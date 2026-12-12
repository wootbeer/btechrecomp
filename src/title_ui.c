/* Joins the game's Esc menu rows (controls, input, cheats, fixes, mods,
 * System) and their settings files for runner/main.c. */
#include <stdio.h>
#include <string.h>

#include "title_ui.h"
#include "cheats.h"
#include "fixes.h"
#include "controls.h"
#include "input_ui.h"
#include "steam.h"
#include "revival.h"
#include <SDL2/SDL.h>

static RecompRuntimeUiItem s_items[TITLE_UI_MAX_ITEMS];
static size_t s_count;

/* System > Add to Steam; the label shows the background job's progress. */
static char s_steam_label[160] = "Add to Steam";
#ifndef __ANDROID__   /* no Steam on Android */
static const RecompRuntimeUiItem s_steam_item = {"steam.add", "System", s_steam_label,
    "Add this copy of the game to your Steam library, with artwork from SteamGridDB. "
    "Steam closes while it is changed and opens again afterwards.",
    RECOMP_RUNTIME_UI_ACTION, 0, 0, 0, NULL, 0, NULL};
#endif

static void refresh_steam_label(void)
{
    char message[140];
    if (btech_steam_status(message, sizeof message) == BTECH_STEAM_IDLE)
        snprintf(s_steam_label, sizeof s_steam_label, "Add to Steam");
    else
        snprintf(s_steam_label, sizeof s_steam_label, "Add to Steam: %s", message);
}

/* System > About: credits, and a link to the author's GitHub page. */
#define BTECH_AUTHOR_URL "https://github.com/wootbeer"
static const char s_credits[] =
    "BattleTech: A Game of Armored Combat, recompiled for PC\n"
    "by wootbeer - " BTECH_AUTHOR_URL "\n"
    "Project page: https://github.com/wootbeer/btechrecomp\n"
    "\n"
    "ORIGINAL GAME\n"
    "BattleTech: A Game of Armored Combat (Sega Genesis, 1994). "
    "(c) FASA Corporation / Extreme Entertainment Group. BattleTech is a trademark of its owners. "
    "This is an unofficial fan project; no game data is included.\n"
    "\n"
    "BUILT ON\n"
    "segagenesisrecomp, recomp-ui and the 68000 and Z80 recompiler cores by Matthew Stanley (mstan) - https://github.com/mstan\n"
    "ymfm by Aaron Giles; Z80 emulator by Nicolas Allemand; clowncommon by Clownacy; "
    "xxHash by Yann Collet; minicoro; rbengine contributors; SDL; Dear ImGui.\n"
    "\n"
    "MODS, CODES AND ART\n"
    "Operation REVIVAL by Vikfield (romhacking.net hack #4240), used only with your own copy of its patch.\n"
    "Game Genie and Action Replay codes as published by the game's players.\n"
    "Steam artwork from SteamGridDB and its contributors.\n"
    "\n"
    "Full license texts are in the licenses folder of release builds.";

const char *title_credits_text(void) { return s_credits; }

static const RecompRuntimeUiItem s_about_item = {"about.open", "System", "About: by wootbeer (opens GitHub)",
    s_credits, RECOMP_RUNTIME_UI_ACTION, 0, 0, 0, NULL, 0, NULL};

static void add_items(const RecompRuntimeUiItem *part, size_t n)
{
    for (size_t i = 0; i < n && s_count < TITLE_UI_MAX_ITEMS; ++i) s_items[s_count++] = part[i];
}

size_t title_ui_items(const RecompRuntimeUiItem **items)
{
    if (!s_count) {
        static size_t (*const sources[])(const RecompRuntimeUiItem **) = {
            controls_ui_items, input_ui_items, cheats_ui_items, fixes_ui_items, revival_ui_items,
        };
        for (size_t k = 0; k < sizeof sources / sizeof sources[0]; ++k) {
            const RecompRuntimeUiItem *part;
            size_t n = sources[k](&part);
            add_items(part, n);
        }
#ifndef __ANDROID__
        add_items(&s_steam_item, 1);
#endif
        add_items(&s_about_item, 1);
    }
    *items = s_items;
    return s_count;
}

