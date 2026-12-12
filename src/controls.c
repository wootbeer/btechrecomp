/* Modern controls for BattleTech (USA).
 *
 * How the game steers a mech (player struct at $FFD264, a3 in the code):
 *   - The d-pad picks one of 8 leg directions; the legs step toward it and
 *     walk ($112, routines $DC2A / $E2EA). Pressing the opposite way walks
 *     backwards.
 *   - The torso has its own angle, $208 (16-bit, 0 = up, $4000 = right),
 *     which turns toward a target angle, $20A, at most $174 per frame
 *     ($1DF3E). Weapons fire along the torso.
 *   - Normally the target is the legs' direction ($E6C0), so the torso turns
 *     first and the legs follow. Holding B keeps the legs walking the way
 *     they were ($222) while the d-pad aims the torso ($1D896).
 *
 * Dual-stick play uses that split. The left stick (or WASD) is the d-pad
 * as before and drives the legs. The right stick (or the mouse) sets the
 * torso's target angle at $1D908, after the game picked its own, and the
 * legs keep following the left stick even while B is held ($DC16). Let go
 * of the right stick and the torso turns back to the legs.
 *
 * Angles: the game's world is drawn 1:1 on screen, but its directions are
 * squashed vertically (it aims with atan2(dx, 2*dy), $1DA12, and moves at
 * half speed vertically, $1DF6E). So a screen direction (sx, sy) is the
 * game angle atan2(sx, -2*sy). */
#include <math.h>
#include <stdio.h>
#include <string.h>

#include <SDL2/SDL.h>

#include "genesis_runtime.h"
#include "save_file.h"
#include "input_map.h"
#include "gamepad.h"
#include "controls.h"
#include "sim_step.h"
#if GENESIS_HAS_RECOMP_NET
#include "netplay/genesis_netplay.h"
#endif

#define PLAYER_STRUCT 0xFFD264u
#define CAMERA_X 0xFFCA86u           /* world position of the screen's left edge */
#define CAMERA_Y 0xFFCA88u
#define TORSO_ABOVE_FEET 24          /* the struct's position is at the mech's feet */
#define STICK_DEADZONE 12000
#define AIM_HOLD_FRAMES 30           /* keep the aim this long after letting go */

enum { CT_STICK, CT_MOUSE_KEYS, CT_COUNT };

static const RecompRuntimeUiItem s_items[CT_COUNT] = {
    [CT_STICK] = {"controls.right_stick_aim", "Controls", "Right stick aims the torso",
        "Dual-stick play: the left stick walks the legs, the right stick turns the torso. Let go and the torso turns back to the legs.",
        RECOMP_RUNTIME_UI_BOOL, 0, 1, 1, NULL, 0, NULL},
    [CT_MOUSE_KEYS] = {"controls.mouse_keys", "Controls", "Mouse and WASD",
        "WASD walks the legs and the mouse aims the torso. Left, right and middle click are A, B and C.",
        RECOMP_RUNTIME_UI_BOOL, 0, 1, 1, NULL, 0, NULL},
};
static int s_value[CT_COUNT] = {[CT_STICK] = 1, [CT_MOUSE_KEYS] = 0};

/* ------------------------------------------------------------------ */
/* Menu rows and controls.ini                                           */

size_t controls_ui_items(const RecompRuntimeUiItem **items)
{
    *items = s_items;
#ifdef __ANDROID__
    return CT_MOUSE_KEYS;   /* no mouse and WASD row: touches arrive as mouse clicks there */
#else
    return CT_COUNT;
#endif
}

static int find_key(const char *key)
{
    for (int i = 0; i < CT_COUNT; ++i) if (!strcmp(key, s_items[i].key)) return i;
    return -1;
}

int controls_ui_get(const char *key, int *out)
{
    int i = find_key(key);
    if (i < 0) return 0;
    *out = s_value[i]; return 1;
}

static void update_cursor(void);

int controls_ui_set(const char *key, int v, int *accepted)
{
    int i = find_key(key);
    if (i < 0) return 0;
    *accepted = v >= s_items[i].minimum && v <= s_items[i].maximum;
    if (*accepted) { s_value[i] = v; update_cursor(); }
    return 1;
}

void controls_ui_load(const char *path)
{
    FILE *f = fopen(path, "r");
    if (!f) return;
    char line[256];
    while (fgets(line, sizeof line, f)) {
        char key[128]; int v;
        if (sscanf(line, " %127[^= ] = %d", key, &v) != 2) continue;
        int i = find_key(key);
        if (i >= 0 && v >= s_items[i].minimum && v <= s_items[i].maximum) s_value[i] = v;
    }
    fclose(f);
}

