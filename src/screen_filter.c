/* Screen filters: see screen_filter.h.
 *
 * CRT follows Timothy Lottes' PUBLIC DOMAIN CRT shader (libretro crt-lottes):
 * gaussian scanlines and pixels in linear light with an aperture-grille mask,
 * flat (no tube curve). LCD follows LCD3x by Gigaherz (PUBLIC DOMAIN, libretro
 * lcd3x). The same three filters as btgarecomp's RT64 ones, done on the CPU at
 * an integer scale k:
 *
 * - Scanlines and LCD (and Bloom alone) depend only on the source pixel and
 *   its position within its k x k block, so each output channel is one lookup
 *   in a table built when the scale or mode changes.
 * - CRT mixes three source pixels across and three lines down, with weights
 *   that again depend only on the position within the block: a horizontal
 *   pass per source line, then each output row mixes three of those rows.
 *   Planar float rows, so the compiler vectorizes it (built at -O3).
 * - Bloom is a gaussian blur at the source resolution, added to the picture
 *   in linear light before the filter, so the glow also takes the scanlines
 *   and mask (as in the shader, where bloom is added before the mask).
 * - The passes run on up to three worker threads, split by rows.
 */
#include "screen_filter.h"
#include "save_file.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_SCALE 5
#define MIN_SCALE 2

static int s_mode = SCREEN_FILTER_OFF;
static int s_bloom = 0;

/* --- settings ------------------------------------------------------------ */

void screen_filter_load(const char *path)
{
    FILE *f = fopen(path, "r");
    if (!f) return;
    char line[128];
    while (fgets(line, sizeof line, f)) {
        int v;
        if (sscanf(line, " screen_filter = %d", &v) == 1)
            s_mode = v >= 0 && v < SCREEN_FILTER_COUNT ? v : SCREEN_FILTER_OFF;
        else if (sscanf(line, " bloom = %d", &v) == 1)
            s_bloom = v != 0;
    }
    fclose(f);
}

int screen_filter_save(const char *path)
{
    FILE *f = save_file_begin(path);
    if (!f) return 0;
    fprintf(f, "# Screen filters (Esc menu, Video). 0 off, 1 CRT, 2 Scanlines, 3 LCD.\n");
    fprintf(f, "screen_filter = %d\n", s_mode);
    fprintf(f, "bloom = %d\n", s_bloom);
    return save_file_end(f, path);
}

int  screen_filter_mode(void) { return s_mode; }
void screen_filter_set_mode(int mode)
{
    s_mode = mode >= 0 && mode < SCREEN_FILTER_COUNT ? mode : SCREEN_FILTER_OFF;
}
int  screen_filter_bloom(void) { return s_bloom; }
void screen_filter_set_bloom(int on) { s_bloom = on != 0; }

/* --- constants ----------------------------------------------------------- */

/* CRT: Lottes' hardPix -3, hardScan -8, mask 0.5 / 1.5. The scanline and mask
 * darkening is made up with a brightness boost, as the shader's settings do. */
static const float kHardPix = -3.0f, kHardScan = -8.0f;
static const float kMaskDark = 0.5f, kMaskLight = 1.5f, kCrtBoost = 1.35f;
static const float kBloomAmount = 0.15f;
static const float kPi = 3.14159265f;

/* --- buffers and tables -------------------------------------------------- */

static SDL_Renderer *s_renderer;
static SDL_Texture *s_texture;
static int s_tex_w, s_tex_h;

typedef struct { void *p; size_t cap; } Buf;
static Buf b_out;            /* uint32 ow * oh */
static Buf b_src8;           /* uint32 w * h: source with bloom, LUT modes */
static Buf b_lin[3];         /* float w * h, linear source planes */
static Buf b_tmp[3];         /* float w * h, bloom horizontal pass */
static Buf b_hrow[3];        /* float h * ow, CRT horizontal pass */
static Buf b_col;            /* int ow: source column of each output column */
static Buf b_mask[3];        /* float ow: CRT aperture grille per channel */

static float s_lin[256];
static uint8_t s_enc[4096];
static int s_tables_ready;

