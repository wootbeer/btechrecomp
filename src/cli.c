/* Command-line options (COMMAND_LINE.md).
 *
 * Settings: any setting by its id, `--<id>=<value>`, `--<id> <value>` or
 * `--set <id>=<value>`, applied right after the saved settings load and saved
 * with them, as a change in the Esc menu would be. Values: on/off for
 * switches, a choice's name (case and spaces ignored, a prefix will do) or
 * number, numbers in range. Ids are listed by --list-settings.
 *
 * Also: --rom <file>, --play (straight into the game with the last ROM),
 * --fullscreen / --windowed, --add-to-steam, --list-settings, --help.
 * Key and pad bindings: --input.p1.key.<button>=<key name> and
 * --input.p1.pad.<button>=<pad button or axis name>. */
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <SDL2/SDL.h>

#include "app_config.h"
#include "input_map.h"
#include "screen_filter.h"
#include "steam.h"
#include "title_ui.h"

/* ------------------------------------------------------------------ */
/* Settings that live in the runner (settings.ini, video-filters.ini)   */

typedef struct {
    const char *id, *help;
    RecompRuntimeUiItemType type;
    int minimum, maximum;
    const char *const *choices;
    int choice_count;
    int *field;              /* g_app_config field, or NULL */
    int (*get)(void);        /* or these */
    void (*set)(int);
} RunnerSetting;

static const char *const s_fullscreen_names[] = {"windowed", "borderless", "exclusive"};
static const char *const s_filter_names[] = {"off", "crt", "scanlines", "lcd"};
static int bloom_get(void) { return screen_filter_bloom(); }
static void bloom_set(int v) { screen_filter_set_bloom(v); }
static int filter_get(void) { return screen_filter_mode(); }
static void filter_set(int v) { screen_filter_set_mode(v); }

static RunnerSetting s_runner[] = {
    {"display.fullscreen", "Window mode", RECOMP_RUNTIME_UI_CHOICE, 0, 2, s_fullscreen_names, 3, &g_app_config.fullscreen},
    {"display.window_scale", "Window size as a multiple of 320x224", RECOMP_RUNTIME_UI_INT, 1, 10, NULL, 0, &g_app_config.window_scale},
    {"graphics.linear_filter", "Smooth (bilinear) scaling", RECOMP_RUNTIME_UI_BOOL, 0, 1, NULL, 0, &g_app_config.linear_filter},
    {"video.screen_filter", "Screen filter", RECOMP_RUNTIME_UI_CHOICE, 0, 3, s_filter_names, 4, NULL, filter_get, filter_set},
    {"video.bloom", "Bloom", RECOMP_RUNTIME_UI_BOOL, 0, 1, NULL, 0, NULL, bloom_get, bloom_set},
    {"audio.volume", "Volume (0-100)", RECOMP_RUNTIME_UI_INT, 0, 100, NULL, 0, &g_app_config.volume},
    {"audio.rate", "Audio output rate in Hz", RECOMP_RUNTIME_UI_INT, 8000, 192000, NULL, 0, &g_app_config.audio_freq},
    {"audio.bypass_filter", "Unfiltered audio", RECOMP_RUNTIME_UI_BOOL, 0, 1, NULL, 0, &g_app_config.audio_filter_bypass},
    {"system.rewind", "Rewind", RECOMP_RUNTIME_UI_BOOL, 0, 1, NULL, 0, &g_app_config.rewind_enabled},
};
#define RUNNER_COUNT (sizeof s_runner / sizeof s_runner[0])

/* ------------------------------------------------------------------ */
/* What was asked                                                       */

#define MAX_SETTINGS 128
static struct { char id[96]; char value[96]; } s_settings[MAX_SETTINGS];
static int s_setting_count;
static int s_play, s_list, s_help, s_steam;

int title_cli_play(void) { return s_play; }

static void add_setting(const char *id, const char *value)
{
    if (s_setting_count >= MAX_SETTINGS) return;
    snprintf(s_settings[s_setting_count].id, sizeof s_settings[0].id, "%s", id);
    snprintf(s_settings[s_setting_count].value, sizeof s_settings[0].value, "%s", value);
    ++s_setting_count;
}

static int is_setting_id(const char *id)
{
    if (!strncmp(id, "input.p1.key.", 13) || !strncmp(id, "input.p1.pad.", 13)) return 1;
    for (size_t i = 0; i < RUNNER_COUNT; ++i) if (!strcmp(id, s_runner[i].id)) return 1;
    const RecompRuntimeUiItem *items;
    size_t n = title_ui_items(&items);
    for (size_t i = 0; i < n; ++i)
        if (items[i].type != RECOMP_RUNTIME_UI_ACTION && !strcmp(id, items[i].key)) return 1;
    return 0;
}

