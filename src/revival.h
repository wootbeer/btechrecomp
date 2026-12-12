/* Operation REVIVAL, romhacking.net hack #4240 (src/revival.c). */
#ifndef BTECH_REVIVAL_H
#define BTECH_REVIVAL_H
#include <stddef.h>
#include "recomp_runtime_ui.h"
/* Folders to look for the .ips in, each with a trailing separator. */
void revival_set_dirs(const char *game_dir, const char *settings_dir);
/* At each reset, before the cheats patch the ROM: put the hack's data into
 * g_rom or take it out. Returns 1 when g_rom changed. */
int revival_post_reset_before_cheats(void);
/* 1 while the hack is in g_rom (its two code patches are then forced on). */
int revival_active(void);
/* A loaded state says whether the hack was in g_rom: make g_rom match.
 * Returns 0 when it can't (the patch file is missing). */
int revival_restore_state(int active);
size_t revival_ui_items(const RecompRuntimeUiItem **items);
int revival_ui_get(const char *key, int *out);
int revival_ui_set(const char *key, int v, int *accepted);
void revival_ui_load(const char *path);
int revival_ui_save(const char *path);
#endif
