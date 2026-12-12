/* Esc menu input rows for player 1 (src/input_ui.c). */
#ifndef BTECH_INPUT_UI_H
#define BTECH_INPUT_UI_H
#include <stddef.h>
#include "recomp_runtime_ui.h"
union SDL_Event;
/* settings.ini, where the bindings are saved. */
void input_ui_set_settings_path(const char *path);
void input_ui_refresh(void);   /* update the binding labels */
void input_ui_tick(void);      /* time out a pad capture */
size_t input_ui_items(const RecompRuntimeUiItem **items);
int input_ui_get(const char *key, int *out);
int input_ui_set(const char *key, int v, int *accepted);
int input_ui_action(const char *key);
/* 1 when the event was used (rebinding, or pad navigation of the open menu). */
int input_ui_event(const union SDL_Event *ev, RecompRuntimeUi *ui);
#endif
