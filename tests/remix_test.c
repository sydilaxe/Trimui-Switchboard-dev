/* src/loopremix by itself: the arrangements, then notes passing by. No Switchboard in it, as in any other app */
#include "loopremix.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static int bad; static void yes(const char *w, int k) { printf("%s %s\n", k ? "ok  " : "FAIL", w); bad += !k; }
static LrBar in, o; static char txt[9000];
static const char *steps(void) { *txt = 0; for (int i = 0; i < o.count; i++) sprintf(txt + strlen(txt), "%g:%d ", o.n[i].at / 6, o.n[i].key); return txt; }
static void is(const char *w, const char *want) { int k = !strcmp(steps(), want); yes(w, k); if (!k) printf("   got  %s\n   want %s\n", txt, want); }
static double T; static struct { double t; int on, key, vel; } lg[90000]; static int nl, snd[16][128], low;
static LoopRemix x;
static void em(void *u, int on, int ch, int key, int vel) { (void)u; if (nl < 90000) lg[nl].t = T, lg[nl].on = on, lg[nl].key = key, lg[nl++].vel = vel; snd[ch][key] += on ? 1 : -1; if (snd[ch][key] < 0) low = 1; }
static int sounding(void) { int n = 0; for (int c = 0; c < 16; c++) for (int k = 0; k < 128; k++) n += snd[c][k] != 0; return n; }
/* a loop of 16 steps, step n is key 40 + n, for so many ticks */
static double end[16]; static int loop_on = 1;
static void go(double ticks) { for (double e = T + ticks; T < e - 1e-9; ) { T += .125; int s = (int)(T / 6); double d = T - s * 6; if (loop_on && d == 0) lr_note(&x, 1, 0, 40 + s % 16, 90, T), end[s % 16] = T + 3; for (int i = 0; i < 16; i++) if (end[i] && T >= end[i]) end[i] = 0, lr_note(&x, 0, 0, 40 + i, 0, T); lr_run(&x, T); } }
static int heard(int from, const char *want) { char b[4000] = ""; for (int i = from; i < nl; i++) if (lg[i].on) sprintf(b + strlen(b), "%d ", lg[i].key - 40); int k = !strncmp(b, want, strlen(want)); if (!k) printf("   heard %s\n   not   %s\n", b, want); return k; }
int main(void)
{
    for (int i = 0; i < 16; i++) in.n[in.count++] = (LrNote){i * 6, 3, 0, i, 90};
    lr_bar(&in, 1, LR_NORMAL, 1, &o, NULL); is("normal, type 2, variation 2: pieces of 2 6 2 6 steps from 0 2 6 8", "0:0 1:1 2:2 3:3 4:4 5:5 6:6 7:7 8:6 9:7 10:8 11:9 12:10 13:11 14:12 15:13 ");
    lr_bar(&in, 0, LR_NORMAL, 1, &o, NULL); is("type 1: ten and six", "0:0 1:1 2:2 3:3 4:4 5:5 6:6 7:7 8:8 9:9 10:2 11:3 12:4 13:5 14:6 15:7 ");
    lr_bar(&in, 15, LR_BREAK, 0, &o, NULL); yes("break 1: the last half beat is silent", o.count == 14 && o.n[13].at == 78);
    lr_bar(&in, 15, LR_BREAK, 15, &o, NULL); yes("break 16: all of it, at 44% of its length", o.count == 16 && o.n[5].len > 1.31f && o.n[5].len < 1.33f);
    lr_bar(&in, 15, LR_PITCH, 0, &o, NULL); { int k = 1, a[16] = {0}; for (int i = 0; i < o.count; i++) a[(int)(o.n[i].at / 6)] = o.n[i].key; k = a[0] == 0 && a[1] == 10 && a[4] == 0; k &= a[5] == 13; yes("pitch 1: steps 13 to 16 go up a semitone", k && o.count == 16); }
    lr_bar(&in, 15, LR_REVERSE, 15, &o, NULL); yes("reverse 16: twice as long, in this order", o.count == 16 && o.n[0].key == 15 && o.n[15].key == 0 && o.n[0].len == 6);
    lr_bar(&in, 15, LR_ROLL, 0, &o, NULL); { int k = 0, v[4] = {0}; for (int i = 0; i < o.count; i++) if (o.n[i].at >= 84) { if (k < 4) v[k] = o.n[i].vel; k++; } yes("roll 1: four 32nds at the end, 40 50 40 50", k == 4 && v[0] == 40 && v[1] == 50 && v[2] == 40 && v[3] == 50); }
    { LrBar one = {.count = 1}; one.n[0] = (LrNote){36, 3, 0, 60, 90}; lr_bar(&one, 2, LR_ROLL, 0, &o, NULL); int k = 0; for (int i = 0; i < o.count; i++) k += o.n[i].at >= 84; yes("roll of an empty place borrows the next note", k > 0); }
    { LrBar e = {0}; int n = 0; for (int i = 0; i < LR_TYPES * LR_KINDS * LR_VARS; i++) lr_bar(&e, i / LR_VARS / LR_KINDS, i / LR_VARS % LR_KINDS, i % LR_VARS, &o, NULL), n += o.count; yes("nothing in, nothing out", !n); }
    lr_bar(&in, 8, LR_BACKWARDS, 0, &o, NULL); is("backwards", "0:1 1:0 2:1 3:0 4:1 5:0 6:1 7:0 8:1 9:0 10:1 11:0 12:1 13:0 14:1 15:0 ");
    lr_bar(&in, 0, LR_STUTTER, 6, &o, NULL); is("stutter: three steps from the second beat", "0:4 1:5 2:6 3:4 4:5 5:6 6:4 7:5 8:6 9:4 10:5 11:6 12:4 13:5 14:6 15:4 ");
    lr_bar(&in, 0, LR_SPEED, 0, &o, NULL); yes("speed: twice as fast, twice", o.count == 32 && o.n[1].at == 3 && o.n[16].key == 0 && o.n[16].at == 48); lr_bar(&in, 0, LR_SPEED, 9, &o, NULL); yes("half as fast from the third beat", o.count == 8 && o.n[1].key == 9 && o.n[1].at == 12);
    lr_bar(&in, 0, LR_JUNGLE, 0, &o, NULL); is("jungle, tame: the chop alone", "0:0 1:1 2:2 3:3 4:4 5:5 6:6 7:7 8:0 9:1 10:10 11:11 12:12 13:13 14:14 15:15 "); { int k = 0, z = 0; for (int v = 0; v < 16; v++) { lr_bar(&in, 15, LR_JUNGLE, v, &o, NULL); k += o.count; for (int i = 0; i < o.count; i++) z += o.n[i].at == 24; } yes("and wild: strokes added, the snare on 2 stays put", k > 16 * 18 && z == 16); }
    lr_bar(&in, 1, LR_RUSH, 6, &o, NULL); { int k = o.count == 12 + 2 + 2 + 4; for (int i = 13; i < o.count; i++) k &= o.n[i].vel >= o.n[i - 1].vel && o.n[i].key >= o.n[i - 1].key; yes("rush: the snare over the last beat, faster, louder, higher", k && o.n[12].key == 4 && o.n[o.count - 1].key > 12); }
    { int k = 1, n = 0; uint8_t f[16], m[16], g[16]; for (int t = 0; t < 16; t++) for (int d = 0; d < LR_KINDS; d++) for (int v = 0; v < 16; v++) { lr_bar(&in, t, d, v, &o, NULL); lr_map(t, d, v, f, m); if (d == LR_NORMAL || d == LR_SHUFFLE || d == LR_STUTTER || d == LR_BACKWARDS || (d == LR_JUNGLE && !t)) for (int i = 0; i < 16; i++) k &= o.count == 16 && o.n[i].key == f[i]; for (int i = 0; i < o.count; i++) k &= o.n[i].at >= 0 && o.n[i].at < 96 && (!i || o.n[i].at >= o.n[i - 1].at); if (d == LR_SHUFFLE) { if (v && memcmp(f, g, 16)) n++; memcpy(g, f, 16); } } yes("all 2816: in the bar, in order, and as the screen says", k); yes("shuffles differ", n > 180); }

    /* notes passing by */
    lr_init(&x, em, 0); lr_start(&x, 0); T = -.125; go(48); int st; yes("listening for a bar first", lr_state(&x, &st) == LR_LISTENING); lr_remix(&x, T); int a = nl; go(12); yes("pressed too early: the loop goes on", heard(a, "8 9 ")); x.set.play = 0; go(132 + 48 - 12);      /* step 4 of bar 3 is next... */
    yes("then ready", lr_state(&x, &st) == LR_READY);
    while ((int)(T * 8 + .5) % 768 != 767) go(.125);
    a = nl; x.set = (LrSet){.play = 1, .type = 1, .kind = LR_NORMAL, .var = 1, .bars = 1}; go(96); yes("the remix, from the bar's first note", heard(a, "0 1 2 3 4 5 6 7 6 7 8 9 10 11 12 13 "));
    a = nl; go(96); yes("the next is made from the loop, not from the remix", heard(a, "0 1 2 3 4 5 6 7 6 7 8 9 10 11 12 13 "));
    go(60); a = nl; lr_loop(&x, T); go(36); yes("back in the middle of a bar: the loop is where it would have been", heard(a, "10 11 12 13 14 15 "));
    a = nl; for (int i = 0; i < 400; i++) { if (i % 3 == 2) lr_loop(&x, T); else lr_dice(&x, T); go(1 + i % 7 * .5); } lr_loop(&x, T); while ((int)(T * 8 + .5) % 768 != 767) go(.125); a = nl; go(96); yes("mashed 400 times, then back: the loop as it was", heard(a, "0 1 2 3 4 5 6 7 8 9 10 11 12 13 14 15 "));
    go(1); lr_remix(&x, T); go(200); loop_on = 0; go(400); yes("the loop ends: the remix ends a bar later, all let go", !sounding() && !low);
    loop_on = 1; go(400); x.set.hold = 1; go(20); loop_on = 0; a = nl; go(960); yes("held: it plays on without the loop", nl - a > 200); lr_halt(&x, 1); go(3); a = nl; go(200); yes("Stop stops it", nl == a && !sounding()); lr_halt(&x, 0); x.set.play = 0; x.set.hold = 0; loop_on = 1; go(200);
    x.set.play = 1; x.set.every = 1; x.set.kind = LR_JUNGLE; go(5); int ch = 0; { LrSet w = x.set; go(300); yes("not extended: only the RS7000's kinds, and nothing changes by itself", x.set.kind == LR_PITCH && w.type == x.set.type && w.var == x.set.var); } x.set.extended = 1; go(1); x.set.kind = LR_JUNGLE; go(1); yes("extended: the others too", x.set.kind == LR_JUNGLE); for (int i = 0; i < 8; i++) { LrSet w = x.set; go(96); ch += w.type != x.set.type || w.var != x.set.var; } yes("a new one each bar", ch == 8); x.set.every = 0; x.set.play = 0; go(9);
    lr_note(&x, 1, 3, 99, 80, T); go(200); lr_remix(&x, T); go(20); yes("a long note stops for the remix", !snd[3][99] || x.nvoice); lr_loop(&x, T); yes("and sounds again after it", snd[3][99] == 1); lr_note(&x, 0, 3, 99, 0, T); yes("until it is let go", !snd[3][99]);
    srand(5); for (int i = 0; i < 300000; i++) { int r = rand() % 100; if (r < 30) lr_note(&x, 1, rand() & 1, 40 + rand() % 60, 1 + rand() % 127, T); else if (r < 58) lr_note(&x, 0, rand() & 1, 40 + rand() % 60, 0, T); else if (r < 62) lr_dice(&x, T); else if (r < 65) lr_loop(&x, T); else if (r < 70) x.set.kind = rand() % LR_KINDS, x.set.bars = rand() % 10, x.set.hold = rand() & 1, x.set.every = rand() % 3, x.set.extended = rand() & 1; else if (r == 70 && rand() % 50 == 0) lr_start(&x, T); else if (r == 71) lr_halt(&x, rand() % 4 == 0); else { T += rand() % 20 * .25; lr_run(&x, T); } nl = 0; }
    lr_clear(&x, 0); yes("300,000 random presses and notes: nothing left hanging", !sounding() && !low);
    printf(bad ? "%d failed\n" : "all passed\n", bad); return bad;
}
