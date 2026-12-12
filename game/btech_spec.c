/* GameSpec for BattleTech (USA): ROM entry points and the title's hooks. */
#include "game_spec.h"
#include "genesis_runtime.h"
#include "cheats.h"
#include "fixes.h"
#include "controls.h"
#include "revival.h"

static void title_entry(void) { recomp_call_addr(0x000200u); }
static void title_vblank(void) { recomp_call_addr(0x01FE54u); }
static void title_hblank(void) { recomp_call_addr(0x01FE62u); }
static void title_post_reset(void)
{
    /* Cheats out, Operation REVIVAL's data in or out, cheats back in. */
    btech_cheats_rom_release();
    revival_post_reset_before_cheats();
    btech_cheats_post_reset();
}
static int title_instruction_hook(uint32_t pc)
{
    if (pc == 0x000200u) title_post_reset();   /* power-on and every reset */
    btech_controls_instruction_hook(pc);
    btech_fixes_instruction_hook(pc);
    return btech_cheats_instruction_hook(pc);
}
/* One byte of state outside guest memory: whether Operation REVIVAL is in
 * g_rom, so rewind, Reset game and replays restore it. */
static size_t title_rb_save(void *dst, size_t cap)
{
    if (!dst) return 1;
    if (cap < 1) return 0;
    ((uint8_t *)dst)[0] = (uint8_t)revival_active();
    return 1;
}
static int title_rb_load(const void *src, size_t len)
{
    if (len != 1) return 0;
    revival_restore_state(((const uint8_t *)src)[0]);
    return 1;
}
/* Cheats, fixes and Operation REVIVAL change the game on this machine only. */
static int title_netplay_allowed(void) { return !btech_cheats_any() && !btech_fixes_any() && !revival_active(); }
static void title_frame_post(uint64_t frame) { (void)frame; btech_cheats_frame(); }

const GameSpec g_game_spec = {
    .display_name = "BattleTech: A Game of Armored Combat",
    .short_name = "BTECH",
    .boxart = "boxart.png",
    .expected_rom_crc32 = 0x409E5D14u,
    .expected_rom_size = 2097152u,
    .call_entry_point = title_entry,
    .call_vblank = title_vblank,
    .call_hblank = title_hblank,
    .on_post_reset = title_post_reset,
    .on_frame_post = title_frame_post,
    .instruction_hook = title_instruction_hook,
    .rb_state_save = title_rb_save,
    .rb_state_load = title_rb_load,
    .netplay_allowed = title_netplay_allowed,
};
