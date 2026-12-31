/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Switchboard on the Brick: ports from brickio's midi, routes from sb.c, four pages. */
#define _GNU_SOURCE
#include <SDL2/SDL.h>
#include <ctype.h>
#include <dirent.h>
#include <pthread.h>
#include <sched.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>
#include "brick_input.h"
#include "gfx.h"
#include "midi.h"
#include "sb.h"
#include "loopremix.h"
#include "appupdate.h"
#include "update.h"
#include "web.h"
#define W 640
#define H 480
#define BG 0x14171a
#define PANEL 0x20262b
#define INK 0xe8e6df
#define DIM 0x8b9398
#define ACC 0xf2a33a
#define GOOD 0x5fc48f
#define BAD 0xe8604c
static uint64_t now_ns(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1000000000ull + t.tv_nsec; }
static Sb sb; static SbProfile prof[SB_PROFILES]; static pthread_mutex_t mu;     /* (in main: whoever holds it runs at the most urgent waiter's priority) */
/* ------------------------------------------------------------ devices <-> ports */
static SbParse ps[SB_PORTS]; static int dev_of[SB_PORTS]; static atomic_uint act_in[SB_PORTS], act_out[SB_PORTS];
static struct { char t[72]; uint32_t c; } mon[64]; static int nmon; static int mon_hold, mon_clock;
static int quiet[SB_PORTS];      /* a service file is going there: nothing else may */
static struct { int port, n, of; char what[64]; } job = {.port = -1};
static int setp = -1, setc, setask, setv[128];  /* the settings page: its port, and what the device said (SB_ASK: nothing yet) */
static uint8_t *wcap; static int nwcap, wcap_port = -1;      /* the computer listens here */
static uint8_t *cap; static int ncap, cap_port = -1; static uint64_t cap_t; static int cap_n;     /* a dump being caught */
static int cur_port; static uint64_t cur_t;
static int last_pc = -1, last_pc_port = -1, last_pc_ch;
static void describe(int in, int port, const uint8_t *b, int n)
{
    if (mon_hold || (b[0] >= 0xf8 && !mon_clock)) return;
    char m[48]; int c = (b[0] & 15) + 1;
    switch (b[0] & 0xf0) {
    case 0x90: snprintf(m, sizeof m, "ch%-2d note %3d  vel %d", c, b[1], b[2]); break;
    case 0x80: snprintf(m, sizeof m, "ch%-2d off  %3d", c, b[1]); break;
    case 0xb0: snprintf(m, sizeof m, "ch%-2d CC %3d = %d", c, b[1], b[2]); break;
    case 0xc0: snprintf(m, sizeof m, "ch%-2d program %d", c, b[1] + 1); break;
    case 0xd0: snprintf(m, sizeof m, "ch%-2d pressure %d", c, b[1]); break;
    case 0xa0: snprintf(m, sizeof m, "ch%-2d key %d pressure %d", c, b[1], b[2]); break;
    case 0xe0: snprintf(m, sizeof m, "ch%-2d bend %+d", c, (b[1] | b[2] << 7) - 8192); break;
    default: if (b[0] == 0xf0) snprintf(m, sizeof m, "SysEx %d bytes", n); else snprintf(m, sizeof m, "%s", b[0] == 0xf8 ? "clock" : b[0] == 0xfa ? "start" : b[0] == 0xfb ? "continue" : b[0] == 0xfc ? "stop" : "position"); }
    snprintf(mon[nmon & 63].t, sizeof mon[0].t, "%s %-14.14s %s", in ? "IN " : "OUT", sb.port[port].name, m); mon[nmon & 63].c = in ? INK : DIM; nmon++;
}
static void emit(void *ud, int port, const uint8_t *b, int n)
{
    if (dev_of[port] < 0 || (quiet[port] && ud != quiet)) return;
    midi_send_to(dev_of[port], b, n); if (b[0] != 0xf8) atomic_store(&act_out[port], SDL_GetTicks()); describe(0, port, b, n);
}
static void got(void *ud, const uint8_t *b, int n)
{
    (void)ud; if (b[0] != 0xf8) atomic_store(&act_in[cur_port], SDL_GetTicks()); describe(1, cur_port, b, n);
    if ((b[0] & 0xf0) == 0xc0) last_pc = b[1], last_pc_port = cur_port, last_pc_ch = b[0] & 15;
    if (wcap_port == cur_port && b[0] < 0xf8 && nwcap + n <= 1 << 18) memcpy(wcap + nwcap, b, n), nwcap += n;
    if (b[0] == 0xf0 && setp == cur_port && sb.port[setp].profile >= 0) { int v, id = sb_setting_heard(&prof[sb.port[setp].profile], b, n, &v); if (id >= 0) { setv[id] = v; return; } }
    if (b[0] == 0xf0 && cap_port == cur_port) { if (ncap + n <= 1 << 20) memcpy(cap + ncap, b, n), ncap += n, cap_n++; cap_t = cur_t; return; }
    sb_in(&sb, cur_port, b, n, cur_t);
}
static unsigned gen_seen = ~0u; static int count_seen = -1;
static void look_ports(void)        /* (locked) brickio's numbers move when something is pulled out: go by name */
{
    unsigned g = midi_ports_gen(); int n = midi_count(); if (g == gen_seen && n == count_seen) return;
    gen_seen = g; count_seen = n;
    for (int i = 0; i < SB_PORTS; i++) dev_of[i] = -1, sb.port[i].here = 0;
    for (int d = 0; d < n; d++) { char nm[40], u[40]; if (!midi_port_name(d, nm, sizeof nm)) continue;
        snprintf(u, sizeof u, "%s", nm);
        for (int k = 2; k <= SB_PORTS + 1; k++) { int p = sb_port(&sb, u); if (p < 0) break; if (dev_of[p] < 0) { dev_of[p] = d; sb.port[p].here = 1; if (!ps[p].sx) ps[p].sx = malloc(SB_SYXBUF); break; } snprintf(u, sizeof u, "%.32s #%d", nm, k); } }
}
static void raw(int dev, const uint8_t *b, int n, uint64_t t, void *ud)
{
    (void)ud; pthread_mutex_lock(&mu); look_ports();
    for (int p = 0; p < sb.nport; p++) if (dev_of[p] == dev) { cur_port = p; cur_t = t; sb_feed(&ps[p], b, n, got, NULL); break; }
    pthread_mutex_unlock(&mu);
}
/* the effects' own thread: a look every millisecond, only while a route has one */
static atomic_int fx_live, fx_stop;
static void *fx_loop(void *ud)
{
    (void)ud; struct sched_param sp = {.sched_priority = 30}; pthread_setschedparam(pthread_self(), SCHED_FIFO, &sp);      /* (below brickio's reader) */
    struct timespec w; clock_gettime(CLOCK_MONOTONIC, &w);
    while (!atomic_load(&fx_stop)) {
        w.tv_nsec += atomic_load(&fx_live) ? 1000000 : 10000000; if (w.tv_nsec >= 1000000000) w.tv_nsec -= 1000000000, w.tv_sec++;
        clock_nanosleep(CLOCK_MONOTONIC, TIMER_ABSTIME, &w, NULL); if (!atomic_load(&fx_live)) { clock_gettime(CLOCK_MONOTONIC, &w); continue; }
        pthread_mutex_lock(&mu); uint64_t t = now_ns(); sb_fx_run(&sb, t); pthread_mutex_unlock(&mu);
        if (t > (uint64_t)w.tv_sec * 1000000000ull + w.tv_nsec + 20000000ull) clock_gettime(CLOCK_MONOTONIC, &w);     /* held up: no rush to catch up */
    }
    return NULL;
}
/* ------------------------------------------------------------ patches: files in patches/<device>/ */
typedef struct { char dev[32], name[64]; int svc; } Pat; static Pat pat[2000]; static int npat; static char note[80]; static Uint32 note_t;
static void say(const char *s) { snprintf(note, sizeof note, "%s", s); note_t = SDL_GetTicks(); }
static int pcmp(const void *a, const void *b) { const Pat *x = a, *y = b; int k = x->svc - y->svc; if (!k) k = strcasecmp(x->dev, y->dev); return k ? k : strcasecmp(x->name, y->name); }
static int is_syx(const char *n) { int l = strlen(n); return n[0] != '.' && l > 4 && l < 64 && !strcasecmp(n + l - 4, ".syx"); }
static int is_patch(const char *n) { int l = strlen(n); return is_syx(n) || (n[0] != '.' && l > 4 && l < 64 && !strcasecmp(n + l - 4, ".snp")); }   /* .snp: knob positions, as plain MIDI */
static void scan_patches(void)
{
    npat = 0; mkdir("import", 0755);
    for (int sv = 0; sv < 2; sv++) { const char *top = sv ? "service" : "patches"; mkdir(top, 0755); DIR *d = opendir(top); if (!d) continue;
        for (struct dirent *e; (e = readdir(d));) { if (e->d_name[0] == '.' || e->d_name[0] == '_' || strlen(e->d_name) > 31) continue;
            char p[80]; snprintf(p, sizeof p, "%s/%.40s", top, e->d_name); DIR *q = opendir(p); if (!q) continue;
            for (struct dirent *f; (f = readdir(q)) && npat < 2000;) if (is_patch(f->d_name)) snprintf(pat[npat].dev, 32, "%.31s", e->d_name), pat[npat].svc = sv, snprintf(pat[npat++].name, 64, "%.63s", f->d_name);
            closedir(q); }
        closedir(d); }
    qsort(pat, npat, sizeof *pat, pcmp);
}
static uint8_t *slurp(const char *p, int *n) { FILE *f = fopen(p, "rb"); if (!f) return NULL; fseek(f, 0, SEEK_END); long l = ftell(f); rewind(f); uint8_t *b = l >= 0 && l < 1 << 22 ? malloc(l + 1) : NULL; if (b && fread(b, 1, l, f) != (size_t)l) free(b), b = NULL; fclose(f); if (b) b[l] = 0, *n = l; return b; }
static int spill(const char *p, const void *b, int n)    /* beside, then over: a pulled plug never leaves half a file */
{ char t[200]; snprintf(t, sizeof t, "%s.new", p); FILE *f = fopen(t, "wb"); if (!f) return 0; int k = fwrite(b, 1, n, f) == (size_t)n; k &= !fflush(f) && !fsync(fileno(f)); k &= !fclose(f); if (!k || rename(t, p)) { unlink(t); return 0; } return 1; }
static const char *port_dir(int p) { return sb.port[p].profile >= 0 && prof[sb.port[p].profile].name[0] ? prof[sb.port[p].profile].name : sb.port[p].name; }
static void cleanname(char *o, int no, const uint8_t *s, int n) { int k = 0; for (int i = 0; i < n && k < no - 1; i++) if (isalnum(s[i]) || strchr(" _-+", s[i])) if (s[i]) o[k++] = s[i]; while (k && o[k - 1] == ' ') k--; o[k] = 0; }
/* one file for each message, named as the device names them when its profile knows where */
static int store(const char *dev, const SbProfile *q, const char *base, const uint8_t *b, int n)
{
    char dir[60]; cleanname(dir, 32, (const uint8_t *)dev, strlen(dev)); if (!dir[0]) strcpy(dir, "Other"); char p[200]; snprintf(p, sizeof p, "patches/%s", dir); mkdir(p, 0755);
    int made = 0, msgs = 0, *at = malloc(sizeof(int) * (n / 2 + 2)); if (!at) return 0;       /* the whole messages, a cut one left out */
    uint8_t *w = malloc(n + 1); int wn = 0; if (!w) { free(at); return 0; }
    for (int i = 0; i < n;) { if (b[i] != 0xf0) { i++; continue; } int e = i + 1; while (e < n && b[e] < 0x80) e++; if (e >= n || b[e] != 0xf7) { i = e; continue; } e++; if (!wn || sb_patch_starts(q, b + i, e - i)) at[msgs++] = wn; memcpy(w + wn, b + i, e - i); wn += e - i; i = e; }
    at[msgs] = wn;
    for (int k0 = 0; k0 < msgs; k0++) { b = w; int i = at[k0], e = at[k0 + 1];
        char nm[48] = ""; if (q && q->name_len > 0 && q->name_at >= 0 && i + q->name_at + q->name_len < e) cleanname(nm, 32, b + i + q->name_at, q->name_len);
        if (!nm[0]) { if (msgs > 1) snprintf(nm, sizeof nm, "%.30s %03d", base, made + 1); else snprintf(nm, sizeof nm, "%.30s", base); }
        for (int k = 1; k < 1000; k++) { if (k == 1) snprintf(p, sizeof p, "patches/%s/%s.syx", dir, nm); else snprintf(p, sizeof p, "patches/%s/%s (%d).syx", dir, nm, k); if (access(p, F_OK)) break; }
        made += spill(p, b + i, e - i); }
    free(at); free(w); return made;
}
/* a sender of its own: SysEx rests between messages, and nothing else waits for it */
static struct { int port, svc; char file[128]; } sq[16]; static int sqn; static pthread_cond_t sqc = PTHREAD_COND_INITIALIZER;
static int battery(void) { int v = 100; FILE *f = fopen("/sys/class/power_supply/axp2202-battery/capacity", "r"); if (f) { if (fscanf(f, "%d", &v) != 1) v = 100; fclose(f); } return v; }
static void queue_file(int port, const char *top, const char *file, int svc) { if (sqn < 16 && !strstr(file, "..")) { sq[sqn].port = port; sq[sqn].svc = svc; snprintf(sq[sqn++].file, 128, "%s/%s", top, file); pthread_cond_signal(&sqc); } }   /* (locked) */
static void ask_patch(void *ud, int port, const char *file) { (void)ud; queue_file(port, "patches", file, 0); }
/* one whole message, or one CC; its length, 0 at the end. What is neither is stepped over */
static int next_msg(const uint8_t *b, int n, int *i)
{
    for (; *i < n; ++*i) { int k = *i; if ((b[k] & 0xf0) == 0xb0 && k + 2 < n && b[k + 1] < 128 && b[k + 2] < 128) return 3;
        if (b[k] != 0xf0) continue;
        int e = k + 1; while (e < n && b[e] < 0x80) e++;
        if (e < n && b[e] == 0xf7) return e + 1 - k; }
    return 0;
}
static void *sender(void *ud)
{
    (void)ud; for (;;) { pthread_mutex_lock(&mu); while (!sqn) pthread_cond_wait(&sqc, &mu); int port = sq[0].port, svc = sq[0].svc; char f[128]; memcpy(f, sq[0].file, 128); memmove(sq, sq + 1, --sqn * sizeof *sq); int gap = sb.port[port].profile >= 0 ? prof[sb.port[port].profile].gap_ms : 60; pthread_mutex_unlock(&mu);
        int n = 0; uint8_t *b = slurp(f, &n); if (!b) { say("That file is gone"); continue; }
        int all = 0, done = 0; for (int i = 0, l; (l = next_msg(b, n, &i)); i += l) all++;
        unsigned lost = midi_dropped(); int gone = 0;
        pthread_mutex_lock(&mu);
        if (svc) { for (int r = 0; r < sb.nroute; r++) if (sb.route[r].dst == port) sb_route_flush(&sb, r); quiet[port] = 1; if (gap < 100) gap = 100; job.port = port; job.n = 0; job.of = all; snprintf(job.what, sizeof job.what, "%.60s", strrchr(f, '/') + 1); }
        pthread_mutex_unlock(&mu); if (svc) usleep(300000);
        for (int i = 0, l; !gone && (l = next_msg(b, n, &i)); i += l) { pthread_mutex_lock(&mu); if (dev_of[port] < 0) gone = 1; else { emit(quiet, port, b + i, l); done++; if (svc) job.n = done; } pthread_mutex_unlock(&mu); usleep(l == 3 ? 1500 : l * 320 + gap * 1000); }
        pthread_mutex_lock(&mu); if (svc) { quiet[port] = 0; job.port = -1; } pthread_mutex_unlock(&mu);
        char t[80]; if (gone && done < all) snprintf(t, sizeof t, "%s left after %d of %d messages", sb.port[port].name, done, all); else if (midi_dropped() != lost) snprintf(t, sizeof t, "Some of it did not go out: send it again"); else snprintf(t, sizeof t, "Sent, %d message%s", all, all == 1 ? "" : "s"); say(t); fprintf(stderr, "sent %s: %d of %d, %s\n", f, done, all, t);
        free(b); }
    return NULL;
}
static void import_all(void)
{
    DIR *d = opendir("import"); if (!d) return; int n = 0, files = 0;
    for (struct dirent *e; (e = readdir(d));) if (is_syx(e->d_name)) { char p[120], q[140]; snprintf(p, sizeof p, "import/%.63s", e->d_name); int l; uint8_t *b = slurp(p, &l); if (!b) continue;
        char base[64], dev[32] = "Imported"; snprintf(base, sizeof base, "%.*s", (int)strlen(e->d_name) - 4, e->d_name); const SbProfile *pf = NULL;
        for (int i = 0; i < sb.nprof; i++) if (prof[i].name[0] && !strncasecmp(base, prof[i].name, strlen(prof[i].name))) pf = &prof[i], snprintf(dev, sizeof dev, "%s", prof[i].name);    /* "K3m pads.syx" goes to the K3m */
        int k = store(dev, pf, base, b, l); free(b); n += k; if (k) { files++; mkdir("import/done", 0755); snprintf(q, sizeof q, "import/done/%.63s", e->d_name); rename(p, q); } }
    closedir(d); if (files) { char t[80]; snprintf(t, sizeof t, "Imported %d patches from %d files", n, files); say(t); }
}
static void load_profiles(void)
{
    DIR *d = opendir("profiles"); if (!d) return;
    for (struct dirent *e; (e = readdir(d)) && sb.nprof < SB_PROFILES;) { int l = strlen(e->d_name); if (e->d_name[0] == '.' || l < 5 || strcasecmp(e->d_name + l - 4, ".txt")) continue; char p[300], er[40]; snprintf(p, sizeof p, "profiles/%s", e->d_name); int n; char *t = (char *)slurp(p, &n); if (!t) continue;
        SbProfile *q = &prof[sb.nprof]; if (sb_profile_parse(q, t, er, sizeof er)) { if (!q->name[0]) snprintf(q->name, sizeof q->name, "%.*s", l - 4 > 23 ? 23 : l - 4, e->d_name); sb.nprof++; } if (er[0]) fprintf(stderr, "profile %s: %s\n", e->d_name, er); free(t); }
    closedir(d);
}
/* ------------------------------------------------------------ screen */
static SDL_Window *win; static SDL_Renderer *ren; static SDL_Texture *tex; static uint32_t fb[W * H]; static int reset;
static void make_screen(int r) { if (tex) SDL_DestroyTexture(tex), tex = NULL; if (r) { if (ren) SDL_DestroyRenderer(ren); ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_ACCELERATED); if (!ren) ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE); SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "1"); }
    tex = ren ? SDL_CreateTexture(ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, W, H) : NULL; if (tex) SDL_SetTextureBlendMode(tex, SDL_BLENDMODE_NONE); }
