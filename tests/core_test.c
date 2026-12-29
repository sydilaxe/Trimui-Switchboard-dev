#include "../src/sb.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static char lg[8192]; static int bad, cnt; static char lastpatch[80];
static void em(void *u, int p, const uint8_t *b, int n) { (void)u; cnt++; if (strlen(lg) > 7000) return; sprintf(lg + strlen(lg), "%d:", p); for (int i = 0; i < n; i++) sprintf(lg + strlen(lg), "%02X", b[i]); strcat(lg, " "); }
static void pt(void *u, int p, const char *f) { (void)u; sprintf(lastpatch, "%d %s", p, f); }
static void is(const char *what, const char *want) { int k = !strcmp(lg, want); printf("%s %s\n", k ? "ok  " : "FAIL", what); if (!k) { printf("   got  %s\n   want %s\n", lg, want); bad++; } *lg = 0; }
static void yes(const char *what, int k) { printf("%s %s\n", k ? "ok  " : "FAIL", what); bad += !k; *lg = 0; }
static uint64_t T = 1000000000ull;
static void in(Sb *s, int p, int a, int b, int c) { uint8_t m[3] = {a, b, c}; sb_in(s, p, m, (a & 0xf0) == 0xc0 || (a & 0xf0) == 0xd0 ? 2 : a >= 0xf8 ? 1 : 3, T += 20000000); }
static Sb *g; static void fm(void *u, const uint8_t *b, int n) { (void)u; em(0, 9, b, n); }
static SbProfile pr[2];
int main(void)
{
    char err[64]; FILE *f = fopen("profiles/K3m.txt", "r"); static char tx[8192]; fread(tx, 1, 8191, f);
    yes("K3m profile reads", sb_profile_parse(&pr[0], tx, err, 64) && !*err && pr[0].nmap == 9 && pr[0].role == SB_R_SYNTH);
    yes("a Hapax definition reads", sb_profile_parse(&pr[1], "VERSION 1 # only 1\r\nTRACKNAME Thing\r\nOUTCHAN 03\r\n[CC]\r\n74:64 CUTOFF\r\n19:DEFAULT=5 RES\r\n[/CC]\r\n[NRPN]\n1:2:14 WIDE\n[/NRPN]\n", err, 64) && !*err && pr[1].chan == 2 && pr[1].nmap == 3 && pr[1].map[0].def == 64 && !strcmp(pr[1].map[1].name, "RES") && pr[1].map[2].hi == 16383);
    yes("a broken #SB line is named", sb_profile_parse(&pr[1], "VERSION 1\n#SB SYSEX 74 0 99 X = F0 zz F7\n", err, 64) && !strcmp(err, "line 2"));
    static SbProfile ro; static Sb z; sb_profile_parse(&ro, "VERSION 1\n#SB SYSEX 7 0 127 GS = F0 41 10 42 12 << 40 00 7F vv ck F7\n", err, 64); z.prof = &ro; z.nprof = 1; uint8_t rb[24]; int rn = sb_control(&z, 0, 0, 7, 0, rb);
    em(0, 1, rb, rn); is("Roland's checksum (GS reset, as published)", "1:F04110421240007F0041F7 ");
    Sb *s = g = calloc(1, sizeof *s); sb_init(s, em, 0); s->prof = pr; s->nprof = 1; s->patch = pt;
    int h = sb_port(s, "Hapax"), a = sb_port(s, "A"), b = sb_port(s, "B"); for (int i = 0; i < 3; i++) s->port[i].here = 1;
    int r = sb_route_add(s, h, a);
    in(s, h, 0x90, 60, 100); is("through as it is", "1:903C64 ");
    s->route[r].transpose = 12; s->route[r].chan = 4; in(s, h, 0x80, 60, 0); is("a held note ends where it began, route changed since", "1:803C00 ");
    in(s, h, 0x90, 60, 100); s->route[r].on = 0; in(s, h, 0x90, 60, 0); is("and with the route off", "1:944864 1:844840 "); s->route[r].on = 1; s->route[r].transpose = 0; s->route[r].chan = -1;
    int r2 = sb_route_add(s, b, a); in(s, h, 0x90, 60, 100); in(s, b, 0x90, 60, 90); in(s, h, 0x80, 60, 0); is("two players on one note: no early end", "1:903C64 1:903C5A "); in(s, b, 0x80, 60, 0); is("the last one ends it", "1:803C00 "); sb_route_remove(s, r2);
    s->route[r].from = SB_SRC_AT; s->route[r].to = 11; in(s, h, 0xd0, 127, 0); in(s, h, 0xd0, 0, 0); is("breath as aftertouch becomes CC 11", "1:B00B7F 1:B00B00 ");
    s->port[a].profile = 0; s->route[r].to = 74; in(s, h, 0xd0, 63, 0); is("breath to K3m cutoff (49 = the manual's example)", "1:F0400010000" "10A0301F7 "); s->route[r].from = -1;
    in(s, h, 0xb0, 1, 5); is("a CC the K3m knows stays a CC", "1:B00105 "); s->port[a].profile = -1;
    s->route[r].lo = 60; in(s, h, 0x90, 59, 9); is("below the split: nothing", ""); s->route[r].lo = 0;
    uint8_t sx[] = {0xf0, 1, 2, 0xf7}; sb_in(s, h, sx, 4, T); is("SysEx only where asked", ""); s->route[r].types |= SB_SYSEX; sb_in(s, h, sx, 4, T); is("and then whole", "1:F00102F7 ");
    /* songs */
    int q = sb_route_add(s, h, b); s->route[q].on = 0; SbSong g1 = {.name = "One", .trig_port = h, .trig_chan = -1, .trig_pc = 5, .bar = 1, .routes = 1ull << q, .nsend = 1, .send = {{.port = b, .chan = 2, .bank = 130, .pc = 7, .patch = "K3m/pad.syx"}}}; s->song[s->nsong++] = g1;
    in(s, h, 0xc0, 5, 0); is("a song at once while stopped", "2:B20001 2:B22002 2:C207 "); yes("it asked for its patch, and changed the routes", !strcmp(lastpatch, "2 K3m/pad.syx") && !s->route[r].on && s->route[q].on);
    s->route[r].on = 1; s->route[q].on = 0; s->route[r].types &= ~SB_CLOCK; in(s, h, 0xfa, 0, 0); for (int i = 0; i < 50; i++) in(s, h, 0xf8, 0, 0); in(s, h, 0xc0, 5, 0); for (int i = 50; i < 96; i++) in(s, h, 0xf8, 0, 0);
    yes("sent half a bar early, it waits", s->route[r].on == 1); in(s, h, 0xf8, 0, 0); yes("and lands on the bar", s->route[q].on == 1 && !s->route[r].on);
    /* a circle */
    s->route[r].on = 1; int k = sb_route_add(s, a, h); cnt = 0; for (int i = 0; i < 400; i++) { uint8_t m[3] = {0xb0, 7, 9}; sb_in(s, h, m, 3, T += 1000000); } yes("a circle is cut", !s->route[r].on && s->route[r].looped && cnt < 60); s->route[r].on = 1; s->route[r].looped = 0; (void)k;
    for (int i = 0; i < 400; i++) { uint8_t m[3] = {0xd0, i % 127, 0}; sb_in(s, h, m, 2, T += 1000000); } yes("a fast breath isn't one", s->route[r].on); for (int i = 0; i < 200; i++) in(s, h, 0x90, 60, 100 - i % 2 * 100); yes("nor a fast repeated note", s->route[r].on);
    static char o1[20000], o2[20000]; sb_save(s, o1, 20000); Sb *t = calloc(1, sizeof *t); sb_init(t, em, 0); t->prof = pr; t->nprof = 1; sb_load(t, o1); sb_save(t, o2, 20000); yes("settings come back the same", !strcmp(o1, o2) && t->nroute == s->nroute && t->nsong == 1);
    static uint8_t buf[SB_SYXBUF]; SbParse p = {.sx = buf}; uint8_t raw[] = {0x90, 60, 100, 62, 0xf8, 101, 0xf0, 1, 0xf8, 2, 0xf7, 0xd3, 5, 6, 0xf0, 9, 0x80, 1, 2}; for (unsigned i = 0; i < sizeof raw; i++) sb_feed(&p, raw + i, 1, fm, 0);
    is("bytes to messages: running status, clock inside, a cut SysEx", "9:903C64 9:F8 9:903E65 9:F8 9:F00102F7 9:D305 9:D306 9:800102 ");
    srand(1); for (int i = 0; i < 300000; i++) { uint8_t x = rand() & 1 ? rand() & 127 : rand() & 255; T += 100000; struct { int d; } z; (void)z; sb_feed(&p, &x, 1, fm, 0); *lg = 0; uint8_t m[3] = {0x80 | (rand() & 0x7f), rand() & 127, rand() & 127}; if (m[0] < 0xf0) sb_in(s, rand() % 3, m, (m[0] & 0xe0) == 0xc0 ? 2 : 3, T); } yes("300,000 random messages", 1);
    for (int i = 0; i < s->nroute; i++) sb_route_flush(s, i);
    int left = 0; for (int x = 0; x < 3; x++) for (int c = 0; c < 16; c++) for (int n = 0; n < 128; n++) left += s->held[x][c][n]; yes("and no note left hanging", !left);
    sb_done(s); sb_done(t); free(s); free(t); printf(bad ? "%d FAILED\n" : "all passed\n", bad); return !!bad;
}
