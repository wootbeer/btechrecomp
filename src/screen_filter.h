/* Screen filters for the final picture: CRT, Scanlines, LCD and Bloom, run on
 * the CPU (the SDL renderer has no shaders) at 2x-5x and drawn with linear
 * scaling. Called from the engine via lib-patches/segagenesisrecomp/. */
#pragma once

#include <stdint.h>
#include <SDL.h>

#ifdef __cplusplus
extern "C" {
#endif

enum {
    SCREEN_FILTER_OFF = 0,
    SCREEN_FILTER_CRT = 1,       /* Timothy Lottes' CRT shader, flat */
    SCREEN_FILTER_SCANLINES = 2, /* dark gaps between the lines, nothing else */
    SCREEN_FILTER_LCD = 3,       /* LCD3x, a handheld LCD grid */
    SCREEN_FILTER_COUNT
};

/* Settings in <exe folder>/video-filters.ini (the engine rewrites
 * settings.ini from its own fields, so they cannot live there). */
void screen_filter_load(const char *path);
int  screen_filter_save(const char *path);

int  screen_filter_mode(void);
void screen_filter_set_mode(int mode);
int  screen_filter_bloom(void);
void screen_filter_set_bloom(int on);

/* Draw `pixels` (ARGB8888, `w` x `h`, `stride` pixels per row) filtered over
 * the renderer's current viewport. Returns 0 when no filter is on, or on any
 * failure; the caller then draws its own unfiltered texture. */
int screen_filter_draw(SDL_Renderer *renderer, const uint32_t *pixels,
                       int w, int h, int stride);

/* Frees the filter's texture and buffers (renderer teardown). */
void screen_filter_shutdown(void);

#ifdef __cplusplus
}
#endif