/* Per scale and mode. */
static int s_cfg_w = -1, s_cfg_k = -1, s_cfg_mode = -1;
static uint8_t s_lut[MAX_SCALE * MAX_SCALE * 3][256]; /* LUT modes */
static float s_hw[MAX_SCALE][3];  /* CRT horizontal weights per sub-column */
static float s_vw[MAX_SCALE][3];  /* CRT vertical weights per sub-row */

static void *grow(Buf *b, size_t bytes)
{
    if (bytes > b->cap) {
        void *n = realloc(b->p, bytes);
        if (!n) return NULL;
        b->p = n; b->cap = bytes;
    }
    return b->p;
}

static inline int clampi(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }

static inline uint8_t encode(float v)
{
    float i = v * 4095.0f + 0.5f;
    i = i < 0.0f ? 0.0f : i > 4095.0f ? 4095.0f : i;
    return s_enc[(int)i];
}

static void init_tables(void)
{
    if (s_tables_ready) return;
    for (int i = 0; i < 256; ++i) s_lin[i] = powf(i / 255.0f, 2.2f);
    for (int i = 0; i < 4096; ++i) s_enc[i] = (uint8_t)(powf(i / 4095.0f, 1.0f / 2.2f) * 255.0f + 0.5f);
    s_tables_ready = 1;
}

static void configure(int w, int k, int mode)
{
    if (w == s_cfg_w && k == s_cfg_k && mode == s_cfg_mode) return;
    int ow = w * k;
    int *col = (int *)b_col.p;
    for (int ox = 0; ox < ow; ++ox) col[ox] = ox / k;
    for (int c = 0; c < 3; ++c) {
        float *m = (float *)b_mask[c].p;
        for (int ox = 0; ox < ow; ++ox) m[ox] = ox % 3 == c ? kMaskLight : kMaskDark;
    }
    for (int s = 0; s < k; ++s) {
        float d0 = (s + 0.5f) / k - 0.5f; /* offset from the pixel's centre */
        float sum = 0.0f;
        for (int o = -1; o <= 1; ++o) {
            float d = (float)o - d0;
            s_hw[s][o + 1] = exp2f(kHardPix * d * d);
            s_vw[s][o + 1] = exp2f(kHardScan * d * d) * kCrtBoost;
            sum += s_hw[s][o + 1];
        }
        for (int i = 0; i < 3; ++i) s_hw[s][i] /= sum;
    }
    if (mode != SCREEN_FILTER_CRT) {
        const float off[3] = { kPi * 0.5f, kPi * (0.5f - 2.0f / 3.0f), kPi * (0.5f - 4.0f / 3.0f) };
        for (int sy = 0; sy < k; ++sy) {
            float yf = 1.0f;
            if (mode == SCREEN_FILTER_SCANLINES)
                /* The last sub-row of each line is the gap; from 4x the first
                 * is slightly dimmed too, for a rounder line. */
                yf = sy == k - 1 ? 0.45f : (k >= 4 && sy == 0) ? 0.9f : 1.0f;
            else if (mode == SCREEN_FILTER_LCD)
                yf = (16.0f + sinf((sy + 0.5f) / k * 2.0f * kPi)) / 17.0f;
            for (int sx = 0; sx < k; ++sx)
                for (int c = 0; c < 3; ++c) {
                    float xf = mode == SCREEN_FILTER_LCD
                        ? (4.0f + sinf((sx + 0.5f) / k * 2.0f * kPi + off[c])) / 5.0f : 1.0f;
                    uint8_t *t = s_lut[(sy * k + sx) * 3 + c];
                    /* As in the shaders, the factors scale the encoded value. */
                    for (int v = 0; v < 256; ++v) {
                        float o = v * yf * xf + 0.5f;
                        t[v] = (uint8_t)(o > 255.0f ? 255.0f : o);
                    }
                }
        }
    }
    s_cfg_w = w; s_cfg_k = k; s_cfg_mode = mode;
}

/* --- worker threads ------------------------------------------------------ */

