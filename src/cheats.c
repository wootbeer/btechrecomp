/* Cheats for BattleTech (USA): the published Game Genie and Action Replay
 * codes, rebuilt for the recompiled game, with an Esc menu section.
 *
 * A Game Genie patches ROM bytes. Bytes in the data area (tables, maps)
 * still work that way here: we patch the runner's ROM image, g_rom. Bytes
 * in the 68000 code area do not, because that code was translated to C at
 * build time. Each of those codes is instead rebuilt as a pair of game_hook
 * sites (game/game.toml) that undo exactly what the skipped instruction
 * did, so the game behaves as it does with the real Game Genie. Action
 * Replay ("PAR") codes write RAM every frame.
 *
 * Settings are kept in cheats.ini next to the exe. Extra codes can be put
 * in cheats.txt (see docs/CHEATS.md). */
#include <ctype.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "genesis_runtime.h"
#include "save_file.h"
#include "recomp_runtime_ui.h"
#include "cheats.h"
#include "revival.h"

/* ------------------------------------------------------------------ */
/* The cheats                                                           */

enum {
    CH_INF_AMMO, CH_INF_LIVES, CH_NO_SHOT_DAMAGE, CH_NO_BUMP_DAMAGE,
    CH_KEEP_GUN, CH_DANGER_HEAT, CH_MINES,
    CH_START_LIVES, CH_START_MISSION,
    CH_MAX_MG, CH_MAX_AC, CH_MAX_INFERNO, CH_MAX_LASER, CH_MAX_MINES,
    CH_MAX_PPC, CH_MAX_LRM, CH_MAX_ARROW, CH_MAX_GAUSS,
    CH_PAR_TIME, CH_PAR_ENERGY, CH_PAR_LESS_DAMAGE,
    CH_PAR_WEAPON_A, CH_PAR_WEAPON_B, CH_PAR_WEAPON_C, CH_PAR_AMMO_FLAG,
    CH_CUSTOM,
    CH_COUNT
};

static const char *const s_off_on[] = {"Off", "On"};
static const char *const s_lives_names[] = {"Normal (3)", "1", "2", "4", "5", "7", "9"};
static const uint16_t s_lives_values[] = {0, 1, 2, 4, 5, 7, 9};
/* The Game Genie codes for the start mission write 0/2/3/4 where the game
 * writes 1. The names are the published ones. */
static const char *const s_mission_names[] = {"Normal: Alshain (1)", "Rasalhague (2)", "Ridderkerk (3)", "Avon (4)", "Swamp (5)"};
static const uint16_t s_mission_values[] = {0, 0x0000, 0x0003, 0x0002, 0x0004};

#define BOOL_ROW(key, label, desc) {key, "Cheats", label, desc, RECOMP_RUNTIME_UI_BOOL, 0, 1, 1, NULL, 0, NULL}

