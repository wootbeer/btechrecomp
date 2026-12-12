/* Esc menu rows for the launcher's input settings: player 1's device, pad
 * type and deadzone, and press-to-rebind rows for every key and pad
 * button. Plus a few launcher options that also work while playing.
 *
 * Bindings live in the runner's g_input_map and are saved to settings.ini
 * by the menu's save (app_config_save), the same file the launcher uses. */
#include <stdio.h>
#include <string.h>

#include <SDL2/SDL.h>

#include "app_config.h"
#include "input_map.h"
#include "gamepad.h"
#include "input_ui.h"

#define P1 0

static const char *const s_button_names[GB_COUNT] = {
    "Up", "Down", "Left", "Right", "A", "B", "C", "Start", "X", "Y", "Z", "Mode"
};
static const char *const s_device_names[] = {"None", "Keyboard", "Gamepad", "Keyboard and gamepad"};
static const char *const s_pad_names[] = {"3-button", "6-button"};

enum {
    IN_DEVICE, IN_PAD_TYPE, IN_DEADZONE,
    IN_KEY_FIRST, IN_KEY_LAST = IN_KEY_FIRST + GB_COUNT - 1,
    IN_PAD_FIRST, IN_PAD_LAST = IN_PAD_FIRST + GB_COUNT - 1,
    IN_RESET,
    IN_SC_SAVE, IN_SC_LOAD, IN_SC_REWIND, IN_SC_CLEAR,
    IN_INTEGER_SCALE, IN_SKIP_LAUNCHER,
    IN_COUNT
};

static RecompRuntimeUiItem s_items[IN_COUNT];
static char s_labels[IN_COUNT][96];
static char s_keys[IN_COUNT][40];

static char s_settings_path[700];

void input_ui_set_settings_path(const char *path)
{
    snprintf(s_settings_path, sizeof s_settings_path, "%s", path);
}

/* A rebind ends on a later key press, after the menu's own save ran. */
static void save_bindings(void)
{
    if (s_settings_path[0] && !app_config_save(s_settings_path))
        fprintf(stderr, "[NOTE] Could not save %s\n", s_settings_path);
}

/* Rebinding in progress: which row, or -1. */
static int s_capture = -1;
static Uint32 s_capture_started;

/* Pad buttons by the names printed on an Xbox-style pad. */
static const char *button_name(int code)
{
    static const char *const names[] = {
        "A", "B", "X", "Y", "Back", "Guide", "Start", "Left stick click", "Right stick click",
        "LB", "RB", "D-pad up", "D-pad down", "D-pad left", "D-pad right", "Misc", "Paddle 1",
        "Paddle 2", "Paddle 3", "Paddle 4", "Touchpad"};
    if (code >= 0 && code < (int)(sizeof names / sizeof names[0])) return names[code];
    const char *n = SDL_GameControllerGetStringForButton((SDL_GameControllerButton)code);
    return n ? n : "?";
}

static const char *pad_bind_name(const GamepadBind *b, char *buf, size_t size)
{
    if (b->kind == GP_BIND_BUTTON) {
        snprintf(buf, size, "%s", button_name(b->code));
    } else if (b->kind == GP_BIND_AXIS) {
        const char *n = SDL_GameControllerGetStringForAxis((SDL_GameControllerAxis)b->code);
        snprintf(buf, size, "%s%s", n ? n : "?", b->axis_dir < 0 ? "-" : "+");
    } else {
        snprintf(buf, size, "(none)");
    }
    return buf;
}

/* A state shortcut's button, as the row shows it. */
static const char *shortcut_name(int code, int original, char *buf, size_t size)
{
    if (code == INPUT_SHORTCUT_NONE || !g_input_map.shortcuts.enabled) return "(none)";
    if (code == INPUT_SHORTCUT_ORIGINAL) {
        if (original < 0) return "Back + right stick click";
        snprintf(buf, size, "%s (3-button pad only)", button_name(original));
        return buf;
    }
    snprintf(buf, size, "%s", button_name(code));
    return buf;
}

static int *shortcut_slot(int row)
{
    InputShortcuts *s = &g_input_map.shortcuts;
    return row == IN_SC_SAVE ? &s->save_button : row == IN_SC_LOAD ? &s->load_button : &s->rewind_button;
}

