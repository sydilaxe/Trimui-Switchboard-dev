/* SPDX-License-Identifier: GPL-3.0-or-later */
#define _GNU_SOURCE
#include "update.h"
#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/resource.h>
#include <sys/syscall.h>
#include <unistd.h>
#include "appupdate.h"
#include "brick_input.h"
#include "gfx.h"
#include "https.h"
#include "update_app.h"

static const UpdateApp app = {.repo = APP_REPO, .version = APP_VERSION, .asset = APP_NAME "-mustardos.muxapp", .folder = APP_NAME "/", .binary = APP_BINARY,
                              .api_env = APP_ENV "_UPDATE_API", .mine = mine};
static atomic_int working;       /* 1: looking, 2: fetching and putting in */
static int ready, hidden = 1, shown, restart; static uint32_t shown_at, clock_;

static void *work(void *u)
{
    (void)u; setpriority(PRIO_PROCESS, syscall(SYS_gettid), 19);       /* (on Linux it is this thread's alone) */
    if (atomic_load(&working) == 1) update_check(); else update_install(".");
    atomic_store(&working, 0); return NULL;
}
static void start(int what)
{
    pthread_t t; if (atomic_load(&working)) return;
    atomic_store(&working, what); if (pthread_create(&t, NULL, work, NULL)) atomic_store(&working, 0); else pthread_detach(t);
}
int upd_tick(uint32_t now, int busy)
{
    static int set, tries, was = UP_IDLE; static uint32_t next;
    UpdateStatus *s = update_status(); clock_ = now;
    if (!set) {
        const char *e = getenv(APP_ENV "_UPDATE"), *test = getenv(APP_ENV "_UPDATE_API"); set = 1; update_setup(&app); next = now + (test ? 300 : 6000);
        if (e && *e == '0') return 0;
        /* with no certificates a download can't be trusted, so there is no looking either */
        ready = !https_init(APP_NAME "/" APP_VERSION " (TrimUI Brick)", "cacert.pem") || test;
    }
    if (!ready) return 0;
    int st = s->state;
    if (tries < 5 && (int32_t)(now - next) >= 0 && (st == UP_IDLE || st == UP_CHECK_FAILED) && !atomic_load(&working)) tries++, next = now + 60000, start(1);     /* Wi-Fi may take a while */
    if (st != was) {
        was = st; if (st == UP_AVAILABLE || st == UP_INSTALLED || st == UP_FAILED) hidden = 0;
        fprintf(stderr, "update: this is %s, state %d, latest %s %s\n", APP_VERSION, st, s->latest, st == UP_CHECK_FAILED || st == UP_FAILED ? s->err : "");
    }
    int on = !hidden && !busy && st >= UP_AVAILABLE && st != UP_CHECK_FAILED; if (on && shown != st) shown_at = now; shown = on ? st : 0;
    return restart && !busy;
}
int upd_box(void) { return shown ? shown * 1000 + (shown == UP_INSTALLING ? update_status()->progress : 0) + 1 : 0; }
void upd_draw(uint32_t ink, uint32_t dim, uint32_t acc, uint32_t bg)
{
    UpdateStatus *s = update_status(); if (!shown) return;
    char a[80], b[80] = ""; const char *k = ""; const int x = 28, y = 250, w = 584, h = 112;
    switch (shown) {
    case UP_AVAILABLE: snprintf(a, sizeof a, APP_NAME " %.20s is out", s->latest); strcpy(b, "This is " APP_VERSION ". Your settings stay as they are."); k = "A get it    B not now"; break;
    case UP_INSTALLING: snprintf(a, sizeof a, "Getting %.20s: %d%%", s->latest, s->progress); strcpy(b, "You can go on playing."); k = "B hide this"; break;
    case UP_INSTALLED: snprintf(a, sizeof a, "%.20s is in", s->latest); strcpy(b, "It starts the next time you open " APP_NAME ", or now."); k = "A start it now    B next time"; break;
    default: snprintf(a, sizeof a, "Couldn't get %.20s", s->latest); snprintf(b, sizeof b, "Nothing changed: %.44s", s->err); k = "A try again    B leave it"; }
    gfx_fill(x - 3, y - 3, w + 6, h + 6, acc); gfx_fill(x, y, w, h, bg); gfx_text(x + 16, y + 10, a, acc, FONT_LARGE); gfx_text(x + 16, y + 46, b, ink, FONT_SMALL); gfx_text(x + 16, y + 80, k, dim, FONT_SMALL);
    if (shown == UP_INSTALLING) gfx_fill(x, y + h - 4, w * s->progress / 100, 4, acc);
}
int upd_key(int b)
{
    if (!shown || (b != BI_A && b != BI_B)) return 0;
    if (clock_ - shown_at < 700) return 1;       /* it has just come up under the player's thumb */
    if (b == BI_B) { hidden = 1; shown = 0; return 1; }
    if (shown == UP_AVAILABLE || shown == UP_FAILED) start(2); else if (shown == UP_INSTALLED) restart = 1;
    return 1;
}
void upd_finish(void) { for (int i = 0; i < 150 && atomic_load(&working) == 2 && update_status()->progress >= 100; i++) usleep(100000); }
