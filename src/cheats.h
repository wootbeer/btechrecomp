/* BattleTech cheats (src/cheats.c). */
#ifndef BTECH_CHEATS_H
#define BTECH_CHEATS_H
#include <stdint.h>
int btech_cheats_instruction_hook(uint32_t pc);
void btech_cheats_post_reset(void);
void btech_cheats_frame(void);
#endif