static void refresh_labels(void)
{
    const PlayerInput *pi = &g_input_map.p[P1];
    static const char *const sc_names[] = {"Save state", "Load state", "Rewind"};
    static const int sc_original[] = {SDL_CONTROLLER_BUTTON_LEFTSHOULDER, SDL_CONTROLLER_BUTTON_RIGHTSHOULDER, -1};
    for (int r = IN_SC_SAVE; r <= IN_SC_REWIND; ++r) {
        char buf[64];
        if (s_capture == r)
            snprintf(s_labels[r], sizeof s_labels[r], "%s: press button (5s)", sc_names[r - IN_SC_SAVE]);
        else
            snprintf(s_labels[r], sizeof s_labels[r], "%s: %s", sc_names[r - IN_SC_SAVE],
                     shortcut_name(*shortcut_slot(r), sc_original[r - IN_SC_SAVE], buf, sizeof buf));
    }
    for (int b = 0; b < GB_COUNT; ++b) {
        int row = IN_KEY_FIRST + b;
        if (s_capture == row) {
            snprintf(s_labels[row], sizeof s_labels[row], "%s: press a key...", s_button_names[b]);
        } else {
            const char *n = pi->key[b] > 0 ? SDL_GetScancodeName((SDL_Scancode)pi->key[b]) : "";
            snprintf(s_labels[row], sizeof s_labels[row], "%s: %s", s_button_names[b], n && *n ? n : "(none)");
        }
        row = IN_PAD_FIRST + b;
        if (s_capture == row) {
            snprintf(s_labels[row], sizeof s_labels[row], "%s: press button (5s)", s_button_names[b]);
        } else {
            char buf[48];
            snprintf(s_labels[row], sizeof s_labels[row], "%s: %s", s_button_names[b], pad_bind_name(&pi->pad[b], buf, sizeof buf));
        }
    }
}

static void build_items(void)
{
    static int built;
    if (built) return;
    built = 1;
    s_items[IN_DEVICE] = (RecompRuntimeUiItem){"input.p1.device", "Input", "Player 1 uses",
        "Which devices control player 1.", RECOMP_RUNTIME_UI_CHOICE, 0, 3, 1, s_device_names, 4, NULL};
    s_items[IN_PAD_TYPE] = (RecompRuntimeUiItem){"input.p1.pad_type", "Input", "Controller type",
        "The Genesis pad the game sees. BattleTech uses the 3-button pad.", RECOMP_RUNTIME_UI_CHOICE, 0, 1, 1, s_pad_names, 2, NULL};
    s_items[IN_DEADZONE] = (RecompRuntimeUiItem){"input.p1.deadzone", "Input", "Stick deadzone (%)",
        "How far the left stick must move before it counts as a d-pad press.", RECOMP_RUNTIME_UI_INT, 5, 90, 5, NULL, 0, NULL};
    for (int b = 0; b < GB_COUNT; ++b) {
        int row = IN_KEY_FIRST + b;
        snprintf(s_keys[row], sizeof s_keys[row], "input.p1.key.%d", b);
        s_items[row] = (RecompRuntimeUiItem){s_keys[row], "Input/Keyboard keys", s_labels[row],
            "Select, then press the key to use. Esc or any pad button cancels, Delete clears. A key another button uses is swapped with it.", RECOMP_RUNTIME_UI_ACTION, 0, 0, 0, NULL, 0, NULL};
        row = IN_PAD_FIRST + b;
        snprintf(s_keys[row], sizeof s_keys[row], "input.p1.pad.%d", b);
        s_items[row] = (RecompRuntimeUiItem){s_keys[row], "Input/Gamepad buttons", s_labels[row],
            "Select, then press player 1's pad button or push the stick or trigger to use. Esc cancels (or wait 5 seconds), Delete clears. A button another one uses is swapped with it.", RECOMP_RUNTIME_UI_ACTION, 0, 0, 0, NULL, 0, NULL};
    }
    s_items[IN_RESET] = (RecompRuntimeUiItem){"input.p1.reset", "Input", "Reset player 1 controls",
        "Put player 1's keys, pad buttons, state buttons, device, pad type and deadzone back to the defaults.", RECOMP_RUNTIME_UI_ACTION, 0, 0, 0, NULL, 0, NULL};
    s_items[IN_INTEGER_SCALE] = (RecompRuntimeUiItem){"graphics.integer_scale", "Video", "Integer scaling",
        "Scale the picture by whole numbers only, for even pixels.", RECOMP_RUNTIME_UI_BOOL, 0, 1, 1, NULL, 0, NULL};
    s_items[IN_SKIP_LAUNCHER] = (RecompRuntimeUiItem){"launcher.skip", "Video", "Skip the launcher",
#ifdef __ANDROID__
        "Play starts the game directly. To get the launcher back, tap Open launcher on the app's start screen, or turn this off again.",
#else
        "Start the game directly next time. To get the launcher back, start the game with --launcher or turn this off again.",
#endif
        RECOMP_RUNTIME_UI_BOOL, 0, 1, 1, NULL, 0, NULL};
    for (int r = IN_SC_SAVE; r <= IN_SC_REWIND; ++r)
        s_items[r] = (RecompRuntimeUiItem){r == IN_SC_SAVE ? "input.p1.state_save" : r == IN_SC_LOAD ? "input.p1.state_load" : "input.p1.state_rewind",
            "Input/State buttons", s_labels[r],
            "Select, then press player 1's pad button for this. That button then does only this, not a game button. Esc cancels (or wait 5 seconds), Delete unbinds.",
            RECOMP_RUNTIME_UI_ACTION, 0, 0, 0, NULL, 0, NULL};
    s_items[IN_SC_CLEAR] = (RecompRuntimeUiItem){"input.p1.state_clear", "Input/State buttons", "Unbind all three",
        "Free these buttons for the game. Save and load states from System in this menu, or F7 (states) and F8 (rewind) on a keyboard.",
        RECOMP_RUNTIME_UI_ACTION, 0, 0, 0, NULL, 0, NULL};
    refresh_labels();
}

