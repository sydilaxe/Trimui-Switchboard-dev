/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Switchboard's core: MIDI in from any port, out to any others, by routes. No files, no threads, no devices:
 * the app gives it bytes (sb_in) and it gives bytes back (SbEmit). The caller holds one lock round every call. */
#pragma once
#include <stdint.h>
#define SB_PORTS 48
#define SB_ROUTES 64
#define SB_SONGS 64
#define SB_SENDS 12
#define SB_MAPS 160      /* the controls of one profile */
#define SB_PROFILES 48
#define SB_SYXBUF 65536  /* the longest SysEx passed on or captured */
enum { SB_NOTE = 1, SB_CC = 2, SB_PC = 4, SB_BEND = 8, SB_TOUCH = 16, SB_CLOCK = 32, SB_SYSEX = 64, SB_ALL = 127 };
enum { SB_SRC_AT = 128, SB_SRC_BEND = 129 };          /* beside CC 0..127, as a source or target of shaping */
typedef enum { SB_R_ANY, SB_R_SEQ, SB_R_PLAYER, SB_R_CONTROL, SB_R_SYNTH, SB_R_SAMPLER, SB_R_PEDAL, SB_R_GATE, SB_R_COUNT } SbRole;
extern const char *const sb_role_names[SB_R_COUNT];

typedef struct { uint8_t kind; /* 0 CC, 1 NRPN, 2 SysEx (written from CC a) */ uint8_t a, b, wide; int lo, hi, def; char name[24]; uint8_t tpl[24], ntpl; } SbMap;
#define SB_ASK (-9999)
typedef struct { uint8_t id, keepout; int16_t lo, hi, def; char name[28]; } SbSetting;    /* a setting inside the device, by its number; keepout: not kept in a setup */
typedef struct { uint64_t id[2]; int16_t val; char name[28]; } SbChoice;     /* a value with a name, for the settings whose bits are set */
typedef struct { char name[36]; uint8_t msg[24], n; } SbAction;               /* something the device does when told */
typedef struct {
    char name[24], match[24]; SbRole role; int chan; /* 0..15, -1 not given */
    SbMap map[SB_MAPS]; int nmap;
    uint8_t req[24]; int nreq;     /* asks the device for the patch it plays */
    uint8_t pat[24]; int npat;     /* a patch's first message begins so: the messages after it are the same patch */
    SbChoice choice[64]; int nchoice; SbAction action[24]; int naction;
    SbSetting set[128]; int nset; uint8_t wr[24], rd[24]; int nwr, nrd;    /* how to write one and to ask for one */
    int gap_ms;                    /* rest between SysEx messages */
    int name_at, name_len;         /* where a dump keeps its name (ASCII), len 0: nowhere */
} SbProfile;
/* a Hapax instrument definition, with Switchboard's own lines in it as "#SB ..." comments; 0 if it isn't one */
int sb_patch_starts(const SbProfile *, const uint8_t *msg, int n);
int sb_profile_parse(SbProfile *, const char *text, char *err, int nerr);

typedef struct { char name[40]; int here; SbRole role; int profile; } SbPort;   /* profile -1: none */
/* effects on a route (sb_fx.c): up to three, one after the other */
#define SB_FXS 3
#define SB_FXP 6
#define SB_SCALES 12
enum { SB_FX_NONE, SB_FX_CHORD, SB_FX_SCALE, SB_FX_ARP, SB_FX_DELAY, SB_FX_LFO, SB_FX_CHANCE, SB_FX_REMIX, SB_FX_COUNT };
typedef struct { uint8_t type, nlearn; int8_t learn[6]; int16_t p[SB_FXP]; } SbFx;
typedef struct {
    uint8_t on, types; uint16_t chans;    /* bit n: channel n+1 */
    int8_t src, dst, chan, transpose;     /* chan -1: as it came */
    uint8_t lo, hi;                       /* the notes that pass */
    int16_t from, to;                     /* shaping: controller `from` becomes `to`; -1 off */
    int8_t curve; uint8_t min, max;       /* -100..100 (soft .. hard), and the range it is fitted to */
    uint8_t looped;                       /* turned off by the loop guard: say so */
    SbFx fx[SB_FXS];
} SbRoute;
typedef struct { int8_t port; int8_t chan; int16_t bank, pc; char patch[64]; } SbSend;  /* patch: a file in patches/, or "" */
typedef struct { char name[24]; int8_t trig_port, trig_chan; int16_t trig_pc; uint8_t bar; uint64_t routes; int nsend; SbSend send[SB_SENDS]; } SbSong;