static const RecompRuntimeUiItem s_items[CH_COUNT] = {
    [CH_INF_AMMO] = BOOL_ROW("cheats.inf_ammo", "Infinite ammo", "Game Genie AXYT-CA3Y."),
    [CH_INF_LIVES] = BOOL_ROW("cheats.inf_lives", "Infinite lives", "Game Genie AX7T-AA7L."),
    [CH_NO_SHOT_DAMAGE] = BOOL_ROW("cheats.no_shot_damage", "No permanent damage from shots", "Game Genie AMZT-CA4Y: enemy shots don't do lasting damage."),
    [CH_NO_BUMP_DAMAGE] = BOOL_ROW("cheats.no_bump_damage", "No permanent damage from objects", "Game Genie AM0A-CA26: running into most objects doesn't do lasting damage."),
    [CH_KEEP_GUN] = BOOL_ROW("cheats.keep_gun", "Don't lose gun from overheating", "Game Genie ATGA-CA54."),
    [CH_DANGER_HEAT] = BOOL_ROW("cheats.danger_heat", "Danger overheating", "Game Genie PLKT-EXXA."),
    [CH_MINES] = BOOL_ROW("cheats.mines", "Mines are everywhere", "Game Genie AVGA-AAG0."),
    [CH_START_LIVES] = {"cheats.start_lives", "Cheats", "Starting lives", "Game Genie AH3T/AM3T/AX3T/A13T/A93T/BH3T-AAHL. Takes effect when a new game starts.", RECOMP_RUNTIME_UI_CHOICE, 0, 6, 1, s_lives_names, 7, NULL},
    [CH_START_MISSION] = {"cheats.start_mission", "Cheats", "Starting mission", "Game Genie AD3T/AS3T/AM3T/AX3T-AAHW. Takes effect when a new game starts.", RECOMP_RUNTIME_UI_CHOICE, 0, 4, 1, s_mission_names, 5, NULL},
    [CH_MAX_MG] = BOOL_ROW("cheats.max_mg", "Machine gun holds 999", "Game Genie 693T-TGHG."),
    [CH_MAX_AC] = BOOL_ROW("cheats.max_ac", "Auto cannon holds 500", "Game Genie 8X3T-TCHJ."),
    [CH_MAX_INFERNO] = BOOL_ROW("cheats.max_inferno", "Inferno missiles hold 500", "Game Genie 8X3T-TCHL."),
    [CH_MAX_LASER] = BOOL_ROW("cheats.max_laser", "Large laser holds 500", "Game Genie 8X3T-TCHN."),
    [CH_MAX_MINES] = BOOL_ROW("cheats.max_mines", "Thunder mines hold 500", "Game Genie 8X3T-TCHR."),
    [CH_MAX_PPC] = BOOL_ROW("cheats.max_ppc", "PPC holds 250", "Game Genie 9M3T-TAHT."),
    [CH_MAX_LRM] = BOOL_ROW("cheats.max_lrm", "Long-range missiles hold 500", "Game Genie 8X3T-TCHW."),
    [CH_MAX_ARROW] = BOOL_ROW("cheats.max_arrow", "Arrow missiles hold 250", "Game Genie 9M3T-TAHY."),
    [CH_MAX_GAUSS] = BOOL_ROW("cheats.max_gauss", "Gauss rifle holds 250", "Game Genie 9M3T-TAH0."),
    [CH_PAR_TIME] = BOOL_ROW("cheats.par_time", "Infinite time", "Action Replay FFCAFC:09FF."),
    [CH_PAR_ENERGY] = BOOL_ROW("cheats.par_energy", "Infinite energy", "Action Replay FFD43E:0000 and FFD424:0000."),
    [CH_PAR_LESS_DAMAGE] = BOOL_ROW("cheats.par_less_damage", "Take less damage", "Action Replay FFD424:0000."),
    [CH_PAR_WEAPON_A] = BOOL_ROW("cheats.par_weapon_a", "Infinite A button weapon", "Action Replay FFD45A:0063."),
    [CH_PAR_WEAPON_B] = BOOL_ROW("cheats.par_weapon_b", "Infinite B button weapon", "Action Replay FFD45C:03E7."),
    [CH_PAR_WEAPON_C] = BOOL_ROW("cheats.par_weapon_c", "Infinite C button weapon", "Action Replay FFD45E:03E7."),
    [CH_PAR_AMMO_FLAG] = BOOL_ROW("cheats.par_ammo_flag", "Unlimited ammunition (game's flag)", "Action Replay FFCAC3:01: turns on the game's own unlimited-ammo flag."),
    [CH_CUSTOM] = BOOL_ROW("cheats.custom", "Codes from cheats.txt", "Your own Game Genie and Action Replay codes, one per line in cheats.txt next to the game."),
};

static int s_value[CH_COUNT];
/* Rows that a code in cheats.txt turns on. Kept apart from s_value so they
 * are not saved to cheats.ini and go away with "Codes from cheats.txt". */
