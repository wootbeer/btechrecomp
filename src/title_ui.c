/* Joins the title's Esc menu rows (Controls, Cheats) for runner/main.c. */
#include <stdio.h>
#include <string.h>

#include "title_ui.h"
#include "cheats.h"
#include "controls.h"
#include "input_ui.h"
#include "steam.h"
#include "revival.h"

static RecompRuntimeUiItem s_items[TITLE_UI_MAX_ITEMS];
static size_t s_count;

/* System > Add to Steam; its label shows how it went. */
static char s_steam_label[160] = "Add to Steam";
static const RecompRuntimeUiItem s_steam_item = {"steam.add", "System", s_steam_label,
    "Add this copy of the game to your Steam library, with artwork from SteamGridDB. "
    "Steam closes while it is changed and opens again afterwards.",
    RECOMP_RUNTIME_UI_ACTION, 0, 0, 0, NULL, 0, NULL};

/* Called while the menu is drawn: the label follows the background job. */
static void refresh_steam_label(void)
{
    char message[140];
    int state = btech_steam_status(message, sizeof message);
    if (state == BTECH_STEAM_IDLE) snprintf(s_steam_label, sizeof s_steam_label, "Add to Steam");
    else snprintf(s_steam_label, sizeof s_steam_label, "Add to Steam: %s", message);
}

size_t title_ui_items(const RecompRuntimeUiItem **items)
{
    if (!s_count) {
        const RecompRuntimeUiItem *part;
        size_t n = controls_ui_items(&part);
        for (size_t i = 0; i < n && s_count < TITLE_UI_MAX_ITEMS; ++i) s_items[s_count++] = part[i];
        n = input_ui_items(&part);
        for (size_t i = 0; i < n && s_count < TITLE_UI_MAX_ITEMS; ++i) s_items[s_count++] = part[i];
        n = cheats_ui_items(&part);
        for (size_t i = 0; i < n && s_count < TITLE_UI_MAX_ITEMS; ++i) s_items[s_count++] = part[i];
        n = revival_ui_items(&part);
        for (size_t i = 0; i < n && s_count < TITLE_UI_MAX_ITEMS; ++i) s_items[s_count++] = part[i];
#ifndef __ANDROID__   /* no Steam on Android */
        if (s_count < TITLE_UI_MAX_ITEMS) s_items[s_count++] = s_steam_item;
#endif
    }
    *items = s_items;
    return s_count;
}

int title_ui_get(const char *key, int *out)
{
    refresh_steam_label();   /* rows are read while the menu is drawn */
    input_ui_refresh();
    return controls_ui_get(key, out) || input_ui_get(key, out) || cheats_ui_get(key, out) ||
           revival_ui_get(key, out);
}

int title_ui_action(const char *key)
{
    if (!strcmp(key, "steam.add")) {
        btech_steam_start();
        refresh_steam_label();
        return 1;
    }
    return input_ui_action(key);
}

int title_ui_event(const union SDL_Event *ev, RecompRuntimeUi *ui)
{
    refresh_steam_label();
    return input_ui_event(ev, ui);
}

int title_ui_set(const char *key, int v, int *accepted)
{
    return controls_ui_set(key, v, accepted) || input_ui_set(key, v, accepted) ||
           cheats_ui_set(key, v, accepted) || revival_ui_set(key, v, accepted);
}

/* `path` is cheats.ini next to the exe; controls.ini sits beside it. */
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
    char controls[700];
    sibling(controls, sizeof controls, path, "controls.ini");
    controls_ui_load(controls);
    char settings[700];
    sibling(settings, sizeof settings, path, "settings.ini");
    input_ui_set_settings_path(settings);
    cheats_ui_load(path);
    char mods[700];
    sibling(mods, sizeof mods, path, "mods.ini");
    revival_ui_load(mods);
}

int title_ui_save(const char *path)
{
    char controls[700];
    sibling(controls, sizeof controls, path, "controls.ini");
    int ok = controls_ui_save(controls);
    char mods[700];
    sibling(mods, sizeof mods, path, "mods.ini");
    ok = revival_ui_save(mods) && ok;
    return cheats_ui_save(path) && ok;
}
