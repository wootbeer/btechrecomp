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

static const char *pad_bind_name(const GamepadBind *b, char *buf, size_t size)
{
    if (b->kind == GP_BIND_BUTTON) {
        const char *n = SDL_GameControllerGetStringForButton((SDL_GameControllerButton)b->code);
        snprintf(buf, size, "%s", n ? n : "?");
    } else if (b->kind == GP_BIND_AXIS) {
        const char *n = SDL_GameControllerGetStringForAxis((SDL_GameControllerAxis)b->code);
        snprintf(buf, size, "%s%s", n ? n : "?", b->axis_dir < 0 ? "-" : "+");
    } else {
        snprintf(buf, size, "(none)");
    }
    return buf;
}

static void refresh_labels(void)
{
    const PlayerInput *pi = &g_input_map.p[P1];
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
        "How far the left stick must move before it counts as a d-pad press.", RECOMP_RUNTIME_UI_INT, 0, 90, 5, NULL, 0, NULL};
    for (int b = 0; b < GB_COUNT; ++b) {
        int row = IN_KEY_FIRST + b;
        snprintf(s_keys[row], sizeof s_keys[row], "input.p1.key.%d", b);
        s_items[row] = (RecompRuntimeUiItem){s_keys[row], "Input/Keyboard keys", s_labels[row],
            "Select, then press the key to use. Esc or any pad button cancels, Backspace clears.", RECOMP_RUNTIME_UI_ACTION, 0, 0, 0, NULL, 0, NULL};
        row = IN_PAD_FIRST + b;
        snprintf(s_keys[row], sizeof s_keys[row], "input.p1.pad.%d", b);
        s_items[row] = (RecompRuntimeUiItem){s_keys[row], "Input/Gamepad buttons", s_labels[row],
            "Select, then press the pad button or push the stick or trigger to use. Esc cancels (or wait 5 seconds), Backspace clears.", RECOMP_RUNTIME_UI_ACTION, 0, 0, 0, NULL, 0, NULL};
    }
    s_items[IN_RESET] = (RecompRuntimeUiItem){"input.p1.reset", "Input", "Reset player 1 controls",
        "Put player 1's keys, pad buttons, device, pad type and deadzone back to the defaults.", RECOMP_RUNTIME_UI_ACTION, 0, 0, 0, NULL, 0, NULL};
    s_items[IN_INTEGER_SCALE] = (RecompRuntimeUiItem){"graphics.integer_scale", "Video", "Integer scaling",
        "Scale the picture by whole numbers only, for even pixels.", RECOMP_RUNTIME_UI_BOOL, 0, 1, 1, NULL, 0, NULL};
    s_items[IN_SKIP_LAUNCHER] = (RecompRuntimeUiItem){"launcher.skip", "Video", "Skip the launcher",
        "Start the game directly next time. To get the launcher back, start the game with --launcher or turn this off again.", RECOMP_RUNTIME_UI_BOOL, 0, 1, 1, NULL, 0, NULL};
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
    /* A pad capture with no press for 5 s cancels itself: with only a
     * controller there is no Esc to press. */
    if (s_capture >= IN_PAD_FIRST && s_capture <= IN_PAD_LAST && now - s_capture_started > 5000) {
        s_capture = -1;
    }
    refresh_labels();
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
    case IN_DEADZONE: *out = pi->deadzone_pct; return 1;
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
    case IN_DEADZONE: if (v < 0 || v > 90) *accepted = 0; else pi->deadzone_pct = v; return 1;
    case IN_INTEGER_SCALE: g_app_config.integer_scale = v != 0; return 1;
    case IN_SKIP_LAUNCHER: g_app_config.skip_launcher = v != 0; return 1;
    }
    return 0;
}

int input_ui_action(const char *key)
{
    int i = find_key(key);
    if (i >= IN_KEY_FIRST && i <= IN_PAD_LAST) {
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
        g_input_map = saved;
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
    if (s_capture >= 0 && !open) end_capture();
    if (s_capture >= 0) {
        int b = s_capture <= IN_KEY_LAST ? s_capture - IN_KEY_FIRST : s_capture - IN_PAD_FIRST;
        int keyboard_row = s_capture <= IN_KEY_LAST;
        PlayerInput *pi = &g_input_map.p[P1];
        switch (ev->type) {
        case SDL_KEYDOWN:
            if (ev->key.repeat) return 1;
            if (ev->key.keysym.scancode == SDL_SCANCODE_ESCAPE) { end_capture(); return 1; }
            if (ev->key.keysym.scancode == SDL_SCANCODE_BACKSPACE) {
                if (keyboard_row) pi->key[b] = 0;
                else pi->pad[b] = (GamepadBind){GP_BIND_NONE, 0, 0};
                end_capture();
                return 1;
            }
            if (keyboard_row) { pi->key[b] = ev->key.keysym.scancode; end_capture(); }
            return 1;
        case SDL_KEYUP:
            return 1;
        case SDL_CONTROLLERBUTTONDOWN:
            /* Ignore the press that started the capture from the pad. */
            if (SDL_GetTicks() - s_capture_started < 150) return 1;
            if (!keyboard_row) pi->pad[b] = (GamepadBind){GP_BIND_BUTTON, ev->cbutton.button, 0};
            end_capture();   /* on a keyboard row, a pad button cancels (no keyboard on a Deck) */
            return 1;
        case SDL_CONTROLLERBUTTONUP:
            return 1;
        case SDL_CONTROLLERAXISMOTION:
            if (!keyboard_row && SDL_GetTicks() - s_capture_started >= 150 &&
                (ev->caxis.value > 20000 || ev->caxis.value < -20000)) {
                pi->pad[b] = (GamepadBind){GP_BIND_AXIS, ev->caxis.axis, ev->caxis.value < 0 ? -1 : 1};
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
