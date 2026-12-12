/* Optional fixes for bugs in the original game (Esc > Fixes). Each one is
 * off by default, so the game plays exactly as the cartridge does unless a
 * fix is switched on. Like the cheats, a fix is a game_hook site
 * (game/game.toml) that changes a register just before an instruction runs;
 * the recompiled code itself is never edited.
 *
 * Settings are kept in fixes.ini beside cheats.ini. */
#include <stdio.h>
#include <string.h>

#include "genesis_runtime.h"
#include "save_file.h"
#include "fixes.h"

enum { FX_PALETTE_FLASH, FX_COUNT };

static const RecompRuntimeUiItem s_items[FX_COUNT] = {
    [FX_PALETTE_FLASH] = {"fixes.palette_flash", "Fixes", "Fix the red flash palette",
        "Original bug: the red flash (when the Rasalhague assembly plant is destroyed too early) "
        "writes each colour into the next slot and runs on into the palette it fades back to. "
        "On: each colour is flashed in place, and the fade returns to the right colours.",
        RECOMP_RUNTIME_UI_BOOL, 0, 1, 1, NULL, 0, NULL},
};

static int s_value[FX_COUNT];

size_t fixes_ui_items(const RecompRuntimeUiItem **items) { *items = s_items; return FX_COUNT; }

static int find_key(const char *key) {
    for (int i = 0; i < FX_COUNT; ++i) if (!strcmp(key, s_items[i].key)) return i;
    return -1;
}

int fixes_ui_get(const char *key, int *out) {
    int i = find_key(key);
    if (i < 0) return 0;
    *out = s_value[i];
    return 1;
}

int fixes_ui_set(const char *key, int v, int *accepted) {
    int i = find_key(key);
    if (i < 0) return 0;
    *accepted = v >= s_items[i].minimum && v <= s_items[i].maximum;
    if (*accepted) s_value[i] = v;
    return 1;
}

void fixes_ui_load(const char *path) {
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

int fixes_ui_save(const char *path) {
    FILE *f = save_file_begin(path);
    if (!f) return 0;
    fprintf(f, "# BattleTech fixes for original-game bugs (Esc > Fixes). 0 = off.\n");
    for (int i = 0; i < FX_COUNT; ++i) fprintf(f, "%s = %d\n", s_items[i].key, s_value[i]);
    return save_file_end(f, path);
}

int btech_fixes_any(void) {
    for (int i = 0; i < FX_COUNT; ++i) if (s_value[i]) return 1;
    return 0;
}

int btech_fixes_instruction_hook(uint32_t pc) {
    switch (pc) {
    /* PaletteFlashFade ($0161EA), loop at $1620A:
     *   move.w (a0)+,d0 / andi.w #$E,d0 / eori.w #$E,d0 / move.w d0,(a0)+ / dbra d7
     * runs 64 times from $FFF2DC but steps a0 twice per colour: colour i lands in
     * slot i+1 and the loop runs over the fade target at $FFF35C. Stepping back
     * one word before the store writes each colour in place. */
    case 0x016214:
        if (s_value[FX_PALETTE_FLASH]) g_cpu.A[0] -= 2;
        break;
    }
    return 0;   /* always run the original instruction */
}
