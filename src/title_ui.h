/* Game-side hooks called from the runner (runner/main.c via lib-patches):
 * Esc menu rows, save-state trailer, command line, portable mode, input. */
#ifndef BTECH_TITLE_UI_H
#define BTECH_TITLE_UI_H

#include <stddef.h>
#include <stdio.h>
#include <stdint.h>
#include "recomp_runtime_ui.h"

#define TITLE_UI_MAX_ITEMS 80

/* Rows to append to the menu; returns how many (at most TITLE_UI_MAX_ITEMS). */
size_t title_ui_items(const RecompRuntimeUiItem **items);
/* 1 when `key` is a title row (then *out is filled or v applied). */
int title_ui_get(const char *key, int *out);
int title_ui_set(const char *key, int v, int *accepted);
/* An ACTION row was chosen; 1 when it is a title row. */
int title_ui_action(const char *key);
/* Once a frame, menu open or not. */
void title_ui_tick(void);
/* Trailer of a save-state file. */
int title_state_write(FILE *f);
int title_state_read(FILE *f);
/* Credits for the launcher's Credits page and System > About. */
const char *title_credits_text(void);
/* Each window event, before the runner; `ui` is the Esc menu. 1 = swallow it. */
union SDL_Event;
int title_ui_event(const union SDL_Event *ev, RecompRuntimeUi *ui);

/* Portable mode (src/portable.c): 1 and `out` (with a trailing separator)
 * when settings and saves go there instead of `exe_dir`. */
int title_data_dir(const char *exe_dir, char *out, size_t size);
/* The folder that holds logs/: the game's folder when it can be written. */
const char *title_logs_base(const char *exe_dir, const char *data_dir);
/* Console log, crash log: <base>/logs/btech-console.log, last_error.log. */
void title_logs_open(const char *exe_dir, const char *data_dir);

/* Command line (src/cli.c). */
/* 1 when argv[*index] (and maybe the next one) was taken. */
int title_cli_arg(int argc, char **argv, int *index);
/* After the settings load: -1 to go on, else the exit code. */
int title_cli_apply(const char *cheats_ini);
/* --play: boot the last ROM without the launcher. */
int title_cli_play(void);

/* Settings files; `path` is cheats.ini, the others sit beside it. */
void title_ui_load(const char *path);
int title_ui_save(const char *path);

/* Live input for `player` (GPAD_* bits from keyboard and pad); may add bits. */
uint16_t title_input_filter(int player, uint16_t mask);
/* Player 1's torso aim for this tick (src/controls.c), see GenesisSimInput.title_aim. */
uint16_t title_sim_aim(void);

#endif