int controls_ui_save(const char *path)
{
    FILE *f = save_file_begin(path);
    if (!f) return 0;
    fprintf(f, "# BattleTech controls (Esc > Controls). 0 = off.\n");
    for (int i = 0; i < CT_COUNT; ++i) fprintf(f, "%s = %d\n", s_items[i].key, s_value[i]);
    return save_file_end(f, path);
}

/* ------------------------------------------------------------------ */
/* Host input (runner thread, while it samples the pads)                */

enum { AIM_NONE, AIM_ANGLE, AIM_POINT };
static int s_aim_mode;               /* what the torso follows now */
static uint16_t s_aim_angle;         /* AIM_ANGLE: game angle from the stick */
static float s_aim_x, s_aim_y;       /* AIM_POINT: cursor in game-screen pixels */
static uint64_t s_aim_frame;         /* last g_frame_count the aim was live */
static int s_mouse_live;             /* the mouse moved since the stick last aimed */
static int s_last_mx = -1, s_last_my = -1;

static SDL_Cursor *s_crosshair;

static void update_cursor(void)
{
    if (s_value[CT_MOUSE_KEYS]) {
        if (!s_crosshair) s_crosshair = SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_CROSSHAIR);
        if (s_crosshair) SDL_SetCursor(s_crosshair);
    } else {
        SDL_SetCursor(SDL_GetDefaultCursor());
    }
}

static uint16_t angle_of(float sx, float sy)
{
    double a = atan2((double)sx, -2.0 * (double)sy);   /* 0 = up, clockwise */
    long v = lround(a * 65536.0 / (2.0 * 3.14159265358979323846));
    return (uint16_t)(v & 0xFFFF);
}

/* Player 1's own pad, when player 1 uses a gamepad, with its right stick pushed. */
static int right_stick(float *x, float *y)
{
    if (!(g_input_map.p[0].device & INPUT_DEV_GAMEPAD)) return 0;
    int instance = gamepad_player_instance(0);
    if (instance < 0) return 0;
    {
        SDL_GameController *c = SDL_GameControllerFromInstanceID((SDL_JoystickID)instance);
        if (!c) return 0;
        int rx = SDL_GameControllerGetAxis(c, SDL_CONTROLLER_AXIS_RIGHTX);
        int ry = SDL_GameControllerGetAxis(c, SDL_CONTROLLER_AXIS_RIGHTY);
        if ((long)rx * rx + (long)ry * ry > (long)STICK_DEADZONE * STICK_DEADZONE) {
            *x = (float)rx; *y = (float)ry;
            return 1;
        }
    }
    return 0;
}

/* The cursor in game-screen pixels, if it is over the game window. */
static int mouse_point(float *x, float *y, Uint32 *buttons)
{
    SDL_Window *w = SDL_GetMouseFocus();
    if (!w) return 0;
    int mx, my;
    *buttons = SDL_GetMouseState(&mx, &my);
    if (mx != s_last_mx || my != s_last_my) {
        if (s_last_mx >= 0) s_mouse_live = 1;
        s_last_mx = mx; s_last_my = my;
    }
    SDL_Renderer *r = SDL_GetRenderer(w);
    if (r) {
        SDL_RenderWindowToLogical(r, mx, my, x, y);
        /* A wider (widescreen) canvas centres the 320-pixel game screen. */
        int lw = 0, lh = 0;
        SDL_RenderGetLogicalSize(r, &lw, &lh);
        if (lw > 320) *x -= (lw - 320) / 2.0f;
    } else {
        int ww, wh;
        SDL_GetWindowSize(w, &ww, &wh);
        *x = ww ? mx * 320.0f / ww : 0; *y = wh ? my * 224.0f / wh : 0;
    }
    return 1;
}

