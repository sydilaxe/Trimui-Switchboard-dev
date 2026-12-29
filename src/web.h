/* SPDX-License-Identifier: GPL-3.0-or-later */
/* A small web server for a computer on the same Wi-Fi: the editor page, the files in patches/, service/ and profiles/, and
 * MIDI through the Brick. Off until asked for; everything but the page itself wants the code on the Brick's screen. */
#pragma once
#include <stdint.h>
typedef struct {
    int (*ports)(char *json, int max); int (*send)(int port, const uint8_t *b, int n); int (*play)(int port, const char *file);
    int (*heard)(int port, uint8_t *o, int max); void (*changed)(void);
} WebHooks;
void web_hooks(WebHooks);
int web_start(int port);
void web_stop(void);
int web_on(void);
void web_where(char url[48], char code[8]);
