/* Operation REVIVAL (romhacking.net hack #4240, by Vikfield): optional.
 *
 * The hack is an IPS patch. Nearly all of it is data the recompiled code
 * reads from the ROM image at run time: weapon names, descriptions and
 * stats ($08F35B-$08F43C), graphics, the title text and the header
 * checksum. Applying those bytes to the runner's ROM image, g_rom, gives the
 * hack's data. Its only two code changes are the Game Genie patches the
 * Cheats menu already reproduces with instruction hooks:
 *   $010C7A 377C -> 6004  arms don't blow off when overheating
 *   $01EC1C D96B -> 6002  objects (lava, spikes, mines) do no lasting damage
 * so with the hack on, those two hooks are forced on as well.
 *
 * The patch is not part of this project: the player puts the hack's own
 * .ips next to the game. Only versions checked against this ROM are used
 * (v1.2 today, recognised by the .ips file's CRC-32).
 *
 * The setting is kept in mods.ini and applies at the next reset or start,
 * when the game reads its tables fresh. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "genesis_runtime.h"
#include "recomp_runtime_ui.h"
#include "revival.h"
#include "save_file.h"
#include "cheats.h"

#define ROM_SIZE 0x200000u

/* CRC-32 of "BattleTech - Operation REVIVAL v1.2.ips" (SHA-256 6e1533fb...aa3d35).
 * Checked against this ROM when added: every record is data except the two
 * code branches below. Another version needs the same check first. */
#define K_V12_CRC 0xFAF1D4EAu

static const char *const k_names[] = {
    "revival.ips",
    "BattleTech - Operation REVIVAL v1.2.ips",
};

/* The hack's two code changes, done by the cheat hooks instead. */
static const uint32_t k_code_patches[] = {0x010C7A, 0x01EC1C};

enum { RV_ENABLED, RV_COUNT };
static int s_value[RV_COUNT];
static char s_label[160] = "Operation REVIVAL";
static RecompRuntimeUiItem s_items[RV_COUNT] = {
    [RV_ENABLED] = {"mods.revival", "Mods", s_label,
        "Vikfield's Operation REVIVAL v1.2 (romhacking.net hack #4240): reworked weapons, "
        "faster projectiles, more ammo, no lasting damage from lava/spikes/mines, arms that don't "
        "blow off, new sprites. Put the hack's .ips (named revival.ips or as downloaded) next to the game. "
        "Takes effect at the next reset.",
        RECOMP_RUNTIME_UI_BOOL, 0, 1, 1, NULL, 0, NULL},
};

static char s_dirs[2][1024];         /* game folder, settings folder */
static uint8_t *s_patched;           /* the hacked bytes, ROM-sized; NULL = no valid patch */
static uint8_t *s_original;          /* the original bytes where the patch differs */
static int s_active;                 /* the patch is in g_rom now */
static char s_status[96] = "patch file not found";

/* ------------------------------------------------------------------ */

static uint32_t crc32_of(const uint8_t *p, size_t n)
{
    uint32_t c = 0xFFFFFFFFu;
    for (size_t i = 0; i < n; ++i) {
        c ^= p[i];
        for (int k = 0; k < 8; ++k) c = (c >> 1) ^ (0xEDB88320u & (0u - (c & 1u)));
    }
    return ~c;
}

static uint8_t *read_all(const char *path, size_t *size)
{
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    uint8_t *buf = NULL;
    size_t cap = 0, n = 0;
    for (;;) {
        if (n == cap) {
            if (cap > (8u << 20)) { free(buf); fclose(f); return NULL; }   /* not an IPS this size */
            cap = cap ? cap * 2 : 65536;
            uint8_t *grown = realloc(buf, cap);
            if (!grown) { free(buf); fclose(f); return NULL; }
            buf = grown;
        }
        size_t got = fread(buf + n, 1, cap - n, f);
        n += got;
        if (got == 0) break;
    }
    fclose(f);
    *size = n;
    return buf;
}

