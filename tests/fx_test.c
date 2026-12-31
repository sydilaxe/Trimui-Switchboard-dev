/* the effects, against a clock that only this test moves */
#include "../src/sb.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static struct { double ms; int p, a, b, c; } lg[200000]; static int nl, bad; static uint64_t T = 5000000000ull, T0; static int sound[16][128], worst;
static void em(void *u, int p, const uint8_t *b, int n) { (void)u; if (nl < 200000) lg[nl].ms = (T - T0) / 1e6, lg[nl].p = p, lg[nl].a = b[0], lg[nl].b = n > 1 ? b[1] : 0, lg[nl++].c = n > 2 ? b[2] : 0; if (n == 3 && (b[0] & 0xe0) == 0x80) { int *x = &sound[b[0] & 15][b[1]]; if ((b[0] & 0xf0) == 0x90 && b[2]) ++*x; else --*x; if (*x > worst || *x < 0) worst = *x < 0 ? 99 : *x; } }
static void yes(const char *w, int k) { printf("%s %s\n", k ? "ok  " : "FAIL", w); bad += !k; if (!k) for (int i = 0; i < nl && i < 40; i++) printf("   %.1f %02X %d %d\n", lg[i].ms, lg[i].a, lg[i].b, lg[i].c); }
static Sb *s; static int h, d, r; static double ck;      /* ck: ms between clocks, 0 none */ static double nextck;
static void go(double ms) { uint64_t e = T + (uint64_t)(ms * 1e6); while (T < e) { T += 1000000; if (ck && T >= nextck * 1e6) { uint8_t m = 0xf8; sb_in(s, h, &m, 1, T); nextck += ck; } sb_fx_run(s, T); } }
static void in(int a, int b, int c) { uint8_t m[3] = {a, b, c}; sb_in(s, h, m, a >= 0xf8 ? 1 : 3, T); }
static void clean(void) { sb_route_flush(s, r); for (int i = 0; i < SB_FXS; i++) sb_fx_type(s, r, i, 0); memset(&sound, 0, sizeof sound); nl = 0; T0 = T; worst = 0; s->route[r].on = 1; s->route[r].looped = 0; }
static int silent(void) { int n = 0; for (int c = 0; c < 16; c++) for (int k = 0; k < 128; k++) n += sound[c][k] != 0 || s->held[d][c][k]; return !n; }
static int seq(const char *want) { static char o[4000]; *o = 0; for (int i = 0; i < nl; i++) if ((lg[i].a & 0xf0) == 0x90) sprintf(o + strlen(o), "%d ", lg[i].b); int k = !strncmp(o, want, strlen(want)); if (!k) printf("   heard %s\n   not   %s\n", o, want); return k; }
static int *P(int i) { static int x; (void)i; return &x; }
int main(void)
{
    (void)P; s = calloc(1, sizeof *s); sb_init(s, em, 0); h = sb_port(s, "Keys"); d = sb_port(s, "Synth"); r = sb_route_add(s, h, d); go(5);
#define FX(i) s->route[r].fx[i].p
    clean(); sb_fx_type(s, r, 0, SB_FX_CHORD); in(0x90, 60, 100); in(0x80, 60, 0); yes("chord: C minor, and all of it let go", seq("60 63 67 ") && nl == 6 && silent());
    FX(0)[0] = 10; in(0x90, 62, 90); yes("in key: D in C major is D minor", seq("60 63 67 62 65 69 ")); FX(0)[0] = 0; in(0x80, 62, 0); yes("the chord turned while it is held: what was played is let go", silent());
    clean(); sb_fx_type(s, r, 0, SB_FX_CHORD); FX(0)[4] = 20; in(0x90, 60, 100); go(100); yes("strummed 20 ms apart", nl == 3 && lg[1].ms >= 20 && lg[1].ms < 22 && lg[2].ms >= 40 && lg[2].ms < 42); in(0x80, 60, 0); go(100); yes("and let go so", silent());
    clean(); sb_fx_type(s, r, 0, SB_FX_CHORD); FX(0)[4] = 100; in(0x90, 60, 100); in(0x80, 60, 0); go(400); yes("let go before the strum is through: nothing stays", silent() && nl == 6);
    clean(); sb_fx_type(s, r, 0, SB_FX_CHORD); in(0x90, 48, 9); in(0x90, 55, 9); in(0x90, 64, 9); yes("a chord learned from the keys held", sb_fx_learn(s, r, 0) == 3); in(0x80, 48, 0); in(0x80, 55, 0); in(0x80, 64, 0); nl = 0; in(0x90, 50, 9); yes("and played from D", seq("50 57 66 ")); in(0x80, 50, 0);
    clean(); sb_fx_type(s, r, 0, SB_FX_SCALE); for (int k = 60; k < 72; k++) in(0x90, k, 80), in(0x80, k, 0); yes("scale: every key lands in C minor", seq("60 60 62 63 63 65 65 67 68 68 70 70 ") && silent());
    FX(0)[2] = 1; nl = 0; for (int k = 60; k < 65; k++) in(0x90, k, 80), in(0x80, k, 0); yes("or is left out", seq("60 62 63 ")); FX(0)[2] = 0; FX(0)[3] = 2; nl = 0; in(0x90, 60, 80); in(0x80, 60, 0); yes("with a third above, in the scale", seq("60 63 ") && silent());
    clean(); sb_fx_type(s, r, 0, SB_FX_SCALE); in(0x90, 60, 80); in(0x90, 61, 80); in(0x80, 60, 0); yes("two keys on one note: the first let go doesn't end it", s->held[d][0][60] == 1 && sound[0][60] == 1); in(0x80, 61, 0); yes("the second does", silent());
    /* arpeggio at our own tempo: 120, 1/16 is 125 ms */
    clean(); sb_fx_type(s, r, 0, SB_FX_ARP); in(0x90, 60, 100); in(0x90, 67, 100); in(0x90, 64, 100); go(1000); yes("arpeggio up, from the first moment", seq("60 64 67 60 64 67 60 64 ") && lg[0].ms < 15);
    double w = 0; int n = 0; double p0 = -1; for (int i = 0; i < nl; i++) if ((lg[i].a & 0xf0) == 0x90) { if (p0 >= 0) { double x = lg[i].ms - p0 - 125; if (n++) w = x > w ? x : -x > w ? -x : w; } p0 = lg[i].ms; } yes("125 ms a step, within a millisecond", w <= 1.01 && n > 5);
    in(0x80, 60, 0); in(0x80, 67, 0); in(0x80, 64, 0); go(300); yes("keys up: it stops, all let go", silent()); n = nl; go(500); yes("and stays so", nl == n);
    clean(); sb_fx_type(s, r, 0, SB_FX_ARP); FX(0)[0] = 2; FX(0)[2] = 2; in(0x90, 60, 9); in(0x90, 64, 9); go(1200); yes("up and down over two octaves", seq("60 64 72 76 72 64 60 64 72 ")); in(0x80, 60, 0); in(0x80, 64, 0); go(200);
    clean(); sb_fx_type(s, r, 0, SB_FX_ARP); FX(0)[5] = 1; in(0x90, 60, 9); in(0x90, 64, 9); in(0x80, 60, 0); in(0x80, 64, 0); go(400); n = nl; go(400); yes("latched: it goes on without the keys", nl > n); in(0x90, 50, 9); go(20); nl = 0; go(600); yes("a new key takes over", seq("50 50 50 ")); in(0x80, 50, 0); in(0xfc, 0, 0); go(300); yes("and Stop ends it", silent());
    clean(); sb_fx_type(s, r, 0, SB_FX_ARP); in(0x90, 60, 9); go(300); FX(0)[1] = 0; go(200); FX(0)[1] = 11; go(200); FX(0)[1] = 5; go(700); in(0x80, 60, 0); go(3000); yes("its rate turned as it plays: nothing left hanging", silent());
    /* on a clock: 100 bpm, 25 ms a tick */
    ck = 25; nextck = T / 1e6 + 7; clean(); go(500); in(0xfa, 0, 0); go(26); double bar = -1; for (int i = nl - 1; i >= 0 && bar < 0; i--) if (lg[i].a == 0xf8) bar = lg[i].ms;
    yes("it follows the clock", sb_fx_external(s)); sb_fx_type(s, r, 0, SB_FX_ARP); go(70); nl = 0; in(0x90, 60, 9); go(1000); w = 0; n = 0; for (int i = 0; i < nl; i++) if (lg[i].a == 0x90) { double x = (lg[i].ms - bar) / 150, y = x - (int)(x + .5); w = y > w ? y : -y > w ? -y : w; n++; } yes("arpeggio on the beat of the clock, from Start", n >= 6 && w * 150 < 1.1); in(0x80, 60, 0); go(300); yes("let go", silent());
    clean(); sb_fx_type(s, r, 0, SB_FX_DELAY); FX(0)[0] = 5; FX(0)[1] = 3; FX(0)[2] = 50; FX(0)[3] = 12; in(0x90, 60, 80); double t0 = lg[nl - 1].ms; go(100); in(0x80, 60, 0); go(2000);
    { int k = 0; double at[4]; int no[4], ve[4]; for (int i = 0; i < nl && k < 4; i++) if (lg[i].a == 0x90) at[k] = lg[i].ms, no[k] = lg[i].b, ve[k++] = lg[i].c; yes("delay: three echoes an eighth apart, an octave higher and half as loud each", k == 4 && no[3] == 96 && ve[1] == 40 && ve[2] == 20 && at[1] - t0 > 299 && at[1] - t0 < 302 && at[3] - t0 > 899 && at[3] - t0 < 902 && silent()); }
    clean(); sb_fx_type(s, r, 0, SB_FX_DELAY); FX(0)[4] = 0; in(0x90, 60, 80); go(20); n = 0; for (int i = 0; i < nl; i++) n += lg[i].a == 0x90; yes("the played note left out", !n); FX(0)[0] = 2; in(0x80, 60, 0); FX(0)[1] = 1; go(4000); yes("the time turned meanwhile: its echoes still end", silent());
    in(0x90, 60, 80); go(10); s->route[r].on = 0; sb_route_flush(s, r); go(3000); yes("turned off among its echoes: silent", silent());
    ck = 0; go(700); yes("the clock pulled out: its own tempo again", !sb_fx_external(s));
    clean(); sb_fx_type(s, r, 0, SB_FX_LFO); go(2000); { int lo = 200, hi = -1, k = 0; for (int i = 0; i < nl; i++) if (lg[i].a == 0xb0 && lg[i].b == 74) { k++; lo = lg[i].c < lo ? lg[i].c : lo; hi = lg[i].c > hi ? lg[i].c : hi; } yes("LFO: CC 74 from 20 to 100 in a bar, 200 messages at most", lo == 20 && hi == 100 && k > 100 && k <= 200); }
    clean(); sb_fx_type(s, r, 0, SB_FX_LFO); FX(0)[0] = SB_SRC_BEND; FX(0)[3] = 0; FX(0)[4] = 127; go(900); sb_fx_type(s, r, 0, 0); yes("a bend is put back when it goes", lg[nl - 1].a == 0xe0 && lg[nl - 1].b == 0 && lg[nl - 1].c == 64);
    clean(); sb_fx_type(s, r, 0, SB_FX_CHANCE); FX(0)[0] = 50; FX(0)[2] = 60; for (int i = 0; i < 1000; i++) { in(0x90, 60, 80); go(20); in(0x80, 60, 0); go(20); } go(100); n = 0; for (int i = 0; i < nl; i++) n += lg[i].a == 0x90; if (n <= 430 || n >= 570 || !silent()) printf("   %d played, held %d, sounding %d\n", n, s->held[d][0][60], sound[0][60]); yes("chance: about half of them, late ones too all let go", n > 430 && n < 570 && silent());
    /* in a row */
    clean(); sb_fx_type(s, r, 0, SB_FX_CHORD); sb_fx_type(s, r, 1, SB_FX_ARP); sb_fx_type(s, r, 2, SB_FX_DELAY); s->route[r].chan = 4; in(0x90, 60, 100); go(400); yes("a chord, arpeggiated, with echoes: one key", seq("60 63 67 ")); in(0x80, 60, 0); go(4000); yes("and silence after", silent()); s->route[r].chan = -1;
    /* the other route on the same synth */
    clean(); int r2 = sb_route_add(s, h, d); sb_fx_type(s, r, 0, SB_FX_SCALE); in(0x90, 60, 80); s->route[r2].on = 0; sb_route_flush(s, r2); yes("two routes hold one note: one let go, it sounds on", s->held[d][0][60] == 1); in(0x80, 60, 0); yes("until the other does", s->held[d][0][60] == 0);
    sb_fx_type(s, r2, 1, SB_FX_ARP); s->route[r2].on = 1; s->route[r].on = 0; sb_route_flush(s, r); in(0x90, 70, 80); go(100); sb_route_remove(s, r); r = 0; memset(sound, 0, sizeof sound); nl = 0; go(600); yes("the route before it removed: it plays on", nl > 5); in(0x80, 70, 0); go(300); yes("and lets go", !s->held[d][0][70]);
    clean(); sb_fx_type(s, r, 0, SB_FX_CHORD); sb_fx_learn(s, r, 0); FX(0)[4] = 33; sb_fx_type(s, r, 2, SB_FX_LFO); s->bpm = 97; s->route[r].fx[0].nlearn = 2; s->route[r].fx[0].learn[1] = 19;
    static char a[9000], b[9000]; sb_save(s, a, 9000); Sb *q = calloc(1, sizeof *q); sb_init(q, em, 0); sb_load(q, a); sb_save(q, b, 9000); yes("kept and read back the same", !strcmp(a, b) && q->bpm == 97 && q->route[0].fx[0].learn[1] == 19 && q->route[0].fx[2].type == SB_FX_LFO); if (strcmp(a, b)) printf("%s---\n%s", a, b);
    { clean(); sb_fx_type(s, r, 1, SB_FX_REMIX); s->route[r].fx[1].learn[SB_RX_EXTENDED] = 1; s->route[r].fx[1].learn[SB_RX_EVERY] = 4; s->route[r].fx[1].p[0] = 1; s->route[r].fx[1].p[2] = 9; sb_save(s, a, 9000); sb_done(q); memset(q, 0, sizeof *q); sb_init(q, em, 0); sb_load(q, a); const SbFx *f = &q->route[0].fx[1]; yes("a remix kept: its settings, extended too, but it begins with the loop", f->type == SB_FX_REMIX && !f->p[0] && f->p[2] == 9 && f->learn[SB_RX_EXTENDED] == 1 && f->learn[SB_RX_EVERY] == 4); }
    clean(); sb_fx_type(s, r, 0, SB_FX_REMIX); in(0x90, 60, 90); go(50); in(0x90, 60, 90); go(50); in(0x80, 60, 0); yes("the loop goes through a remix effect as it is", silent() && nl >= 3);
    /* a delay that hears itself */
    clean(); s->bpm = 120; int back = sb_route_add(s, d, h); (void)back; sb_fx_type(s, r, 0, SB_FX_DELAY); FX(0)[0] = 0; FX(0)[1] = 8; FX(0)[2] = 100; in(0x90, 60, 100); in(0x80, 60, 0); int from = 0; for (int i = 0; i < 6000 && s->route[r].on; i++) { go(1); int to = nl; for (; from < to; from++) if ((lg[from].a & 0xe0) == 0x80) { uint8_t m[3] = {lg[from].a, lg[from].b, lg[from].c}; sb_in(s, h, m, 3, T); } } yes("a delay fed back into itself is cut", !s->route[r].on && s->route[r].looped); go(3000); yes("and silent", !s->held[d][0][60]);
    /* anything at all */
    srand(3); clean(); for (int i = 0; i < 400000; i++) { int x = rand() % 100; T += (rand() % 3) * 1000000; sb_fx_run(s, T); r = rand() % s->nroute;
        if (x < 40) in(0x90 | (rand() & 3), 40 + rand() % 50, rand() % 2 ? 90 : 0); else if (x < 75) in(0x80 | (rand() & 3), 40 + rand() % 50, 0); else if (x < 85) in(0xf8, 0, 0); else if (x == 86) in(0xfa, 0, 0); else if (x == 87) in(0xfc, 0, 0);
        else if (x < 90) sb_fx_type(s, r, rand() % 3, rand() % SB_FX_COUNT); else if (x < 98) { SbFx *f = &s->route[r].fx[rand() % 3]; if (f->type && sb_fx_params(f->type)) { int k = rand() % sb_fx_params(f->type); f->p[k] = sb_fx_clamp(f->type, k, rand() % 160 - 24); } } else if (x == 98) { s->route[r].on = 1; s->route[r].looped = 0; } else if (s->nroute < 5) sb_route_add(s, h, d); else sb_route_remove(s, r); nl = 0; }
    for (int i = 0; i < s->nroute; i++) sb_route_flush(s, i); n = 0; for (int p = 0; p < 2; p++) for (int c = 0; c < 16; c++) for (int k = 0; k < 128; k++) n += s->held[p][c][k]; yes("400,000 random notes, clocks and settings: nothing left hanging", !n);
    sb_done(q); free(q); sb_done(s); free(s);
    printf(bad ? "%d FAILED\n" : "all passed\n", bad); return !!bad;
}