int title_ui_get(const char *key, int *out)
{
    refresh_steam_label();   /* rows are read while the menu is drawn */
    input_ui_refresh();
    return controls_ui_get(key, out) || input_ui_get(key, out) || cheats_ui_get(key, out) ||
           fixes_ui_get(key, out) || revival_ui_get(key, out);
}

int title_ui_action(const char *key)
{
    if (!strcmp(key, "steam.add")) {
        btech_steam_start();
        refresh_steam_label();
        return 1;
    }
    if (!strcmp(key, "about.open")) {
        if (SDL_OpenURL(BTECH_AUTHOR_URL) != 0)
            fprintf(stderr, "[about] could not open %s: %s\n", BTECH_AUTHOR_URL, SDL_GetError());
        return 1;
    }
    return input_ui_action(key);
}

/* Save states end with "BTMODS1\0" and a flags byte (bit 0: Operation REVIVAL
 * in g_rom) so loading one restores the ROM data. Files without it still load. */
static const char k_state_magic[8] = "BTMODS1";

int title_state_write(FILE *f)
{
    return fwrite(k_state_magic, 1, sizeof k_state_magic, f) == sizeof k_state_magic &&
           fputc(revival_active() ? 1 : 0, f) != EOF;
}

int title_state_read(FILE *f)
{
    char magic[sizeof k_state_magic];
    int c = fgetc(f);
    if (c == EOF) return 1;                      /* an older file: nothing to restore */
    magic[0] = (char)c;
    if (fread(magic + 1, 1, sizeof magic - 1, f) != sizeof magic - 1 ||
        memcmp(magic, k_state_magic, sizeof magic) != 0) return 0;
    int flags = fgetc(f);
    if (flags == EOF || fgetc(f) != EOF) return 0;
    revival_restore_state(flags & 1);
    return 1;
}

void title_ui_tick(void)
{
    input_ui_tick();
}

int title_ui_event(const union SDL_Event *ev, RecompRuntimeUi *ui)
{
    refresh_steam_label();
    return input_ui_event(ev, ui);
}

int title_ui_set(const char *key, int v, int *accepted)
{
    return controls_ui_set(key, v, accepted) || input_ui_set(key, v, accepted) ||
           cheats_ui_set(key, v, accepted) || fixes_ui_set(key, v, accepted) ||
           revival_ui_set(key, v, accepted);
}

/* `name` in the folder of `path`. */
static void sibling(char *out, size_t size, const char *path, const char *name)
{
    snprintf(out, size, "%s", path);
    char *slash = strrchr(out, '/'), *bslash = strrchr(out, '\\');
    char *end = slash > bslash ? slash : bslash;
    size_t at = end ? (size_t)(end + 1 - out) : 0;
    snprintf(out + at, size - at, "%s", name);
}

void title_ui_load(const char *path)
{
    char other[1200];
    sibling(other, sizeof other, path, "controls.ini");
    controls_ui_load(other);
    sibling(other, sizeof other, path, "settings.ini");
    input_ui_set_settings_path(other);
    cheats_ui_load(path);
    sibling(other, sizeof other, path, "fixes.ini");
    fixes_ui_load(other);
    sibling(other, sizeof other, path, "mods.ini");
    revival_ui_load(other);
}

int title_ui_save(const char *path)
{
    char other[1200];
    sibling(other, sizeof other, path, "controls.ini");
    int ok = controls_ui_save(other);
    sibling(other, sizeof other, path, "mods.ini");
    ok = revival_ui_save(other) && ok;
    sibling(other, sizeof other, path, "fixes.ini");
    ok = fixes_ui_save(other) && ok;
    return cheats_ui_save(path) && ok;
}
