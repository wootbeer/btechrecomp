/* Modern controls for BattleTech (src/controls.c). */
#ifndef BTECH_CONTROLS_H
#define BTECH_CONTROLS_H
#include <stddef.h>
#include <stdint.h>
#include "recomp_runtime_ui.h"
size_t controls_ui_items(const RecompRuntimeUiItem **items);
int controls_ui_get(const char *key, int *out);
int controls_ui_set(const char *key, int v, int *accepted);
void controls_ui_load(const char *path);
int controls_ui_save(const char *path);
/* Instruction hook for the torso aim sites; always returns 0. */
int btech_controls_instruction_hook(uint32_t pc);
#endif
