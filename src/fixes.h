/* Optional fixes for original-game bugs (src/fixes.c). */
#ifndef BTECH_FIXES_H
#define BTECH_FIXES_H
#include <stddef.h>
#include <stdint.h>
#include "recomp_runtime_ui.h"
size_t fixes_ui_items(const RecompRuntimeUiItem **items);
int fixes_ui_get(const char *key, int *out);
int fixes_ui_set(const char *key, int v, int *accepted);
void fixes_ui_load(const char *path);
int fixes_ui_save(const char *path);
int btech_fixes_instruction_hook(uint32_t pc);
int btech_fixes_any(void);   /* any fix on */
#endif
