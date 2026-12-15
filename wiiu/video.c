#include "notifications.h"
#include <SDL2/SDL.h>
#include <stdint.h>
#include <whb/log.h>

#include "shared.h"
#include "video.h"

static SDL_Window *window = NULL;
static SDL_Renderer *renderer = NULL;
static SDL_Texture *texture = NULL;

static int texture_width = 0;
static int texture_height = 0;

int wiiu_video_init(void)
{
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "0");

    window = SDL_CreateWindow(
        "Genesis Plus GX Aroma",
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

    if (SDL_RenderSetLogicalSize(renderer, 640, 480) != 0)
    {
        WHBLogPrintf("Logical size error: %s", SDL_GetError());
        return 0;
    }

    return 1;
}

int wiiu_video_draw(void)
{
    int src_x = 0;
    int src_y = 0;
    int src_w = bitmap.viewport.w + 2 * bitmap.viewport.x;
    int src_h = bitmap.viewport.h + 2 * bitmap.viewport.y;

    if (!bitmap.data ||
        src_w <= 0 || src_h <= 0 ||
        src_x < 0 || src_y < 0 ||
        src_x + src_w > bitmap.width ||
        src_y + src_h > bitmap.height)
    {
        return 1;
    }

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

    SDL_Rect destination = {0, 0, 640, 480};

    if ((system_hw == SYSTEM_GG) && !config.gg_extra)
    {
        destination.w = (480 * 160) / 144;
        destination.x = (640 - destination.w) / 2;
    }

    SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
    SDL_RenderClear(renderer);

    if (SDL_RenderCopy(
            renderer,
            texture,
            NULL,
            &destination) != 0)
    {
        WHBLogPrintf("Render error: %s", SDL_GetError());
        return 0;
    }

    wiiu_osd_draw(renderer);
    SDL_RenderPresent(renderer);

    return 1;
}

void wiiu_video_shutdown(void)
{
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
}

SDL_Renderer *wiiu_video_get_renderer(void)
{
    return renderer;
}