static int is_code_patch(uint32_t a)
{
    for (size_t i = 0; i < sizeof k_code_patches / sizeof k_code_patches[0]; ++i)
        if (a == k_code_patches[i] || a == k_code_patches[i] + 1) return 1;
    return 0;
}

/* Build s_patched from an IPS. 0 if it doesn't fit this ROM. */
static int apply_ips(const uint8_t *ips, size_t n, const uint8_t *rom, uint8_t *out)
{
    if (n < 8 || memcmp(ips, "PATCH", 5) != 0) return 0;
    memcpy(out, rom, ROM_SIZE);
    size_t i = 5;
    for (;;) {
        if (i + 3 > n) return 0;
        if (!memcmp(ips + i, "EOF", 3)) return 1;
        if (i + 5 > n) return 0;
        uint32_t off = (uint32_t)ips[i] << 16 | (uint32_t)ips[i + 1] << 8 | ips[i + 2];
        uint32_t size = (uint32_t)ips[i + 3] << 8 | ips[i + 4];
        i += 5;
        if (size == 0) {                                   /* run-length record */
            if (i + 3 > n) return 0;
            uint32_t run = (uint32_t)ips[i] << 8 | ips[i + 1];
            if (off + run > ROM_SIZE) return 0;
            memset(out + off, ips[i + 2], run);
            i += 3;
        } else {
            if (i + size > n || off + size > ROM_SIZE) return 0;
            memcpy(out + off, ips + i, size);
            i += size;
        }
    }
}

static void find_patch(void)
{
    free(s_patched); s_patched = NULL;
    free(s_original); s_original = NULL;
    snprintf(s_status, sizeof s_status, "patch file not found");
    for (int d = 0; d < 2; ++d) {
        if (!s_dirs[d][0]) continue;
        for (size_t k = 0; k < sizeof k_names / sizeof k_names[0]; ++k) {
            char path[1200];
            snprintf(path, sizeof path, "%s%s", s_dirs[d], k_names[k]);
            size_t n = 0;
            uint8_t *ips = read_all(path, &n);
            if (!ips) continue;
            uint32_t crc = crc32_of(ips, n);
            if (crc != K_V12_CRC) {
                fprintf(stderr, "[revival] %s: not Operation REVIVAL v1.2 (CRC-32 %08X); ignored\n", path, crc);
                snprintf(s_status, sizeof s_status, "unknown patch version");
                free(ips);
                continue;
            }
            uint8_t *patched = malloc(ROM_SIZE), *original = malloc(ROM_SIZE);
            int ok = patched && original && apply_ips(ips, n, g_rom, patched);
            free(ips);
            if (!ok) {
                fprintf(stderr, "[revival] %s: doesn't fit this ROM; ignored\n", path);
                snprintf(s_status, sizeof s_status, "patch doesn't fit this ROM");
                free(patched); free(original);
                continue;
            }
            /* The two code branches are done by hooks: keep the compiled
             * code's bytes as they are. */
            for (size_t c = 0; c < sizeof k_code_patches / sizeof k_code_patches[0]; ++c)
                memcpy(patched + k_code_patches[c], g_rom + k_code_patches[c], 2);
            memcpy(original, g_rom, ROM_SIZE);
            s_patched = patched;
            s_original = original;
            snprintf(s_status, sizeof s_status, "v1.2");
            fprintf(stderr, "[revival] found %s\n", path);
            return;
        }
    }
}

static void refresh_label(void)
{
    if (s_value[RV_ENABLED] && s_patched && !s_active)
        snprintf(s_label, sizeof s_label, "Operation REVIVAL (reset to apply)");
    else if (!s_value[RV_ENABLED] && s_active)
        snprintf(s_label, sizeof s_label, "Operation REVIVAL (reset to remove)");
    else if (s_patched)
        snprintf(s_label, sizeof s_label, "Operation REVIVAL (%s)", s_status);
    else
        snprintf(s_label, sizeof s_label, "Operation REVIVAL: %s", s_status);
}

