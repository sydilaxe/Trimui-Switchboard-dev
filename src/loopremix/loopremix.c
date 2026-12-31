/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The bar is cut in up to 16 pieces (type); each piece is played from another step of the same bar (kind, variation). Then the
 * kind does its own: reverse doubles the length of the notes it marks (that is what the RS7000 does to notes; only its samples
 * run backwards), roll strikes steps again in 32nds and 64ths, break shortens and silences, pitch transposes.
 * Not from the RS7000: backwards (the steps of each piece in reverse), stutter (1 to 4 steps, from one of the four beats, over and
 * over), shuffle (arrangements made up here; the first eight keep the downbeat), speed (2, 1/2, 3/2, 3/4 times, from one of the beats),
 * jungle (a break chopped; made for one with its snare on beats 2 and 4), rush (a hit struck faster and faster into the next bar). */
#include "loopremix.h"
#include "loopremix_tables.h"
#include <math.h>
#include <string.h>
#define ST 6.f
#define FINE 1.5f
const char *const lr_kind_name[LR_KINDS] = {"normal", "reverse", "roll", "break", "pitch", "backwards", "stutter", "shuffle", "speed", "jungle", "rush"};
static const float RATE[4] = {2, .5f, 1.5f, .75f};
/* ---------------------------------------------------------------- one bar */
static void put(LrBar *b, LrNote h) { if (!(h.at >= 0 && h.at < LR_BAR) || b->count >= LR_MAX) return; int i = b->count++; for (; i && b->n[i - 1].at > h.at; i--) b->n[i] = b->n[i - 1]; b->n[i] = h; }
/* what begins from `a` on, for `len`, goes to `to`; how many notes. hard >= 0: that is their velocity */
static int copy(const LrBar *s, float a, float len, LrBar *d, float to, int gate, int semi, int hard)
{
    int m = 0;
    for (int i = 0; i < s->count; i++) { LrNote h = s->n[i]; if (h.at < a || h.at >= a + len) continue; int k = h.key + semi; m++; if (k < 0 || k > 127) continue; h.key = k; h.at += to - a; h.len = h.len * gate / 100.f; if (hard >= 0) h.vel = hard; put(d, h); }
    return m;
}
static int piece(int type, int i) { if (CUT[type][i] < 0) return 0; return (i == 15 || CUT[type][i + 1] < 0 ? 16 : CUT[type][i + 1]) - CUT[type][i]; }
static const uint8_t CHOP[16][16] = {
    {0, 1, 2, 3, 4, 5, 6, 7, 0, 1, 10, 11, 12, 13, 14, 15}, {0, 1, 2, 3, 4, 5, 2, 7, 8, 7, 10, 11, 12, 13, 4, 15}, {0, 1, 0, 3, 4, 5, 10, 11, 2, 3, 4, 7, 12, 13, 10, 11}, {0, 1, 2, 4, 5, 6, 4, 7, 0, 1, 4, 5, 12, 13, 4, 7},
    {0, 1, 2, 3, 4, 7, 0, 4, 7, 2, 10, 4, 12, 7, 10, 4}, {0, 1, 10, 11, 4, 5, 6, 0, 1, 4, 10, 11, 12, 13, 14, 12}, {0, 3, 4, 7, 0, 3, 4, 7, 0, 3, 4, 7, 12, 4, 12, 4}, {0, 1, 2, 4, 1, 2, 4, 7, 8, 4, 10, 11, 4, 13, 10, 12},
    {10, 11, 0, 1, 4, 5, 10, 4, 0, 1, 10, 11, 12, 13, 0, 4}, {0, 1, 2, 3, 4, 5, 6, 7, 4, 5, 6, 7, 12, 4, 7, 4}, {0, 0, 2, 3, 4, 5, 0, 0, 10, 7, 4, 5, 12, 0, 0, 4}, {0, 1, 4, 0, 1, 4, 0, 1, 4, 0, 1, 4, 12, 13, 12, 15},
    {4, 5, 0, 1, 4, 5, 2, 7, 4, 7, 0, 10, 12, 13, 14, 4}, {0, 1, 2, 7, 4, 7, 9, 7, 0, 10, 4, 9, 12, 7, 9, 15}, {0, 1, 2, 3, 12, 13, 14, 15, 10, 11, 12, 13, 4, 5, 6, 7}, {0, 4, 10, 4, 12, 0, 4, 10, 4, 12, 0, 4, 10, 4, 12, 4}};
