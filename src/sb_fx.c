/* SPDX-License-Identifier: GPL-3.0-or-later */
/* What a route can do to the notes on their way: three effects, one after the other. Ideas from Emilie Gillet's MIDIpal;
 * the code is Switchboard's own. No clock, no thread: the app calls sb_fx_run about every millisecond, under its lock.
 * Time is counted in MIDI clock ticks (24 a beat) that never go back; `zero` is where the bar last began. Whatever a
 * note became is remembered with it, so letting it go ends just that, whatever has been turned since. */
#include "sb.h"
#include "loopremix.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define EVS 2048
typedef struct { uint8_t ch, note, n, rep; uint8_t o[7]; int8_t tr; int16_t ms[7]; float dt; } Key;       /* a key down, and what it became */
typedef struct {
    Key key[48]; int nkey;
    uint8_t an[32], av[32], ac[32]; int na, phys, idx; long step; double org; uint64_t hold;                /* the arpeggiator's keys and place */
    int last, held; uint64_t sent; double ph0; long cyc; float ra, rb;                                       /* the LFO */
} Slot;
typedef struct { double tick; uint64_t ns; uint32_t seq; uint8_t route, slot, on, ch, note, vel; } Ev;
typedef struct { LoopRemix x; Sb *s; struct SbFxState *f; int slot; uint64_t t; } Rmx;       /* the remix: src/loopremix does it, this is where it sits */
struct SbFxState { Rmx *x[SB_FXS]; Slot s[SB_FXS]; uint8_t cnt[16][128]; int ch, ons; uint64_t ont; };
struct SbFxClock { Ev ev[EVS]; int nev; uint32_t seq; double base, zero; uint64_t tb, last; double per; int ext, port, arm, halt; uint32_t rnd; };

