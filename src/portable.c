/* Where settings, save states, saves and logs go.
 * With portable.txt next to the game they stay in the game's folder,
 * otherwise in %LOCALAPPDATA%\btechrecomp or ~/.config/btechrecomp.
 * A first run creates portable.txt when the game's folder is writable. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <direct.h>
#define make_dir(p) _mkdir(p)
#else
#define make_dir(p) mkdir((p), 0755)
#endif

#include "title_ui.h"
#include "save_file.h"
#include "revival.h"
#include "cheats.h"

#define APP_FOLDER "btechrecomp"

static int exists(const char *path)
{
    struct stat st;
    return stat(path, &st) == 0;
}

/* Sealed installs can't be written to: a Flatpak (under /app) or a macOS
 * .app bundle (writing there breaks its signature). A game merely started by
 * Flatpak Steam also sees FLATPAK_ID, so that isn't checked. */
static int sealed_install(const char *exe_dir)
{
#ifdef __ANDROID__
    (void)exe_dir;
    return 1;
#else
#ifdef __linux__
    if (strncmp(exe_dir, "/app/", 5) == 0) return 1;
#endif
    return strstr(exe_dir, ".app/Contents/") != NULL;
#endif
}

#ifndef __ANDROID__
/* The profile folder, with a trailing separator. */
static int profile_dir(char *out, size_t size)
{
    int n;
#ifdef _WIN32
    const char *base = getenv("LOCALAPPDATA");
    if (!base || !*base) return 0;
    n = snprintf(out, size, "%s\\" APP_FOLDER "\\", base);
#else
    const char *xdg = getenv("XDG_CONFIG_HOME"), *home = getenv("HOME");
    if (xdg && *xdg) n = snprintf(out, size, "%s/" APP_FOLDER "/", xdg);
    else if (home && *home) n = snprintf(out, size, "%s/.config/" APP_FOLDER "/", home);
    else return 0;
#endif
    return n > 0 && (size_t)n < size;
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
#endif

int title_data_dir(const char *exe_dir, char *out, size_t size)
{
#ifdef __ANDROID__
    /* The engine already uses the app's own files folder. */
    (void)exe_dir; (void)out; (void)size;
    return 0;
#else
    int sealed = sealed_install(exe_dir);
    char path[1024], profile[700];
    snprintf(path, sizeof path, "%sportable.txt", exe_dir);
    if (!sealed && exists(path)) return 0;
    int have_profile = profile_dir(profile, sizeof profile);
    /* No profile folder yet: a first run, or an install from before portable
     * mode (settings.ini in the game's folder). Stay portable if we can. */
    if (!sealed && !(have_profile && exists(profile)) && write_marker(path)) return 0;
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
#endif
}

/* Logs go to <game folder>/logs so they are easy to find, or to the settings
 * folder when the game's folder can't be written. */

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
    const char *fallback = (data_dir && *data_dir) ? data_dir : exe_dir;
    if (!sealed_install(exe_dir) && *exe_dir && writable_logs(exe_dir))
        snprintf(s_logs_base, sizeof s_logs_base, "%s", exe_dir);
    else
        snprintf(s_logs_base, sizeof s_logs_base, "%s", fallback);
    /* The engine appends "/logs"; drop the trailing separator. */
    size_t n = strlen(s_logs_base);
    while (n > 1 && (s_logs_base[n - 1] == '/' || s_logs_base[n - 1] == '\\')) s_logs_base[--n] = 0;
    return s_logs_base;
}

void title_logs_open(const char *exe_dir, const char *data_dir)
{
    revival_set_dirs(exe_dir, data_dir);   /* where to look for the REVIVAL .ips */
    btech_cheats_set_game_dir(exe_dir);    /* cheats.txt may sit next to the game */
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

/* Safe saves (save_file.h) */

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