static int s_forced[CH_COUNT];
static int val(int i) { return s_value[i] ? s_value[i] : (s_value[CH_CUSTOM] ? s_forced[i] : 0); }

/* ------------------------------------------------------------------ */
/* ROM data patches (Game Genie codes on data)                          */

typedef struct { uint32_t addr; uint16_t value; uint16_t original; int applied; } RomPatch;

#define MAX_CUSTOM 64
static RomPatch s_rom_patches[CH_COUNT];      /* one per data cheat */
static RomPatch s_custom_rom[MAX_CUSTOM];
static int s_custom_rom_count;
typedef struct { uint32_t addr; uint16_t value; int word; } RamCode;
static RamCode s_custom_ram[MAX_CUSTOM];
static int s_custom_ram_count;

static uint16_t rom_word(uint32_t a) { return (uint16_t)(g_rom[a] << 8 | g_rom[a + 1]); }
static void rom_set_word(uint32_t a, uint16_t v) { g_rom[a] = (uint8_t)(v >> 8); g_rom[a + 1] = (uint8_t)v; }

static void rom_patch_apply(RomPatch *p, int on) {
    if (on && !p->applied) {
        p->original = rom_word(p->addr);
        rom_set_word(p->addr, p->value);
        p->applied = 1;
    } else if (!on && p->applied) {
        rom_set_word(p->addr, p->original);
        p->applied = 0;
    }
}

static int s_rom_ready;   /* g_rom holds the game (after on_post_reset) */

static void init_rom_patches(void) {
    static const struct { int id; uint32_t addr; uint16_t value; } k[] = {
        {CH_DANGER_HEAT, 0x029360, 0xC96A},
        {CH_MAX_MG, 0x08F3E6, 0x03E7}, {CH_MAX_AC, 0x08F3E8, 0x01F4},
        {CH_MAX_INFERNO, 0x08F3EA, 0x01F4}, {CH_MAX_LASER, 0x08F3EC, 0x01F4},
        {CH_MAX_MINES, 0x08F3EE, 0x01F4}, {CH_MAX_PPC, 0x08F3F0, 0x00FA},
        {CH_MAX_LRM, 0x08F3F2, 0x01F4}, {CH_MAX_ARROW, 0x08F3F4, 0x00FA},
        {CH_MAX_GAUSS, 0x08F3F6, 0x00FA},
    };
    for (size_t i = 0; i < sizeof k / sizeof k[0]; ++i) {
        s_rom_patches[k[i].id].addr = k[i].addr;
        s_rom_patches[k[i].id].value = k[i].value;
    }
}

static void sync_rom_patches(void) {
    if (!s_rom_ready) return;
    /* Last in, first out: custom codes come out (in reverse) before the menu
     * patches change, so a code on the same word as a menu cheat never saves
     * the other's value as its original. */
    for (int i = s_custom_rom_count - 1; i >= 0; --i) rom_patch_apply(&s_custom_rom[i], 0);
    for (int i = 0; i < CH_COUNT; ++i)
        if (s_rom_patches[i].addr) rom_patch_apply(&s_rom_patches[i], val(i) != 0);
    if (s_value[CH_CUSTOM])
        for (int i = 0; i < s_custom_rom_count; ++i) rom_patch_apply(&s_custom_rom[i], 1);
}

/* ------------------------------------------------------------------ */
/* cheats.txt                                                           */

static const char s_gg_alphabet[] = "ABCDEFGHJKLMNPRSTVWXYZ0123456789";

/* Genesis Game Genie: 8 characters, 40 bits, scrambled as
 * ijklmnop IJKLMNOP ABCDEFGH defghabc QRSTUVWX (A-X address, a-p data). */