uint16_t title_input_filter(int player, uint16_t mask)
{
    if (player != 0) return mask;
    static int cursor_set;   /* mouse_keys can come on from controls.ini before the window exists */
    if (!cursor_set) { cursor_set = 1; update_cursor(); }
    float x, y;
    if (s_value[CT_STICK] && right_stick(&x, &y)) {
        s_aim_mode = AIM_ANGLE;
        s_aim_angle = angle_of(x, y);
        s_aim_frame = g_frame_count;
        s_mouse_live = 0;
    }
#ifdef __ANDROID__
    s_value[CT_MOUSE_KEYS] = 0;   /* SDL turns touches into mouse clicks; the touch pad is the touch input */
#endif
    if (s_value[CT_MOUSE_KEYS]) {
        /* WASD only when player 1 uses the keyboard, and only keys no button
         * is bound to (6-button defaults put X/Y/Z on A/S/D). */
        const PlayerInput *pi = &g_input_map.p[0];
        const Uint8 *ks = (pi->device & INPUT_DEV_KEYBOARD) ? SDL_GetKeyboardState(NULL) : NULL;
        if (ks) {
            static const struct { SDL_Scancode sc; int button; } wasd[] = {
                {SDL_SCANCODE_W, GB_UP}, {SDL_SCANCODE_S, GB_DOWN},
                {SDL_SCANCODE_A, GB_LEFT}, {SDL_SCANCODE_D, GB_RIGHT},
            };
            for (int k = 0; k < 4; ++k) {
                int bound = 0;
                for (int b = 0; b < GB_COUNT; ++b) if (pi->key[b] == (int)wasd[k].sc) bound = 1;
                if (!bound && ks[wasd[k].sc]) mask |= input_button_bit(wasd[k].button);
            }
        }
        Uint32 buttons = 0;
        if (mouse_point(&x, &y, &buttons)) {
            if (buttons & SDL_BUTTON(SDL_BUTTON_LEFT)) mask |= input_button_bit(GB_A);
            if (buttons & SDL_BUTTON(SDL_BUTTON_RIGHT)) mask |= input_button_bit(GB_B);
            if (buttons & SDL_BUTTON(SDL_BUTTON_MIDDLE)) mask |= input_button_bit(GB_C);
            if (s_mouse_live && s_aim_frame != g_frame_count) {
                s_aim_mode = AIM_POINT;
                s_aim_x = x; s_aim_y = y;
                s_aim_frame = g_frame_count;
            }
        } else {
            s_mouse_live = 0;   /* left the window */
        }
    }
    return mask;
}

/* ------------------------------------------------------------------ */
/* Game hooks                                                           */

static int aim_live(void)
{
    if (s_aim_mode == AIM_NONE) return 0;
    if (g_frame_count - s_aim_frame > AIM_HOLD_FRAMES) { s_aim_mode = AIM_NONE; return 0; }
    return 1;
}

static uint16_t aim_angle(void)
{
    if (s_aim_mode == AIM_ANGLE) return s_aim_angle;
    int16_t px = (int16_t)m68k_read16(PLAYER_STRUCT + 0x104);
    int16_t py = (int16_t)m68k_read16(PLAYER_STRUCT + 0x108);
    int16_t cx = (int16_t)m68k_read16(CAMERA_X);
    int16_t cy = (int16_t)m68k_read16(CAMERA_Y);
    float sx = s_aim_x - (float)(int16_t)(px - cx);
    float sy = s_aim_y - (float)(int16_t)(py - cy - TORSO_ABOVE_FEET);
    if (sx * sx + sy * sy < 16.0f) return m68k_read16(PLAYER_STRUCT + 0x20A);   /* on the mech: keep */
    return angle_of(sx, sy);
}

/* Once a tick, when the runner collects input: the aim goes into the tick's
 * input record (GenesisSimInput.title_aim), so replays record and play it
 * back. 0 = not aiming. */
uint16_t title_sim_aim(void)
{
#if GENESIS_HAS_RECOMP_NET
    if (genesis_netplay_active()) return 0;   /* not in the shared input yet */
#endif
    if (!aim_live()) return 0;
    return (uint16_t)((aim_angle() & 0xFFFEu) | 1u);
}

int btech_controls_instruction_hook(uint32_t pc)
{
    uint16_t aim = genesis_sim_input()->title_aim;
    if ((g_cpu.A[3] & 0xFFFFFFu) != PLAYER_STRUCT || !(aim & 1u)) return 0;
    switch (pc) {
    /* $1D908: bsr $1DF3E turns the torso toward $20A. The game has just
     * picked the target (legs, d-pad with B held, or lock-on); aim wins. */
    case 0x01D908:
        m68k_write16(PLAYER_STRUCT + 0x20A, (uint16_t)(aim & 0xFFFEu));
        break;
    /* $DC16: with B held, the legs would keep walking the stored direction
     * $222 instead of the d-pad. While aiming, store the d-pad so the legs
     * follow the left stick. */
    case 0x00DC16:
        m68k_write16(PLAYER_STRUCT + 0x222, (uint16_t)g_cpu.D[5]);
        break;
    }
    return 0;
}
