#include "curvature.h"
#include "peripherals.h"
#include "bezels.h"
#include "version.h"
#include "notifications.h"
#include <SDL2/SDL.h>
#include <stdint.h>
#include <whb/log.h>

#include "shared.h"
#include "video.h"
#include "ntsc_filters.h"
#include "video_effects.h"

static SDL_Window *window = NULL;
static SDL_Renderer *renderer = NULL;
static SDL_Texture *texture = NULL;

static int texture_width = 0;
static int texture_height = 0;
static int native_width = 0;
static int native_height = 0;
static int frame_valid = 0;

int wiiu_video_init(void)
{
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "0");

    window = SDL_CreateWindow(
        APP_DISPLAY_NAME,
        SDL_WINDOWPOS_UNDEFINED,
        SDL_WINDOWPOS_UNDEFINED,
        854,
        480,
        SDL_WINDOW_SHOWN
    );

    if (!window)
    {
        WHBLogPrintf("Window error: %s", SDL_GetError());
        return 0;
    }

    renderer = SDL_CreateRenderer(
        window,
        -1,
        SDL_RENDERER_ACCELERATED |
        SDL_RENDERER_PRESENTVSYNC
    );

    if (!renderer)
    {
        WHBLogPrintf("Renderer error: %s", SDL_GetError());
        return 0;
    }

    SDL_RendererInfo info;

    if (SDL_GetRendererInfo(renderer, &info) == 0)
    {
        WHBLogPrintf("Renderer: %s", info.name);
    }

    if (SDL_RenderSetLogicalSize(renderer, 854, 480) != 0)
    {
        WHBLogPrintf("Logical size error: %s", SDL_GetError());
        return 0;
    }

    return 1;
}

static int video_draw_frame(void)
{
    int src_x = 0;
    int src_y = 0;
    int src_w = wiiu_ntsc_width(
        bitmap.viewport.w + 2 * bitmap.viewport.x);
    int src_h = bitmap.viewport.h + 2 * bitmap.viewport.y;

    if (!bitmap.data ||
        src_w <= 0 || src_h <= 0 ||
        src_x < 0 || src_y < 0 ||
        src_x + src_w > bitmap.width ||
        src_y + src_h > bitmap.height)
    {
        return 1;
    }

    frame_valid = 0;

    /* Recreate texture when game resolution changes */
    if (!texture ||
        texture_width != src_w ||
        texture_height != src_h)
    {
        if (texture)
        {
            SDL_DestroyTexture(texture);
            texture = NULL;
        }

        texture = SDL_CreateTexture(
            renderer,
            SDL_PIXELFORMAT_RGB565,
            SDL_TEXTUREACCESS_STREAMING,
            src_w,
            src_h
        );

        if (!texture)
        {
            WHBLogPrintf("Texture error: %s", SDL_GetError());
            return 0;
        }

        texture_width = src_w;
        texture_height = src_h;

        WHBLogPrintf("Texture: %d x %d", src_w, src_h);
    }

    const uint8_t *pixels =
        bitmap.data +
        src_y * bitmap.pitch +
        src_x * sizeof(uint16_t);

    if (SDL_UpdateTexture(
            texture,
            NULL,
            pixels,
            bitmap.pitch) != 0)
    {
        WHBLogPrintf("Update error: %s", SDL_GetError());
        return 0;
    }

    native_width = bitmap.viewport.w + 2 * bitmap.viewport.x;
    native_height = src_h;
    frame_valid = 1;
    return 1;
}

static int video_draw_scene(void)
{
    if (!texture || !frame_valid) return 0;

    int rw = 4, rh = 3;

    if (video_effects.aspect == ASPECT_PIXEL)
    {
        rw = native_width;
        rh = native_height;
    }
    else if (video_effects.aspect == ASPECT_16_9)
    {
        rw = 16;
        rh = 9;
    }
    else if (video_effects.aspect == ASPECT_AUTO &&
             system_hw == SYSTEM_GG && !config.gg_extra)
    {
        rw = 10;
        rh = 9;
    }

    int margin = video_effects.bezel == BEZEL_NONE
        ? 0 : 30;
    int max_w = 854 - 2 * margin;
    int h = 480 - 2 * margin;
    if (h * rw / rh > max_w)
        h = max_w * rh / rw;

    if (video_effects.integer_scaling)
    {
        int factor = h / native_height;
        if (factor >= 1)
            h = factor * native_height;
    }

    int w = h * rw / rh;
    SDL_Rect destination = {
        (854 - w) / 2, (480 - h) / 2, w, h
    };

    SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
    SDL_RenderClear(renderer);

    if (!wiiu_bezels_draw(renderer, &destination))
    {
        video_effects.bezel = BEZEL_NONE;
        wiiu_bezels_shutdown();
        wiiu_osd_push(OSD_ERROR, "Bezel disabled");
    }

    SDL_ScaleMode scale = video_effects.linear
        ? SDL_ScaleModeLinear : SDL_ScaleModeNearest;
    SDL_ScaleMode current_scale;

    if (SDL_GetTextureScaleMode(texture, &current_scale) != 0)
        return 0;

    if (current_scale != scale &&
        SDL_SetTextureScaleMode(texture, scale) != 0)
        return 0;

    peripheral_view(destination.x,destination.y,destination.w,destination.h,video_effects.curvature);
    if (wiiu_curvature_draw(renderer, texture, &destination) != 0)
    {
        WHBLogPrintf("Render error: %s", SDL_GetError());
        return 0;
    }

    if (!wiiu_video_effects_draw(renderer, &destination,
            native_width, native_height))
    {
        WHBLogPrintf("Video effects error: %s", SDL_GetError());
        video_effects.scanlines = 0;
        video_effects.mask = MASK_NONE;
        wiiu_video_effects_shutdown();
        wiiu_osd_push(OSD_ERROR, "Video effects disabled");
    }



    return 1;
}

int wiiu_video_draw(void)
{
    if (!video_draw_frame()) return 0;
    if (!video_draw_scene()) return 0;

    peripheral_draw();
    wiiu_osd_draw(renderer);
    SDL_RenderPresent(renderer);
    return 1;
}

int wiiu_video_draw_preview(void)
{
    return video_draw_scene();
}

void wiiu_video_shutdown(void)
{
    wiiu_bezels_shutdown();
    wiiu_video_effects_shutdown();
    wiiu_ntsc_shutdown();

    if (texture)
    {
        SDL_DestroyTexture(texture);
        texture = NULL;
    }

    if (renderer)
    {
        SDL_DestroyRenderer(renderer);
        renderer = NULL;
    }

    if (window)
    {
        SDL_DestroyWindow(window);
        window = NULL;
    }

    texture_width = 0;
    texture_height = 0;
    frame_valid = 0;
}

SDL_Renderer *wiiu_video_get_renderer(void)
{
    return renderer;
}