static int gg_decode(const char *code, uint32_t *addr, uint16_t *value) {
    uint64_t bits = 0; int n = 0;
    for (const char *c = code; *c && n < 8; ++c) {
        if (*c == '-') continue;
        const char *p = strchr(s_gg_alphabet, toupper((unsigned char)*c));
        if (!p || !*c) return 0;
        bits = bits << 5 | (uint64_t)(p - s_gg_alphabet); ++n;
    }
    if (n != 8) return 0;
    {
        /* Nothing may follow the 8th letter. */
        int seen = 0; const char *c = code;
        for (; *c && seen < 8; ++c) if (*c != '-') ++seen;
        if (*c) return 0;
    }
    static const char pattern[] = "ijklmnopIJKLMNOPABCDEFGHdefghabcQRSTUVWX";
    uint32_t a = 0; uint16_t d = 0;
    for (int i = 0; i < 40; ++i) {
        int bit = (int)(bits >> (39 - i) & 1); char t = pattern[i];
        if (t >= 'A' && t <= 'X') a |= (uint32_t)bit << (23 - (t - 'A'));
        else d |= (uint16_t)(bit << (15 - (t - 'a')));
    }
    *addr = a; *value = d; return 1;
}

/* A Game Genie code that patches 68000 code only works if we rebuilt it. */
static int builtin_for_code(uint32_t addr, uint16_t value) {
    static const struct { uint32_t addr; uint16_t value; int id; int choice; } k[] = {
        {0x01E934, 0x6004, CH_INF_AMMO, 1}, {0x00FBAA, 0x6004, CH_INF_LIVES, 1},
        {0x01EB54, 0x6002, CH_NO_SHOT_DAMAGE, 1}, {0x01EC1C, 0x6002, CH_NO_BUMP_DAMAGE, 1},
        {0x010C7A, 0x6004, CH_KEEP_GUN, 1}, {0x004CD6, 0x0004, CH_MINES, 1},
    };
    for (size_t i = 0; i < sizeof k / sizeof k[0]; ++i)
        if (k[i].addr == addr && k[i].value == value) { s_forced[k[i].id] = k[i].choice; return 1; }
    if (addr == 0x00F3EA)
        for (int i = 1; i < 7; ++i) if (s_lives_values[i] == value) { s_forced[CH_START_LIVES] = i; return 1; }
    if (addr == 0x00F3F2)
        for (int i = 1; i < 5; ++i) if (s_mission_values[i] == value) { s_forced[CH_START_MISSION] = i; return 1; }
    return 0;
}