#define MAX_WORKERS 3
typedef void (*JobFn)(int begin, int end);
static SDL_Thread *s_thread[MAX_WORKERS];
static SDL_sem *s_go[MAX_WORKERS], *s_done;
static int s_workers = -1;
static JobFn s_job;
static int s_job_n;
static SDL_atomic_t s_quit;

static void job_part(int part, int parts, int *b, int *e)
{
    *b = (int)((long long)s_job_n * part / parts);
    *e = (int)((long long)s_job_n * (part + 1) / parts);
}

static int worker_main(void *arg)
{
    int index = (int)(intptr_t)arg;
    for (;;) {
        SDL_SemWait(s_go[index]);
        if (SDL_AtomicGet(&s_quit)) return 0;
        int b, e;
        job_part(index + 1, s_workers + 1, &b, &e);
        s_job(b, e);
        SDL_SemPost(s_done);
    }
}

static void start_workers(void)
{
    if (s_workers >= 0) return;
    s_workers = 0;
    int want = SDL_GetCPUCount() - 2; /* leave the game and audio threads a core each */
    if (want > MAX_WORKERS) want = MAX_WORKERS;
    if (want <= 0 || !(s_done = SDL_CreateSemaphore(0))) return;
    SDL_AtomicSet(&s_quit, 0);
    for (int i = 0; i < want; ++i) {
        if (!(s_go[i] = SDL_CreateSemaphore(0))) break;
        s_thread[i] = SDL_CreateThread(worker_main, "screen_filter", (void *)(intptr_t)i);
        if (!s_thread[i]) { SDL_DestroySemaphore(s_go[i]); s_go[i] = NULL; break; }
        ++s_workers;
    }
}

static void parallel(JobFn fn, int n)
{
    if (n <= 0) return;
    if (s_workers <= 0 || n < 8) { fn(0, n); return; }
    s_job = fn; s_job_n = n;
    for (int i = 0; i < s_workers; ++i) SDL_SemPost(s_go[i]);
    int b, e;
    job_part(0, s_workers + 1, &b, &e);
    fn(b, e);
    for (int i = 0; i < s_workers; ++i) SDL_SemWait(s_done);
}

/* --- passes -------------------------------------------------------------- */

static struct {
    const uint32_t *pixels;
    int w, h, stride, k, ow, oh, mode, bloom;
} F;

static const float kBlur[9] = { 0.0276f, 0.0663f, 0.1238f, 0.1802f, 0.2042f,
                                0.1802f, 0.1238f, 0.0663f, 0.0276f };

/* Source rows: linear planes, and the bloom's horizontal blur. */
static void pass_linear(int y0, int y1)
{
    int w = F.w;
    float *p[3] = { (float *)b_lin[0].p, (float *)b_lin[1].p, (float *)b_lin[2].p };
    for (int y = y0; y < y1; ++y) {
        const uint32_t *row = F.pixels + (size_t)y * F.stride;
        size_t o = (size_t)y * w;
        for (int x = 0; x < w; ++x) {
            uint32_t c = row[x];
            p[0][o + x] = s_lin[(c >> 16) & 0xFF];
            p[1][o + x] = s_lin[(c >> 8) & 0xFF];
            p[2][o + x] = s_lin[c & 0xFF];
        }
        if (!F.bloom) continue;
        for (int c = 0; c < 3; ++c) {
            const float *s = p[c] + o;
            float *t = (float *)b_tmp[c].p + o;
            for (int x = 0; x < w; ++x) {
                float acc = 0.0f;
                if (x >= 4 && x < w - 4)
                    for (int i = 0; i < 9; ++i) acc += s[x - 4 + i] * kBlur[i];
                else
                    for (int i = 0; i < 9; ++i) acc += s[clampi(x - 4 + i, 0, w - 1)] * kBlur[i];
                t[x] = acc * kBloomAmount;
            }
        }
    }
}

/* Source rows: add the bloom's vertical blur; then the CRT's horizontal pass,
 * or the 8-bit source the lookup modes read. */
