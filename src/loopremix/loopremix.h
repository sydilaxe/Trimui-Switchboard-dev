/* SPDX-License-Identifier: GPL-3.0-or-later */
/* loopremix: the Loop Remix of Yamaha's RS7000, for any app that has notes and a beat.
 * Plain C, by itself: no allocation, clock, thread, lock or device. Copy the three files (loopremix.c, .h, _tables.h).
 *
 * Two ways in:
 *  1. An app with its own patterns calls lr_bar(): one bar of notes in, the remixed bar out. Keep the pattern: that is the undo.
 *  2. An app that only has notes passing by keeps a LoopRemix: give it every note (lr_note), call lr_run about every
 *     millisecond, and send on what it gives back. It writes down all that comes in, also while a remix plays in its place,
 *     so each remix is made from the loop itself, never from a remix, and going back is at once and in time.
 *
 * Time is in MIDI clock ticks, 24 a beat, as a double that never goes back; a bar is 4/4. One caller at a time. */
#pragma once
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
enum { LR_NORMAL, LR_REVERSE, LR_ROLL, LR_BREAK, LR_PITCH,         /* the RS7000's, from its own tables */
       LR_BACKWARDS, LR_STUTTER, LR_SHUFFLE, LR_SPEED, LR_JUNGLE, LR_RUSH,      /* and more, not in the RS7000 */
       LR_KINDS, LR_ORIGINAL = LR_BACKWARDS };
#define LR_TYPES 16             /* how the bar is cut; jungle: how wild; rush: how long, and of what */
#define LR_VARS 16              /* of each kind */
#define LR_BAR 96               /* ticks; a step is 6 */
#define LR_MAX 512              /* notes in a bar */
#define LR_LOG 1024             /* notes remembered, over all the bars of the loop */
#define LR_VOICES 64
extern const char *const lr_kind_name[LR_KINDS];

typedef struct { float at, len; uint8_t ch, key, vel; } LrNote;       /* ticks from the bar's start */
typedef struct { LrNote n[LR_MAX]; int count; } LrBar;

/* ---- one bar. work: three bars to work in, or NULL to use the stack (18 KB). in and out may not be the same */
void lr_bar(const LrBar *in, int type, int kind, int var, LrBar *out, LrBar work[3]);
/* for a screen: the step each step is taken from, and whether something is done to it (1) or it is silent (2) */
void lr_map(int type, int kind, int var, uint8_t from[16], uint8_t mark[16]);

/* ---- notes passing by */
typedef struct {
    uint8_t play;                /* 0: the loop as it is, 1: the remix */
    uint8_t type, kind, var;     /* 0.. */
    uint8_t bars;                /* how long the loop is: a remix is made from what came so many bars ago, 1..8 */
    uint8_t hold;                /* 1: the bars before the remix began, over and over; 0: what goes on coming in */
    uint8_t extended;            /* 0: as the RS7000, its five kinds and no more; 1: all kinds, and every */
    uint8_t every;               /* another type and variation by itself after so many bars; 0: never */
} LrSet;
typedef void (*LrEmit)(void *ud, int on, int ch, int key, int vel);
typedef struct LoopRemix {
    LrSet set;                   /* write to it at any time; heard at the next lr_run */
    /* private */
    struct { double on; float len; uint8_t ch, key, vel; } log[LR_LOG], kept[LR_LOG];
    int nlog, nkept, seen, playing, holding, halted, ready, step, next; double since, ksince, zero; long bar, from, dealt; LrSet was;
    struct { double end; uint8_t ch, key; } voice[LR_VOICES]; int nvoice;
    struct { uint8_t ch, key; } thru[LR_VOICES]; int nthru;
    LrBar in, out, work[3]; uint32_t rnd, gen; LrEmit emit; void *ud;
} LoopRemix;                     /* about 90 KB */
void lr_init(LoopRemix *, LrEmit, void *ud);
void lr_note(LoopRemix *, int on, int ch, int key, int vel, double tick);
void lr_run(LoopRemix *, double tick);
void lr_start(LoopRemix *, double tick);       /* a bar begins here (MIDI Start, on its first clock): what was written down is forgotten */
void lr_halt(LoopRemix *, int stopped);        /* MIDI Stop: no remix until it goes on */
void lr_zero(LoopRemix *, double tick);        /* some bar line, if there was no start */
void lr_clear(LoopRemix *, int silent);        /* forget all of it; silent: without letting its notes go. The settings stay */
void lr_loop(LoopRemix *, double tick);        /* back to the loop, now */
void lr_remix(LoopRemix *, double tick);       /* play the remix, now */
void lr_dice(LoopRemix *, double tick);        /* another type and variation of the same kind, and play it */
enum { LR_LISTENING, LR_READY, LR_PLAYING };
int  lr_state(const LoopRemix *, int *step);   /* listening: not a whole loop yet, a remix begins when there is */
#ifdef __cplusplus
}
#endif
