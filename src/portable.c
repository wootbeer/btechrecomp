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
#include "save_file.h"
#include "revival.h"
#include "cheats.h"
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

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

/* The game's own folder is read-only: it is itself the Flatpak (installed
 * under /app) or sits inside a macOS .app. A game merely started by Flatpak Steam also sees FLATPAK_ID,
 * but its folder is the player's. */
static int sealed_install(const char *exe_dir)
{
    if (!exe_dir) return 0;
#if defined(__linux__) && !defined(__ANDROID__)
    if (strncmp(exe_dir, "/app/", 5) == 0) return 1;
#endif
    /* Inside a macOS .app: writing there breaks the bundle's signature. */
    return strstr(exe_dir, ".app/Contents/") != NULL;
}

int title_data_dir(const char *exe_dir, char *out, size_t size)
{
#ifdef __ANDROID__
    /* The app's own files folder; the engine chose it already. */
    (void)exe_dir; (void)out; (void)size;
    return 0;
#endif
    /* Flatpak: the game's folder isn't the player's to write. (An AppImage's
     * folder is: the runner's exe folder is where the .AppImage file sits.) */
    int sealed = sealed_install(exe_dir);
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

/* ------------------------------------------------------------------ */
/* Logs: <game folder>/logs, so they are easy to find and attach.       */
/* Falls back to the settings folder when the game's folder can't be   */
/* written (Program Files, AppImage, Flatpak, Android).                 */

int console_capture_open_file(const char *path, const char *header);   /* runner */
void crash_report_set_log_path(const char *path);                       /* runner */

static char s_logs_base[1024];

static int writable_logs(const char *base)
{
    char dir[1100], probe[1200];
    snprintf(dir, sizeof dir, "%slogs", base);
    make_dir(dir);
    snprintf(probe, sizeof probe, "%s/.write-test", dir);
    FILE *f = fopen(probe, "w");
    if (!f) return 0;
    fclose(f);
    remove(probe);
    return 1;
}

const char *title_logs_base(const char *exe_dir, const char *data_dir)
{
    if (s_logs_base[0]) return s_logs_base;
    int sealed = sealed_install(exe_dir);
#ifdef __ANDROID__
    sealed = 1;
#endif
    const char *first = sealed ? NULL : exe_dir;
    const char *second = (data_dir && *data_dir) ? data_dir : exe_dir;
    if (first && *first && writable_logs(first)) snprintf(s_logs_base, sizeof s_logs_base, "%s", first);
    else snprintf(s_logs_base, sizeof s_logs_base, "%s", second);
    /* The engine joins "<base>/logs"; drop a trailing separator so the
     * path reads cleanly (a "\\/logs" join works but looks odd). */
    size_t n = strlen(s_logs_base);
    while (n > 1 && (s_logs_base[n - 1] == '/' || s_logs_base[n - 1] == '\\')) s_logs_base[--n] = 0;
    return s_logs_base;
}

void title_logs_open(const char *exe_dir, const char *data_dir)
{
    revival_set_dirs(exe_dir, data_dir);   /* where to look for the REVIVAL .ips */
    btech_cheats_set_game_dir(exe_dir);   /* cheats.txt may sit next to the game */
    const char *base = title_logs_base(exe_dir, data_dir);
    char dir[1100], path[1200];
    snprintf(dir, sizeof dir, "%s/logs", base);
    make_dir(dir);
    snprintf(path, sizeof path, "%s/last_error.log", dir);
    crash_report_set_log_path(path);
    snprintf(path, sizeof path, "%s/btech-console.log", dir);
    if (console_capture_open_file(path, "BattleTech Recomp console log (the previous run is btech-console.log.previous)\n"))
        fprintf(stderr, "[logs] %s\n", path);
}

/* ------------------------------------------------------------------ */
/* Safe saves (save_file.h)                                             */

FILE *save_file_begin(const char *path)
{
    char tmp[1100];
    snprintf(tmp, sizeof tmp, "%s.tmp", path);
    return fopen(tmp, "w");
}

int save_file_end(FILE *f, const char *path)
{
    char tmp[1100];
    snprintf(tmp, sizeof tmp, "%s.tmp", path);
    if (!f) return 0;
    int ok = fflush(f) == 0 && !ferror(f);
    ok = fclose(f) == 0 && ok;
    if (!ok) { remove(tmp); return 0; }
#ifdef _WIN32
    /* rename() won't replace an existing file on Windows. */
    if (!MoveFileExA(tmp, path, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) { remove(tmp); return 0; }
#else
    if (rename(tmp, path) != 0) { remove(tmp); return 0; }
#endif
    return 1;
}
