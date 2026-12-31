/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "sb.h"
#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
const char *const sb_role_names[SB_R_COUNT] = {"ANY", "SEQUENCER", "PLAYER", "CONTROL", "SYNTH", "SAMPLER", "PEDAL", "GATE"};

void sb_init(Sb *s, SbEmit e, void *ud) { memset(s, 0, sizeof *s); s->emit = e; s->ud = ud; s->now_song = s->next_song = -1; }
int sb_port(Sb *s, const char *name)
{
    for (int i = 0; i < s->nport; i++) if (!strcmp(s->port[i].name, name)) return i;
    if (s->nport == SB_PORTS) return -1;
    SbPort *p = &s->port[s->nport];
    memset(p, 0, sizeof *p); snprintf(p->name, sizeof p->name, "%s", name); p->profile = -1;
    for (int i = 0; i < s->nprof; i++) if (s->prof[i].match[0] && strcasestr(name, s->prof[i].match)) { p->profile = i; p->role = s->prof[i].role; break; }
    return s->nport++;
}
int sb_route_add(Sb *s, int src, int dst)
{
    if (s->nroute == SB_ROUTES) return -1;
    SbRoute r = {.on = 1, .types = SB_ALL & ~SB_SYSEX, .chans = 0xffff, .src = src, .dst = dst, .chan = -1, .hi = 127, .from = -1, .to = -1, .max = 127};
    int k = s->nroute++; s->route[k] = r;
    memset(s->out[k], 0, sizeof s->out[k]); memset(s->echo[k], 0, sizeof s->echo[k]); s->ck_n[k] = 0;
    return k;
}
static void put(Sb *s, int port, const uint8_t *b, int n) { if (port >= 0 && port < s->nport) s->emit(s->ud, port, b, n); }
static void note_off(Sb *s, int r, int c, int k, int vel)
{
    int o = s->out[r][c][k]; if (!o) return;
    int dst = s->route[r].dst, oc = s->och[r][c][k]; s->out[r][c][k] = 0; o--;
    uint8_t *h = &s->held[dst][oc][o];
    if (*h && --*h == 0) { uint8_t m[3] = {0x80 | oc, o, vel}; put(s, dst, m, 3); }     /* the last route holding it */
}
void sb_route_flush(Sb *s, int r) { sb_fx_flush(s, r); for (int c = 0; c < 16; c++) for (int k = 0; k < 128; k++) note_off(s, r, c, k, 64); }
void sb_route_remove(Sb *s, int r)
{
    if (r < 0 || r >= s->nroute) return;
    sb_route_flush(s, r); sb_fx_gone(s, r);
    int n = s->nroute - r - 1;
    memmove(&s->route[r], &s->route[r + 1], n * sizeof s->route[0]); memmove(s->out[r], s->out[r + 1], n * sizeof s->out[0]);
    memmove(s->och[r], s->och[r + 1], n * sizeof s->och[0]); memmove(s->echo[r], s->echo[r + 1], n * sizeof s->echo[0]);
    s->nroute--;
    for (int i = 0; i < s->nsong; i++) { uint64_t m = s->song[i].routes, lo = m & ((1ull << r) - 1); s->song[i].routes = lo | (r < 63 ? (m >> (r + 1)) << r : 0); }
}
int sb_shape(const SbRoute *r, int v)
{
    float x = v / 127.f, g = powf(2.f, r->curve / 50.f); x = powf(x, g);
    int o = (int)lrintf(r->min + (r->max - r->min) * x);
    return o < 0 ? 0 : o > 127 ? 127 : o;
}
int sb_control(const Sb *s, int p, int ch, int cc, int v, uint8_t *o)
{
    if (p < 0 || p >= s->nprof) return 0;
    for (int i = 0; i < s->prof[p].nmap; i++) {
        const SbMap *m = &s->prof[p].map[i];
        if (m->kind != 2 || m->a != cc) continue;
        int x = m->lo + (int)lrintf((m->hi - m->lo) * v / 127.f);
        int n = 0, sum = 0;
        for (int k = 0; k < m->ntpl; k++) {
            uint8_t t = m->tpl[k];      /* 0x80 up, but for F0 and F7, are places to fill */
            if (t == 0x85) { sum = 0; continue; }                       /* << : the checksum counts from here */
            if (t == 0x86) { o[n++] = (128 - sum % 128) % 128; continue; }   /* ck : Roland's */
            o[n] = t == 0x81 ? (x >> 4) & 15 : t == 0x82 ? x & 15 : t == 0x83 ? x & 127 : t == 0x84 ? (x >> 7) & 127 : t >= 0x90 && t <= 0x97 ? (uint8_t)((t & 7) << 4 | ch) : t;
            sum += o[n++];
        }
        return n;
    }
    return 0;
}
int sb_setting(const SbProfile *p, int id, int v, int unit, uint8_t *o)
{
    const uint8_t *t = v == SB_ASK ? p->rd : p->wr; int n = v == SB_ASK ? p->nrd : p->nwr;
    for (int i = 0; i < n; i++) o[i] = t[i] == 0x87 ? id : t[i] == 0x84 ? v >> 7 & 127 : t[i] == 0x83 ? v & 127 : t[i] == 0x88 ? v >> 7 & 1 ? 2 : 0 : t[i] >= 0x90 && t[i] <= 0x97 ? (t[i] & 7) << 4 | unit : t[i];
    return n;
}
int sb_setting_heard(const SbProfile *p, const uint8_t *b, int n, int *v)
{
    if (!p->nwr || n != p->nwr) return -1;
    int id = -1; *v = 0;
    for (int i = 0; i < n; i++) { if (i < 4 && p->wr[i] < 0x80 && p->wr[i] != b[i]) return -1;
        if (p->wr[i] == 0x87) id = b[i]; else if (p->wr[i] == 0x84) *v |= b[i] << 7; else if (p->wr[i] == 0x83) *v |= b[i]; else if (p->wr[i] == 0x88) *v |= (b[i] >> 1 & 1) << 7; }
    for (int i = 0; i < p->nset; i++) if (p->set[i].id == id) { if (p->set[i].lo < 0 && *v > 127) *v -= 256; return id; }      /* two's complement, in eight bits */
    return -1;
}
const SbChoice *sb_choice(const SbProfile *p, int id, int v, int step)
{
    const SbChoice *all[64]; int n = 0, at = -1; for (int i = 0; i < p->nchoice; i++) if (p->choice[i].id[id >> 6 & 1] >> (id & 63) & 1) { if (p->choice[i].val == v) at = n; all[n++] = &p->choice[i]; }
    if (!n || (!step && at < 0)) return NULL;
    if (at < 0) return all[step > 0 ? 0 : n - 1];
    at += step; return all[at < 0 ? 0 : at >= n ? n - 1 : at];
}
/* the same thing over and over, faster than anyone plays: a cable or a thru has made a circle */
static int circling(Sb *s, int r, const uint8_t *b, int n, uint64_t t)
{
    if (b[0] == 0xf8) {
        if (t - s->ck_t[r] > 1000000000ull) { s->ck_t[r] = t; s->ck_n[r] = 0; }
        return ++s->ck_n[r] > 300;      /* 750 bpm */
    }
    if (n != 3 && n != 2) return 0;
    uint32_t h = 1 + (b[0] | b[1] << 8 | (n > 2 ? b[2] : 0) << 16); int k = 0;
    for (int i = 0; i < 8; i++) { if (s->echo[r][i].h == h) { k = i; break; } if (s->echo[r][i].t < s->echo[r][k].t) k = i; }
    if (s->echo[r][k].h != h || t - s->echo[r][k].t > 25000000ull) s->echo[r][k].n = 0;
    s->echo[r][k].h = h; s->echo[r][k].t = t;
    return ++s->echo[r][k].n > 24;
}
static void through(Sb *s, int r, const uint8_t *b, int n, uint64_t t)
{
    SbRoute *q = &s->route[r]; int hi = b[0] & 0xf0, c = b[0] & 15;
    int fx = hi < 0xb0 && sb_fx_on(q);
    if (hi == 0x80 || (hi == 0x90 && b[2] == 0)) { if (fx) { int k = b[1] + q->transpose; if (k >= 0 && k < 128) sb_fx_note(s, r, 0, c, k, 64, t); return; } note_off(s, r, c, b[1], hi == 0x80 ? b[2] : 64); return; }   /* whatever has changed since */
    if (!q->on) return;
    if (b[0] >= 0xf0) {
        int ty = b[0] == 0xf0 ? SB_SYSEX : SB_CLOCK;
        if (!(q->types & ty)) return;
        if (circling(s, r, b, n, t)) { q->on = 0; q->looped = 1; sb_route_flush(s, r); return; }
        put(s, q->dst, b, n); return;
    }
    if (!(q->chans >> c & 1)) return;
    static const uint8_t ty[7] = {SB_NOTE, SB_NOTE, SB_TOUCH, SB_CC, SB_PC, SB_TOUCH, SB_BEND};
    int shaped = q->from >= 0 && ((hi == 0xb0 && b[1] == q->from) || (hi == 0xd0 && q->from == SB_SRC_AT) || (hi == 0xe0 && q->from == SB_SRC_BEND));
    if (!(q->types & ty[(hi >> 4) - 8]) && !shaped) return;
    if (circling(s, r, b, n, t)) { q->on = 0; q->looped = 1; sb_route_flush(s, r); return; }
    int oc = q->chan >= 0 ? q->chan : c;
    if (hi == 0x90 || hi == 0xa0) {
        int k = b[1] + q->transpose;
        if (b[1] < q->lo || b[1] > q->hi || k < 0 || k > 127) return;
        if (fx) { if (hi == 0x90) sb_fx_note(s, r, 1, c, k, b[2], t); return; }       /* (a key's own pressure has no one note to go to) */
        if (hi == 0xa0) { uint8_t m[3] = {0xa0 | oc, k, b[2]}; put(s, q->dst, m, 3); return; }
        note_off(s, r, c, b[1], 64);
        s->out[r][c][b[1]] = 1 + k; s->och[r][c][b[1]] = oc; s->held[q->dst][oc][k]++;
        uint8_t m[3] = {0x90 | oc, k, b[2]}; put(s, q->dst, m, 3); return;
    }
    uint8_t m[24]; int len = n;
    if (shaped) {
        int v = sb_shape(q, hi == 0xd0 ? b[1] : b[2]);
        if (q->to == SB_SRC_AT) m[0] = 0xd0 | oc, m[1] = v, len = 2;
        else if (q->to == SB_SRC_BEND) m[0] = 0xe0 | oc, m[1] = 0, m[2] = v, len = 3;
        else m[0] = 0xb0 | oc, m[1] = q->to, m[2] = v, len = 3;
    } else { memcpy(m, b, n); m[0] = hi | oc; }
    if ((m[0] & 0xf0) == 0xb0) { uint8_t x[24]; int k = sb_control(s, s->port[q->dst].profile, oc, m[1], m[2], x); if (k) { put(s, q->dst, x, k); return; } }
    put(s, q->dst, m, len);
}
void sb_song_go(Sb *s, int n)
{
    s->next_song = -1; if (n < 0 || n >= s->nsong) return;
    SbSong *g = &s->song[n]; s->now_song = n;
    for (int r = 0; r < s->nroute; r++) { int on = g->routes >> r & 1; if (s->route[r].on && !on) sb_route_flush(s, r); s->route[r].on = on; s->route[r].looped = 0; }
    for (int i = 0; i < g->nsend; i++) {
        SbSend *x = &g->send[i]; if (x->port < 0) continue;
        if (x->patch[0] && s->patch) s->patch(s->ud, x->port, x->patch);
        if (x->pc < 0) continue;
        if (x->bank >= 0) { uint8_t a[3] = {0xb0 | x->chan, 0, x->bank >> 7 & 127}, b[3] = {0xb0 | x->chan, 32, x->bank & 127}; put(s, x->port, a, 3); put(s, x->port, b, 3); }
        uint8_t m[2] = {0xc0 | x->chan, x->pc}; put(s, x->port, m, 2);
    }
}
void sb_in(Sb *s, int port, const uint8_t *b, int n, uint64_t t)
{
    if (n < 1 || port < 0 || port >= s->nport) return;
    int hi = b[0] & 0xf0, lead = 1; if ((hi == 0x90 || hi == 0x80) && n > 2) s->down[port][b[1]] = hi == 0x90 && b[2];
    if (b[0] == 0xfa || b[0] == 0xfb || b[0] == 0xfc) sb_fx_transport(s, b[0]); else if (b[0] == 0xf8) lead = sb_fx_clock(s, port, t);
    if (b[0] == 0xfa) s->tick = 0, s->running = 1;
    else if (b[0] == 0xfb) s->running = 1;
    else if (b[0] == 0xfc) s->running = 0;
    else if (b[0] == 0xf2 && n == 3) s->tick = (b[1] | b[2] << 7) * 6;
    else if (b[0] == 0xf8 && s->running && lead) { if (s->next_song >= 0 && s->tick % 96 == 0) sb_song_go(s, s->next_song); s->tick++; }
    if ((b[0] & 0xf0) == 0xc0)
        for (int i = 0; i < s->nsong; i++) { SbSong *g = &s->song[i];
            if (g->trig_pc == b[1] && g->trig_port == port && (g->trig_chan < 0 || g->trig_chan == (b[0] & 15))) {
                if (g->bar && s->running) s->next_song = i; else sb_song_go(s, i);
                return; } }                    /* a song's own program change goes no further */
    for (int r = 0; r < s->nroute; r++) if (s->route[r].src == port) through(s, r, b, n, t);
    if (b[0] == 0xf8 && lead) sb_fx_run(s, t);      /* on the tick, not up to a millisecond after */
}
void sb_panic(Sb *s)
{
    for (int r = 0; r < s->nroute; r++) sb_route_flush(s, r);
    memset(s->held, 0, sizeof s->held); memset(s->down, 0, sizeof s->down);
    for (int p = 0; p < s->nport; p++) if (s->port[p].here) for (int c = 0; c < 16; c++) {
        uint8_t m[4][3] = {{0xb0 | c, 64, 0}, {0xb0 | c, 123, 0}, {0xb0 | c, 120, 0}, {0xe0 | c, 0, 64}};
        for (int i = 0; i < 4; i++) put(s, p, m[i], 3); }
}
void sb_feed(SbParse *p, const uint8_t *b, int n, void (*msg)(void *, const uint8_t *, int), void *ud)
{
    for (int i = 0; i < n; i++) { uint8_t x = b[i];
        if (x >= 0xf8) { if (x != 0xfe && x != 0xf9 && x != 0xfd) msg(ud, &x, 1); continue; }
        if (p->insx) {
            if (x < 0x80) { if (p->nsx < SB_SYXBUF - 1) p->sx[p->nsx++] = x; else p->lost = 1; continue; }
            p->insx = 0;
            if (x == 0xf7) { p->sx[p->nsx++] = x; if (!p->lost) msg(ud, p->sx, p->nsx); p->st = 0; continue; }
        }
        if (x == 0xf0) { p->st = 0; p->lost = 0; p->nsx = 0; if (p->sx) { p->insx = 1; p->sx[p->nsx++] = x; } continue; }
        if (x & 0x80) { p->st = x == 0xf1 || x == 0xf2 || x == 0xf3 || x < 0xf0 ? x : 0; p->nd = 0; continue; }
        if (!p->st) continue;
        p->d[p->nd++] = x;
        int need = p->st == 0xf1 || p->st == 0xf3 || (p->st & 0xf0) == 0xc0 || (p->st & 0xf0) == 0xd0 ? 1 : 2;
        if (p->nd < need) continue;
        uint8_t m[3] = {p->st, p->d[0], p->d[1]}; p->nd = 0; msg(ud, m, need + 1);
        if (p->st >= 0xf0) p->st = 0;
    }
}
/* ---------------------------------------------------------------- profiles */
static char *trim(char *s) { while (isspace((unsigned char)*s)) s++; char *e = s + strlen(s); while (e > s && isspace((unsigned char)e[-1])) *--e = 0; return s; }
static int tpl(uint8_t *o, char *s)     /* hex, and: 1n the channel, hh ll a value's nibbles, vv 7 bits, mm its top 7, << .. ck Roland's checksum; in WRITE and READ pp the setting, qq a value's eighth bit, packed as Retrokits does */
{
    int n = 0; for (char *t = strtok(s, " \t,"); t; t = strtok(NULL, " \t,")) {
        if (n == 24 || strlen(t) != 2) return 0;
        if (!strcasecmp(t, "hh")) o[n++] = 0x81; else if (!strcasecmp(t, "ll")) o[n++] = 0x82; else if (!strcasecmp(t, "vv")) o[n++] = 0x83; else if (!strcasecmp(t, "mm")) o[n++] = 0x84;
        else if (!strcmp(t, "<<")) o[n++] = 0x85; else if (!strcasecmp(t, "ck")) o[n++] = 0x86; else if (!strcasecmp(t, "pp")) o[n++] = 0x87; else if (!strcasecmp(t, "qq")) o[n++] = 0x88;
        else if ((t[1] == 'n' || t[1] == 'N') && t[0] >= '0' && t[0] <= '7') o[n++] = 0x90 | (t[0] - '0');
        else { char *e; long v = strtol(t, &e, 16); if (*e || (v > 127 && v != 0xf0 && v != 0xf7)) return 0; o[n++] = v; } }
    return n > 2 && o[0] == 0xf0 && o[n - 1] == 0xf7 ? n : 0;
}
static int sbline(SbProfile *p, char *s)
{
    char *v = s; while (*v && !isspace((unsigned char)*v)) v++; if (*v) *v++ = 0; v = trim(v);
    if (!strcmp(s, "MATCH")) snprintf(p->match, sizeof p->match, "%s", v);
    else if (!strcmp(s, "ROLE")) { int i = 0; for (; i < SB_R_COUNT; i++) if (!strcasecmp(v, sb_role_names[i])) { p->role = i; break; } if (i == SB_R_COUNT) return 0; }
    else if (!strcmp(s, "GAP")) p->gap_ms = atoi(v);
    else if (!strcmp(s, "NAMEAT")) return sscanf(v, "%d %d", &p->name_at, &p->name_len) == 2;
    else if (!strcmp(s, "WRITE")) return (p->nwr = tpl(p->wr, v)) > 0;
    else if (!strcmp(s, "READ")) return (p->nrd = tpl(p->rd, v)) > 0;
    else if (!strcmp(s, "CHOICE")) { if (p->nchoice == 64) return 0; SbChoice *c = &p->choice[p->nchoice]; memset(c, 0, sizeof *c); char *e = v; do { long id = strtol(e, &e, 10); if (id < 0 || id > 127) return 0; c->id[id >> 6] |= 1ull << (id & 63); } while (*e == ',' && e++);
        int val, at = 0; if (sscanf(e, "%d %n", &val, &at) < 1 || !at || !e[at]) return 0; c->val = val; snprintf(c->name, sizeof c->name, "%s", e + at); p->nchoice++; }
    else if (!strcmp(s, "ACTION")) { char *eq = strchr(v, '='); if (!eq || p->naction == 24) return 0; *eq = 0; SbAction *c = &p->action[p->naction]; snprintf(c->name, sizeof c->name, "%s", trim(v)); c->n = tpl(c->msg, eq + 1); if (!c->n) return 0; p->naction++; }
    else if (!strcmp(s, "KEEPOUT")) { for (int i = 0; i < p->nset; i++) if (p->set[i].id == atoi(v)) { p->set[i].keepout = 1; return 1; } return 0; }
    else if (!strcmp(s, "SETTING")) { int id, lo, hi, df, at = 0; if (p->nset == 128 || sscanf(v, "%d %d %d %d %n", &id, &lo, &hi, &df, &at) < 4 || id < 0 || id > 127 || lo < -128 || hi < lo || hi > 16383) return 0;
        SbSetting *q = &p->set[p->nset++]; memset(q, 0, sizeof *q); q->id = id; q->lo = lo; q->hi = hi; q->def = df; snprintf(q->name, sizeof q->name, "%s", v + at); }
    else if (!strcmp(s, "RANGE")) return 1;      /* the editor's */
    else if (!strcmp(s, "PATCH")) {       /* how a patch's first message begins; xx is anything. The rest go with it */
        for (char *t = strtok(v, " \t"); t && p->npat < 24; t = strtok(NULL, " \t")) { char *e; long x = !strcasecmp(t, "xx") ? 255 : strtol(t, &e, 16); if (x != 255 && (*e || x < 0 || x > 0xf0)) return 0; p->pat[p->npat++] = x; }
        return p->npat > 1; }
    else if (!strcmp(s, "REQUEST")) return (p->nreq = tpl(p->req, v)) > 0;
    else if (!strcmp(s, "SYSEX")) {     /* cc low high NAME = F0 ... F7 */
        SbMap m = {.kind = 2, .def = -1}; int cc, at = 0; char *eq = strchr(v, '='); if (!eq || p->nmap == SB_MAPS) return 0; *eq = 0;
        if (sscanf(v, "%d %d %d %n", &cc, &m.lo, &m.hi, &at) < 3 || cc < 0 || cc > 127) return 0;
        m.a = cc; snprintf(m.name, sizeof m.name, "%s", trim(v + at)); m.ntpl = tpl(m.tpl, eq + 1); if (!m.ntpl) return 0; p->map[p->nmap++] = m; }
    else return 0;
    return 1;
}
int sb_patch_starts(const SbProfile *p, const uint8_t *b, int n)
{
    if (!p || !p->npat) return 1;
    if (n < p->npat) return 0;
    for (int i = 0; i < p->npat; i++) if (p->pat[i] != 255 && p->pat[i] != b[i]) return 0;
    return 1;
}
int sb_profile_parse(SbProfile *p, const char *text, char *err, int nerr)
{
    memset(p, 0, sizeof *p); p->chan = -1; p->gap_ms = 60; if (nerr) *err = 0;
    char ln[256], sec[16] = ""; int no = 0, ok = 0;
    while (*text) {
        int n = strcspn(text, "\r\n"); snprintf(ln, sizeof ln, "%.*s", n > 255 ? 255 : n, text); text += n; if (*text == '\r') text++; if (*text == '\n') text++; no++;
        char *s = trim(ln);
        if (!strncmp(s, "\xef\xbb\xbf", 3)) s += 3;
        if (!strncmp(s, "#SB ", 4)) { if (!sbline(p, trim(s + 4)) && nerr && !*err) snprintf(err, nerr, "line %d", no); continue; }
        char *h = strchr(s, '#'); if (h) *h = 0;
        s = trim(s); if (!*s) continue;
        if (*s == '[') { if (s[1] == '/') sec[0] = 0; else { snprintf(sec, sizeof sec, "%.15s", s + 1); char *e = strchr(sec, ']'); if (e) *e = 0; } continue; }
        if (!*sec) { char *v = s; while (*v && !isspace((unsigned char)*v)) v++; if (*v) *v++ = 0; v = trim(v);
            if (!strcmp(s, "VERSION")) ok = 1; else if (!strcmp(s, "TRACKNAME")) { if (strcmp(v, "NULL")) snprintf(p->name, sizeof p->name, "%s", v); }
            else if (!strcmp(s, "OUTCHAN")) { int c = atoi(v); p->chan = c >= 1 && c <= 16 ? c - 1 : -1; } continue; }
        int cc = !strcmp(sec, "CC"), nr = !strcmp(sec, "NRPN");
        if ((cc || nr) && p->nmap < SB_MAPS) { SbMap m = {.kind = nr, .hi = 127, .def = -1}; int a, b = 0, d = 7, k = 0;
            if (cc ? sscanf(s, "%d%n", &a, &k) < 1 : sscanf(s, "%d:%d:%d%n", &a, &b, &d, &k) < 3 || a > 127 || b > 127) continue;
            m.a = a; m.b = b; m.wide = d == 14; if (m.wide) m.hi = 16383;
            s += k; if (!strncmp(s, ":DEFAULT=", 9)) { m.def = strtol(s + 9, &s, 10); } else if (*s == ':') m.def = strtol(s + 1, &s, 10);
            snprintf(m.name, sizeof m.name, "%s", trim(s)); if (a >= 0 && a < 128) p->map[p->nmap++] = m; }
    }
    if (!ok && nerr && !*err) snprintf(err, nerr, "no VERSION line");
    return ok;
}
/* ---------------------------------------------------------------- settings: tab-separated, ports by name */
int sb_save(const Sb *s, char *o, int max)
{
    int n = snprintf(o, max, "switchboard\t1\n");
#define P(...) do { if (n < max) n += snprintf(o + n, max - n, __VA_ARGS__); } while (0)
    for (int i = 0; i < s->nport; i++) P("port\t%s\t%d\t%s\n", s->port[i].name, s->port[i].role, s->port[i].profile >= 0 ? s->prof[s->port[i].profile].name : "-");
    for (int i = 0; i < s->nroute; i++) { const SbRoute *r = &s->route[i]; P("route\t%s\t%s\t%d %d %d %d %d %d %d %d %d %d %d %d\n", s->port[r->src].name, s->port[r->dst].name, r->on, r->types, r->chans, r->chan, r->transpose, r->lo, r->hi, r->from, r->to, r->curve, r->min, r->max);
        for (int k = 0; k < SB_FXS; k++) { const SbFx *f = &r->fx[k]; if (!f->type) continue; P("fx\t%d\t%s\t%d %d %d %d %d %d %d", k, sb_fx_name(f->type), f->p[0], f->p[1], f->p[2], f->p[3], f->p[4], f->p[5], f->nlearn); for (int j = 0; j < f->nlearn; j++) P(" %d", f->learn[j]); P("\n"); } }
    if (s->bpm) P("tempo\t%d\t-\t-\n", s->bpm);
    for (int i = 0; i < s->nsong; i++) { const SbSong *g = &s->song[i]; P("song\t%s\t%s\t%d %d %d %llu\n", g->name, s->port[g->trig_port].name, g->trig_chan, g->trig_pc, g->bar, (unsigned long long)g->routes);
        for (int k = 0; k < g->nsend; k++) P("send\t%s\t%d %d %d\t%s\n", s->port[g->send[k].port].name, g->send[k].chan, g->send[k].bank, g->send[k].pc, g->send[k].patch[0] ? g->send[k].patch : "-"); }
#undef P
    return n < max ? n : -1;
}
void sb_load(Sb *s, const char *t)
{
    char ln[256]; if (strncmp(t, "switchboard\t1", 13)) return;
    while (*t) { int n = strcspn(t, "\n"); snprintf(ln, sizeof ln, "%.*s", n > 255 ? 255 : n, t); t += n; if (*t) t++;
        char *f[5] = {0}; int k = 0; for (char *p = ln; p && k < 5;) { f[k++] = p; p = strchr(p, '\t'); if (p) *p++ = 0; }
        if (k == 4 && !strcmp(f[0], "port")) { int i = sb_port(s, f[1]); if (i >= 0) { int r = atoi(f[2]); s->port[i].role = r >= 0 && r < SB_R_COUNT ? r : 0; s->port[i].profile = -1; for (int q = 0; q < s->nprof; q++) if (!strcmp(s->prof[q].name, f[3])) s->port[i].profile = q; } }
        else if (k == 4 && !strcmp(f[0], "route")) { int a = sb_port(s, f[1]), b = sb_port(s, f[2]), v[12]; if (a < 0 || b < 0) continue;
            if (sscanf(f[3], "%d %d %d %d %d %d %d %d %d %d %d %d", v, v + 1, v + 2, v + 3, v + 4, v + 5, v + 6, v + 7, v + 8, v + 9, v + 10, v + 11) != 12) continue;
            int r = sb_route_add(s, a, b); if (r < 0) continue;
            SbRoute *q = &s->route[r];
            q->on = !!v[0]; q->types = v[1] & SB_ALL; q->chans = v[2]; q->chan = v[3] >= 0 && v[3] < 16 ? v[3] : -1; q->transpose = v[4] < -60 ? -60 : v[4] > 60 ? 60 : v[4]; q->lo = v[5] & 127; q->hi = v[6] & 127;
            q->from = v[7] >= -1 && v[7] <= 129 ? v[7] : -1; q->to = v[8] >= 0 && v[8] <= 129 ? v[8] : -1; if (q->to < 0) q->from = -1; q->curve = v[9] < -100 ? -100 : v[9] > 100 ? 100 : v[9]; q->min = v[10] & 127; q->max = v[11] & 127; }
        else if (k == 4 && !strcmp(f[0], "fx") && s->nroute) { int slot = atoi(f[1]), ty = 1, v[13] = {0}; if (slot < 0 || slot >= SB_FXS) continue; for (; ty < SB_FX_COUNT; ty++) if (!strcmp(f[2], sb_fx_name(ty))) break; if (ty == SB_FX_COUNT) continue;
            char *e = f[3]; int got = 0; for (; got < 13; got++) { char *x; long y = strtol(e, &x, 10); if (x == e) break; v[got] = y < -999 ? -999 : y > 999 ? 999 : y; e = x; }
            SbFx *q = &s->route[s->nroute - 1].fx[slot]; memset(q, 0, sizeof *q); q->type = ty; for (int j = 0; j < sb_fx_params(ty); j++) q->p[j] = sb_fx_clamp(ty, j, v[j]); q->nlearn = v[6] < 0 ? 0 : v[6] > 5 ? 5 : v[6]; for (int j = 0; j < q->nlearn; j++) q->learn[j] = v[7 + j] < 0 ? 0 : v[7 + j] > 60 ? 60 : v[7 + j];
            if (ty == SB_FX_REMIX) q->p[0] = 0, q->nlearn = 2;       /* begins with the loop */
            if (!sb_fx_ready(s, s->nroute - 1)) q->type = 0; }
        else if (k == 4 && !strcmp(f[0], "tempo")) { int b = atoi(f[1]); s->bpm = b < 20 ? 0 : b > 300 ? 300 : b; }
        else if (k == 4 && !strcmp(f[0], "song") && s->nsong < SB_SONGS) { SbSong g = {0}; int c, pc, bar; unsigned long long m; if (sscanf(f[3], "%d %d %d %llu", &c, &pc, &bar, &m) != 4) continue;
            snprintf(g.name, sizeof g.name, "%s", f[1]); g.trig_port = sb_port(s, f[2]); if (g.trig_port < 0) continue;
            g.trig_chan = c >= 0 && c < 16 ? c : -1; g.trig_pc = pc & 127; g.bar = !!bar; g.routes = m; s->song[s->nsong++] = g; }
        else if (k == 4 && !strcmp(f[0], "send") && s->nsong) { SbSong *g = &s->song[s->nsong - 1]; int c, b, pc, p = sb_port(s, f[1]); if (g->nsend == SB_SENDS || p < 0 || sscanf(f[2], "%d %d %d", &c, &b, &pc) != 3) continue;
            SbSend *x = &g->send[g->nsend++]; x->port = p; x->chan = c & 15; x->bank = b; x->pc = pc > 127 ? -1 : pc; snprintf(x->patch, sizeof x->patch, "%s", strcmp(f[3], "-") ? f[3] : ""); }
    }
}