/* ------------------------------------------------------------------ */

void revival_set_dirs(const char *game_dir, const char *settings_dir)
{
    snprintf(s_dirs[0], sizeof s_dirs[0], "%s", game_dir ? game_dir : "");
    snprintf(s_dirs[1], sizeof s_dirs[1], "%s", settings_dir ? settings_dir : "");
    if (!strcmp(s_dirs[0], s_dirs[1])) s_dirs[1][0] = 0;
    /* The patch is read and checked at the first reset; until then just
     * say whether a file is there. */
    for (int d = 0; d < 2; ++d)
        for (size_t k = 0; k < sizeof k_names / sizeof k_names[0]; ++k) {
            char path[1200];
            if (!s_dirs[d][0]) continue;
            snprintf(path, sizeof path, "%s%s", s_dirs[d], k_names[k]);
            FILE *f = fopen(path, "rb");
            if (f) { fclose(f); snprintf(s_status, sizeof s_status, "patch file found"); return; }
        }
}

static void put_in_rom(int want);
int revival_active(void) { return s_active; }

int revival_post_reset_before_cheats(void)
{
    /* The first reset: g_rom is the verified original now. */
    static int looked;
    if (!looked) { looked = 1; find_patch(); }
    int want = s_value[RV_ENABLED] && s_patched;
    if (want == s_active) { refresh_label(); return 0; }
    put_in_rom(want);
    return 1;
}

static void put_in_rom(int want)
{
    for (uint32_t a = 0; a < ROM_SIZE; ++a) {
        if (s_patched[a] == s_original[a] || is_code_patch(a)) continue;
        g_rom[a] = want ? s_patched[a] : s_original[a];
    }
    s_active = want;
    fprintf(stderr, "[revival] Operation REVIVAL %s\n", want ? "on" : "off");
    refresh_label();
}

int revival_restore_state(int active)
{
    active = active != 0;
    if (active == s_active) return 1;
    if (active && !s_patched) {
        fprintf(stderr, "[revival] this state was made with Operation REVIVAL on, but its patch "
                "file isn't loaded; the game data won't match\n");
        return 0;
    }
    if (!s_patched) return 1;
    btech_cheats_rom_release();
    put_in_rom(active);
    btech_cheats_post_reset();
    return 1;
}

size_t revival_ui_items(const RecompRuntimeUiItem **items)
{
    refresh_label();
    *items = s_items;
    return RV_COUNT;
}

static int find_key(const char *key)
{
    for (int i = 0; i < RV_COUNT; ++i) if (!strcmp(key, s_items[i].key)) return i;
    return -1;
}

int revival_ui_get(const char *key, int *out)
{
    int i = find_key(key);
    if (i < 0) return 0;
    refresh_label();
    *out = s_value[i];
    return 1;
}

int revival_ui_set(const char *key, int v, int *accepted)
{
    int i = find_key(key);
    if (i < 0) return 0;
    *accepted = 1;
    s_value[i] = v != 0;
    refresh_label();
    return 1;
}

void revival_ui_load(const char *path)
{
    FILE *f = fopen(path, "r");
    if (!f) return;
    char line[256];
    while (fgets(line, sizeof line, f)) {
        char key[96]; int v;
        if (sscanf(line, " %95[^= ] = %d", key, &v) == 2) {
            int i = find_key(key);
            if (i >= 0) s_value[i] = v != 0;
        }
    }
    fclose(f);
}

int revival_ui_save(const char *path)
{
    FILE *f = save_file_begin(path);
    if (!f) return 0;
    fprintf(f, "# Optional ROM hacks (Esc > Mods). 0 = off.\n");
    for (int i = 0; i < RV_COUNT; ++i) fprintf(f, "%s = %d\n", s_items[i].key, s_value[i]);
    return save_file_end(f, path);
}