static int is_file(const char *path)
{
    FILE *f = fopen(path, "rb");
    if (!f) return 0;
    fclose(f);
    return 1;
}

int title_cli_arg(int argc, char **argv, int *index)
{
    const char *arg = argv[*index];
    if (!strcmp(arg, "-h")) { s_help = 1; return 1; }
    if (strncmp(arg, "--", 2) != 0) return 0;
    const char *name = arg + 2;
    if (!strcmp(name, "play")) { s_play = 1; return 1; }
    if (!strcmp(name, "fullscreen")) { add_setting("display.fullscreen", "borderless"); return 1; }
    if (!strcmp(name, "windowed")) { add_setting("display.fullscreen", "windowed"); return 1; }
    if (!strcmp(name, "add-to-steam")) { s_steam = 1; return 1; }
    if (!strcmp(name, "list-settings")) { s_list = 1; return 1; }
    if (!strcmp(name, "help")) { s_help = 1; return 1; }
    char id[96];
    const char *value = NULL;
    if (!strcmp(name, "set")) {
        if (*index + 1 >= argc) { fprintf(stderr, "[cli] --set needs <id>=<value>\n"); return 1; }
        name = argv[++*index];
    }
    const char *eq = strchr(name, '=');
    size_t len = eq ? (size_t)(eq - name) : strlen(name);
    if (len >= sizeof id) return 0;
    memcpy(id, name, len); id[len] = 0;
    if (!is_setting_id(id)) {
        /* The runner's own options were matched before this. */
        fprintf(stderr, "[cli] unknown option %s (see --help and --list-settings)\n", arg);
        return 1;
    }
    if (eq) value = eq + 1;
    else if (*index + 1 < argc && argv[*index + 1][0] != '-' && !is_file(argv[*index + 1]))
        value = argv[++*index];
    else value = "on";                   /* a bare switch; a ROM path after it stays the ROM */
    add_setting(id, value);
    return 1;
}

/* ------------------------------------------------------------------ */
/* Values                                                               */

static int same_text(const char *a, const char *b, int prefix)
{
    while (*a || *b) {
        if (*a == ' ' || *a == '-' || *a == '_') { ++a; continue; }
        if (*b == ' ' || *b == '-' || *b == '_') { ++b; continue; }
        if (!*b) return prefix;
        if (tolower((unsigned char)*a) != tolower((unsigned char)*b)) return 0;
        ++a; ++b;
    }
    return 1;
}

static int parse_value(const char *text, RecompRuntimeUiItemType type, int minimum, int maximum,
                       const char *const *choices, int choice_count, int *out)
{
    if (!*text) return 0;
    if (type == RECOMP_RUNTIME_UI_BOOL) {
        static const char *const on[] = {"on", "true", "yes", "1"}, *const off[] = {"off", "false", "no", "0"};
        for (int i = 0; i < 4; ++i) {
            if (same_text(text, on[i], 0)) { *out = 1; return 1; }
            if (same_text(text, off[i], 0)) { *out = 0; return 1; }
        }
        return 0;
    }
    if (type == RECOMP_RUNTIME_UI_CHOICE && choices) {
        /* A choice's whole name, then one ending in " <text>" ("Mission 2"). */
        for (int i = 0; i < choice_count; ++i)
            if (same_text(choices[i], text, 0)) { *out = minimum + i; return 1; }
        size_t tl = strlen(text);
        for (int i = 0; i < choice_count; ++i) {   /* "3" is "Normal (3)" */
            const char *open = strchr(choices[i], '(');
            if (open && !strncmp(open + 1, text, tl) && open[1 + tl] == ')') { *out = minimum + i; return 1; }
        }
        for (int i = 0; i < choice_count; ++i) {
            size_t cl = strlen(choices[i]);
            if (cl > tl && choices[i][cl - tl - 1] == ' ' && same_text(choices[i] + cl - tl, text, 0)) {
                *out = minimum + i; return 1;
            }
        }
    }
    char *end;
    long v = strtol(text, &end, 10);
    if (*text && !*end) {
        if (v < minimum || v > maximum) return 0;
        *out = (int)v; return 1;
    }
    if (type == RECOMP_RUNTIME_UI_CHOICE && choices) {
        for (int i = 0; i < choice_count; ++i)       /* a prefix of a name */
            if (same_text(choices[i], text, 1)) { *out = minimum + i; return 1; }
    }
    return 0;
}

