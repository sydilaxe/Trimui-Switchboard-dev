/* SPDX-License-Identifier: GPL-3.0-or-later */
#define _GNU_SOURCE
#include "web.h"
#include <arpa/inet.h>
#include <ctype.h>
#include <dirent.h>
#include <ifaddrs.h>
#include <net/if.h>
#include <pthread.h>
#include <signal.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <time.h>
#include <unistd.h>
#define BODY (4 << 20)
static WebHooks hk; static atomic_int on; static int ls = -1, port_, wrong; static pthread_t th; static char code_[8];
void web_hooks(WebHooks h) { hk = h; }
static void new_code(void) { unsigned v = 0; FILE *f = fopen("/dev/urandom", "rb"); if (!f || fread(&v, 4, 1, f) != 1) v = time(NULL) * 2654435761u; if (f) fclose(f); snprintf(code_, sizeof code_, "%06u", v % 1000000); wrong = 0; }
static int wr(int s, const void *b, size_t n) { const char *p = b; while (n) { ssize_t k = send(s, p, n, MSG_NOSIGNAL); if (k <= 0) return 0; p += k; n -= k; } return 1; }
static void reply(int s, int st, const char *type, const void *b, size_t n)
{
    char h[320]; int k = snprintf(h, sizeof h, "HTTP/1.1 %d %s\r\nContent-Type: %s\r\nContent-Length: %zu\r\nConnection: close\r\nCache-Control: no-store\r\nX-Content-Type-Options: nosniff\r\nX-Frame-Options: DENY\r\n\r\n", st, st == 200 ? "OK" : st == 404 ? "Not Found" : st == 403 ? "Forbidden" : "No", type, n);
    if (wr(s, h, k)) wr(s, b, n);
}
static void word(int s, int st, const char *t) { reply(s, st, "text/plain; charset=utf-8", t, strlen(t)); }
/* one of ours: patches/<device>/<file>, service/<device>/<file>, profiles/<file>, plain names, nothing hidden */
static int ours(const char *p, int dir)
{
    int deep = !strncmp(p, "patches/", 8) || !strncmp(p, "service/", 8), prof = !strncmp(p, "profiles/", 9), parts = 1, len = 0; if (strlen(p) > 120) return 0;
    if (dir && (!strcmp(p, "patches") || !strcmp(p, "service") || !strcmp(p, "profiles"))) return 1;
    if (!deep && !prof) return 0;
    for (const char *q = p; *q; q++) { if (*q == '/') { if (!len) return 0; parts++; len = 0; continue; } if (!len && (*q == '.' || *q == ' ')) return 0; if (!isalnum((unsigned char)*q) && !strchr(" _-+().,'&#", *q)) return 0; if (++len > 63) return 0; }
    if (!len) return 0;
    if (dir) return deep && parts == 2;
    const char *e = strrchr(p, '.'); if (!e) return 0;
    return deep ? parts == 3 && (!strcasecmp(e, ".syx") || !strcasecmp(e, ".snp")) : parts == 2 && !strcasecmp(e, ".txt");
}
static void unpct(char *s) { char *o = s; for (; *s; s++) { unsigned v; if (*s == '%' && isxdigit((unsigned char)s[1]) && isxdigit((unsigned char)s[2]) && sscanf(s + 1, "%2x", &v) == 1 && v) *o++ = v, s += 2; else *o++ = *s; } *o = 0; }
static void file_out(int s, const char *p, const char *type) { FILE *f = fopen(p, "rb"); if (!f) { word(s, 404, "not there"); return; } fseek(f, 0, SEEK_END); long n = ftell(f); rewind(f); char *b = n >= 0 && n <= BODY ? malloc(n + 1) : NULL; if (b && fread(b, 1, n, f) == (size_t)n) reply(s, 200, type, b, n); else word(s, 500, "could not read it"); free(b); fclose(f); }
static void serve(int s)
{
    static char h[8192]; int n = 0; char *end = NULL; struct timeval tv = {5, 0}; setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof tv); setsockopt(s, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof tv);
    while (n < (int)sizeof h - 1) { ssize_t k = recv(s, h + n, sizeof h - 1 - n, 0); if (k <= 0) return; n += k; h[n] = 0; if ((end = strstr(h, "\r\n\r\n"))) break; }
    if (!end) return;
    int have = n - (int)(end + 4 - h); char *body0 = end + 4; end[2] = 0; char me[8], path[400]; if (sscanf(h, "%7s %399s", me, path) != 2) return;
    long len = 0; char code[16] = "", host[64] = ""; for (char *l = strstr(h, "\r\n"); l; l = strstr(l, "\r\n")) { l += 2; if (!strncasecmp(l, "Content-Length:", 15)) len = atol(l + 15); else if (!strncasecmp(l, "X-Code:", 7)) sscanf(l + 7, " %15[0-9]", code); else if (!strncasecmp(l, "Host:", 5)) sscanf(l + 5, " %63[^\r\n]", host); }
    for (char *q = host; *q; q++) if (!isdigit((unsigned char)*q) && *q != '.' && *q != ':') { word(s, 403, "Use the address on the Brick's screen."); return; }      /* a page elsewhere can't borrow our name */
    if (!strcmp(me, "GET") && (!strcmp(path, "/") || !strcmp(path, "/index.html"))) { file_out(s, "Switchboard Editor.html", "text/html; charset=utf-8"); return; }
    if (strcmp(code, code_)) { if (*code && ++wrong >= 10) new_code(); usleep(400000); word(s, 401, "code"); return; }
    wrong = 0; if (len < 0 || len > BODY) { word(s, 413, "too big"); return; }
    uint8_t *b = malloc(len + 1); if (!b) return;
    if (have > len) have = len;
    memcpy(b, body0, have); while (have < len) { ssize_t k = recv(s, b + have, len - have, 0); if (k <= 0) { free(b); return; } have += k; }
    char *qs = strchr(path, '?'); int port = -1; if (qs) { *qs++ = 0; sscanf(qs, "port=%d", &port); } unpct(path); int get = !strcmp(me, "GET"), post = !strcmp(me, "POST");
    static char js[65536];
    if (get && !strcmp(path, "/api/ports")) { int k = hk.ports(js, sizeof js); reply(s, 200, "application/json", js, k); }
    else if (get && !strncmp(path, "/api/ls/", 8) && ours(path + 8, 1)) { int k = snprintf(js, sizeof js, "["); DIR *d = opendir(path + 8); if (d) { for (struct dirent *e; (e = readdir(d)) && k < (int)sizeof js - 120;) { char p[420]; snprintf(p, sizeof p, "%s/%.255s", path + 8, e->d_name); struct stat st; if (e->d_name[0] == '.' || stat(p, &st)) continue; int dir = S_ISDIR(st.st_mode); if (!ours(p, dir)) continue; k += snprintf(js + k, sizeof js - k, "%s[\"%s\",%d]", k > 1 ? "," : "", e->d_name, dir); } closedir(d); } k += snprintf(js + k, sizeof js - k, "]"); reply(s, 200, "application/json", js, k); }
    else if (post && !strcmp(path, "/api/send")) { if (hk.send(port, b, len)) word(s, 200, "ok"); else word(s, 409, "That port is gone or busy"); }
    else if (post && !strcmp(path, "/api/play")) { b[len] = 0; if (ours((char *)b, 0) && hk.play(port, (char *)b)) word(s, 200, "ok"); else word(s, 409, "Not sent: the port is gone or busy, or the Brick needs charging"); }
    else if (post && !strcmp(path, "/api/heard")) { static uint8_t o[1 << 18]; int k = hk.heard(port, o, sizeof o); reply(s, 200, "application/octet-stream", o, k); }
    else if (!strncmp(path, "/f/", 3) && ours(path + 3, 0)) { char *p = path + 3;
        if (get) file_out(s, p, "application/octet-stream");
        else if (!strcmp(me, "DELETE")) { if (unlink(p)) word(s, 404, "not there"); else { hk.changed(); word(s, 200, "ok"); } }
        else if (!strcmp(me, "PUT")) { char t[430]; char *sl = strrchr(p, '/'); *sl = 0; char *up = strchr(p, '/'); if (up) { *up = 0; mkdir(p, 0755); *up = '/'; } mkdir(p, 0755); *sl = '/'; snprintf(t, sizeof t, "%s.new", p); FILE *f = fopen(t, "wb"); int ok = f && fwrite(b, 1, len, f) == (size_t)len && !fflush(f) && !fsync(fileno(f)); if (f) ok &= !fclose(f); if (ok) ok = !rename(t, p); if (!ok) unlink(t); if (ok) { hk.changed(); word(s, 200, "ok"); } else word(s, 507, "Couldn't write it: is the card full?"); }
        else word(s, 405, "no"); }
    else word(s, 404, "not there");
    free(b);
}
static void *run(void *u) { (void)u; while (atomic_load(&on)) { int c = accept(ls, NULL, NULL); if (c < 0) { usleep(20000); continue; } if (atomic_load(&on)) serve(c); shutdown(c, SHUT_WR); close(c); } return NULL; }
int web_start(int port)
{
    if (atomic_load(&on)) return 1;
    ls = socket(AF_INET, SOCK_STREAM | SOCK_CLOEXEC, 0); if (ls < 0) return 0;
    int one = 1; setsockopt(ls, SOL_SOCKET, SO_REUSEADDR, &one, sizeof one); struct timeval tv = {0, 300000}; setsockopt(ls, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof tv);
    struct sockaddr_in a = {.sin_family = AF_INET, .sin_port = htons(port), .sin_addr.s_addr = htonl(INADDR_ANY)};
    if (bind(ls, (void *)&a, sizeof a) || listen(ls, 8)) { close(ls); return 0; }
    port_ = port; new_code(); atomic_store(&on, 1); if (pthread_create(&th, NULL, run, NULL)) { atomic_store(&on, 0); close(ls); return 0; }
    return 1;
}
void web_stop(void) { if (!atomic_exchange(&on, 0)) return; pthread_join(th, NULL); close(ls); }
int web_on(void) { return atomic_load(&on); }
void web_where(char u[48], char c[8])
{
    static time_t t; static char w[48]; time_t now = time(NULL);
    if (now != t) { t = now; *w = 0; struct ifaddrs *l; if (!getifaddrs(&l)) { for (struct ifaddrs *i = l; i; i = i->ifa_next) if (i->ifa_addr && i->ifa_addr->sa_family == AF_INET && !(i->ifa_flags & IFF_LOOPBACK) && (i->ifa_flags & IFF_UP)) { if (*w && strncmp(i->ifa_name, "wl", 2)) continue; char ip[20]; inet_ntop(AF_INET, &((struct sockaddr_in *)(void *)i->ifa_addr)->sin_addr, ip, sizeof ip); snprintf(w, sizeof w, "%s:%d", ip, port_); } freeifaddrs(l); } }
    snprintf(u, 48, "%s", w); snprintf(c, 8, "%s", code_);
}
