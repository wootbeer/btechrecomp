/* Title-owned rows for the Esc runtime menu (btechrecomp).
 *
 * lib-patches/segagenesisrecomp/0002-title-menu.patch makes runner/main.c
 * append these rows after its own and route their keys here first. */
#ifndef BTECH_TITLE_UI_H
#define BTECH_TITLE_UI_H

#include <stddef.h>
#include <stdint.h>
#include "recomp_runtime_ui.h"

#define TITLE_UI_MAX_ITEMS 80

/* Rows to append to the menu; returns how many (at most TITLE_UI_MAX_ITEMS). */
size_t title_ui_items(const RecompRuntimeUiItem **items);
/* Return 1 when `key` is a title row (and fill *out / apply v). */
int title_ui_get(const char *key, int *out);
int title_ui_set(const char *key, int v, int *accepted);
/* An ACTION row was chosen; 1 when it is a title row. */
int title_ui_action(const char *key);
/* Every window event, before the runner handles it; `ui` is the Esc menu.
 * Return 1 to swallow the event. */
union SDL_Event;
int title_ui_event(const union SDL_Event *ev, RecompRuntimeUi *ui);

/* Portable mode (src/portable.c): fill `out` (with a trailing separator) and
 * return 1 to keep settings and saves there instead of `exe_dir`. */
int title_data_dir(const char *exe_dir, char *out, size_t size);

/* Settings files next to the exe (`path` is cheats.ini; controls.ini sits beside it). */
void title_ui_load(const char *path);
int title_ui_save(const char *path);

/* Player input as the game sees it (lib-patches 0003): `mask` holds GPAD_*
 * bits from the keyboard and pad; the title may add to it. Called whenever
 * the runner samples live input for `player`. */
uint16_t title_input_filter(int player, uint16_t mask);

#endif