static void load_custom_codes(const char *path) {
    /* Put back what the old list patched first: its entries are replaced
     * below, and an entry's saved original must be the real ROM word. */
    if (s_rom_ready)
        for (int i = s_custom_rom_count - 1; i >= 0; --i) rom_patch_apply(&s_custom_rom[i], 0);
    s_custom_rom_count = s_custom_ram_count = 0;
    memset(s_forced, 0, sizeof s_forced);
    FILE *f = fopen(path, "r");
    if (!f) return;
    char line[256]; int lineno = 0;
    while (fgets(line, sizeof line, f)) {
        ++lineno;
        if (!strchr(line, '\n') && !feof(f)) {
            /* A line longer than the buffer: drop the rest of it. */
            int c;
            while ((c = fgetc(f)) != EOF && c != '\n') {}
        }
        if (lineno == 1 && (unsigned char)line[0] == 0xEF && (unsigned char)line[1] == 0xBB &&
            (unsigned char)line[2] == 0xBF)
            memmove(line, line + 3, strlen(line + 3) + 1);   /* UTF-8 BOM (Notepad) */
        char *hash = strchr(line, '#'); if (hash) *hash = 0;
        char code[64] = {0};
        if (sscanf(line, "%63s", code) != 1) continue;
        uint32_t addr; uint16_t value; unsigned a, v; char *colon = strchr(code, ':');
        if (colon && sscanf(code, "%x:%x", &a, &v) == 2) {
            /* Action Replay: 24-bit RAM address, 2 hex digits = byte, 4 = word. */
            size_t digits = strlen(colon + 1);
            int word = digits == 4;
            if ((colon - code) != 6 || (a & 0xFF0000u) != 0xFF0000u || (digits != 2 && digits != 4) ||
                strspn(colon + 1, "0123456789abcdefABCDEF") != digits || (word && (a & 1)) ||
                s_custom_ram_count >= MAX_CUSTOM) {
                fprintf(stderr, "[cheats] cheats.txt:%d: %s is not a RAM code (FFxxxx:xx or FFxxxx:xxxx, "
                        "word codes at even addresses)\n", lineno, code);
                continue;
            }
            s_custom_ram[s_custom_ram_count++] = (RamCode){a, (uint16_t)v, word};
        } else if (gg_decode(code, &addr, &value)) {
            if (addr < 0x020000u) {
                if (!builtin_for_code(addr, value))
                    fprintf(stderr, "[cheats] cheats.txt:%d: %s patches game code at $%06X; only the "
                            "codes in the Cheats menu work on the recompiled code\n", lineno, code, addr);
            } else if ((addr & 1) || addr >= 0x200000u || s_custom_rom_count >= MAX_CUSTOM) {
                fprintf(stderr, "[cheats] cheats.txt:%d: %s ($%06X) is outside the ROM\n", lineno, code, addr);
            } else {
                s_custom_rom[s_custom_rom_count++] = (RomPatch){addr, value, 0, 0};
            }
        } else {
            fprintf(stderr, "[cheats] cheats.txt:%d: can't read '%s'\n", lineno, code);
        }
    }
    fclose(f);
    fprintf(stderr, "[cheats] cheats.txt: %d ROM and %d RAM codes\n", s_custom_rom_count, s_custom_ram_count);
}

/* ------------------------------------------------------------------ */
/* Menu rows and cheats.ini                                             */

size_t cheats_ui_items(const RecompRuntimeUiItem **items) { *items = s_items; return CH_COUNT; }

static int find_key(const char *key) {
    for (int i = 0; i < CH_COUNT; ++i) if (!strcmp(key, s_items[i].key)) return i;
    return -1;
}

int cheats_ui_get(const char *key, int *out) {
    int i = find_key(key);
    if (i < 0) return 0;
    *out = s_value[i]; return 1;
}

int cheats_ui_set(const char *key, int v, int *accepted) {
    int i = find_key(key);
    if (i < 0) return 0;
    *accepted = v >= s_items[i].minimum && v <= s_items[i].maximum;
    if (*accepted) { s_value[i] = v; sync_rom_patches(); }
    return 1;
}

static char s_txt_path[1200];
static char s_game_dir[1024];   /* with a trailing separator, or empty */

void btech_cheats_set_game_dir(const char *dir) { snprintf(s_game_dir, sizeof s_game_dir, "%s", dir ? dir : ""); }
/* Re-read cheats.txt when its row is switched on. */
static int s_custom_loaded_for;

void cheats_ui_load(const char *path) {
    init_rom_patches();
    FILE *f = fopen(path, "r");
    if (f) {
        char line[256];
        while (fgets(line, sizeof line, f)) {
            char key[128]; int v;
            if (sscanf(line, " %127[^= ] = %d", key, &v) != 2) continue;
            int i = find_key(key);
            if (i >= 0 && v >= s_items[i].minimum && v <= s_items[i].maximum) s_value[i] = v;
        }
        fclose(f);
    }
    /* cheats.txt sits beside cheats.ini. */
    snprintf(s_txt_path, sizeof s_txt_path, "%s", path);
    char *slash = strrchr(s_txt_path, '/'), *bslash = strrchr(s_txt_path, '\\');
    char *dir_end = slash > bslash ? slash : bslash;
    snprintf(dir_end ? dir_end + 1 : s_txt_path, sizeof s_txt_path - (size_t)(dir_end ? dir_end + 1 - s_txt_path : 0), "cheats.txt");
    /* Not there (settings in the user profile): use one next to the game. */
    if (s_game_dir[0]) {
        FILE *t = fopen(s_txt_path, "r");
        if (t) fclose(t);
        else {
            char alt[1200];
            snprintf(alt, sizeof alt, "%scheats.txt", s_game_dir);
            if ((t = fopen(alt, "r")) != NULL) { fclose(t); snprintf(s_txt_path, sizeof s_txt_path, "%s", alt); }
        }
    }
    if (s_value[CH_CUSTOM]) { load_custom_codes(s_txt_path); s_custom_loaded_for = 1; }
}

