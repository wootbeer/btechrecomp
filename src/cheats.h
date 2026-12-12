/* Game Genie and Action Replay cheats (src/cheats.c). */
#ifndef BTECH_CHEATS_H
#define BTECH_CHEATS_H
#include <stddef.h>
#include <stdint.h>
#include "recomp_runtime_ui.h"
size_t cheats_ui_items(const RecompRuntimeUiItem **items);
int cheats_ui_get(const char *key, int *out);
int cheats_ui_set(const char *key, int v, int *accepted);
void cheats_ui_load(const char *path);
int cheats_ui_save(const char *path);
int btech_cheats_instruction_hook(uint32_t pc);
void btech_cheats_post_reset(void);
/* Take the cheat ROM patches out of g_rom; btech_cheats_post_reset puts them back. */
void btech_cheats_rom_release(void);
void btech_cheats_frame(void);
int btech_cheats_any(void);   /* any cheat on */
/* The game's folder, with a trailing separator; cheats.txt may sit there too. */
void btech_cheats_set_game_dir(const char *dir);
#endif