typedef void (*SbEmit)(void *ud, int port, const uint8_t *b, int n);
typedef struct {
    SbPort port[SB_PORTS]; int nport;
    SbRoute route[SB_ROUTES]; int nroute;
    SbSong song[SB_SONGS]; int nsong;
    SbProfile *prof; int nprof;
    SbEmit emit; void *ud;
    void (*patch)(void *ud, int port, const char *file);    /* a song asks for a patch to be sent */
    int now_song, next_song;                                /* -1 none */
    /* private */
    uint8_t out[SB_ROUTES][16][128];       /* a note in: 1 + the note it became */
    uint8_t och[SB_ROUTES][16][128];
    uint8_t held[SB_PORTS][16][128];       /* how many routes hold it down there */
    struct { uint32_t h; int n; uint64_t t; } echo[SB_ROUTES][8];
    uint64_t ck_t[SB_ROUTES]; int ck_n[SB_ROUTES];
    int tick; int running;
    int bpm;                               /* for the effects, while no clock comes in; 0: 120 */
    uint8_t down[SB_PORTS][128];           /* the keys down at each port */
    struct SbFxClock *fc; struct SbFxState *fs[SB_ROUTES];
} Sb;
void sb_init(Sb *, SbEmit, void *ud);
void sb_done(Sb *);                                         /* what it allocated, given back */
int  sb_port(Sb *, const char *name);                       /* its slot, made if new; -1 full */
int  sb_route_add(Sb *, int src, int dst);                  /* everything but SysEx; -1 full */
void sb_route_flush(Sb *, int r);                           /* its held notes let go: before any change to it */
void sb_route_remove(Sb *, int r);
int  sb_fx_on(const SbRoute *);                             /* has it any effect? */
void sb_fx_type(Sb *, int r, int slot, int type);           /* put one in, at its usual settings; the route's notes are let go */
int  sb_fx_ready(Sb *, int r);                              /* after setting fx by hand */
void sb_fx_run(Sb *, uint64_t t_ns);                        /* about every millisecond, and it is called on each clock */
void sb_fx_tempo(Sb *, int bpm, uint64_t t_ns);
int  sb_fx_external(const Sb *);                            /* following a clock now? */
int  sb_fx_learn(Sb *, int r, int slot);  int sb_fx_can_learn(const SbFx *, int param);
const char *sb_fx_name(int type), *sb_fx_param(int type, int i); int sb_fx_params(int type), sb_fx_clamp(int type, int i, int v);
void sb_fx_text(const SbFx *, int param, char *out, int n);
/* the remix keeps two settings more in learn[]: these */
enum { SB_RX_EXTENDED, SB_RX_EVERY };
/* the remix: 0 back to the loop, 1 play the remix, 2 another one of its kind; heard at once */
void sb_fx_remix(Sb *, int r, int slot, int what, uint64_t t_ns);
struct LoopRemix *sb_fx_loopremix(const Sb *, int r, int slot);     /* its state, for the screen (src/loopremix); NULL: none there */
/* for sb.c */
int  sb_fx_clock(Sb *, int port, uint64_t t); void sb_fx_transport(Sb *, int status), sb_fx_note(Sb *, int r, int on, int ch, int k, int vel, uint64_t t), sb_fx_flush(Sb *, int r), sb_fx_gone(Sb *, int r);
void sb_in(Sb *, int port, const uint8_t *msg, int n, uint64_t t_ns);   /* one whole message */
void sb_panic(Sb *);
void sb_song_go(Sb *, int song);                            /* now */
int  sb_shape(const SbRoute *, int v);
int  sb_control(const Sb *, int prof, int chan, int cc, int v, uint8_t *out);   /* a CC in this device's words; bytes, 0: plain CC */

int  sb_setting(const SbProfile *, int id, int v, int unit, uint8_t *out);        /* v SB_ASK: asks */
const SbChoice *sb_choice(const SbProfile *, int id, int v, int step);      /* the one for v (step 0), or the next one along; NULL: no choices, or v isn't one */
int  sb_setting_heard(const SbProfile *, const uint8_t *b, int n, int *v);         /* the id a reply is about, or -1 */

/* one port's bytes into whole messages (running status, real time between bytes) */
typedef struct { uint8_t st, d[2]; int nd; uint8_t *sx; int nsx; int insx, lost; } SbParse;
void sb_feed(SbParse *, const uint8_t *b, int n, void (*msg)(void *, const uint8_t *, int), void *ud);
/* the settings as text, both ways; ports by name */
int  sb_save(const Sb *, char *out, int max);
void sb_load(Sb *, const char *text);