int cheats_ui_save(const char *path) {
    FILE *f = save_file_begin(path);
    if (!f) return 0;
    fprintf(f, "# BattleTech cheats (Esc > Cheats). 0 = off.\n");
    for (int i = 0; i < CH_COUNT; ++i) fprintf(f, "%s = %d\n", s_items[i].key, s_value[i]);
    return save_file_end(f, path);
}


/* ------------------------------------------------------------------ */
/* Game hooks                                                           */

static uint16_t ram16(uint32_t a) { return m68k_read16(a & 0xFFFFFFu); }

/* A skipped instruction that writes one word: remember the word before it
 * runs, put it back right after. */
typedef struct { uint32_t addr; uint16_t value; int armed; } Undo;
static int s_ammo_fallthrough;
static Undo s_undo_ammo, s_undo_lives, s_undo_shot, s_undo_bump, s_undo_gun;

static void undo_save(Undo *u, uint32_t addr) { u->addr = addr & 0xFFFFFFu; u->value = ram16(u->addr); u->armed = 1; }
static void undo_restore(Undo *u) { if (u->armed) { m68k_write16(u->addr, u->value); u->armed = 0; } }

int btech_cheats_instruction_hook(uint32_t pc) {
    switch (pc) {
    /* Infinite ammo, AXYT-CA3Y: the BNE at $1E934 becomes BRA over
     * subq.w #1,(a0,d0.w). The BEQ at $1E92C still reaches the subq, so
     * only the path through $1E934 skips it. */
    case 0x01E934: s_ammo_fallthrough = val(CH_INF_AMMO); break;
    case 0x01E936:
        if (s_ammo_fallthrough) undo_save(&s_undo_ammo, g_cpu.A[0] + (uint32_t)(int16_t)g_cpu.D[0]);
        s_ammo_fallthrough = 0;
        break;
    case 0x01E93A: s_ammo_fallthrough = 0; undo_restore(&s_undo_ammo); break;
    /* Infinite lives, AX7T-AA7L: skip subq.w #1,$FFCAC6. */
    case 0x00FBAA:
        if (val(CH_INF_LIVES)) undo_save(&s_undo_lives, 0xFFCAC6);
        break;
    case 0x00FBB0: undo_restore(&s_undo_lives); break;
    /* AMZT-CA4Y: skip add.w d0,$1C0(a1). */
    case 0x01EB54:
        if (val(CH_NO_SHOT_DAMAGE)) undo_save(&s_undo_shot, g_cpu.A[1] + 0x1C0);
        break;
    case 0x01EB58: undo_restore(&s_undo_shot); break;
    /* AM0A-CA26: skip add.w d4,$1C0(a3). */
    case 0x01EC1C:
        if (val(CH_NO_BUMP_DAMAGE) || revival_active()) undo_save(&s_undo_bump, g_cpu.A[3] + 0x1C0);
        break;
    case 0x01EC20: undo_restore(&s_undo_bump); break;
    /* ATGA-CA54: skip move.w #$FFFF,$1F6(a3). */
    case 0x010C7A:
        if (val(CH_KEEP_GUN) || revival_active()) undo_save(&s_undo_gun, g_cpu.A[3] + 0x1F6);
        break;
    case 0x010C80: undo_restore(&s_undo_gun); break;
    /* Start lives, xx3T-AAHL: the immediate of move.w #3,$FFCAC6 at $F3E8. */
    case 0x00F3F0:
        if (val(CH_START_LIVES)) m68k_write16(0xFFCAC6, s_lives_values[val(CH_START_LIVES)]);
        break;
    /* Start mission, xx3T-AAHW: the immediate of move.w #1,$FFCB36 at $F3F0. */
    case 0x00F3F8:
        if (val(CH_START_MISSION)) m68k_write16(0xFFCB36, s_mission_values[val(CH_START_MISSION)]);
        break;
    /* Mines everywhere, AVGA-AAG0: subi.w #$1E,d4 becomes ori.b #$1E,d4.
     * Pick the d4 for which the subi leaves the ori's result and flags
     * (BLE follows: ori.b sets N from bit 7 and never Z). */
    case 0x004CD6:
        if (val(CH_MINES)) {
            /* d4 = moveq #0 + move.b, so its word is the byte. */
            uint32_t d4 = g_cpu.D[4], low = (d4 & 0xFFu) | 0x1Eu;
            uint32_t want = (low & 0x80u) ? 0x1Eu : low + 0x1Eu;   /* result 0 -> BLE taken */
            g_cpu.D[4] = (d4 & 0xFFFF0000u) | want;
        }
        break;
    }
    return 0;   /* always run the original instruction */
}