static void pass_source(int y0, int y1)
{
    int w = F.w, h = F.h, k = F.k, ow = F.ow;
    for (int y = y0; y < y1; ++y) {
        size_t o = (size_t)y * w;
        float glow[3][1024];
        if (F.bloom)
            for (int c = 0; c < 3; ++c) {
                const float *src = (const float *)b_lin[c].p + o;
                for (int x = 0; x < w; ++x) glow[c][x] = src[x];
                for (int i = -4; i <= 4; ++i) {
                    const float *t = (const float *)b_tmp[c].p + (size_t)clampi(y + i, 0, h - 1) * w;
                    float g = kBlur[i + 4];
                    for (int x = 0; x < w; ++x) glow[c][x] += t[x] * g;
                }
            }
        if (F.mode == SCREEN_FILTER_CRT) {
            for (int c = 0; c < 3; ++c) {
                const float *s = F.bloom ? glow[c] : (const float *)b_lin[c].p + o;
                float *d = (float *)b_hrow[c].p + (size_t)y * ow;
                for (int x = 0; x < w; ++x) {
                    float l = s[x > 0 ? x - 1 : 0], m = s[x], r = s[x < w - 1 ? x + 1 : x];
                    for (int sx = 0; sx < k; ++sx)
                        d[x * k + sx] = l * s_hw[sx][0] + m * s_hw[sx][1] + r * s_hw[sx][2];
                }
            }
        } else if (F.bloom) {
            uint32_t *d = (uint32_t *)b_src8.p + o;
            for (int x = 0; x < w; ++x)
                d[x] = 0xFF000000u | (uint32_t)encode(glow[0][x]) << 16 |
                       (uint32_t)encode(glow[1][x]) << 8 | encode(glow[2][x]);
        }
    }
}

/* Output rows. */
static void pass_output(int oy0, int oy1)
{
    int k = F.k, ow = F.ow, h = F.h;
    uint32_t *out_all = (uint32_t *)b_out.p;
    const int *col = (const int *)b_col.p;
    const uint32_t *pixels = F.bloom ? (const uint32_t *)b_src8.p : F.pixels;
    int stride = F.bloom ? F.w : F.stride;
    float row[3][MAX_SCALE * 1024];
    for (int oy = oy0; oy < oy1; ++oy) {
        int n = oy / k, sy = oy - n * k;
        uint32_t *out = out_all + (size_t)oy * ow;
        if (F.mode == SCREEN_FILTER_CRT) {
            const float w0 = s_vw[sy][0], w1 = s_vw[sy][1], w2 = s_vw[sy][2];
            int r0 = clampi(n - 1, 0, h - 1), r2 = clampi(n + 1, 0, h - 1);
            for (int c = 0; c < 3; ++c) {
                const float *hr = (const float *)b_hrow[c].p;
                const float *a = hr + (size_t)r0 * ow, *b = hr + (size_t)n * ow, *d = hr + (size_t)r2 * ow;
                /* Aperture grille: this channel is bright on every third column. */
                const float *m = (const float *)b_mask[c].p;
                float *rc = row[c];
                for (int ox = 0; ox < ow; ++ox) rc[ox] = (a[ox] * w0 + b[ox] * w1 + d[ox] * w2) * m[ox];
            }
            for (int ox = 0; ox < ow; ++ox)
                out[ox] = 0xFF000000u | (uint32_t)encode(row[0][ox]) << 16 |
                          (uint32_t)encode(row[1][ox]) << 8 | encode(row[2][ox]);
        } else {
            const uint32_t *src = pixels + (size_t)n * stride;
            const uint8_t (*lut)[256] = &s_lut[sy * k * 3];
            for (int ox = 0; ox < ow; ++ox) {
                uint32_t v = src[col[ox]];
                const uint8_t (*t)[256] = lut + (ox - col[ox] * k) * 3;
                out[ox] = 0xFF000000u | (uint32_t)t[0][(v >> 16) & 0xFF] << 16 |
                          (uint32_t)t[1][(v >> 8) & 0xFF] << 8 | t[2][v & 0xFF];
            }
        }
    }
}

/* --- drawing ------------------------------------------------------------- */