static uint32_t mix(uint32_t h) { h *= 2654435761u; h ^= h >> 15; h *= 2246822519u; return h ^ h >> 13; }
/* jungle: what is done to a step: 1 as it is, 2 to 4 that many strokes, 0 a ghost of it */
static int stroke(int type, int var, int step) { uint32_t h = mix(type * 256 + var * 16 + step + 1); if ((int)(h % 100) >= type * 4 || !step || step == 4) return 1; h = h >> 8 & 7; return h < 3 ? 2 : h < 4 ? 3 : h < 6 ? 4 : 0; }
static const uint8_t HIT[4] = {4, 12, 0, 10}, LONG[4] = {2, 4, 8, 16};
/* the step that step k of piece i is taken from */
static int source(int type, int kind, int var, int i, int k, int n)
{
    if (kind == LR_BACKWARDS) return (FROM[LR_NORMAL * 16 + var][i] + n - 1 - k) & 15;
    if (kind == LR_STUTTER) return (var >> 2) * 4 + (CUT[type][i] + k) % ((var & 3) + 1);
    if (kind == LR_JUNGLE) return CHOP[var][(CUT[type][i] + k) & 15];
    if (kind == LR_RUSH) { int t = CUT[type][i] + k; return t >= 16 - LONG[type & 3] ? HIT[type >> 2] : t; }
    if (kind == LR_SPEED) return (int)((var >> 2) * 4 + (CUT[type][i] + k) * RATE[var & 3]) & 15;
    if (kind == LR_SHUFFLE) { int m = 0; while (m < 16 && CUT[type][m] >= 0) m++; uint32_t h = (type * 16 + var + 1) * 2654435761u + i * 40503u; h ^= h >> 15; h *= 2246822519u; h ^= h >> 13; return !i && var < 8 ? k : (CUT[type][h % m] + k) & 15; }
    return (FROM[kind * 16 + var][i] + k) & 15;
}
static void arrange(const LrBar *s, LrBar *d, int type, int kind, int var)
{
    for (int i = 0, n; i < 16 && (n = piece(type, i)); i++) for (int k = 0; k < n; k++) { int f = source(type, kind, var, i, k, n); copy(s, f * ST, ST, d, (CUT[type][i] + k) * ST, kind == LR_REVERSE && BACK[var][f] ? 200 : 100, kind == LR_PITCH ? PITCH[var][f] : 0, -1); }
}
/* for the roll: the same, but a piece with nothing in it borrows the next note there is, so that there is something to strike */
static void filled(const LrBar *s, LrBar *d, int type, int var)
{
    for (int i = 0, n; i < 16 && (n = piece(type, i)); i++) {
        int to = CUT[type][i], f = FROM[LR_ROLL * 16 + var][i], got = 0, first = 0;
        for (int k = 0; k < n; k++) { int m = copy(s, ((f + k) & 15) * ST, ST, d, (to + k) * ST, 100, 0, -1); if (!to && f && !k) first = m; else got += m; }
        if (got || !s->count || (!to && f && n == 1)) continue;
        float end = (((f + n - 1) & 15) + 1) * ST; int j = 0; while (j < s->count && s->n[j].at < end) j++; LrNote h = s->n[j < s->count ? j : 0]; h.at = (to + (first > 0)) * ST; put(d, h);
    }
}
/* the beginning of step f, struck at `to` for `len` */
static void strike(const LrBar *s, int f, LrBar *d, float to, float len, int semi, int hard)
{
    for (int i = 0; i < s->count; i++) { LrNote h = s->n[i]; float o = h.at - f * ST; int k = h.key + semi, v = h.vel * hard / 100; if (o < 0 || o >= ST || o >= len || k < 0 || k > 127) continue; h.at = to + o; if (h.len > len) h.len = len; h.key = k; h.vel = v < 1 ? 1 : v; put(d, h); }
}
static void jungle(const LrBar *s, LrBar *d, int type, int var)
{
    for (int t = 0; t < 16; t++) { int f = CHOP[var][t], n = stroke(type, var, t); if (n == 1) copy(s, f * ST, ST, d, t * ST, 100, 0, -1); else if (!n) strike(s, f, d, t * ST, ST, 0, 45); else for (int j = 0; j < n; j++) strike(s, f, d, t * ST + j * ST / n, ST / n, 0, 60 + 40 * (j + 1) / n); }
}
/* variation: 4 ways of striking (16ths, 32nds, faster and faster, 64ths fading) by 4 of pitch (as it is, up, down, to and fro) */
static void rush(const LrBar *s, LrBar *d, int type, int var)
{
    int n = LONG[type & 3], f = HIT[type >> 2], way = var & 3, tune = var >> 2; float a = (16 - n) * ST, l = n * ST; copy(s, 0, a, d, 0, 100, 0, -1);
    float at = 0; for (int j = 0; at < l - .01f; j++) { float g = way == 0 ? 6 : way == 1 ? 3 : way == 3 ? 1.5f : at < l * .5f ? 6 : at < l * .75f ? 3 : 1.5f, x = at / l; strike(s, f, d, a + at, g, tune == 1 ? (int)(x * 12) : tune == 2 ? -(int)(x * 12) : tune == 3 ? (j & 1) * 7 : 0, way == 3 ? 100 - (int)(x * 70) : 45 + (int)(x * 55)); at += g; }
}
static int in(int v, int n) { return v < 0 ? 0 : v >= n ? n - 1 : v; }
void lr_bar(const LrBar *src, int type, int kind, int var, LrBar *out, LrBar work[3])
{
    LrBar mine[3], *w = work ? work : mine, *s = w, *a = w + 1, *b = w + 2; s->count = a->count = b->count = out->count = 0; type = in(type, LR_TYPES); kind = in(kind, LR_KINDS); var = in(var, LR_VARS);
    for (int i = 0; i < src->count; i++) put(s, src->n[i]);
    if (kind == LR_JUNGLE) { jungle(s, out, type, var); return; }
    if (kind == LR_RUSH) { rush(s, out, type, var); return; }
    if (kind == LR_SPEED) { float v = RATE[var & 3]; for (int i = 0; i < s->count; i++) { LrNote h = s->n[i]; float d = h.at - (var >> 2) * 4 * ST; if (d < 0) d += LR_BAR; h.len /= v; for (h.at = d / v; h.at < LR_BAR; h.at += LR_BAR / v) put(out, h); } return; }
    if (kind != LR_BREAK && kind != LR_ROLL) { arrange(s, out, type, kind, var); return; }
    arrange(s, a, type, kind, var);
    if (kind == LR_BREAK) { for (int i = 0; i < 64; i++) if (GATE[var][i]) copy(a, i * FINE, FINE, out, i * FINE, GATE[var][i], 0, -1); return; }
    filled(s, b, type, var);
    for (int i = 0, j; i < 64; i = j) { int f = ROLL[var][i]; for (j = i + 1; j < 64 && ROLL[var][j] == (f < 0 ? f : -2); j++) {} float at = i * FINE, l = (j - i) * FINE; if (f < 0) copy(a, at, l, out, at, 100, 0, -1); else copy(b, f * ST, l, out, at, 100, 0, HARD[var][i]); }
}
void lr_map(int type, int kind, int var, uint8_t from[16], uint8_t mark[16])
{
    type = in(type, LR_TYPES); kind = in(kind, LR_KINDS); var = in(var, LR_VARS); memset(mark, 0, 16);
    for (int i = 0, n; i < 16 && (n = piece(type, i)); i++) for (int k = 0; k < n; k++) { int t = CUT[type][i] + k, f = source(type, kind, var, i, k, n); from[t] = f; mark[t] = kind == LR_REVERSE ? BACK[var][f] : kind == LR_PITCH ? PITCH[var][f] != 0 : 0; }
    if (kind == LR_JUNGLE) for (int i = 0; i < 16; i++) mark[i] = stroke(type, var, i) != 1;
    if (kind == LR_RUSH) for (int i = 16 - LONG[type & 3]; i < 16; i++) mark[i] = 1;
    if (kind == LR_ROLL) for (int i = 0; i < 64; i++) if (ROLL[var][i] != -1) mark[i / 4] = 1;
    if (kind == LR_BREAK) for (int i = 0; i < 16; i++) { int z = 0, c = 0; for (int j = 0; j < 4; j++) z += !GATE[var][4 * i + j], c += GATE[var][4 * i + j] < 100; mark[i] = z == 4 ? 2 : c > 0; }
}
/* ---------------------------------------------------------------- notes passing by
 * (whatever is given to emit may come back as lr_clear: gen says so, and then nothing more is touched) */
