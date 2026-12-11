/* Operation REVIVAL, romhacking.net hack #4240 (src/revival.c). */
#ifndef BTECH_REVIVAL_H
#define BTECH_REVIVAL_H
#include <stddef.h>
#include "recomp_runtime_ui.h"
void revival_set_dirs(const char *game_dir, const char *settings_dir);
/* At each reset, before the cheats patch the ROM: puts the hack's data in
 * (or takes it out of) g_rom. 1 when it changed g_rom. */
int revival_post_reset_before_cheats(void);
int revival_active(void);
/* A loaded state (rewind, save file, Reset game) says whether the hack was in
 * g_rom when it was made: make g_rom match (the cheats are re-applied).
 * 0 when it can't (the patch file is missing). */
int revival_restore_state(int active);   /* the hack is in g_rom: force its two code patches */
size_t revival_ui_items(const RecompRuntimeUiItem **items);
int revival_ui_get(const char *key, int *out);
int revival_ui_set(const char *key, int v, int *accepted);
void revival_ui_load(const char *path);
int revival_ui_save(const char *path);
#endif