static int bind_from_name(const char *id, const char *value)
{
    const char *button = id + 13;
    int b = -1;
    for (int i = 0; i < GB_COUNT; ++i)
        if (same_text(input_button_name((GenesisButton)i), button, 0)) b = i;
    if (b < 0) { fprintf(stderr, "[cli] %s: no Genesis button called %s\n", id, button); return 0; }
    PlayerInput *pi = &g_input_map.p[0];
    int none = same_text(value, "none", 0);
    if (!strncmp(id, "input.p1.key.", 13)) {
        SDL_Scancode sc = none ? SDL_SCANCODE_UNKNOWN : SDL_GetScancodeFromName(value);
        if (!none && sc == SDL_SCANCODE_UNKNOWN) { fprintf(stderr, "[cli] %s: no key called %s\n", id, value); return 0; }
        pi->key[b] = sc;
        return 1;
    }
    if (none) { pi->pad[b] = (GamepadBind){GP_BIND_NONE, 0, 0}; return 1; }
    SDL_GameControllerButton pb = SDL_GameControllerGetButtonFromString(value);
    if (pb != SDL_CONTROLLER_BUTTON_INVALID) { pi->pad[b] = (GamepadBind){GP_BIND_BUTTON, pb, 0}; return 1; }
    /* An axis: its name and + or -, e.g. lefty- or righttrigger+. */
    char axis[48];
    snprintf(axis, sizeof axis, "%s", value);
    size_t n = strlen(axis);
    int dir = 1;
    if (n && (axis[n - 1] == '+' || axis[n - 1] == '-')) { dir = axis[n - 1] == '-' ? -1 : 1; axis[n - 1] = 0; }
    SDL_GameControllerAxis pa = SDL_GameControllerGetAxisFromString(axis);
    if (pa == SDL_CONTROLLER_AXIS_INVALID) { fprintf(stderr, "[cli] %s: no pad button or axis called %s\n", id, value); return 0; }
    pi->pad[b] = (GamepadBind){GP_BIND_AXIS, pa, dir};
    return 1;
}

static int apply_one(const char *id, const char *text)
{
    int v;
    if (!strncmp(id, "input.p1.key.", 13) || !strncmp(id, "input.p1.pad.", 13)) return bind_from_name(id, text);
    for (size_t i = 0; i < RUNNER_COUNT; ++i) {
        RunnerSetting *s = &s_runner[i];
        if (strcmp(id, s->id)) continue;
        if (!parse_value(text, s->type, s->minimum, s->maximum, s->choices, s->choice_count, &v)) break;
        if (s->field) *s->field = v; else s->set(v);
        return 1;
    }
    const RecompRuntimeUiItem *items;
    size_t n = title_ui_items(&items);
    for (size_t i = 0; i < n; ++i) {
        const RecompRuntimeUiItem *it = &items[i];
        if (strcmp(id, it->key)) continue;
        int accepted = 0;
        if (parse_value(text, it->type, it->minimum, it->maximum, it->choices, (int)it->choice_count, &v) &&
            title_ui_set(id, v, &accepted) && accepted)
            return 1;
        break;
    }
    fprintf(stderr, "[cli] %s: can't use the value '%s' (see --list-settings)\n", id, text);
    return 0;
}

/* ------------------------------------------------------------------ */
/* Lists                                                                */

static void print_value(RecompRuntimeUiItemType type, int v, const char *const *choices, int count, int minimum)
{
    if (type == RECOMP_RUNTIME_UI_BOOL) printf("%s", v ? "on" : "off");
    else if (type == RECOMP_RUNTIME_UI_CHOICE && choices && v - minimum >= 0 && v - minimum < count) printf("%s", choices[v - minimum]);
    else printf("%d", v);
}

static void print_choices(RecompRuntimeUiItemType type, int minimum, int maximum, const char *const *choices, int count)
{
    if (type == RECOMP_RUNTIME_UI_BOOL) printf("on|off");
    else if (type == RECOMP_RUNTIME_UI_CHOICE && choices) {
        for (int i = 0; i < count; ++i) printf("%s%s", i ? "|" : "", choices[i]);
    } else printf("%d-%d", minimum, maximum);
}

