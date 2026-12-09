#include "game_spec.h"
#include "genesis_runtime.h"

static void title_entry(void) { recomp_call_addr(0x000200u); }
static void title_vblank(void) { recomp_call_addr(0x01FE54u); }
static void title_hblank(void) { recomp_call_addr(0x01FE62u); }

const GameSpec g_game_spec = {
    .display_name = "BattleTech: A Game of Armored Combat",
    .short_name = "BTECH",
    .boxart = "boxart.png",
    .expected_rom_crc32 = 0x409E5D14u,
    .expected_rom_size = 2097152u,
    .call_entry_point = title_entry,
    .call_vblank = title_vblank,
    .call_hblank = title_hblank,
};