/* Rows are read while the menu is drawn: keep the binding labels current
 * (settings.ini loads after the rows are built, and --input.p1.* or a reset
 * can change bindings). At most once a millisecond. */
void input_ui_refresh(void)
{
    static Uint32 last;
    Uint32 now = SDL_GetTicks();
    if (now == last) return;
    last = now;
    build_items();
    input_ui_tick();
    refresh_labels();
}

/* Every frame (and on events): a pad capture with no press for 5 s cancels
 * itself, as with only a controller there is no Esc to press. The rows on the
 * Gamepad buttons page are all actions, so the menu never reads them. */
void input_ui_tick(void)
{
    if (((s_capture >= IN_PAD_FIRST && s_capture <= IN_PAD_LAST) ||
         (s_capture >= IN_SC_SAVE && s_capture <= IN_SC_REWIND)) &&
        SDL_GetTicks() - s_capture_started > 5000) {
        s_capture = -1;
        refresh_labels();
    }
}

size_t input_ui_items(const RecompRuntimeUiItem **items)
{
    build_items();
    *items = s_items;
    return IN_COUNT;
}

static int find_key(const char *key)
{
    build_items();
    for (int i = 0; i < IN_COUNT; ++i) if (!strcmp(key, s_items[i].key)) return i;
    return -1;
}

int input_ui_get(const char *key, int *out)
{
    int i = find_key(key);
    const PlayerInput *pi = &g_input_map.p[P1];
    switch (i) {
    case IN_DEVICE: *out = pi->device & 3; return 1;
    case IN_PAD_TYPE: *out = pi->pad_type == PAD_6BUTTON; return 1;
    case IN_DEADZONE: *out = pi->deadzone_pct < 5 ? 5 : pi->deadzone_pct > 90 ? 90 : pi->deadzone_pct; return 1;
    case IN_INTEGER_SCALE: *out = g_app_config.integer_scale != 0; return 1;
    case IN_SKIP_LAUNCHER: *out = g_app_config.skip_launcher != 0; return 1;
    }
    return 0;
}

int input_ui_set(const char *key, int v, int *accepted)
{
    int i = find_key(key);
    PlayerInput *pi = &g_input_map.p[P1];
    *accepted = 1;
    switch (i) {
    case IN_DEVICE: if (v < 0 || v > 3) *accepted = 0; else pi->device = v; return 1;
    case IN_PAD_TYPE: pi->pad_type = v ? PAD_6BUTTON : PAD_3BUTTON; return 1;
    case IN_DEADZONE: if (v < 5 || v > 90) *accepted = 0; else pi->deadzone_pct = v; return 1;
    case IN_INTEGER_SCALE: g_app_config.integer_scale = v != 0; return 1;
    case IN_SKIP_LAUNCHER: g_app_config.skip_launcher = v != 0; return 1;
    }
    return 0;
}