static void list_settings(void)
{
    printf("Settings (--<id>=<value>), with their current values:\n\n");
    for (size_t i = 0; i < RUNNER_COUNT; ++i) {
        RunnerSetting *s = &s_runner[i];
        int v = s->field ? *s->field : s->get();
        printf("  %-34s ", s->id); print_value(s->type, v, s->choices, s->choice_count, s->minimum);
        printf("   [");  print_choices(s->type, s->minimum, s->maximum, s->choices, s->choice_count);
        printf("]  %s\n", s->help);
    }
    const RecompRuntimeUiItem *items;
    size_t n = title_ui_items(&items);
    for (size_t i = 0; i < n; ++i) {
        const RecompRuntimeUiItem *it = &items[i];
        int v = 0;
        if (it->type == RECOMP_RUNTIME_UI_ACTION || !title_ui_get(it->key, &v)) continue;
        printf("  %-34s ", it->key); print_value(it->type, v, it->choices, (int)it->choice_count, it->minimum);
        printf("   ["); print_choices(it->type, it->minimum, it->maximum, it->choices, (int)it->choice_count);
        printf("]  %s\n", it->label);
    }
    printf("\nKey and pad bindings for player 1 (none clears one):\n\n");
    const PlayerInput *pi = &g_input_map.p[0];
    for (int b = 0; b < GB_COUNT; ++b) {
        char pad[48] = "none";
        const GamepadBind *pb = &pi->pad[b];
        if (pb->kind == GP_BIND_BUTTON) snprintf(pad, sizeof pad, "%s", SDL_GameControllerGetStringForButton((SDL_GameControllerButton)pb->code));
        else if (pb->kind == GP_BIND_AXIS) snprintf(pad, sizeof pad, "%s%c", SDL_GameControllerGetStringForAxis((SDL_GameControllerAxis)pb->code), pb->axis_dir < 0 ? '-' : '+');
        const char *key = pi->key[b] > 0 ? SDL_GetScancodeName((SDL_Scancode)pi->key[b]) : "none";
        printf("  input.p1.key.%-6s %-14s  input.p1.pad.%-6s %s\n", input_button_name((GenesisButton)b),
               *key ? key : "none", input_button_name((GenesisButton)b), pad);
    }
}

static void print_help(void)
{
    printf(
        "BattleTech Recomp\n\n"
        "  BattleTechRecomp [options] [rom]\n\n"
        "  --rom <file>           the ROM to play (skips the launcher)\n"
        "  --play                 straight into the game with the last ROM\n"
        "  --launcher             open the launcher even if it is set to be skipped\n"
        "  --fullscreen           borderless fullscreen; --windowed for a window\n"
        "  --<id>=<value>         change a setting (saved, as in the Esc menu)\n"
        "  --set <id>=<value>     the same\n"
        "  --list-settings        every setting's id, value and choices\n"
        "  --add-to-steam         add this copy of the game to Steam and quit\n"
        "  --help                 this list\n\n"
        "Examples:\n"
        "  BattleTechRecomp --play --video.screen_filter=crt --cheats.inf_ammo=on\n"
        "  BattleTechRecomp --input.p1.key.A=J --controls.mouse_keys=on\n\n"
        "Settings, saves and save states are kept in the game's folder while\n"
        "portable.txt is there, otherwise in your user profile.\n");
}

/* ------------------------------------------------------------------ */

int title_cli_apply(const char *cheats_ini)
{
    if (s_help) { print_help(); return 0; }
    int changed = 0, failed = 0;
    {
        /* Steam Deck (Steam sets SteamDeck=1): the first run starts
         * borderless fullscreen; a window on the 1280x800 screen is fiddly. */
        const char *deck = getenv("SteamDeck");
        char path[800];
        snprintf(path, sizeof path, "%s", cheats_ini);
        char *slash = strrchr(path, '/'), *bslash = strrchr(path, '\\');
        char *end = slash > bslash ? slash : bslash;
        size_t at = end ? (size_t)(end + 1 - path) : 0;
        snprintf(path + at, sizeof path - at, "settings.ini");
        FILE *f = fopen(path, "r");
        if (f) fclose(f);
        else if (deck && !strcmp(deck, "1") && g_app_config.fullscreen == 0) {
            g_app_config.fullscreen = 1;
            ++changed;
            fprintf(stderr, "[cli] Steam Deck: first run, borderless fullscreen\n");
        }
    }
    for (int i = 0; i < s_setting_count; ++i) {
        if (apply_one(s_settings[i].id, s_settings[i].value)) ++changed;
        else ++failed;
    }
    if (changed) {
        /* Saved with the others, as the Esc menu would. */
        char path[800];
        snprintf(path, sizeof path, "%s", cheats_ini);
        char *slash = strrchr(path, '/'), *bslash = strrchr(path, '\\');
        char *end = slash > bslash ? slash : bslash;
        size_t at = end ? (size_t)(end + 1 - path) : 0;
        snprintf(path + at, sizeof path - at, "settings.ini");
        app_config_save(path);
        snprintf(path + at, sizeof path - at, "video-filters.ini");
        screen_filter_save(path);
        title_ui_save(cheats_ini);
        fprintf(stderr, "[cli] %d setting%s changed\n", changed, changed == 1 ? "" : "s");
    }
    if (s_list) { list_settings(); return failed ? 1 : 0; }
    if (s_steam) {
        char message[200];
        int ok = btech_steam_add_now(message, sizeof message);
        printf("%s\n", message);
        return ok ? 0 : 1;
    }
    return -1;   /* go on and play */
}