int screen_filter_draw(SDL_Renderer *renderer, const uint32_t *pixels,
                       int w, int h, int stride)
{
    int mode = s_mode, bloom = s_bloom;
    if ((mode == SCREEN_FILTER_OFF && !bloom) || !renderer || !pixels ||
        w <= 0 || h <= 0 || w > 1024)
        return 0;
    init_tables();
    start_workers();

    int pw = 0, ph = 0;
    if (SDL_GetRendererOutputSize(renderer, &pw, &ph) != 0) return 0;
    int k = ph / h < pw / w ? ph / h : pw / w;
    k = clampi(k, MIN_SCALE, MAX_SCALE);
    int ow = w * k, oh = h * k;
    size_t px = (size_t)w * h;

    if (!grow(&b_out, (size_t)ow * oh * 4) || !grow(&b_col, (size_t)ow * sizeof(int)))
        return 0;
    for (int c = 0; c < 3; ++c) {
        if (!grow(&b_mask[c], (size_t)ow * 4)) return 0;
        if ((mode == SCREEN_FILTER_CRT || bloom) && !grow(&b_lin[c], px * 4)) return 0;
        if (mode == SCREEN_FILTER_CRT && !grow(&b_hrow[c], (size_t)h * ow * 4)) return 0;
        if (bloom && !grow(&b_tmp[c], px * 4)) return 0;
    }
    if (bloom && !grow(&b_src8, px * 4)) return 0;
    configure(w, k, mode);

    F.pixels = pixels; F.w = w; F.h = h; F.stride = stride;
    F.k = k; F.ow = ow; F.oh = oh; F.mode = mode; F.bloom = bloom;
    if (mode == SCREEN_FILTER_CRT || bloom) parallel(pass_linear, h);
    if (mode == SCREEN_FILTER_CRT || bloom) parallel(pass_source, h);
    parallel(pass_output, oh);

    if (renderer != s_renderer || !s_texture || s_tex_w != ow || s_tex_h != oh) {
        if (s_texture) SDL_DestroyTexture(s_texture);
        s_texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888,
                                      SDL_TEXTUREACCESS_STREAMING, ow, oh);
        s_renderer = renderer;
        s_tex_w = ow; s_tex_h = oh;
        if (!s_texture) return 0;
        SDL_SetTextureScaleMode(s_texture, SDL_ScaleModeLinear);
    }
    if (SDL_UpdateTexture(s_texture, NULL, b_out.p, ow * (int)sizeof(uint32_t)) != 0) {
        /* A lost device (driver reset) leaves the texture dead: make a new one next frame. */
        SDL_DestroyTexture(s_texture);
        s_texture = NULL;
        return 0;
    }
    return SDL_RenderCopy(renderer, s_texture, NULL, NULL) == 0;
}

void screen_filter_shutdown(void)
{
    if (s_workers > 0) {
        SDL_AtomicSet(&s_quit, 1);
        for (int i = 0; i < s_workers; ++i) SDL_SemPost(s_go[i]);
        for (int i = 0; i < s_workers; ++i) {
            SDL_WaitThread(s_thread[i], NULL);
            SDL_DestroySemaphore(s_go[i]);
            s_thread[i] = NULL; s_go[i] = NULL;
        }
    }
    if (s_done) SDL_DestroySemaphore(s_done);
    s_done = NULL; s_workers = -1;
    if (s_texture) SDL_DestroyTexture(s_texture);
    s_texture = NULL; s_renderer = NULL;
    Buf *all[] = { &b_out, &b_src8, &b_col, &b_mask[0], &b_mask[1], &b_mask[2],
                   &b_lin[0], &b_lin[1], &b_lin[2], &b_tmp[0], &b_tmp[1], &b_tmp[2],
                   &b_hrow[0], &b_hrow[1], &b_hrow[2] };
    for (size_t i = 0; i < sizeof all / sizeof *all; ++i) { free(all[i]->p); all[i]->p = NULL; all[i]->cap = 0; }
    s_cfg_w = s_cfg_k = s_cfg_mode = -1;
}