int input_ui_action(const char *key)
{
    int i = find_key(key);
    if (i == IN_SC_CLEAR) {
        g_input_map.shortcuts.save_button = INPUT_SHORTCUT_NONE;
        g_input_map.shortcuts.load_button = INPUT_SHORTCUT_NONE;
        g_input_map.shortcuts.rewind_button = INPUT_SHORTCUT_NONE;
        s_capture = -1;
        refresh_labels();
        save_bindings();
        return 1;
    }
    if ((i >= IN_KEY_FIRST && i <= IN_PAD_LAST) || (i >= IN_SC_SAVE && i <= IN_SC_REWIND)) {
        s_capture = i;
        s_capture_started = SDL_GetTicks();
        refresh_labels();
        return 1;
    }
    if (i == IN_RESET) {
        /* input_map_init_defaults resets every player; keep the others. */
        InputMap saved = g_input_map;
        input_map_init_defaults();
        PlayerInput fresh = g_input_map.p[P1];
        InputShortcuts shortcuts = g_input_map.shortcuts;   /* state buttons back to unbound */
        g_input_map = saved;
        g_input_map.shortcuts = shortcuts;
        memcpy(fresh.gamepad_guid, saved.p[P1].gamepad_guid, sizeof fresh.gamepad_guid);
        fresh.gamepad_order = saved.p[P1].gamepad_order;
        fresh.gamepad_instance = saved.p[P1].gamepad_instance;
        g_input_map.p[P1] = fresh;
        s_capture = -1;
        refresh_labels();
        save_bindings();
        return 1;
    }
    return 0;
}

/* Keys the runner keeps for itself (save states, overlays, fullscreen,
 * screenshots, the menu). Bound to a button, one press would do both. */
static int reserved_key(SDL_Scancode sc)
{
    return (sc >= SDL_SCANCODE_F1 && sc <= SDL_SCANCODE_F12) || sc == SDL_SCANCODE_ESCAPE ||
           sc == SDL_SCANCODE_AC_BACK;
}

/* Bind `key` to button b; a button that had it gets b's old key. */
static void bind_key(PlayerInput *pi, int b, int key)
{
    for (int o = 0; o < GB_COUNT; ++o)
        if (o != b && pi->key[o] == key) pi->key[o] = pi->key[b];
    pi->key[b] = key;
}

static int same_pad_bind(const GamepadBind *x, const GamepadBind *y)
{
    return x->kind == y->kind && x->code == y->code && (x->kind != GP_BIND_AXIS || x->axis_dir == y->axis_dir);
}

static void bind_pad(PlayerInput *pi, int b, GamepadBind nb)
{
    /* A state shortcut on this button would hide it from the game: free it. */
    if (nb.kind == GP_BIND_BUTTON)
        for (int r = IN_SC_SAVE; r <= IN_SC_REWIND; ++r)
            if (*shortcut_slot(r) == nb.code) *shortcut_slot(r) = INPUT_SHORTCUT_NONE;
    for (int o = 0; o < GB_COUNT; ++o)
        if (o != b && same_pad_bind(&pi->pad[o], &nb)) pi->pad[o] = pi->pad[b];
    pi->pad[b] = nb;
}

/* Only player 1's own controller binds (any pad, if P1 has none yet). */
static int from_p1_pad(SDL_JoystickID which)
{
    int id = gamepad_player_instance(P1);
    return id < 0 || which == id;
}

static void end_capture(void)
{
    s_capture = -1;
    refresh_labels();
    save_bindings();
}

/* Pad buttons that move through the menu while it is open. */
static int menu_input_for_button(int button)
{
    switch (button) {
    case SDL_CONTROLLER_BUTTON_DPAD_UP: return RECOMP_RUNTIME_UI_INPUT_UP;
    case SDL_CONTROLLER_BUTTON_DPAD_DOWN: return RECOMP_RUNTIME_UI_INPUT_DOWN;
    case SDL_CONTROLLER_BUTTON_DPAD_LEFT: return RECOMP_RUNTIME_UI_INPUT_LEFT;
    case SDL_CONTROLLER_BUTTON_DPAD_RIGHT: return RECOMP_RUNTIME_UI_INPUT_RIGHT;
    case SDL_CONTROLLER_BUTTON_A: return RECOMP_RUNTIME_UI_INPUT_ACCEPT;
    case SDL_CONTROLLER_BUTTON_B: return RECOMP_RUNTIME_UI_INPUT_BACK;
    case SDL_CONTROLLER_BUTTON_START: return RECOMP_RUNTIME_UI_INPUT_BACK;
    }
    return -1;
}