static void screen_wake(void) { const char *c = getenv("SK_SCREEN_WAKE"); if (!c || !*c) return; pid_t p = fork(); if (!p) { if (!fork()) { execl("/bin/sh", "sh", c, (char *)NULL); _exit(127); } _exit(0); } if (p > 0) waitpid(p, NULL, 0); }
static void present(void) { static int f; for (int i = 0; i < W * H; i++) fb[i] |= 0xff000000u; if (reset) make_screen(reset == 2), reset = 0; int bad = !tex || SDL_UpdateTexture(tex, NULL, fb, W * 4) < 0; if (ren) { SDL_RenderClear(ren); if (tex) bad |= SDL_RenderCopy(ren, tex, NULL, NULL) < 0; SDL_RenderPresent(ren); } if (bad && f % 60 == 59) make_screen(1); if (++f == 10) screen_wake(); if (f == 85 && getenv("SK_SCREEN_WAKE")) make_screen(1); }
static void txt(int x, int y, const char *s, uint32_t c) { gfx_text(x, y, s, c, FONT_SMALL); }
static void fit(char *o, const char *s, int w) { snprintf(o, 64, "%.60s", s); while (*o && gfx_text_w(o, FONT_SMALL) > w) o[strlen(o) - 1] = 0; }
enum { PG_ROUTES, PG_PATCHES, PG_SONGS, PG_PORTS, PG_SETUPS, PG_MONITOR, PG_N }; static const char *const pgn[PG_N] = {"ROUTES", "PATCHES", "SONGS", "PORTS", "SETUPS", "MONITOR"};
static char setup[200][44]; static int nsetup;      /* the whole of Switchboard, kept under a name: setups/NAME.txt */
static int scmp(const void *a, const void *b) { return strcasecmp(a, b); }
static void scan_setups(void) { nsetup = 0; mkdir("setups", 0755); DIR *d = opendir("setups"); if (!d) return; for (struct dirent *e; (e = readdir(d)) && nsetup < 200;) { int l = strlen(e->d_name); if (e->d_name[0] != '.' && l > 4 && l < 44 && !strcasecmp(e->d_name + l - 4, ".txt")) snprintf(setup[nsetup++], 44, "%.43s", e->d_name); } closedir(d); qsort(setup, nsetup, sizeof *setup, scmp); }
static int setup_save(const char *name) { static char t[65536]; char p[80]; int n = sb_save(&sb, t, sizeof t); snprintf(p, sizeof p, "setups/%s", name); mkdir("setups", 0755); int ok = n > 0 && spill(p, t, n); scan_setups(); return ok; }
static int grid = 1, gx, gy;     /* ROUTES as a grid: from each row's port, to each column's */
static int grid_ports(uint8_t *v) { int n = 0; for (int i = 0; i < sb.nport; i++) { int k = sb.port[i].here; for (int j = 0; j < sb.nroute && !k; j++) k = sb.route[j].src == i || sb.route[j].dst == i; if (k) v[n++] = i; } return n; }
static int grid_cell(int a, int b, int *first, int *plain) { int on = 0, all = 0; *first = -1; *plain = 1; for (int i = 0; i < sb.nroute; i++) { SbRoute *q = &sb.route[i]; if (q->src != a || q->dst != b) continue; all++; if (*first < 0 || (q->on && !sb.route[*first].on)) *first = i; if (q->on) on++;
    if (q->on && ((q->types | SB_SYSEX) != SB_ALL || q->chans != 0xffff || q->chan >= 0 || q->transpose || q->lo || q->hi != 127 || q->from >= 0 || sb_fx_on(q))) *plain = 0; } return on ? on : all ? -1 : 0; }     /* routes on, -1: only ones that are off */
