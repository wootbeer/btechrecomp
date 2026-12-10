/* Where settings, save states and saves go (portable mode).
 *
 * With portable.txt in the game's folder, they stay in that folder. Without
 * it, they go to the user profile: %LOCALAPPDATA%\btechrecomp on Windows,
 * $XDG_CONFIG_HOME/btechrecomp (~/.config/btechrecomp) elsewhere.
 *
 * Portable by default: on a first run, with no profile folder yet, the game
 * creates portable.txt. A folder it can't write to (Program Files) gets the
 * profile instead. Earlier builds always used the game's folder, so a folder
 * that already has settings.ini gets portable.txt too, keeping them. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#ifdef _WIN32
#include <direct.h>
#define make_dir(p) _mkdir(p)
#else
#define make_dir(p) mkdir((p), 0755)
#endif

#include "title_ui.h"

#define APP_FOLDER "btechrecomp"

static int exists(const char *path)
{
    struct stat st;
    return stat(path, &st) == 0;
}

static int profile_dir(char *out, size_t size)
{
#ifdef _WIN32
    const char *base = getenv("LOCALAPPDATA");
    if (!base || !*base) return 0;
    snprintf(out, size, "%s\\" APP_FOLDER "\\", base);
#else
    const char *xdg = getenv("XDG_CONFIG_HOME"), *home = getenv("HOME");
    if (xdg && *xdg) snprintf(out, size, "%s/" APP_FOLDER "/", xdg);
    else if (home && *home) snprintf(out, size, "%s/.config/" APP_FOLDER "/", home);
    else return 0;
#endif
    return 1;
}

static int write_marker(const char *path)
{
    FILE *f = fopen(path, "w");
    if (!f) return 0;
    fputs("BattleTech Recomp keeps its settings, save states and saves in this folder\n"
          "while this file is here. Delete it to keep them in your user profile\n"
          "instead (%LOCALAPPDATA%\\btechrecomp on Windows, ~/.config/btechrecomp\n"
          "on Linux).\n", f);
    return fclose(f) == 0;
}

int title_data_dir(const char *exe_dir, char *out, size_t size)
{
    /* AppImage and Flatpak: the game's folder isn't the player's to write. */
    int sealed = getenv("APPIMAGE") || getenv("FLATPAK_ID");
    char path[1024], profile[700];
    snprintf(path, sizeof path, "%sportable.txt", exe_dir);
    if (!sealed && exists(path)) return 0;                 /* portable: the game's folder */
    int have_profile = profile_dir(profile, sizeof profile);
    if (!sealed && !(have_profile && exists(profile))) {
        /* First run of this install, or one from before portable mode. */
        if (write_marker(path)) return 0;
    }
    if (!have_profile) return 0;
    if (!exists(profile)) {
        char parent[700];
        snprintf(parent, sizeof parent, "%s", profile);
        parent[strlen(parent) - 1] = 0;                    /* drop the trailing slash */
#ifndef _WIN32
        /* ~/.config may not exist yet. */
        char *slash = strrchr(parent, '/');
        if (slash) { *slash = 0; make_dir(parent); *slash = '/'; }
#endif
        make_dir(parent);
    }
    if (!exists(profile)) return 0;
    snprintf(out, size, "%s", profile);
    fprintf(stderr, "[portable] settings in %s (put portable.txt next to the game to keep them there)\n", profile);
    return 1;
}