void lr_init(LoopRemix *x, LrEmit emit, void *ud) { memset(x, 0, sizeof *x); x->emit = emit; x->ud = ud; x->rnd = 2463534242u; x->set.bars = 1; }
void lr_clear(LoopRemix *x, int silent)
{
    x->gen++; int nv = x->nvoice, nt = x->nthru; x->nlog = x->nkept = x->seen = x->playing = x->holding = x->ready = x->nvoice = x->nthru = x->next = x->out.count = 0; if (silent) return;
    for (int i = 0; i < nv; i++) x->emit(x->ud, 0, x->voice[i].ch, x->voice[i].key, 0);
    for (int i = 0; i < nt; i++) x->emit(x->ud, 0, x->thru[i].ch, x->thru[i].key, 0);
}
void lr_zero(LoopRemix *x, double t) { x->zero = t; }
void lr_start(LoopRemix *x, double t) { x->zero = x->since = t; x->nlog = 0; x->seen = 1; x->halted = 0; }
void lr_halt(LoopRemix *x, int stopped) { x->halted = stopped; }
static int thru(const LoopRemix *x, int ch, int key) { for (int i = 0; i < x->nthru; i++) if (x->thru[i].ch == ch && x->thru[i].key == key) return i; return -1; }
static int thru_new(LoopRemix *x, int ch, int key) { if (thru(x, ch, key) >= 0) return 1; if (x->nthru == LR_VOICES) return 0; x->thru[x->nthru].ch = ch; x->thru[x->nthru++].key = key; return 1; }
static void ended(LoopRemix *x, int ch, int key, double t) { for (int i = x->nlog - 1; i >= 0; i--) if (x->log[i].len < 0 && x->log[i].key == key && x->log[i].ch == ch) { x->log[i].len = t - x->log[i].on; return; } }
void lr_note(LoopRemix *x, int on, int ch, int key, int vel, double t)
{
    if (key < 0 || key > 127) return;
    if (!x->seen) x->seen = 1, x->since = t;
    ended(x, ch, key, t);
    if (!on) { int i = thru(x, ch, key); if (i < 0) return; x->thru[i] = x->thru[--x->nthru]; x->emit(x->ud, 0, ch, key, vel); return; }      /* (not there: it was let go when the remix began) */
    if (x->nlog == LR_LOG) { int d = LR_LOG / 4; x->since = x->log[d].on; memmove(x->log, x->log + d, (x->nlog -= d) * sizeof *x->log); }
    x->log[x->nlog].on = t; x->log[x->nlog].len = -1; x->log[x->nlog].ch = ch; x->log[x->nlog].key = key; x->log[x->nlog++].vel = vel;
    if (x->playing) return;
    if (thru(x, ch, key) >= 0) { uint32_t g = x->gen; x->emit(x->ud, 0, ch, key, 0); if (g != x->gen) return; }      /* struck again without being let go */
    if (thru_new(x, ch, key)) x->emit(x->ud, 1, ch, key, vel);
}
static int quiet(LoopRemix *x, double upto)
{
    uint32_t g = x->gen;
    for (int i = 0; i < x->nvoice;) if (x->voice[i].end <= upto) { int c = x->voice[i].ch, k = x->voice[i].key; x->voice[i] = x->voice[--x->nvoice]; x->emit(x->ud, 0, c, k, 0); if (g != x->gen) return 0; } else i++;
    return 1;
}
static int play(LoopRemix *x, double upto, double t)
{
    uint32_t g = x->gen;
    while (x->next < x->out.count && x->out.n[x->next].at <= upto) {
        LrNote h = x->out.n[x->next++]; if (h.len < 0) continue;
        for (int i = 0; i < x->nvoice; i++) if (x->voice[i].ch == h.ch && x->voice[i].key == h.key) { x->voice[i] = x->voice[--x->nvoice]; x->emit(x->ud, 0, h.ch, h.key, 0); if (g != x->gen) return 0; break; }
        if (x->nvoice == LR_VOICES) continue;
        x->voice[x->nvoice].end = t + (h.len < .5f ? .5f : h.len); x->voice[x->nvoice].ch = h.ch; x->voice[x->nvoice++].key = h.key;
        x->emit(x->ud, 1, h.ch, h.key, h.vel); if (g != x->gen) return 0;
    }
    return 1;
}
static int rnd16(LoopRemix *x) { x->rnd ^= x->rnd << 13; x->rnd ^= x->rnd >> 17; x->rnd ^= x->rnd << 5; return x->rnd >> 11 & 15; }
static void deal(LoopRemix *x) { int a = x->set.type, b = x->set.var; do x->set.type = rnd16(x), x->set.var = rnd16(x); while (x->set.type == a && x->set.var == b); }
void lr_run(LoopRemix *x, double t)
{
    if (x->set.kind >= (x->set.extended ? LR_KINDS : LR_ORIGINAL)) x->set.kind = x->set.extended ? LR_KINDS - 1 : LR_ORIGINAL - 1;
    { long b = (long)floor((t - x->zero + .5) / LR_BAR); if (!x->playing) x->dealt = b; else if (x->set.extended && x->set.every && (b - x->dealt >= x->set.every || b < x->dealt)) { x->dealt = b; deal(x); } }
    uint32_t g = x->gen; LrSet p = x->set; p.bars = p.bars < 1 ? 1 : p.bars > 8 ? 8 : p.bars; if (!x->seen) x->seen = 1, x->since = t;
    /* half a tick of grace, as the RS7000 has: a note a little early belongs to the step it is meant for */
    double rel = t - x->zero + .5; long b = (long)floor(rel / LR_BAR), f = b - p.bars; double u = rel - (double)b * LR_BAR; x->step = in((int)(u / 6), 16);
    x->ready = x->zero + (double)f * LR_BAR >= x->since - 1;
    int hold = p.hold && p.play && (x->holding || x->ready);
    if (hold && !x->holding) { memcpy(x->kept, x->log, x->nlog * sizeof *x->log); x->nkept = x->nlog; x->ksince = x->since; x->from = b; }
    x->holding = hold; if (hold) { long n = (b - x->from) % p.bars; f = x->from - p.bars + (n < 0 ? n + p.bars : n); }
    int want = p.play && !x->halted && x->zero + (double)f * LR_BAR >= (hold ? x->ksince : x->since) - 1, turned = memcmp(&x->was, &p, sizeof p) != 0;
    if (!quiet(x, t)) return;
    if (!want) {
        if (!x->playing) return;
        x->playing = 0; if (!quiet(x, 1e300)) return;
        for (int i = 0; i < x->nlog; i++) if (x->log[i].len < 0 && thru(x, x->log[i].ch, x->log[i].key) < 0 && thru_new(x, x->log[i].ch, x->log[i].key)) { x->emit(x->ud, 1, x->log[i].ch, x->log[i].key, x->log[i].vel); if (g != x->gen) return; }      /* what the loop is holding sounds again */
        return;
    }
    if (!x->playing || b != x->bar || turned) {
        if (x->playing && b == x->bar + 1 && !play(x, LR_BAR, t)) return;      /* the last of the bar before */
        x->in.count = 0; int n = hold ? x->nkept : x->nlog;
        for (int i = 0; i < n && x->in.count < LR_MAX; i++) { double on = hold ? x->kept[i].on : x->log[i].on, a = on - x->zero - (double)f * LR_BAR + .5; float l = hold ? x->kept[i].len : x->log[i].len; if (a < 0 || a >= LR_BAR) continue; if (l < 0) { l = t - on; if (l < 6) l = 6; }
            x->in.n[x->in.count++] = (LrNote){a, l, hold ? x->kept[i].ch : x->log[i].ch, hold ? x->kept[i].key : x->log[i].key, hold ? x->kept[i].vel : x->log[i].vel}; }
        lr_bar(&x->in, p.type, p.kind, p.var, &x->out, x->work);
        double go = !x->playing || (b != x->bar && b != x->bar + 1) ? u - 2 : b != x->bar ? -1 : u;       /* pressed just after the beat: the beat is still played */
        for (x->next = 0; x->next < x->out.count && (x->playing && b == x->bar ? x->out.n[x->next].at <= go : x->out.n[x->next].at < go); x->next++) {}
        x->bar = b; x->was = p;
        if (!x->playing) {       /* what the loop has just struck and the remix would too isn't struck twice */
            for (int i = x->next; i < x->out.count && x->out.n[i].at <= u; i++) { LrNote *h = &x->out.n[i]; int j = x->nlog - 1; while (j >= 0 && x->log[j].on >= t - 2.5 && (x->log[j].ch != h->ch || x->log[j].key != h->key)) j--; if (j < 0 || x->log[j].on < t - 2.5) continue;
                int k = thru(x, h->ch, h->key); if (k >= 0 && x->nvoice < LR_VOICES) { x->thru[k] = x->thru[--x->nthru]; x->voice[x->nvoice].end = t + (h->len < .5f ? .5f : h->len); x->voice[x->nvoice].ch = h->ch; x->voice[x->nvoice++].key = h->key; } h->len = -1; }
            x->playing = 1; while (x->nthru) { int c = x->thru[0].ch, k = x->thru[0].key; x->thru[0] = x->thru[--x->nthru]; x->emit(x->ud, 0, c, k, 0); if (g != x->gen) return; } }
    }
    play(x, u, t);
}
void lr_loop(LoopRemix *x, double t) { x->set.play = 0; lr_run(x, t); }
void lr_remix(LoopRemix *x, double t) { x->set.play = 1; lr_run(x, t); }
void lr_dice(LoopRemix *x, double t) { deal(x); lr_remix(x, t); }
int lr_state(const LoopRemix *x, int *step) { if (step) *step = x->step; return x->playing ? LR_PLAYING : x->ready ? LR_READY : LR_LISTENING; }
