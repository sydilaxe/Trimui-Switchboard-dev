/* SPDX-License-Identifier: GPL-3.0-or-later */
/* what update.c needs to know of this app. To release: the version here and in README.md's first line, then the workflow with v<version> */
#pragma once
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#define APP_NAME "Switchboard"
#define APP_BINARY "switchboard"
#define APP_VERSION "0.3.1"
#define APP_REPO "sydilaxe/Trimui-Switchboard-dev"
#define APP_ENV "SW"
/* the player's own files: never written. Of the patches and service files that come with it only new ones go in, and not those the player has deleted.
 * The profiles that come with it are replaced, as when it is installed by hand */
static int mine(const char *rel, int exists)
{
    static const char *const f[] = {"switchboard.txt", "log.txt", "sysinfo.txt", "no_keep_awake"};
    for (unsigned i = 0; i < sizeof f / sizeof *f; i++) if (!strcmp(rel, f[i])) return 1;
    if (!strncmp(rel, "setups/", 7) || !strncmp(rel, "import/", 7)) return 1;
    if (strncmp(rel, "patches/", 8) && strncmp(rel, "service/", 8)) return 0;
    char gone[320]; snprintf(gone, sizeof gone, "patches/_deleted/%s", strrchr(rel, '/') + 1);
    return exists || !access(gone, F_OK);
}
