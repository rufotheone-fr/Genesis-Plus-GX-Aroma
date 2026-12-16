#include "curvature.h"
#include "video_effects.h"
#include <stdlib.h>
#include <math.h>

video_effects_t video_effects = {0, 0, MASK_NONE, 25, ASPECT_AUTO, 0, BEZEL_NONE, 0};

static SDL_Texture *overlay;
static int old_w, old_h, old_sw, old_sh;
static int old_scan, old_mask, old_intensity;

void wiiu_video_effects_shutdown(void)
{
    if (overlay) SDL_DestroyTexture(overlay);
    overlay = NULL;
}

static void effect_pixel(Uint8 *p,
    int x, int y, int w, int h, int sw, int sh)
{
    int r = 255, g = 255, b = 255;
    int dim = 255 - video_effects.mask_intensity * 255 / 100;

    if (video_effects.mask == MASK_APERTURE ||
        video_effects.mask == MASK_SHADOW)
    {
        int shift = video_effects.mask == MASK_SHADOW
            ? (y / 2) % 3 : 0;
        int channel = (x + shift) % 3;
        r = channel == 0 ? 255 : dim;
        g = channel == 1 ? 255 : dim;
        b = channel == 2 ? 255 : dim;
    }
    else if (video_effects.mask == MASK_LCD)
    {
        if ((x * sw) % w < sw || (y * sh) % h < sh)
            r = g = b = dim;
    }

    if (video_effects.scanlines > 0)
    {
        const double pi = 3.141592653589793;
        double step = (double)sh / h;
        double phase = (y + 0.5) * step;
        double t = pi * step;
        double weight = 0.5 + 0.5 *
            cos(2.0 * pi * phase) * sin(t) / t;
        int light = 255 - (int)(weight *
            video_effects.scanlines * 2.55 + 0.5);
        r = r * light / 255;
        g = g * light / 255;
        b = b * light / 255;
    }

    p[0] = r;
    p[1] = g;
    p[2] = b;
    p[3] = 255;
}

static int build_overlay(SDL_Renderer *renderer,
    int w, int h, int sw, int sh)
{
    wiiu_video_effects_shutdown();

    SDL_Surface *surface = SDL_CreateRGBSurfaceWithFormat(
        0, w, h, 32, SDL_PIXELFORMAT_RGBA32);

    if (!surface) return 0;

    if (SDL_LockSurface(surface) != 0)
    {
        SDL_FreeSurface(surface);
        return 0;
    }

    for (int y = 0; y < h; y++)
    {
        Uint8 *row = (Uint8 *)surface->pixels + y * surface->pitch;
        for (int x = 0; x < w; x++)
            effect_pixel(row + x * 4, x, y, w, h, sw, sh);
    }

    SDL_UnlockSurface(surface);
    overlay = SDL_CreateTextureFromSurface(renderer, surface);
    SDL_FreeSurface(surface);

    if (!overlay) return 0;

    if (SDL_SetTextureBlendMode(overlay, SDL_BLENDMODE_MOD) != 0 ||
        SDL_SetTextureScaleMode(overlay, SDL_ScaleModeNearest) != 0)
    {
        wiiu_video_effects_shutdown();
        return 0;
    }

    return 1;
}

int wiiu_video_effects_draw(SDL_Renderer *renderer,
    const SDL_Rect *dst, int sw, int sh)
{
    if (!video_effects.scanlines &&
        (video_effects.mask == MASK_NONE ||
         !video_effects.mask_intensity))
        return 1;

    if (!dst || dst->w <= 0 || dst->h <= 0 ||
        sw <= 0 || sh <= 0)
        return 0;

    if (!overlay ||
        old_w != dst->w || old_h != dst->h ||
        old_sw != sw || old_sh != sh ||
        old_scan != video_effects.scanlines ||
        old_mask != video_effects.mask ||
        old_intensity != video_effects.mask_intensity)
    {
        if (!build_overlay(renderer, dst->w, dst->h, sw, sh))
            return 0;

        old_w = dst->w;
        old_h = dst->h;
        old_sw = sw;
        old_sh = sh;
        old_scan = video_effects.scanlines;
        old_mask = video_effects.mask;
        old_intensity = video_effects.mask_intensity;
    }

    return wiiu_curvature_draw(renderer, overlay, dst) == 0;
}
