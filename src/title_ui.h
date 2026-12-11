/* Title-owned rows for the Esc runtime menu (btechrecomp).
 *
 * lib-patches/segagenesisrecomp/0002-title-menu.patch makes runner/main.c
 * append these rows after its own and route their keys here first. */
#ifndef BTECH_TITLE_UI_H
#define BTECH_TITLE_UI_H

#include <stddef.h>
#include <stdio.h>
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
/* Once a frame, menu open or not. */
void title_ui_tick(void);
/* The end of a save-state file (runner_save/load_state_file). */
int title_state_write(FILE *f);
int title_state_read(FILE *f);
/* Credits for the launcher's Credits page and System > About. */
const char *title_credits_text(void);
/* Every window event, before the runner handles it; `ui` is the Esc menu.
 * Return 1 to swallow the event. */
union SDL_Event;
int title_ui_event(const union SDL_Event *ev, RecompRuntimeUi *ui);

/* Portable mode (src/portable.c): fill `out` (with a trailing separator) and
 * return 1 to keep settings and saves there instead of `exe_dir`. */
int title_data_dir(const char *exe_dir, char *out, size_t size);
/* The folder that holds logs/: the game's folder when it can be written. */
const char *title_logs_base(const char *exe_dir, const char *data_dir);
/* Console log, crash log: <base>/logs/btech-console.log, last_error.log. */
void title_logs_open(const char *exe_dir, const char *data_dir);

/* Command line (src/cli.c). title_cli_arg: 1 when argv[*index] (and maybe
 * the next) was taken. title_cli_apply runs after the settings load: -1 to
 * go on, otherwise the exit code (--help, --list-settings, --add-to-steam).
 * title_cli_play: --play, boot the last ROM without the launcher. */
int title_cli_arg(int argc, char **argv, int *index);
int title_cli_apply(const char *cheats_ini);
int title_cli_play(void);

/* Settings files next to the exe (`path` is cheats.ini; controls.ini sits beside it). */
void title_ui_load(const char *path);
int title_ui_save(const char *path);

/* Player input as the game sees it (lib-patches 0003): `mask` holds GPAD_*
 * bits from the keyboard and pad; the title may add to it. Called whenever
 * the runner samples live input for `player`. */
uint16_t title_input_filter(int player, uint16_t mask);
/* Player 1's torso aim for this tick (src/controls.c): see GenesisSimInput.title_aim. */
uint16_t title_sim_aim(void);

#endif