static Uint32 setwait; static int kb, kbx, kby, kbn; static char kbt[33], kbwhat[40]; enum { KB_SETUP = 1, KB_PATCH, KB_SONG, KB_WHOLE, KB_REWHOLE };
static const char *const kbk[4] = {"ABCDEFGHIJ", "KLMNOPQRST", "UVWXYZ+-_ ", "0123456789"};
static void kb_open(int why, const char *what, const char *was) { kb = why; kbx = kby = 0; snprintf(kbwhat, sizeof kbwhat, "%s", what); snprintf(kbt, sizeof kbt, "%.32s", was); kbn = strlen(kbt); }
static int page, cur[PG_N], edit = -1, efield, target, asking; static char ask_t[64];
enum { F_SRC, F_DST, F_ON, F_CHAN, F_TRANS, F_LO, F_HI, F_NOTES, F_CC, F_PCH, F_BEND, F_TOUCH, F_CLOCK, F_SYX, F_FROM, F_TO, F_CURVE, F_COUNT };
static const char *const fn[F_COUNT] = {"From", "To", "On", "Channel out", "Transpose", "Lowest note", "Highest note", "Notes", "Controls (CC)", "Programs", "Bend", "Pressure", "Clock", "SysEx", "Shape: take", "Shape: send as", "Shape: curve"};
static void ctl_name(int v, char *o) { if (v < 0) strcpy(o, "off"); else if (v == SB_SRC_AT) strcpy(o, "pressure"); else if (v == SB_SRC_BEND) strcpy(o, "bend"); else sprintf(o, "CC %d", v); }
static const int fbit[F_COUNT] = {[F_NOTES] = SB_NOTE, [F_CC] = SB_CC, [F_PCH] = SB_PC, [F_BEND] = SB_BEND, [F_TOUCH] = SB_TOUCH, [F_CLOCK] = SB_CLOCK, [F_SYX] = SB_SYSEX};
static void field(int r, int f, char *o)
{
    SbRoute *q = &sb.route[r]; *o = 0;
    switch (f) { case F_SRC: strcpy(o, sb.port[q->src].name); break; case F_DST: strcpy(o, sb.port[q->dst].name); break; case F_ON: strcpy(o, q->on ? "on" : q->looped ? "off: it went in a circle" : "off"); break;
    case F_CHAN: if (q->chan < 0) strcpy(o, "as it comes"); else sprintf(o, "%d", q->chan + 1); break; case F_TRANS: sprintf(o, "%+d", q->transpose); break; case F_LO: sprintf(o, "%d", q->lo); break; case F_HI: sprintf(o, "%d", q->hi); break;
    case F_FROM: ctl_name(q->from, o); break; case F_TO: ctl_name(q->to, o); break; case F_CURVE: sprintf(o, "%+d", q->curve); break; default: strcpy(o, q->types & fbit[f] ? "pass" : "stop"); }
}
/* after a route's own fields: its three effects, each with its settings, and the tempo they go by */
enum { FK_ROUTE, FK_TYPE, FK_PARAM, FK_TEMPO };
static int fcount(int r) { int n = F_COUNT + SB_FXS + 1; for (int i = 0; i < SB_FXS; i++) n += sb_fx_params(sb.route[r].fx[i].type); return n; }
static int fkind(int r, int f, int *slot, int *par)
{
    *slot = *par = 0; if (f < F_COUNT) return FK_ROUTE; f -= F_COUNT;
    for (int i = 0; i < SB_FXS; i++) { int n = sb_fx_params(sb.route[r].fx[i].type); *slot = i; if (!f) return FK_TYPE; if (f <= n) { *par = f - 1; return FK_PARAM; } f -= n + 1; }
    return FK_TEMPO;
}
static void fshow(int r, int f, char *name, char *o)
{
    int s, p, k = fkind(r, f, &s, &p); SbFx *x = &sb.route[r].fx[s];
    if (k == FK_ROUTE) { strcpy(name, fn[f]); field(r, f, o); } else if (k == FK_TYPE) { sprintf(name, "Effect %d", s + 1); strcpy(o, sb_fx_name(x->type)); }
    else if (k == FK_PARAM) { snprintf(name, 60, "   %s", sb_fx_param(x->type, p)); sb_fx_text(x, p, o, 60); }
    else { strcpy(name, "Tempo for effects"); if (sb_fx_external(&sb)) strcpy(o, "following the clock"); else sprintf(o, "%d", sb.bpm ? sb.bpm : 120); }
}
static int wrap(int v, int n) { return n ? (v % n + n) % n : 0; }
static int clampi(int v, int a, int b) { return v < a ? a : v > b ? b : v; }
static void turn(int r, int f, int d)
{
    SbRoute *q = &sb.route[r]; int s, p, kind = fkind(r, f, &s, &p);
    if (kind == FK_TYPE) { sb_fx_type(&sb, r, s, wrap(q->fx[s].type + (d > 0 ? 1 : -1), SB_FX_COUNT)); return; }
    if (kind == FK_PARAM) { q->fx[s].p[p] = sb_fx_clamp(q->fx[s].type, p, q->fx[s].p[p] + d); return; }       /* as it plays */
    if (kind == FK_TEMPO) { sb_fx_tempo(&sb, (sb.bpm ? sb.bpm : 120) + d, now_ns()); return; }
    sb_route_flush(&sb, r);
    switch (f) { case F_SRC: q->src = wrap(q->src + d, sb.nport); break; case F_DST: q->dst = wrap(q->dst + d, sb.nport); break; case F_ON: q->on ^= 1; q->looped = 0; break; case F_CHAN: q->chan = wrap(q->chan + 1 + d, 17) - 1; break;
    case F_TRANS: q->transpose = clampi(q->transpose + d, -60, 60); break; case F_LO: q->lo = clampi(q->lo + d, 0, q->hi); break; case F_HI: q->hi = clampi(q->hi + d, q->lo, 127); break;
    case F_FROM: q->from = wrap(q->from + 1 + d, 131) - 1; if (q->from >= 0 && q->to < 0) q->to = 11; break; case F_TO: q->to = wrap((q->to < 0 ? 0 : q->to) + d, 130); break; case F_CURVE: q->curve = clampi(q->curve + d * 5, -100, 100); break; default: q->types ^= fbit[f]; }
}
static atomic_int web_dirty;
static int dirty; static Uint32 dirty_t;
static void touch(void) { dirty = 1; dirty_t = SDL_GetTicks(); }
static void lamp(int x, int y, unsigned t, int here) { uint32_t c = !here ? 0x3a4248 : SDL_GetTicks() - t < 120 && t ? ACC : GOOD; gfx_disc(x, y, 5, c); }
static int list_top(int c, int n, int rows) { int t = c - rows / 2; if (t > n - rows) t = n - rows; return t < 0 ? 0 : t; }
static void bar(int y, int on) { gfx_fill(12, y - 4, W - 24, 28, on ? 0x33414a : PANEL); if (on) gfx_fill(12, y - 4, 4, 28, ACC); }
/* the remix, played with the buttons: TYPE and VARIATION as the RS7000's two knobs, REMIX, and back to the loop */
static int rmx = -1;          /* the slot on the screen, of route `edit` */
static LoopRemix *rmx_at(void) { return edit >= 0 && rmx >= 0 ? sb_fx_loopremix(&sb, edit, rmx) : NULL; }
static void rmx_press(int k)
{
    SbFx *f = &sb.route[edit].fx[rmx]; int kinds = f->learn[SB_RX_EXTENDED] ? LR_KINDS : LR_ORIGINAL; uint64_t t = now_ns();
    if (k == BI_A || k == BI_F1 || k == BI_R1) sb_fx_remix(&sb, edit, rmx, 1, t);          /* (R1: until it is let go) */
    else if (k == BI_B || k == BI_F2) sb_fx_remix(&sb, edit, rmx, 0, t);
    else if (k == BI_Y) sb_fx_remix(&sb, edit, rmx, 2, t);
    else if (k == BI_SELECT) { sb_fx_remix(&sb, edit, rmx, 0, t); rmx = -1; touch(); }
    else { if (k == BI_LEFT || k == BI_RIGHT) f->p[1] = wrap(f->p[1] + (k == BI_RIGHT ? 1 : -1), LR_TYPES);
        if (k == BI_UP || k == BI_DOWN) { int v = wrap(f->p[2] * LR_VARS + f->p[3] + (k == BI_UP ? 1 : -1), kinds * LR_VARS); f->p[2] = v / LR_VARS; f->p[3] = v % LR_VARS; }
        if (k == BI_L2 || k == BI_R2) f->p[2] = wrap(f->p[2] + (k == BI_R2 ? 1 : -1), kinds);
        if (k == BI_X) { f->learn[SB_RX_EXTENDED] ^= 1; if (!f->learn[SB_RX_EXTENDED] && f->p[2] >= LR_ORIGINAL) f->p[2] = LR_NORMAL; }
        if (k == BI_L1) { if (!f->learn[SB_RX_EXTENDED]) say("That is one of the extended ones: X"); else f->learn[SB_RX_EVERY] = f->learn[SB_RX_EVERY] >= 8 ? 0 : f->learn[SB_RX_EVERY] ? f->learn[SB_RX_EVERY] * 2 : 1; }
        touch(); }
}
static void rmx_draw(LoopRemix *x)
{
    const SbFx *f = &sb.route[edit].fx[rmx]; int step, st = lr_state(x, &step), ext = f->learn[SB_RX_EXTENDED]; char t[80]; uint8_t from[16], mark[16]; lr_map(f->p[1], f->p[2], f->p[3], from, mark);
    gfx_fill(16, 76, 296, 74, PANEL); txt(28, 84, "TYPE", DIM); txt(28 + 170, 84, "LEFT/RIGHT", DIM); sprintf(t, "%d", f->p[1] + 1); gfx_text(28, 108, t, INK, FONT_LARGE);
    gfx_fill(328, 76, 296, 74, PANEL); txt(340, 84, "VARIATION", DIM); txt(340 + 194, 84, "UP/DOWN", DIM); snprintf(t, sizeof t, "%s %d", lr_kind_name[f->p[2]], f->p[3] + 1); gfx_text(340, 108, t, f->p[2] >= LR_ORIGINAL ? ACC : INK, FONT_LARGE);
    for (int i = 0; i < 16; i++) { int a = 16 + i * 38, now = i == step && st != LR_LISTENING, src = st == LR_PLAYING ? from[i] : i; gfx_fill(a, 166, 36, 74, now ? INK : i % 4 ? PANEL : 0x2a343b); int h = 6 + src * 4; if (st != LR_PLAYING || mark[i] != 2) gfx_fill(a + 4, 236 - h, 28, h, st != LR_PLAYING ? DIM : mark[i] ? ACC : GOOD); sprintf(t, "%d", from[i] + 1); txt(a + 18 - gfx_text_w(t, FONT_SMALL) / 2, 246, t, mark[i] == 2 ? 0x4a555d : mark[i] ? ACC : INK); }
    const char *say_ = st == LR_PLAYING ? "REMIX" : f->p[0] ? "REMIX, when a whole loop is in" : st == LR_READY ? "LOOP" : "Listening for a whole loop"; gfx_fill(16, 276, 608, 44, st == LR_PLAYING ? ACC : PANEL); gfx_text(28, 284, say_, st == LR_PLAYING ? BG : st == LR_READY ? GOOD : DIM, FONT_LARGE);
    txt(28, 332, "A  remix", INK); txt(230, 332, "B  back to the loop", INK); txt(28, 356, "Y  another one", INK); txt(230, 356, "R1 held  remix till let go", INK); txt(28, 380, "L2/R2  kind", INK);
    snprintf(t, sizeof t, "X  extended: %s", ext ? "on" : "off, as the RS7000"); txt(230, 380, t, ext ? ACC : INK); if (ext) { if (f->learn[SB_RX_EVERY]) sprintf(t, "L1  a new one every %d bar%s", f->learn[SB_RX_EVERY], f->learn[SB_RX_EVERY] > 1 ? "s" : ""); else strcpy(t, "L1  a new one by itself: no"); txt(230, 404, t, INK); }
}
static void draw(void)
{
    gfx_clear(BG); int x = 16; for (int i = 0; i < PG_N; i++) { int w = gfx_text_w(pgn[i], FONT_SMALL); if (i == page) gfx_fill(x - 6, 8, w + 12, 28, ACC); txt(x, 12, pgn[i], i == page ? BG : DIM); x += w + 26; }
    int here = 0; for (int i = 0; i < sb.nport; i++) here += sb.port[i].here; char t[128], a[64], b[64]; snprintf(t, sizeof t, "%d ports", here); txt(W - 16 - gfx_text_w(t, FONT_SMALL), 12, t, here ? GOOD : DIM);
    const char *help = "";
    LoopRemix *rx = page == PG_ROUTES ? rmx_at() : NULL;
    if (rx) { SbRoute *q = &sb.route[edit]; snprintf(t, sizeof t, "%.30s  ->  %.30s", sb.port[q->src].name, sb.port[q->dst].name); fit(a, t, 600); txt(16, 48, a, ACC); rmx_draw(rx); help = "SELECT done   START panic"; }
    else if (page == PG_ROUTES && edit >= 0) { SbRoute *q = &sb.route[edit]; int all = fcount(edit), top, sl, pa; if (efield >= all) efield = all - 1; top = list_top(efield, all, 11); snprintf(t, sizeof t, "%.30s  ->  %.30s", sb.port[q->src].name, sb.port[q->dst].name); fit(a, t, 600); txt(16, 48, a, ACC);
        for (int i = 0; i < 11 && top + i < all; i++) { int f = top + i, y = 80 + i * 31, k = fkind(edit, f, &sl, &pa); char nm[64]; bar(y, f == efield); fshow(edit, f, nm, a); txt(28, y, nm, k == FK_TYPE ? INK : DIM); fit(b, a, 330); txt(270, y, b, k == FK_TYPE && q->fx[sl].type ? ACC : INK); }
        help = fkind(edit, efield, &sl, &pa) == FK_PARAM && sb_fx_can_learn(&q->fx[sl], pa) ? "LEFT/RIGHT change   hold a chord, A learns it   B back" : "LEFT/RIGHT change   L2/R2 by ten   X remix   B back"; }
    else if (page == PG_ROUTES && grid) { uint8_t v[SB_PORTS]; int nv = grid_ports(v); gx = clampi(gx, 0, nv ? nv - 1 : 0); gy = clampi(gy, 0, nv ? nv - 1 : 0); if (!nv) txt(28, 80, "Plug a MIDI device or hub into the top port.", INK);
        int top = list_top(gy, nv, 10), left = list_top(gx, nv, 11);
        if (nv) txt(16, 48, "FROM", DIM), txt(180, 48, "TO", DIM);
        for (int i = 0; i < 11 && left + i < nv; i++) { sprintf(t, "%d", left + i + 1); int x = 214 + i * 38; if (left + i == gx) gfx_fill(x, 44, 36, 24, 0x33414a); txt(x + 18 - gfx_text_w(t, FONT_SMALL) / 2, 48, t, left + i == gx ? ACC : INK); }
        for (int j = 0; j < 10 && top + j < nv; j++) { int y = 72 + j * 32, a0 = v[top + j]; gfx_fill(12, y, 200, 30, top + j == gy ? 0x33414a : PANEL); lamp(24, y + 14, act_in[a0], sb.port[a0].here); sprintf(t, "%d ", top + j + 1); strcat(t, sb.port[a0].name); fit(a, t, 170); txt(36, y + 7, a, !sb.port[a0].here ? DIM : top + j == gy ? ACC : INK);
            for (int i = 0; i < 11 && left + i < nv; i++) { int b0 = v[left + i], f, pl, k = grid_cell(a0, b0, &f, &pl), x = 214 + i * 38, me = left + i == gx && top + j == gy; gfx_fill(x, y, 36, 30, me ? INK : left + i == gx || top + j == gy ? 0x33414a : PANEL); if (me) gfx_fill(x + 2, y + 2, 32, 26, PANEL);
                if (k > 0) { gfx_fill(x + 7, y + 6, 22, 18, ACC); if (!pl) gfx_fill(x + 11, y + 10, 14, 10, PANEL); if (k > 1) { sprintf(t, "%d", k); txt(x + 18 - gfx_text_w(t, FONT_SMALL) / 2, y + 7, t, pl ? BG : ACC); } } else if (k < 0) gfx_fill(x + 11, y + 13, 14, 4, sb.route[f].looped ? BAD : DIM); else if (a0 == b0) gfx_fill(x + 17, y + 14, 2, 2, 0x4a555d); } }
        if (nv) { char c[64]; fit(a, sb.port[v[gy]].name, 250); fit(c, sb.port[v[gx]].name, 250); snprintf(t, sizeof t, "%s  ->  %s", a, c); txt(16, 402, t, ACC); } help = "A on/off  X its details  Y effects  B as a list"; }
    else if (page == PG_ROUTES) { if (!sb.nroute) { txt(28, 80, here ? "No routes yet. A makes the first." : "Plug a MIDI device or hub into the top port.", INK); }
        int top = list_top(cur[0], sb.nroute, 12); for (int i = 0; i < 12 && top + i < sb.nroute; i++) { SbRoute *q = &sb.route[top + i]; int y = 56 + i * 31; bar(y, top + i == cur[0]); lamp(32, y + 9, act_in[q->src], sb.port[q->src].here); uint32_t c = q->on ? INK : DIM;
            fit(a, sb.port[q->src].name, 170); txt(46, y, a, c); txt(224, y, q->looped ? "LOOP" : q->on ? " -> " : "  x ", q->looped ? BAD : q->on ? ACC : DIM); lamp(282, y + 9, act_out[q->dst], sb.port[q->dst].here); fit(a, sb.port[q->dst].name, 170); txt(296, y, a, c);
            *t = 0; if (q->chan >= 0) sprintf(t + strlen(t), "ch%d ", q->chan + 1); if (q->transpose) sprintf(t + strlen(t), "%+d ", q->transpose); if (q->from >= 0) strcat(t, "shaped "); for (int j = 0; j < SB_FXS; j++) if (q->fx[j].type) strcat(t, sb_fx_name(q->fx[j].type)), strcat(t, " "); fit(b, t, 140); txt(480, y, b, ACC); }
        help = "A edit  X new  Y on/off  SELECT remove  B grid"; }
    else if (page == PG_PATCHES) { if (!npat) txt(28, 80, "Put .syx files in this app's import folder,", INK), txt(28, 108, "or press X to catch one from a synth.", INK);
        int top = list_top(cur[1], npat, 11); for (int i = 0; i < 11 && top + i < npat; i++) { Pat *p = &pat[top + i]; int y = 56 + i * 31; bar(y, top + i == cur[1]); fit(a, p->dev, 150); txt(28, y, a, DIM); snprintf(t, sizeof t, "%.*s", (int)strlen(p->name) - 4, p->name); fit(b, t, p->svc ? 300 : 400); txt(200, y, b, INK); if (p->svc) txt(530, y, "SERVICE", BAD); }
        if (sb.nport) { target = clampi(target, 0, sb.nport - 1); snprintf(t, sizeof t, "To: %s", sb.port[target].name); lamp(24, 412, act_out[target], sb.port[target].here); txt(40, 402, t, ACC); }
        if (cap_port >= 0) { if (cap_n) snprintf(t, sizeof t, "Catching: %d messages, %d bytes", cap_n, ncap); else snprintf(t, sizeof t, "Now send the patch from %s", sb.port[cap_port].name); gfx_fill(60, 190, 520, 80, ACC); fit(a, t, 490); txt(76, 220, a, BG); }
        help = "A send  </> port  X catch  Y to song  B name  SELECT del"; }
    else if (page == PG_SONGS) { if (!sb.nsong) { txt(28, 80, "Set the routes up, send a program change", INK); txt(28, 108, "from your sequencer, then press X here.", INK); }
        int top = list_top(cur[2], sb.nsong, 12); for (int i = 0; i < 12 && top + i < sb.nsong; i++) { SbSong *g = &sb.song[top + i]; int y = 56 + i * 31; bar(y, top + i == cur[2]); txt(28, y, g->name, top + i == sb.now_song ? ACC : INK); snprintf(t, sizeof t, "PC %d from %.16s%s%s", g->trig_pc + 1, sb.port[g->trig_port].name, g->bar ? ", on the bar" : ", at once", top + i == sb.next_song ? " ..." : ""); fit(a, t, 400); txt(200, y, a, DIM); }
        help = "A go  X keep now  Y bar/at once  B name  SELECT remove"; }
    else if (page == PG_PORTS && setp >= 0) { SbProfile *p = &prof[sb.port[setp].profile]; int all = p->nset + p->naction, top = list_top(setc, all, 11); snprintf(t, sizeof t, "%s settings", p->name); txt(16, 50, t, ACC);
        for (int i = 0; i < 11 && top + i < all; i++) { int y = 84 + i * 31; bar(y, top + i == setc); if (top + i >= p->nset) { txt(28, y, p->action[top + i - p->nset].name, GOOD); continue; }
            SbSetting *q = &p->set[top + i]; int v = setv[q->id]; const SbChoice *c = v == SB_ASK ? NULL : sb_choice(p, q->id, v, 0); int has = sb_choice(p, q->id, SB_ASK, 1) != NULL; txt(28, y, q->name, v == SB_ASK ? DIM : INK);
            if (v == SB_ASK) strcpy(t, "?"); else if (c) snprintf(t, sizeof t, "%s", c->name); else sprintf(t, has ? "%d (other)" : q->lo < 0 ? "%+d" : "%d", v); fit(a, t, has ? 280 : 90); txt(has ? 330 : 400, y, a, v == q->def || v == SB_ASK ? DIM : ACC);
            if (!has) { snprintf(t, sizeof t, "%d-%d, usual %d", q->lo, q->hi, q->def); if (q->lo < 0) snprintf(t, sizeof t, "%d to %+d", q->lo, q->hi); fit(a, t, 170); txt(470, y, a, 0x55606a); } }
        help = setc >= p->nset ? "A do it  B back" : "LEFT/RIGHT change  Y usual  SELECT save setup  X reread"; }
    else if (page == PG_PORTS) { if (!sb.nport) txt(28, 80, "Plug a MIDI device or hub into the top port.", INK);
        int top = list_top(cur[PG_PORTS], sb.nport, 12); for (int i = 0; i < 12 && top + i < sb.nport; i++) { SbPort *p = &sb.port[top + i]; int y = 56 + i * 31; bar(y, top + i == cur[PG_PORTS]); lamp(32, y + 9, act_in[top + i], p->here); fit(a, p->name, 230); txt(46, y, a, p->here ? INK : DIM); fit(a, p->profile >= 0 ? prof[p->profile].name : "no profile", 170); txt(290, y, a, p->profile >= 0 ? ACC : DIM); txt(480, y, sb_role_names[p->role], DIM); }
        if (sb.nport) { int q = sb.port[clampi(cur[PG_PORTS], 0, sb.nport - 1)].profile; help = q >= 0 && prof[q].nset + prof[q].naction ? "LEFT/RIGHT what is on it  A role  X its settings" : "LEFT/RIGHT what is on it   A its role"; }
        if (web_on()) { char u[48], cd[8]; web_where(u, cd); if (*u) snprintf(t, sizeof t, "Computer: http://%s   code %s", u, cd); else snprintf(t, sizeof t, "Computer: no Wi-Fi yet"); gfx_fill(12, 402, W - 24, 32, 0x33414a); txt(24, 409, t, ACC); } else txt(24, 409, "Y: let a computer on this Wi-Fi in", DIM); }
    else if (page == PG_SETUPS) { txt(16, 50, "Routes, ports and songs, all together", DIM); if (!nsetup) txt(28, 90, "None yet. X keeps what is set now.", INK);
        int top = list_top(cur[page], nsetup, 11); for (int i = 0; i < 11 && top + i < nsetup; i++) { int y = 84 + i * 31; bar(y, top + i == cur[page]); snprintf(t, sizeof t, "%.*s", (int)strlen(setup[top + i]) - 4, setup[top + i]); txt(28, y, t, INK); } help = nsetup ? "A load  X save new  Y save over  B name  SELECT del" : "X save new"; }
    else { for (int i = 0; i < 14; i++) { int k = nmon - 14 + i; if (k >= 0) txt(20, 52 + i * 26, mon[k & 63].t, mon[k & 63].c); } help = "A hold  X clock shown  START panic"; }
    if (kb) { gfx_fill(40, 90, 560, 300, 0x2a343b); txt(64, 106, kbwhat, ACC); gfx_fill(64, 134, 512, 34, BG); snprintf(t, sizeof t, "%s|", kbt); txt(76, 142, t, INK); for (int j = 0; j < 4; j++) for (int i = 0; i < 10; i++) { char c[3] = {kbk[j][i] == ' ' ? 0 : kbk[j][i], 0, 0}; if (!c[0]) strcpy(c, "SP"); int on = i == kbx && j == kby; gfx_fill(64 + i * 52, 186 + j * 42, 46, 36, on ? ACC : PANEL); txt(64 + i * 52 + 23 - gfx_text_w(c, FONT_SMALL) / 2, 194 + j * 42, c, on ? BG : INK); }
        help = "A type  B rub out  Y lower case  X save  SELECT cancel"; }
    gfx_fill(0, H - 40, W, 40, PANEL); if (asking) { gfx_fill(0, H - 40, W, 40, BAD); snprintf(t, sizeof t, "%s  A yes   B no", ask_t); txt(16, H - 30, t, BG); } else if (note[0] && SDL_GetTicks() - note_t < 3000) txt(16, H - 30, note, ACC); else txt(16, H - 30, help, DIM);
}
static void ask(const char *s) { asking = 1; snprintf(ask_t, sizeof ask_t, "%s", s); }
static void kb_done(void)
{
    char nm[40], a[200], b[200]; cleanname(nm, 33, (const uint8_t *)kbt, kbn); int why = kb, c = cur[page]; kb = 0; if (!nm[0]) { say("It needs a name"); return; }
    if (why == KB_SONG && c < sb.nsong) { snprintf(sb.song[c].name, sizeof sb.song[c].name, "%.23s", nm); touch(); }
    else if (why == KB_WHOLE || why == KB_REWHOLE) { char f[44]; snprintf(f, sizeof f, "%.36s.txt", nm); snprintf(b, sizeof b, "setups/%s", f); if (!access(b, F_OK)) { say("That name is taken"); return; }
        if (why == KB_WHOLE) say(setup_save(f) ? "Saved" : "Couldn't save it"); else if (c < nsetup) { snprintf(a, sizeof a, "setups/%s", setup[c]); say(rename(a, b) ? "Couldn't rename it" : "Renamed"); scan_setups(); }
        for (int i = 0; i < nsetup; i++) if (!strcmp(setup[i], f)) cur[page] = i; }
    else if (why == KB_PATCH && c < npat) { const char *top = pat[c].svc ? "service" : "patches"; snprintf(a, sizeof a, "%s/%s/%s", top, pat[c].dev, pat[c].name); snprintf(b, sizeof b, "%s/%s/%s%s", top, pat[c].dev, nm, pat[c].name + strlen(pat[c].name) - 4);
        if (!access(b, F_OK)) { say("That name is taken"); return; } if (rename(a, b)) { say("Couldn't rename it"); return; }
        char was[100], is[100]; snprintf(was, sizeof was, "%s/%s", pat[c].dev, pat[c].name); snprintf(is, sizeof is, "%s%s", b + 8, ""); for (int i = 0; i < sb.nsong; i++) for (int j = 0; j < sb.song[i].nsend; j++) if (!pat[c].svc && !strcmp(sb.song[i].send[j].patch, was)) snprintf(sb.song[i].send[j].patch, 64, "%s", is), touch();
        scan_patches(); say("Renamed"); }
    else if (why == KB_SETUP && setp >= 0) { SbProfile *p = &prof[sb.port[setp].profile]; static uint8_t o[128 * 24]; int n = 0, k = 0; for (int i = 0; i < p->nset; i++) if (!p->set[i].keepout && setv[p->set[i].id] != SB_ASK) n += sb_setting(p, p->set[i].id, setv[p->set[i].id], 0, o + n), k++;
        char dir[40]; cleanname(dir, 32, (const uint8_t *)p->name, strlen(p->name)); snprintf(a, sizeof a, "patches/%s", dir); mkdir(a, 0755); snprintf(b, sizeof b, "%s/%s.syx", a, nm); if (!access(b, F_OK)) { say("That name is taken"); return; } if (!spill(b, o, n)) { say("Couldn't save it"); return; } scan_patches(); char t[80]; snprintf(t, sizeof t, "Saved on PATCHES, %d settings", k); say(t); }
}
static void press(int k)     /* (locked) */
{
    if (k == BI_START) { sb_panic(&sb); say("Panic: every note off"); return; }
    if (job.port >= 0) return;                 /* a service file is going out: hands off */
    if (kb) { if (k == BI_LEFT) kbx = wrap(kbx - 1, 10); if (k == BI_RIGHT) kbx = wrap(kbx + 1, 10); if (k == BI_UP) kby = wrap(kby - 1, 4); if (k == BI_DOWN) kby = wrap(kby + 1, 4); if (k == BI_B && kbn) kbt[--kbn] = 0; if ((k == BI_A || k == BI_Y) && kbn < 32) kbt[kbn++] = k == BI_Y ? tolower(kbk[kby][kbx]) : kbk[kby][kbx], kbt[kbn] = 0; if (k == BI_SELECT) kb = 0; if (k == BI_X) kb_done(); return; }
    if (asking) { int was = asking; asking = 0; if (k != BI_A) return; int c = cur[page];
        if (was == 2) { char f[128]; snprintf(f, sizeof f, "%s/%s", pat[c].dev, pat[c].name); queue_file(target, "service", f, 1); return; }
        if (was == 3) { if (setp < 0) return; SbProfile *p = &prof[sb.port[setp].profile]; int i = setc - p->nset; if (i >= 0 && i < p->naction) { uint8_t m[24]; for (int j = 0; j < p->action[i].n; j++) { int v = p->action[i].msg[j]; m[j] = v >= 0x90 && v <= 0x97 ? (v & 7) << 4 : v; } emit(NULL, setp, m, p->action[i].n); say("Told it"); setwait = SDL_GetTicks() + 500; } return; }
        if (was >= 4 && was <= 6) { if (c >= nsetup) return; char p[80], q[100], nm[44]; snprintf(nm, sizeof nm, "%s", setup[c]); snprintf(p, sizeof p, "setups/%s", nm);
            if (was == 5) { say(setup_save(nm) ? "Saved over" : "Couldn't save it"); return; }
            if (was == 6) { mkdir("setups/_deleted", 0755); snprintf(q, sizeof q, "setups/_deleted/%s", nm); say(rename(p, q) ? "Couldn't delete it" : "Moved to setups/_deleted"); scan_setups(); cur[page] = clampi(c, 0, nsetup ? nsetup - 1 : 0); return; }
            int n; char *f = (char *)slurp(p, &n); if (!f || strncmp(f, "switchboard\t1", 13)) { free(f); say("That file isn't a setup"); return; }
            if (strcmp(nm, "Before loading.txt") && !setup_save("Before loading.txt")) { free(f); say("Couldn't keep the present one: not loaded"); return; }
            for (int i = 0; i < sb.nroute; i++) sb_route_flush(&sb, i); sb.nroute = sb.nsong = sb.bpm = 0; sb.now_song = sb.next_song = -1; edit = setp = -1; gx = gy = cur[PG_ROUTES] = cur[PG_SONGS] = 0; for (int i = 0; i < sb.nport; i++) sb.port[i].role = 0;
            sb_load(&sb, f); free(f); touch(); char t[90]; snprintf(t, sizeof t, "Loaded. Routes: %d, songs: %d", sb.nroute, sb.nsong); say(t); for (int i = 0; i < nsetup; i++) if (!strcmp(setup[i], nm)) cur[page] = i; return; }
        if (page == PG_ROUTES && c < sb.nroute) sb_route_remove(&sb, c), cur[0] = clampi(c, 0, sb.nroute ? sb.nroute - 1 : 0), touch();
        else if (page == PG_SONGS && c < sb.nsong) { memmove(&sb.song[c], &sb.song[c + 1], (--sb.nsong - c) * sizeof *sb.song); sb.now_song = sb.next_song = -1; cur[2] = clampi(c, 0, sb.nsong ? sb.nsong - 1 : 0); touch(); }
        else if (page == PG_PATCHES && c < npat) { char a[160], b[160]; mkdir("patches/_deleted", 0755); snprintf(a, sizeof a, "%s/%s/%s", pat[c].svc ? "service" : "patches", pat[c].dev, pat[c].name); snprintf(b, sizeof b, "patches/_deleted/%s", pat[c].name); say(rename(a, b) ? "Couldn't move it" : "Moved to patches/_deleted"); scan_patches(); cur[1] = clampi(c, 0, npat ? npat - 1 : 0); }
        return; }
    if (cap_port >= 0) { if (k == BI_B || k == BI_X) cap_port = -1; return; }
    if (rmx_at()) { rmx_press(k); return; }
    if (k == BI_L1 || k == BI_R1) { page = wrap(page + (k == BI_R1 ? 1 : -1), PG_N); edit = setp = -1; return; }
    int *c = &cur[page], n = page == PG_ROUTES ? sb.nroute : page == PG_PATCHES ? npat : page == PG_SONGS ? sb.nsong : page == PG_PORTS ? sb.nport : page == PG_SETUPS ? nsetup : 0;
    if (edit >= 0 && k == BI_X) { SbRoute *q = &sb.route[edit]; int i = 0; while (i < SB_FXS && q->fx[i].type != SB_FX_REMIX) i++; if (i == SB_FXS) { for (i = 0; i < SB_FXS && q->fx[i].type; i++) {} if (i == SB_FXS) { say("Its three effects are in use: set one to none"); return; } sb_fx_type(&sb, edit, i, SB_FX_REMIX); touch(); } rmx = i; if (!q->on) say("This route is off"); return; }
    if (edit >= 0) { int sl, pa; if (k == BI_UP || k == BI_DOWN) efield = wrap(efield + (k == BI_DOWN ? 1 : -1), fcount(edit)); else if (k == BI_A && fkind(edit, efield, &sl, &pa) == FK_PARAM && sb_fx_can_learn(&sb.route[edit].fx[sl], pa)) { int n = sb_fx_learn(&sb, edit, sl); char t[60]; if (n) sprintf(t, "Learned, %d notes", n), touch(); else strcpy(t, "Hold the chord down, then press A"); say(t); } else if (k == BI_LEFT || k == BI_RIGHT || k == BI_L2 || k == BI_R2) turn(edit, efield, k == BI_LEFT ? -1 : k == BI_RIGHT ? 1 : k == BI_L2 ? -10 : 10), touch(); else if (k == BI_B || k == BI_A) edit = -1; return; }
    if (page == PG_ROUTES && grid) { uint8_t v[SB_PORTS]; int nv = grid_ports(v); if (k == BI_B) { grid = 0; return; } if (!nv) return; gx = clampi(gx, 0, nv - 1); gy = clampi(gy, 0, nv - 1);
        if (k == BI_UP) gy = wrap(gy - 1, nv); if (k == BI_DOWN) gy = wrap(gy + 1, nv); if (k == BI_LEFT) gx = wrap(gx - 1, nv); if (k == BI_RIGHT) gx = wrap(gx + 1, nv); if (k == BI_L2) gx = clampi(gx - 10, 0, nv - 1); if (k == BI_R2) gx = clampi(gx + 10, 0, nv - 1);
        if (k != BI_A && k != BI_X && k != BI_Y) return;
        int f, pl, a = v[gy], b = v[gx], g = grid_cell(a, b, &f, &pl); if (f < 0) { f = sb_route_add(&sb, a, b); if (f < 0) { say("64 routes is all it holds: remove one on the list"); return; } if (k == BI_X) sb.route[f].on = 0, say("New, and off: set it, then turn it on"); }
        else if (k == BI_A) for (int i = 0; i < sb.nroute; i++) { SbRoute *q = &sb.route[i]; if (q->src == a && q->dst == b && q->on == (g > 0)) turn(i, F_ON, 1); }
        cur[0] = f; if (k != BI_A) edit = f, efield = k == BI_Y ? F_COUNT : 0; touch(); return; }
    if (page == PG_ROUTES && k == BI_B) { grid = 1; if (cur[0] < sb.nroute) { uint8_t v[SB_PORTS]; int nv = grid_ports(v); for (int i = 0; i < nv; i++) { if (v[i] == sb.route[cur[0]].src) gy = i; if (v[i] == sb.route[cur[0]].dst) gx = i; } } return; }
    if (setp < 0) { if (k == BI_UP) *c = clampi(*c - 1, 0, n ? n - 1 : 0); if (k == BI_DOWN) *c = clampi(*c + 1, 0, n ? n - 1 : 0); if (k == BI_L2) *c = clampi(*c - 10, 0, n ? n - 1 : 0); if (k == BI_R2) *c = clampi(*c + 10, 0, n ? n - 1 : 0); }
    if (page == PG_ROUTES) {
        if ((k == BI_X || (k == BI_A && !n)) && sb.nport) { int r = sb_route_add(&sb, 0, sb.nport > 1 ? 1 : 0); if (r < 0) say("64 routes is all it holds"); else { sb.route[r].on = 0; cur[0] = edit = r; efield = 0; touch(); say("New, and off: set it, then turn it on"); } }
        else if (k == BI_A && n) edit = *c, efield = 0; else if (k == BI_Y && n) turn(*c, F_ON, 1), touch(); else if (k == BI_SELECT && n) ask("Remove this route?");
    } else if (page == PG_PATCHES) {
        if ((k == BI_LEFT || k == BI_RIGHT) && sb.nport) target = wrap(target + (k == BI_RIGHT ? 1 : -1), sb.nport);
        else if (k == BI_A && n && sb.nport) { if (!sb.port[target].here) say("That port isn't connected"); else { char f[128]; snprintf(f, sizeof f, "%s/%s", pat[*c].dev, pat[*c].name); if (!pat[*c].svc) ask_patch(NULL, target, f), say("Sending"); else if (battery() < 30) say("Charge the Brick past 30% first"); else { char t[64], nm[64]; snprintf(nm, sizeof nm, "%.63s", pat[*c].name); snprintf(t, sizeof t, "%.24s to %.16s?", nm, sb.port[target].name); ask(t); asking = 2; } } }
        else if (k == BI_X && sb.nport) { if (!sb.port[target].here) say("That port isn't connected"); else { ncap = cap_n = 0; cap_port = target; int q = sb.port[target].profile; if (q >= 0 && prof[q].nreq) { uint8_t m[24]; for (int i = 0; i < prof[q].nreq; i++) { int v = prof[q].req[i]; m[i] = v >= 0x90 && v <= 0x97 ? (v & 7) << 4 | (prof[q].chan < 0 ? 0 : prof[q].chan) : v; } emit(NULL, target, m, prof[q].nreq); } } }
        else if (k == BI_Y && n && sb.nport) { if (pat[*c].svc) say("Service files stay out of songs"); else if (sb.now_song < 0) say("Choose a song first, on SONGS"); else { SbSong *g = &sb.song[sb.now_song]; int at = 0; while (at < g->nsend && g->send[at].port != target) at++; if (at == SB_SENDS) say("That song is full"); else { if (at == g->nsend) g->send[g->nsend++] = (SbSend){.port = target, .bank = -1, .pc = -1};
            if (strlen(pat[*c].dev) + strlen(pat[*c].name) > 62) say("That name is too long for a song"); else { snprintf(g->send[at].patch, 64, "%s/%s", pat[*c].dev, pat[*c].name); char t[60]; snprintf(t, sizeof t, "%s will load it", g->name); say(t); touch(); } } } }
        else if (k == BI_B && n) { char t[40]; snprintf(t, sizeof t, "%.*s", (int)strlen(pat[*c].name) - 4 > 32 ? 32 : (int)strlen(pat[*c].name) - 4, pat[*c].name); kb_open(KB_PATCH, "Rename", t); }
        else if (k == BI_SELECT && n) ask("Delete this patch?");
    } else if (page == PG_SONGS) {
        if (k == BI_A && n) sb_song_go(&sb, *c); else if (k == BI_Y && n) sb.song[*c].bar ^= 1, touch(); else if (k == BI_B && n) kb_open(KB_SONG, "Name this song", sb.song[*c].name); else if (k == BI_SELECT && n) ask("Remove this song?");
        else if (k == BI_X) { if (last_pc < 0) say("Send a program change first"); else if (sb.nsong < SB_SONGS) { SbSong g = {.trig_port = last_pc_port, .trig_chan = last_pc_ch, .trig_pc = last_pc, .bar = 1}; int at = sb.nsong; for (int i = 0; i < sb.nsong; i++) if (sb.song[i].trig_pc == last_pc && sb.song[i].trig_port == last_pc_port && sb.song[i].trig_chan == last_pc_ch) at = i;
            if (at < sb.nsong) g = sb.song[at], g.routes = 0; else snprintf(g.name, sizeof g.name, "Song %d", at + 1); for (int r = 0; r < sb.nroute; r++) if (sb.route[r].on) g.routes |= 1ull << r; sb.song[at] = g; if (at == sb.nsong) sb.nsong++, say("Kept"); else say("Song updated"); cur[2] = at; sb.now_song = at; touch(); } }
    } else if (page == PG_PORTS && setp >= 0) { SbProfile *p = &prof[sb.port[setp].profile]; int all = p->nset + p->naction;
        if (k == BI_B) { setp = -1; return; } if (k == BI_UP) setc = wrap(setc - 1, all); if (k == BI_DOWN) setc = wrap(setc + 1, all); if (k == BI_X) { setask = 0; for (int i = 0; i < 128; i++) setv[i] = SB_ASK; }
        if (setc >= p->nset) { if (k == BI_A) { ask(p->action[setc - p->nset].name); asking = 3; } return; }
        if (!p->nset) return;
        SbSetting *q = &p->set[setc]; int *v = &setv[q->id], old = *v, st = q->hi > 1000 ? 128 : 1, d = k == BI_LEFT ? -1 : k == BI_RIGHT ? 1 : k == BI_L2 ? -10 : k == BI_R2 ? 10 : 0;
        if (k == BI_SELECT) { int got = 0, want = 0; for (int i = 0; i < p->nset; i++) if (!p->set[i].keepout) want++, got += setv[p->set[i].id] != SB_ASK; if (got < want) say("Not all of it is read yet: X reads it again"); else kb_open(KB_SETUP, "Name this setup", ""); return; }
        if (d || k == BI_Y) { if (*v == SB_ASK) { say("It hasn't answered: X reads it again"); return; } const SbChoice *c = d ? sb_choice(p, q->id, *v, d > 0 ? 1 : -1) : NULL; *v = k == BI_Y ? q->def : c ? c->val : clampi(*v + d * st, q->lo, q->hi); if (*v != old) { uint8_t m[24]; int l = sb_setting(p, q->id, *v, 0, m); emit(NULL, setp, m, l); if (q->keepout) say("Unplug it and plug it in again for this one"); } }
    } else if (page == PG_PORTS) { if (k == BI_Y) { if (web_on()) web_stop(), say("The computer is shut out"); else if (!web_start(8080)) say("Couldn't start the server"); return; }
        if (!n) return; SbPort *p = &sb.port[*c];
        if (k == BI_X && p->profile >= 0 && prof[p->profile].nset + prof[p->profile].naction) { if (!p->here) { say("That port isn't connected"); return; } setp = *c; setc = setask = 0; for (int i = 0; i < 128; i++) setv[i] = SB_ASK; return; }
        if (k == BI_LEFT || k == BI_RIGHT) { p->profile = wrap(p->profile + 1 + (k == BI_RIGHT ? 1 : -1), sb.nprof + 1) - 1; if (p->profile >= 0 && prof[p->profile].role) p->role = prof[p->profile].role; touch(); } else if (k == BI_A) p->role = wrap(p->role + 1, SB_R_COUNT), touch();
    } else if (page == PG_SETUPS) { char t[60]; if (k == BI_X) { kb_open(KB_WHOLE, "Name for all of this", ""); return; } if (!n) return; int l = strlen(setup[*c]) - 4;
        if (k == BI_A) snprintf(t, sizeof t, "Load %.*s?", l, setup[*c]), ask(t), asking = 4; else if (k == BI_Y) snprintf(t, sizeof t, "Save over %.*s?", l, setup[*c]), ask(t), asking = 5; else if (k == BI_SELECT) snprintf(t, sizeof t, "Delete %.*s?", l, setup[*c]), ask(t), asking = 6; else if (k == BI_B) snprintf(t, sizeof t, "%.*s", l > 32 ? 32 : l, setup[*c]), kb_open(KB_REWHOLE, "Rename", t);
    } else { if (k == BI_A) mon_hold ^= 1; if (k == BI_X) mon_clock ^= 1; }
}
/* ------------------------------------------------------------ what the web server may ask (its thread) */
static int w_ports(char *o, int max) { pthread_mutex_lock(&mu); int n = snprintf(o, max, "["); for (int i = 0; i < sb.nport && n < max - 90; i++) { char nm[40]; int k = 0; for (const char *s = sb.port[i].name; *s && k < 39; s++) nm[k++] = isalnum((unsigned char)*s) || strchr(" _-+#.()", *s) ? *s : '_'; nm[k] = 0; if (sb.port[i].here) n += snprintf(o + n, max - n, "%s{\"id\":\"%d\",\"name\":\"%s\"}", n > 1 ? "," : "", i, nm); } n += snprintf(o + n, max - n, "]"); pthread_mutex_unlock(&mu); return n; }
static int w_send(int port, const uint8_t *b, int n) { pthread_mutex_lock(&mu); int ok = port >= 0 && port < sb.nport && dev_of[port] >= 0 && !quiet[port]; if (ok) for (int i = 0, l; (l = next_msg(b, n, &i)); i += l) emit(NULL, port, b + i, l); pthread_mutex_unlock(&mu); return ok; }
static int w_play(int port, const char *file) { pthread_mutex_lock(&mu); int svc = !strncmp(file, "service/", 8), ok = port >= 0 && port < sb.nport && dev_of[port] >= 0 && job.port < 0 && !(svc && battery() < 30) && (svc || !strncmp(file, "patches/", 8)); if (ok) queue_file(port, svc ? "service" : "patches", file + 8, svc); pthread_mutex_unlock(&mu); return ok; }
static int w_heard(int port, uint8_t *o, int max) { pthread_mutex_lock(&mu); if (port != wcap_port) wcap_port = port, nwcap = 0; int n = nwcap < max ? nwcap : max; memcpy(o, wcap, n); memmove(wcap, wcap + n, nwcap -= n); pthread_mutex_unlock(&mu); return n; }
static void w_changed(void) { atomic_store(&web_dirty, 1); }
static void save(void) { static char t[65536]; int n = sb_save(&sb, t, sizeof t); if (n > 0 && spill("switchboard.txt", t, n)) dirty = 0; else say("Couldn't save the settings"); }
int main(void)
{
    mlockall(MCL_CURRENT | MCL_FUTURE); SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_JOYSTICK) < 0) { fprintf(stderr, "SDL_Init: %s\n", SDL_GetError()); return 1; }
    SDL_ShowCursor(SDL_DISABLE); win = SDL_CreateWindow("Switchboard", SDL_WINDOWPOS_UNDEFINED, SDL_WINDOWPOS_UNDEFINED, 1024, 768, SDL_WINDOW_SHOWN | (getenv("SW_WINDOWED") ? 0 : SDL_WINDOW_FULLSCREEN)); if (!win) return 1;
    make_screen(1); gfx_target(fb); bi_init("SW"); bi_open_joysticks(); cap = malloc(1 << 20); wcap = malloc(1 << 18); web_hooks((WebHooks){w_ports, w_send, w_play, w_heard, w_changed});
    { pthread_mutexattr_t a; pthread_mutexattr_init(&a); pthread_mutexattr_setprotocol(&a, PTHREAD_PRIO_INHERIT); if (pthread_mutex_init(&mu, &a)) pthread_mutex_init(&mu, NULL); }
    sb_init(&sb, emit, NULL); sb.patch = ask_patch; sb.prof = prof; for (int i = 0; i < SB_PORTS; i++) dev_of[i] = -1;
    if (getenv("SW_WEB")) web_start(atoi(getenv("SW_WEB")));
    load_profiles(); { int n; char *t = (char *)slurp("switchboard.txt", &n); if (t) sb_load(&sb, t), free(t); } scan_patches(); import_all(); scan_patches(); scan_setups();
    pthread_t th, fth; pthread_create(&th, NULL, sender, NULL); pthread_create(&fth, NULL, fx_loop, NULL); midi_set_raw(raw, NULL); midi_start(getenv("SW_MIDI"), NULL);
    const char *script = getenv("SW_KEYS"), *shot = getenv("SW_SHOTS"); int fr = 0, nshot = 0, held[BI_COUNT] = {0}, again = 0; Uint32 rep = 0;     /* (tests: buttons from a string, a picture at each '!') */
    for (int run = 1; run;) { Uint32 t0 = SDL_GetTicks(); SDL_Event e;
        pthread_mutex_lock(&mu); look_ports();
        while (SDL_PollEvent(&e)) { if (e.type == SDL_QUIT) run = 0; else if (e.type == SDL_RENDER_TARGETS_RESET) reset = 1; else if (e.type == SDL_RENDER_DEVICE_RESET) reset = 2; else if (e.type == SDL_JOYDEVICEADDED) bi_open_joysticks();
            BiEvent ev[8]; int n = bi_event(&e, ev, 8); for (int i = 0; i < n; i++) if (ev[i].type == BI_EV_BUTTON) { held[ev[i].button] = ev[i].down; if (!ev[i].down) { if (ev[i].button == BI_R1 && rmx_at()) sb_fx_remix(&sb, edit, rmx, 0, now_ns()); continue; } if (ev[i].button == BI_MENU) { if (job.port < 0) run = 0; } else if (!upd_key(ev[i].button)) press(ev[i].button), rep = t0 + 350; } }
        static const int rk[] = {BI_UP, BI_DOWN, BI_LEFT, BI_RIGHT, BI_L2, BI_R2}; if (t0 > rep) for (int i = 0; i < 6; i++) if (held[rk[i]]) press(rk[i]), rep = t0 + 60;
        if (cap_port >= 0 && cap_n && now_ns() - cap_t > 900000000ull) { int p = cap_port, q = sb.port[p].profile; cap_port = -1; char base[40]; time_t tt = time(NULL); struct tm m; localtime_r(&tt, &m); strftime(base, sizeof base, "Caught %m-%d %H.%M", &m); int k = store(port_dir(p), q >= 0 ? &prof[q] : NULL, base, cap, ncap); char t[60]; snprintf(t, sizeof t, k ? "Kept %d patches" : "Couldn't keep it", k); say(t); scan_patches(); }
        if (edit < 0) rmx = -1;
        if (setp >= 0 && (sb.port[setp].profile < 0 || !sb.port[setp].here)) setp = -1;
        if (setwait && SDL_GetTicks() > setwait) { setwait = 0; setask = 0; for (int i = 0; i < 128; i++) setv[i] = SB_ASK; }
        if (setp >= 0 && !setwait) { SbProfile *p = &prof[sb.port[setp].profile]; if (setask < p->nset) { uint8_t m[24]; int l = sb_setting(p, p->set[setask++].id, SB_ASK, 0, m); emit(NULL, setp, m, l); } }     /* one question a frame */
        if (atomic_exchange(&web_dirty, 0)) { char keep[SB_PORTS][24]; for (int i = 0; i < sb.nport; i++) snprintf(keep[i], 24, "%s", sb.port[i].profile >= 0 ? prof[sb.port[i].profile].name : ""); setp = -1; kb = 0; sb.nprof = 0; load_profiles(); for (int i = 0; i < sb.nport; i++) { sb.port[i].profile = -1; for (int j = 0; j < sb.nprof; j++) if (keep[i][0] && !strcmp(prof[j].name, keep[i])) sb.port[i].profile = j; } scan_patches(); cur[1] = clampi(cur[1], 0, npat ? npat - 1 : 0); }
        { int live = 0; for (int i = 0; i < sb.nroute; i++) live |= sb.route[i].on && sb_fx_on(&sb.route[i]); atomic_store(&fx_live, live); }
        pthread_mutex_unlock(&mu);      /* drawing takes a while, and notes don't wait for it: at worst a word on the screen is a frame old */
        draw(); int jp = job.port; if (jp >= 0) { char t[96]; gfx_fill(40, 170, 560, 130, BAD); snprintf(t, sizeof t, "Sending to %s: %d of %d", sb.port[jp].name, job.n, job.of); txt(60, 190, t, BG); fit(t, job.what, 500); txt(60, 220, t, BG); txt(60, 250, "Leave both plugged in and switched on.", BG); }
        upd_draw(INK, DIM, ACC, BG);
        pthread_mutex_lock(&mu);
        if (upd_tick(SDL_GetTicks(), job.port >= 0 || sqn || cap_port >= 0 || kb || asking || edit >= 0 || setp >= 0)) run = 0, again = RELAUNCH_STATUS;
        if (script && *script && ++fr > 20 && fr % 6 == 0) { char ch = *script++; if (ch == '!') { char p[120]; snprintf(p, sizeof p, "%s%d.ppm", shot ? shot : "/tmp/s", nshot++); FILE *f = fopen(p, "wb"); fprintf(f, "P6 %d %d 255\n", W, H); for (int i = 0; i < W * H; i++) fputc(fb[i] >> 16 & 255, f), fputc(fb[i] >> 8 & 255, f), fputc(fb[i] & 255, f); fclose(f); } else if (ch == 'q') run = 0; else { const char *ks = "udlrabxyLR[]stmf"; const char *q = strchr(ks, ch); if (q && !upd_key(q - ks)) press(q - ks); } }
        static char st[65536]; int sn = 0; if (dirty && SDL_GetTicks() - dirty_t > 2000) sn = sb_save(&sb, st, sizeof st), dirty = 0;
        pthread_mutex_unlock(&mu); if (sn && (sn < 0 || !spill("switchboard.txt", st, sn))) say("Couldn't save the settings"), touch();       /* the card may be slow: not while notes wait */
        present(); Uint32 d = SDL_GetTicks() - t0; if (d < 25) SDL_Delay(25 - d); }
    upd_finish(); atomic_store(&fx_stop, 1); pthread_join(fth, NULL); web_stop(); pthread_mutex_lock(&mu); for (int r = 0; r < sb.nroute; r++) sb_route_flush(&sb, r); if (dirty) save(); pthread_mutex_unlock(&mu); SDL_Delay(30); midi_stop(); bi_switch_close(); SDL_Quit(); return again;
}