int input_ui_event(const SDL_Event *ev, RecompRuntimeUi *ui)
{
    int open = ui && recomp_runtime_ui_is_open(ui);
    input_ui_tick();
    if (s_capture >= 0 && !open) end_capture();
    /* Back + Start on a controller opens the menu (a Steam Deck has no Esc). */
    if (!open && ui && ev->type == SDL_CONTROLLERBUTTONDOWN &&
        (ev->cbutton.button == SDL_CONTROLLER_BUTTON_START || ev->cbutton.button == SDL_CONTROLLER_BUTTON_BACK)) {
        SDL_GameController *c = SDL_GameControllerFromInstanceID(ev->cbutton.which);
        if (c && SDL_GameControllerGetButton(c, SDL_CONTROLLER_BUTTON_START) &&
            SDL_GameControllerGetButton(c, SDL_CONTROLLER_BUTTON_BACK)) {
            recomp_runtime_ui_open(ui);
            return 1;
        }
    }
    if (s_capture >= IN_SC_SAVE && s_capture <= IN_SC_REWIND) {
        switch (ev->type) {
        case SDL_KEYDOWN:
            if (ev->key.repeat) return 1;
            if (ev->key.keysym.scancode == SDL_SCANCODE_DELETE) *shortcut_slot(s_capture) = INPUT_SHORTCUT_NONE;
            end_capture();   /* Delete unbinds; any other key (Esc, Back) cancels */
            return 1;
        case SDL_KEYUP: case SDL_CONTROLLERBUTTONUP: case SDL_CONTROLLERAXISMOTION:
            return 1;
        case SDL_CONTROLLERBUTTONDOWN: {
            if (SDL_GetTicks() - s_capture_started < 150 || !from_p1_pad(ev->cbutton.which)) return 1;
            int code = ev->cbutton.button;
            for (int r = IN_SC_SAVE; r <= IN_SC_REWIND; ++r)
                if (*shortcut_slot(r) == code) *shortcut_slot(r) = INPUT_SHORTCUT_NONE;
            *shortcut_slot(s_capture) = code;
            g_input_map.shortcuts.enabled = 1;
            end_capture();
            return 1;
        }
        }
        return 0;
    }
    if (s_capture >= 0) {
        int b = s_capture <= IN_KEY_LAST ? s_capture - IN_KEY_FIRST : s_capture - IN_PAD_FIRST;
        int keyboard_row = s_capture <= IN_KEY_LAST;
        PlayerInput *pi = &g_input_map.p[P1];
        switch (ev->type) {
        case SDL_KEYDOWN:
            if (ev->key.repeat) return 1;
            if (ev->key.keysym.scancode == SDL_SCANCODE_ESCAPE || ev->key.keysym.sym == SDLK_AC_BACK ||
                ev->key.keysym.scancode == SDL_SCANCODE_AC_BACK) { end_capture(); return 1; }
            if (ev->key.keysym.scancode == SDL_SCANCODE_DELETE) {
                if (keyboard_row) pi->key[b] = 0;
                else pi->pad[b] = (GamepadBind){GP_BIND_NONE, 0, 0};
                end_capture();
                return 1;
            }
            if (keyboard_row) {
                if (reserved_key(ev->key.keysym.scancode)) {
                    fprintf(stderr, "[input] %s is kept for the runner's own shortcuts\n",
                            SDL_GetScancodeName(ev->key.keysym.scancode));
                    return 1;   /* keep waiting for another key */
                }
                bind_key(pi, b, ev->key.keysym.scancode);
                end_capture();
            }
            return 1;
        case SDL_KEYUP:
            return 1;
        case SDL_CONTROLLERBUTTONDOWN:
            /* Ignore the press that started the capture from the pad. */
            if (SDL_GetTicks() - s_capture_started < 150) return 1;
            if (!keyboard_row) {
                if (!from_p1_pad(ev->cbutton.which)) return 1;
                bind_pad(pi, b, (GamepadBind){GP_BIND_BUTTON, ev->cbutton.button, 0});
            }
            end_capture();   /* on a keyboard row, a pad button cancels (no keyboard on a Deck) */
            return 1;
        case SDL_CONTROLLERBUTTONUP:
            return 1;
        case SDL_CONTROLLERAXISMOTION:
            if (!keyboard_row && SDL_GetTicks() - s_capture_started >= 150 && from_p1_pad(ev->caxis.which) &&
                (ev->caxis.value > 20000 || ev->caxis.value < -20000)) {
                bind_pad(pi, b, (GamepadBind){GP_BIND_AXIS, ev->caxis.axis, ev->caxis.value < 0 ? -1 : 1});
                end_capture();
            }
            return 1;
        }
        return 0;
    }
    if (open && ev->type == SDL_CONTROLLERBUTTONDOWN) {
        int k = menu_input_for_button(ev->cbutton.button);
        if (k >= 0) {
            recomp_runtime_ui_handle_input(ui, k, 1, 0);
            recomp_runtime_ui_handle_input(ui, k, 0, 0);
            return 1;
        }
    }
    return 0;
}