const char *const sb_scale_name[SB_SCALES] = {"major", "minor", "harmonic minor", "dorian", "phrygian", "lydian", "mixolydian", "major pentatonic", "minor pentatonic", "blues", "whole tone", "hirajoshi"};
static const uint16_t SC[SB_SCALES] = {0xab5, 0x5ad, 0x9ad, 0x6ad, 0x5ab, 0xad5, 0x6b5, 0x295, 0x4a9, 0x4e9, 0x555, 0x18d};      /* bit n: n semitones above the root */
static const char *const KEYN[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
#define NRATE 15
static const char *const RN[NRATE] = {"1/32", "1/16 triplet", "1/16", "1/8 triplet", "1/16 dotted", "1/8", "1/4 triplet", "1/8 dotted", "1/4", "1/4 dotted", "1/2", "1 bar", "2 bars", "4 bars", "8 bars"};
static const int RT[NRATE] = {3, 4, 6, 8, 9, 12, 16, 18, 24, 36, 48, 96, 192, 384, 768};
#define NCH 13
static const char *const CN[NCH] = {"major", "minor", "major 7", "minor 7", "7", "sus 2", "sus 4", "add 9", "fifths", "octave", "in key, 3 notes", "in key, 4 notes", "learned"};
static const int8_t CT[10][4] = {{0, 4, 7, -1}, {0, 3, 7, -1}, {0, 4, 7, 11}, {0, 3, 7, 10}, {0, 4, 7, 10}, {0, 2, 7, -1}, {0, 5, 7, -1}, {0, 4, 7, 14}, {0, 7, 12, -1}, {0, 12, -1, -1}};
static const char *const VOICE[3] = {"close", "open", "wide"}, *const ORDER[6] = {"up", "down", "up and down", "as played", "random", "all at once"}, *const WAVE[7] = {"sine", "triangle", "rising", "falling", "square", "random steps", "random glide"},
    *const RUNS[3] = {"always", "while keys are down", "always, each key restarts"}, *const OTHER[2] = {"move to the nearest", "leave out"}, *const NY[2] = {"no", "yes"}, *const PLAYS[2] = {"the loop", "the remix"}, *const BARS[4] = {"1 bar", "2 bars", "4 bars", "8 bars"}, *const TAKES[2] = {"what goes on coming in", "the last bars, held"};
enum { T_NUM, T_PCT, T_MS, T_KEY, T_SCALE, T_RATE, T_CHORD, T_VOICE, T_ORDER, T_WAVE, T_RUNS, T_OTHER, T_NY, T_CTL, T_STEPS, T_SEMI, T_PLAYS, T_ONE, T_KIND, T_BARS, T_TAKES };
static const struct { const char *name; int n; struct { const char *name; int16_t lo, hi, def; uint8_t fmt; } p[SB_FXP]; } FX[SB_FX_COUNT] = {
    [SB_FX_NONE] = {"none", 0, {{0}}},
    [SB_FX_CHORD] = {"chord", 5, {{"Chord", 0, NCH - 1, 1, T_CHORD}, {"Key", 0, 11, 0, T_KEY}, {"Scale", 0, SB_SCALES - 1, 0, T_SCALE}, {"Voicing", 0, 2, 0, T_VOICE}, {"Strum", 0, 120, 0, T_MS}}},
    [SB_FX_SCALE] = {"scale", 4, {{"Key", 0, 11, 0, T_KEY}, {"Scale", 0, SB_SCALES - 1, 1, T_SCALE}, {"Other notes", 0, 1, 0, T_OTHER}, {"Harmony", -7, 7, 0, T_STEPS}}},
    [SB_FX_ARP] = {"arpeggio", 6, {{"Order", 0, 5, 0, T_ORDER}, {"Rate", 0, 11, 2, T_RATE}, {"Octaves", 1, 4, 1, T_NUM}, {"Length", 5, 100, 60, T_PCT}, {"Swing", 0, 75, 0, T_PCT}, {"Latch", 0, 1, 0, T_NY}}},
    [SB_FX_DELAY] = {"delay", 5, {{"Time", 0, 11, 7, T_RATE}, {"Repeats", 1, 8, 3, T_NUM}, {"Fade to", 10, 100, 70, T_PCT}, {"Each one higher by", -24, 24, 0, T_SEMI}, {"Played note too", 0, 1, 1, T_NY}}},
    [SB_FX_LFO] = {"LFO", 6, {{"Moves", 0, SB_SRC_BEND, 74, T_CTL}, {"Shape", 0, 6, 0, T_WAVE}, {"Rate", 0, NRATE - 1, 11, T_RATE}, {"Lowest", 0, 127, 20, T_NUM}, {"Highest", 0, 127, 100, T_NUM}, {"Runs", 0, 2, 0, T_RUNS}}},
    [SB_FX_CHANCE] = {"chance", 4, {{"Notes that play", 0, 100, 80, T_PCT}, {"Velocity varies by", 0, 100, 20, T_PCT}, {"Late by up to", 0, 100, 0, T_MS}, {"Octave jumps", 0, 100, 0, T_PCT}}},
    [SB_FX_REMIX] = {"remix", 6, {{"Plays", 0, 1, 0, T_PLAYS}, {"Type", 0, LR_TYPES - 1, 1, T_ONE}, {"Kind", 0, LR_KINDS - 1, 0, T_KIND}, {"Variation", 0, LR_VARS - 1, 1, T_ONE}, {"Loop", 0, 3, 0, T_BARS}, {"Made from", 0, 1, 0, T_TAKES}}},
};
const char *sb_fx_name(int t) { return t >= 0 && t < SB_FX_COUNT ? FX[t].name : "?"; }
int sb_fx_params(int t) { return t >= 0 && t < SB_FX_COUNT ? FX[t].n : 0; }
const char *sb_fx_param(int t, int i) { return FX[t].p[i].name; }
void sb_fx_text(const SbFx *f, int i, char *o, int n)
{
    int v = f->p[i], k = FX[f->type].p[i].fmt;
#define L(a) snprintf(o, n, "%s", (a)[v])
    switch (k) { case T_PCT: snprintf(o, n, "%d%%", v); break; case T_MS: snprintf(o, n, v ? "%d ms" : "none", v); break; case T_KEY: L(KEYN); break; case T_SCALE: L(sb_scale_name); break; case T_RATE: L(RN); break;
    case T_CHORD: if (v == NCH - 1 && !f->nlearn) snprintf(o, n, "learned: none yet"); else L(CN); break; case T_VOICE: L(VOICE); break; case T_ORDER: L(ORDER); break; case T_WAVE: L(WAVE); break; case T_RUNS: L(RUNS); break; case T_OTHER: L(OTHER); break; case T_NY: L(NY); break; case T_PLAYS: L(PLAYS); break; case T_KIND: L(lr_kind_name); break; case T_BARS: L(BARS); break; case T_TAKES: L(TAKES); break; case T_ONE: snprintf(o, n, "%d", v + 1); break;
    case T_CTL: if (v == SB_SRC_AT) snprintf(o, n, "pressure"); else if (v == SB_SRC_BEND) snprintf(o, n, "bend"); else snprintf(o, n, "CC %d", v); break;
    case T_STEPS: if (v) snprintf(o, n, "%+d scale step%s", v, v == 1 || v == -1 ? "" : "s"); else snprintf(o, n, "none"); break; case T_SEMI: snprintf(o, n, v ? "%+d semitones" : "no", v); break; default: snprintf(o, n, "%d", v); }
#undef L
}
int sb_fx_clamp(int t, int i, int v) { return v < FX[t].p[i].lo ? FX[t].p[i].lo : v > FX[t].p[i].hi ? FX[t].p[i].hi : v; }

/* ---------------------------------------------------------------- time */
static struct SbFxClock *clk(Sb *s) { if (!s->fc) { s->fc = calloc(1, sizeof *s->fc); if (s->fc) { s->fc->rnd = 2463534242u; s->fc->port = -1; } } return s->fc; }
static float rnd(struct SbFxClock *c) { c->rnd ^= c->rnd << 13; c->rnd ^= c->rnd >> 17; c->rnd ^= c->rnd << 5; return (c->rnd >> 8) / 16777216.f; }
static double inner(const Sb *s) { return 60e9 / (24. * (s->bpm >= 20 ? s->bpm : 120)); }
static double pos_at(Sb *s, uint64_t t)
{
    struct SbFxClock *c = s->fc; if (!c->tb) { c->tb = t; c->per = inner(s); }
    double d = t > c->tb ? (double)(t - c->tb) : 0;
    if (c->ext && t > c->last && t - c->last > 500000000ull) { c->base += .98; c->tb = t; c->ext = 0; c->per = inner(s); return c->base; }     /* the clock went away: go on at our own tempo */
    d /= c->per; if (c->ext && d > .98) d = .98;
    return c->base + d;
}
void sb_fx_tempo(Sb *s, int bpm, uint64_t t) { if (clk(s)) sb_fx_run(s, t); s->bpm = bpm < 20 ? 20 : bpm > 300 ? 300 : bpm; }
int sb_fx_external(const Sb *s) { return s->fc && s->fc->ext; }
/* a clock tick. 0: another port is already leading, and this one doesn't count */
int sb_fx_clock(Sb *s, int port, uint64_t t)
{
    struct SbFxClock *c = clk(s); if (!c) return 1;
    double p = pos_at(s, t);
    if (c->ext && c->port != port) return 0;
    if (!c->ext) { c->ext = 1; c->port = port; c->base = ceil(p); }
    else { double d = (double)(t - c->last); c->base += 1; if (d > 4e6 && d < 2e8) c->per = c->per > 1.5 * d || c->per < .6 * d ? d : c->per + .2 * (d - c->per); }
    c->tb = c->last = t; if (c->arm) { c->arm = 0; c->zero = c->base; for (int r = 0; r < s->nroute; r++) if (s->fs[r]) for (int i = 0; i < SB_FXS; i++) { Slot *q = &s->fs[r]->s[i]; q->org = c->zero; q->step = -1; q->idx = 0; if (s->fs[r]->x[i]) lr_start(&s->fs[r]->x[i]->x, c->zero); } }
    return 1;
}
void sb_fx_transport(Sb *s, int what)
{
    struct SbFxClock *c = clk(s); if (!c) return;
    if (what == 0xfa) c->arm = 1;
    c->halt = what == 0xfc;
    if (what == 0xfc) for (int r = 0; r < s->nroute; r++) if (s->fs[r]) for (int i = 0; i < SB_FXS; i++) if (s->route[r].fx[i].type == SB_FX_ARP && !s->fs[r]->s[i].phys) s->fs[r]->s[i].na = 0;      /* a latched one stops too */
}
/* ---------------------------------------------------------------- notes out */
int sb_fx_on(const SbRoute *q) { for (int i = 0; i < SB_FXS; i++) if (q->fx[i].type) return 1; return 0; }
static void out(Sb *s, int r, int on, int ch, int k, int vel, uint64_t t)
{
    struct SbFxState *f = s->fs[r]; SbRoute *q = &s->route[r]; int c = q->chan >= 0 ? q->chan : ch; uint8_t *h = &s->held[q->dst][c][k];
    if (on) {
        if (!q->on) return;
        if (t - f->ont > 1000000000ull) f->ont = t, f->ons = 0;
        if (++f->ons > 400) { if (q->on) { q->on = 0; q->looped = 1; sb_route_flush(s, r); } return; }      /* faster than any music: it feeds itself */
        if (f->cnt[c][k] == 255 || *h == 255) return;
        if (f->cnt[c][k]) { uint8_t m[3] = {0x80 | c, k, 64}; s->emit(s->ud, q->dst, m, 3); }
        f->cnt[c][k]++; ++*h; uint8_t m[3] = {0x90 | c, k, vel < 1 ? 1 : vel > 127 ? 127 : vel}; s->emit(s->ud, q->dst, m, 3);
    } else if (f->cnt[c][k]) { f->cnt[c][k]--; if (*h && --*h == 0) { uint8_t m[3] = {0x80 | c, k, 64}; s->emit(s->ud, q->dst, m, 3); } }
}
static void note(Sb *s, int r, int slot, int on, int ch, int k, int vel, uint64_t t);
static void later(Sb *s, int r, int slot, int on, int ch, int k, int vel, double tick, uint64_t ns)
{
    struct SbFxClock *c = s->fc; if (c->nev >= (on ? EVS / 2 : EVS)) return;       /* the ends always find room */
    c->ev[c->nev++] = (Ev){tick, ns, c->seq++, r, slot, on, ch, k, vel};
}
static void soon(Sb *s, int r, int slot, int on, int ch, int k, int vel, uint64_t t, int ms) { if (k < 0 || k > 127) return; if (ms > 0) later(s, r, slot, on, ch, k, vel, -1, t + ms * 1000000ull); else note(s, r, slot, on, ch, k, vel, t); }
static int in_scale(int k, int root, int sc) { return SC[sc] >> ((k - root + 120) % 12) & 1; }
static int snap(int k, int root, int sc) { for (int d = 0; d < 7; d++) { if (k - d >= 0 && in_scale(k - d, root, sc)) return k - d; if (k + d < 128 && in_scale(k + d, root, sc)) return k + d; } return k; }
static int steps(int k, int n, int root, int sc) { int d = n < 0 ? -1 : 1; while (n) { k += d; if (k < 0 || k > 127) return -1; if (in_scale(k, root, sc)) n -= d; } return k; }
static Key *key_new(Slot *q, int ch, int k) { if (q->nkey == 48) return NULL; Key *y = &q->key[q->nkey++]; memset(y, 0, sizeof *y); y->ch = ch; y->note = k; return y; }
static int key_find(Slot *q, int ch, int k) { for (int i = 0; i < q->nkey; i++) if (q->key[i].ch == ch && q->key[i].note == k) return i; return -1; }
static void key_gone(Slot *q, int i) { memmove(&q->key[i], &q->key[i + 1], (--q->nkey - i) * sizeof *q->key); }
static void note(Sb *s, int r, int slot, int on, int ch, int k, int vel, uint64_t t)
{
    if (slot >= SB_FXS) { out(s, r, on, ch, k, vel, t); return; }
    SbFx *f = &s->route[r].fx[slot]; Slot *q = &s->fs[r]->s[slot]; const int16_t *p = f->p;
    switch (f->type) {
    case SB_FX_NONE: break;
    case SB_FX_REMIX: { Rmx *m = s->fs[r]->x[slot]; if (!m) break; m->t = t; lr_note(&m->x, on, ch, k, vel, pos_at(s, t)); return; }
    case SB_FX_LFO: if (on) { if (p[5] == 2 || (p[5] == 1 && !q->held)) q->ph0 = pos_at(s, t), q->cyc = -1; q->held++; } else if (q->held) q->held--; break;
    case SB_FX_ARP:
        if (on) {
            if (!q->phys && p[5]) q->na = 0;                /* latched: a new handful takes over */
            q->phys++;
            for (int i = 0; i < q->na; i++) if (q->an[i] == k && q->ac[i] == ch) return;
            if (q->na == 32) return;
            q->an[q->na] = k; q->av[q->na] = vel; q->ac[q->na] = ch;
            if (q->na++ == 0) { double at = pos_at(s, t), R = RT[p[1]]; q->idx = 0;
                if (s->fc->ext) { q->org = s->fc->zero; double g = (at - q->org) / R; q->step = (long)floor(g); if (g - q->step < .35) q->step--, q->hold = t + 12000000ull; else q->hold = 0; }     /* just after the step: play it, a moment later so that a chord is whole */
                else q->org = at, q->step = -1, q->hold = t + 12000000ull; }
        } else { if (q->phys) q->phys--; if (!p[5]) for (int i = 0; i < q->na; i++) if (q->an[i] == k && q->ac[i] == ch) { q->na--; memmove(q->an + i, q->an + i + 1, q->na - i); memmove(q->av + i, q->av + i + 1, q->na - i); memmove(q->ac + i, q->ac + i + 1, q->na - i); break; } }
        return;
    default:
        if (!on) {
            int i = key_find(q, ch, k); if (i < 0) return;
            Key y = q->key[i]; key_gone(q, i);
            for (int j = 0; j < y.n; j++) soon(s, r, slot + 1, 0, ch, y.o[j], 64, t, y.ms[j]);
            if (y.rep) { double at = pos_at(s, t); for (int j = 1; j <= y.rep; j++) { int o = k + j * y.tr; if (o >= 0 && o < 128) later(s, r, slot + 1, 0, ch, o, 64, at + j * y.dt, 0); } }
            return;
        }
        Key *y = key_new(q, ch, k); if (!y) return;
        if (f->type == SB_FX_SCALE) {
            if (!in_scale(k, p[0], p[1]) && p[2]) return;
            y->o[y->n++] = snap(k, p[0], p[1]); if (p[3]) { int h = steps(y->o[0], p[3], p[0], p[1]); if (h >= 0) y->o[y->n++] = h; }
        } else if (f->type == SB_FX_CHORD) {
            int c[7], n = 0, kind = p[0];
            if (kind < 10) { for (int i = 0; i < 4; i++) if (CT[kind][i] >= 0) c[n++] = k + CT[kind][i]; }
            else if (kind < 12) { int b = snap(k, p[1], p[2]); for (int i = 0; i < kind - 7; i++) c[n++] = i ? steps(b, 2 * i, p[1], p[2]) : b; }
            else { c[n++] = k; for (int i = 0; i < f->nlearn; i++) c[n++] = k + f->learn[i]; }
            if (p[3] == 1 && n > 2) c[1] += 12;
            if (p[3] == 2 && n < 7) c[n++] = c[0] - 12;
            for (int i = 1; i < n; i++) for (int j = i; j && c[j] < c[j - 1]; j--) { int x = c[j]; c[j] = c[j - 1]; c[j - 1] = x; }
            for (int i = 0; i < n; i++) if (c[i] >= 0 && c[i] < 128 && (!i || c[i] != c[i - 1])) y->ms[y->n] = y->n * p[4], y->o[y->n++] = c[i];
        } else if (f->type == SB_FX_CHANCE) {
            struct SbFxClock *c = s->fc; if (rnd(c) * 100 >= p[0]) return;
            vel += (int)lrintf((rnd(c) * 2 - 1) * p[1] * 1.27f); vel = vel < 1 ? 1 : vel > 127 ? 127 : vel;
            int o = k; if (rnd(c) * 100 < p[3]) o += rnd(c) < .5f ? -12 : 12; if (o < 0 || o > 127) o = k;
            y->ms[0] = (int)(rnd(c) * p[2]); y->o[y->n++] = o;
        } else {        /* delay */
            if (p[4]) y->o[y->n++] = k;
            y->dt = RT[p[0]]; y->rep = p[1]; y->tr = p[3]; double at = pos_at(s, t); float v = vel;
            Key z = *y; if (p[4]) note(s, r, slot + 1, 1, ch, k, vel, t);
            for (int j = 1; j <= z.rep; j++) { v *= p[2] / 100.f; int o = k + j * z.tr; if (o >= 0 && o < 128) later(s, r, slot + 1, 1, ch, o, v < 1 ? 1 : (int)v, at + j * z.dt, 0); }
            return;
        }
        Key z = *y; for (int i = 0; i < z.n; i++) soon(s, r, slot + 1, 1, ch, z.o[i], vel, t, z.ms[i]);
        return;
    }
    note(s, r, slot + 1, on, ch, k, vel, t);
}
void sb_fx_note(Sb *s, int r, int on, int ch, int k, int vel, uint64_t t) { if (!clk(s) || !s->fs[r] || k < 0 || k > 127) return; if (on) s->fs[r]->ch = ch; note(s, r, 0, on, ch, k, vel, t); }
/* ---------------------------------------------------------------- what comes by itself */
static void arp(Sb *s, int r, int i, double at, uint64_t t)
{
    SbFx *f = &s->route[r].fx[i]; Slot *q = &s->fs[r]->s[i]; const int16_t *p = f->p; double R = RT[p[1]];
    if (!p[5] && !q->phys) q->na = 0;
    if (!q->na || (q->hold && t < q->hold)) return;
    long now = (long)floor((at - q->org) / R); if (now - q->step > 2 || q->step > now + 1) q->step = now - (q->hold != 0);     /* its rate was turned, or the bar began anew */
    double due = q->org + (q->step + 1) * R + ((q->step + 1) & 1 ? R * p[4] / 200. : 0); if (at < due && !q->hold) return;
    q->hold = 0; q->step++;
    int o[32]; for (int j = 0; j < q->na; j++) o[j] = j;
    if (p[0] != 3) for (int j = 1; j < q->na; j++) for (int k = j; k && q->an[o[k]] < q->an[o[k - 1]]; k--) { int x = o[k]; o[k] = o[k - 1]; o[k - 1] = x; }
    int n = q->na * p[2], x = q->idx++, a = x % n, b = a;
    if (p[0] == 1) a = b = n - 1 - a; else if (p[0] == 2 && n > 1) { int m = 2 * n - 2; a = x % m; a = b = a < n ? a : m - a; } else if (p[0] == 4) a = b = (int)(rnd(s->fc) * n) % n; else if (p[0] == 5) { int oc = x % p[2]; a = oc * q->na; b = a + q->na - 1; }
    double end = (due > at ? at : due) + R * p[3] / 100.; if (end < at + .4) end = at + .4;
    int num[32], v[32], c[32], m = 0; for (int j = a; j <= b; j++) { int w = o[j % q->na], k = q->an[w] + 12 * (j / q->na); if (k < 128) num[m] = k, v[m] = q->av[w], c[m++] = q->ac[w]; }
    for (int j = 0; j < m; j++) { if (s->fc->nev >= EVS / 2) return; later(s, r, i + 1, 0, c[j], num[j], 64, end, 0); note(s, r, i + 1, 1, c[j], num[j], v[j], t); if (!s->route[r].on) return; }
}
static void lfo(Sb *s, int r, int i, double at, uint64_t t)
{
    SbRoute *g = &s->route[r]; const int16_t *p = g->fx[i].p; Slot *q = &s->fs[r]->s[i]; if (p[5] == 1 && !q->held) return;
    double x = (at - (p[5] ? q->ph0 : s->fc->zero)) / RT[p[2]]; long c = (long)floor(x); float h = (float)(x - c), v;
    if (c != q->cyc) { q->ra = q->rb; q->rb = rnd(s->fc); q->cyc = c; }
    switch (p[1]) { case 0: v = .5f - .5f * cosf(6.2831853f * h); break; case 1: v = h < .5f ? 2 * h : 2 - 2 * h; break; case 2: v = h; break; case 3: v = 1 - h; break; case 4: v = h < .5f; break; case 5: v = q->rb; break; default: v = q->ra + (q->rb - q->ra) * (.5f - .5f * cosf(3.1415927f * h)); }
    int bend = p[0] == SB_SRC_BEND, val = (int)lrintf((p[3] + (p[4] - p[3]) * v) * (bend ? 16383 / 127.f : 1)); if (bend) val &= ~15;
    if (val == q->last || t - q->sent < 10000000ull) return;
    int ch = g->chan >= 0 ? g->chan : s->fs[r]->ch; uint8_t m[24] = {0xb0 | ch, p[0], val}; int n = 3;
    if (p[0] == SB_SRC_AT) m[0] = 0xd0 | ch, m[1] = val, n = 2; else if (bend) m[0] = 0xe0 | ch, m[1] = val & 127, m[2] = val >> 7;
    else { uint8_t y[24]; int k = sb_control(s, s->port[g->dst].profile, ch, p[0], val, y); if (k) { if (t - q->sent < 30000000ull) return; memcpy(m, y, k); n = k; } }     /* a synth that takes it as SysEx: fewer */
    q->last = val; q->sent = t; s->emit(s->ud, g->dst, m, n);
}
static void rx_out(void *ud, int on, int ch, int k, int vel)
{
    Rmx *m = ud; int r = 0; while (r < SB_ROUTES && m->s->fs[r] != m->f) r++;       /* (routes move up when one is removed) */
    if (r < m->s->nroute) note(m->s, r, m->slot + 1, on, ch, k, on ? vel : 64, m->t);
}
static void remix(Sb *s, int r, int i, double at, uint64_t t)
{
    Rmx *m = s->fs[r]->x[i]; if (!m) return; int16_t *p = s->route[r].fx[i].p; LrSet *q = &m->x.set; m->t = t;
    q->play = p[0]; q->type = p[1]; q->kind = p[2]; q->var = p[3]; q->bars = 1 << p[4]; q->hold = p[5]; q->extended = s->route[r].fx[i].learn[SB_RX_EXTENDED] > 0; q->every = s->route[r].fx[i].learn[SB_RX_EVERY];
    lr_zero(&m->x, s->fc->zero); lr_halt(&m->x, s->fc->halt); lr_run(&m->x, at); p[1] = q->type; p[2] = q->kind; p[3] = q->var;      /* (it may deal new ones by itself) */
}
void sb_fx_remix(Sb *s, int r, int slot, int what, uint64_t t)
{
    if (r < 0 || r >= s->nroute || !clk(s) || !s->fs[r] || !s->fs[r]->x[slot] || s->route[r].fx[slot].type != SB_FX_REMIX) return;
    int16_t *p = s->route[r].fx[slot].p; if (what == 2) { int a = p[1], b = p[3]; do p[1] = (int)(rnd(s->fc) * LR_TYPES), p[3] = (int)(rnd(s->fc) * LR_VARS); while (p[1] == a && p[3] == b); }
    p[0] = what > 0; sb_fx_run(s, t);
}
struct LoopRemix *sb_fx_loopremix(const Sb *s, int r, int slot) { return r >= 0 && r < s->nroute && s->fs[r] && s->fs[r]->x[slot] && s->route[r].fx[slot].type == SB_FX_REMIX ? &s->fs[r]->x[slot]->x : NULL; }
void sb_fx_run(Sb *s, uint64_t t)
{
    struct SbFxClock *c = s->fc; if (!c) return; double at = pos_at(s, t); if (!c->ext) c->base = at, c->tb = t, c->per = inner(s);      /* (so that a tempo turned is heard from here on) */
    for (int pass = 0; pass < 2; pass++) {
        for (int guard = 0; guard < EVS; guard++) {          /* what is due, in its order; at one moment, as it was made */
            int b = -1; double bl = 0;
            for (int i = 0; i < c->nev; i++) { Ev *e = &c->ev[i]; double l = e->tick >= 0 ? (at - e->tick) * c->per : t >= e->ns ? (double)(t - e->ns) : -1; if (l < 0) continue;
                if (b < 0 || l > bl + 1000 || (l > bl - 1000 && e->seq < c->ev[b].seq)) b = i, bl = l; }
            if (b < 0) break;
            Ev e = c->ev[b]; c->ev[b] = c->ev[--c->nev]; if (e.route < s->nroute && s->fs[e.route]) note(s, e.route, e.slot, e.on, e.ch, e.note, e.vel, t);
        }
        if (!pass) for (int r = 0; r < s->nroute; r++) if (s->route[r].on && s->fs[r]) for (int i = 0; i < SB_FXS && s->route[r].on; i++) { if (s->route[r].fx[i].type == SB_FX_ARP) arp(s, r, i, at, t); else if (s->route[r].fx[i].type == SB_FX_LFO) lfo(s, r, i, at, t); else if (s->route[r].fx[i].type == SB_FX_REMIX) remix(s, r, i, at, t); }
    }
}
/* ---------------------------------------------------------------- set up, and let go */
void sb_fx_flush(Sb *s, int r)
{
    struct SbFxState *f = s->fs[r]; if (!f) return; SbRoute *q = &s->route[r];
    if (s->fc) for (int i = 0; i < s->fc->nev;) { if (s->fc->ev[i].route == r) s->fc->ev[i] = s->fc->ev[--s->fc->nev]; else i++; }
    for (int c = 0; c < 16; c++) for (int k = 0; k < 128; k++) { int n = f->cnt[c][k]; uint8_t *h = &s->held[q->dst][c][k]; if (!n) continue; f->cnt[c][k] = 0; if (*h <= n) { *h = 0; uint8_t m[3] = {0x80 | c, k, 64}; s->emit(s->ud, q->dst, m, 3); } else *h -= n; }
    for (int i = 0; i < SB_FXS; i++) if (q->fx[i].type == SB_FX_LFO && q->fx[i].p[0] == SB_SRC_BEND && f->s[i].last >= 0) { uint8_t m[3] = {0xe0 | (q->chan >= 0 ? q->chan : f->ch), 0, 64}; s->emit(s->ud, q->dst, m, 3); }
    memset(f->s, 0, sizeof f->s); memset(f->cnt, 0, sizeof f->cnt); f->ch = f->ons = 0; f->ont = 0; for (int i = 0; i < SB_FXS; i++) { f->s[i].last = -1, f->s[i].cyc = -1; if (f->x[i]) lr_clear(&f->x[i]->x, 1); }
}
int sb_fx_ready(Sb *s, int r)      /* room for what its effects remember; 0: none left */
{
    if (!sb_fx_on(&s->route[r])) return 1;
    if (!clk(s)) return 0;
    if (!s->fs[r]) { s->fs[r] = calloc(1, sizeof *s->fs[r]); if (!s->fs[r]) return 0; for (int i = 0; i < SB_FXS; i++) s->fs[r]->s[i].last = -1, s->fs[r]->s[i].cyc = -1; }
    for (int i = 0; i < SB_FXS; i++) if (s->route[r].fx[i].type == SB_FX_REMIX && !s->fs[r]->x[i]) { Rmx *m = calloc(1, sizeof *m); if (!m) return 0; m->s = s; m->f = s->fs[r]; m->slot = i; lr_init(&m->x, rx_out, m); s->fs[r]->x[i] = m; }
    return 1;
}
void sb_fx_type(Sb *s, int r, int slot, int type)
{
    sb_route_flush(s, r); SbFx *f = &s->route[r].fx[slot]; memset(f, 0, sizeof *f); f->type = type; for (int i = 0; i < FX[type].n; i++) f->p[i] = FX[type].p[i].def; if (type == SB_FX_REMIX) f->nlearn = 2;
    if (!sb_fx_ready(s, r)) f->type = 0;
}
void sb_fx_gone(Sb *s, int r)      /* route r is being taken out (already flushed), those after it move up */
{
    struct SbFxState *f = s->fs[r]; memmove(&s->fs[r], &s->fs[r + 1], (SB_ROUTES - 1 - r) * sizeof *s->fs); s->fs[SB_ROUTES - 1] = f;
    if (s->fc) for (int i = 0; i < s->fc->nev; i++) if (s->fc->ev[i].route > r) s->fc->ev[i].route--;
}
int sb_fx_learn(Sb *s, int r, int slot)      /* the chord held at the route's From, as steps from its lowest note; how many notes */
{
    SbFx *f = &s->route[r].fx[slot]; int lo = -1, n = 0; const uint8_t *d = s->down[s->route[r].src]; int8_t l[6];
    for (int k = 0; k < 128; k++) if (d[k]) { if (lo < 0) lo = k; else if (n < 5) l[n++] = k - lo > 60 ? 60 : k - lo; }
    if (!n) return 0; memcpy(f->learn, l, sizeof l); f->nlearn = n; f->p[0] = NCH - 1; return n + 1;
}
int sb_fx_can_learn(const SbFx *f, int param) { return f->type == SB_FX_CHORD && param == 0; }
void sb_done(Sb *s) { for (int r = 0; r < SB_ROUTES; r++) { if (s->fs[r]) for (int i = 0; i < SB_FXS; i++) free(s->fs[r]->x[i]); free(s->fs[r]); s->fs[r] = NULL; } free(s->fc); s->fc = NULL; }