/* ------------------------------------------------------------------ */
/* Frame hooks                                                          */

void btech_cheats_post_reset(void) {
    s_rom_ready = 1;
    sync_rom_patches();
}

/* Take every cheat ROM patch out, so the original bytes are in g_rom (before
 * Operation REVIVAL changes them); btech_cheats_post_reset puts them back. */
void btech_cheats_rom_release(void) {
    if (!s_rom_ready) return;
    for (int i = s_custom_rom_count - 1; i >= 0; --i) rom_patch_apply(&s_custom_rom[i], 0);
    for (int i = CH_COUNT - 1; i >= 0; --i)
        if (s_rom_patches[i].addr) rom_patch_apply(&s_rom_patches[i], 0);
}

int btech_cheats_any(void) {
    for (int i = 0; i < CH_COUNT; ++i) if (val(i)) return 1;
    return 0;
}

void btech_cheats_frame(void) {
    if (s_value[CH_CUSTOM] && !s_custom_loaded_for) {
        load_custom_codes(s_txt_path);
        s_custom_loaded_for = 1;
        sync_rom_patches();
    } else if (!s_value[CH_CUSTOM]) {
        s_custom_loaded_for = 0;
    }
    if (val(CH_PAR_TIME)) m68k_write16(0xFFCAFC, 0x09FF);
    if (val(CH_PAR_ENERGY)) { m68k_write16(0xFFD43E, 0); m68k_write16(0xFFD424, 0); }
    if (val(CH_PAR_LESS_DAMAGE)) m68k_write16(0xFFD424, 0);
    if (val(CH_PAR_WEAPON_A)) m68k_write16(0xFFD45A, 0x0063);
    if (val(CH_PAR_WEAPON_B)) m68k_write16(0xFFD45C, 0x03E7);
    if (val(CH_PAR_WEAPON_C)) m68k_write16(0xFFD45E, 0x03E7);
    if (val(CH_PAR_AMMO_FLAG)) m68k_write8(0xFFCAC3, 0x01);
    if (s_value[CH_CUSTOM])
        for (int i = 0; i < s_custom_ram_count; ++i) {
            if (s_custom_ram[i].word) m68k_write16(s_custom_ram[i].addr, s_custom_ram[i].value);
            else m68k_write8(s_custom_ram[i].addr, (uint8_t)s_custom_ram[i].value);
        }
}
