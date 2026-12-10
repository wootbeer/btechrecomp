/* Title-owned rows for the F1 runtime menu (btechrecomp).
 *
 * lib-patches/segagenesisrecomp/0002-title-menu.patch makes runner/main.c
 * append these rows after its own and route their keys here first. */
#ifndef BTECH_TITLE_UI_H
#define BTECH_TITLE_UI_H

#include <stddef.h>
#include "recomp_runtime_ui.h"

#define TITLE_UI_MAX_ITEMS 48

/* Rows to append to the menu; returns how many (at most TITLE_UI_MAX_ITEMS). */
size_t title_ui_items(const RecompRuntimeUiItem **items);
/* Return 1 when `key` is a title row (and fill *out / apply v). */
int title_ui_get(const char *key, int *out);
int title_ui_set(const char *key, int v, int *accepted);
/* Settings file next to the exe. */
void title_ui_load(const char *path);
int title_ui_save(const char *path);

#endif
