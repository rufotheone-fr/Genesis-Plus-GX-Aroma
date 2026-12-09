#include <SDL2/SDL.h>
#include <SDL2/SDL_image.h>
#include <whb/log.h>
#include <stdbool.h>

#include <stdio.h>
#include <string.h>
#include <sys/stat.h>

#include "covers.h"
#include "storage.h"

static bool image_initialized = false;

int wiiu_covers_init(void)
{
    if (image_initialized)
        return 1;

    const SDL_version *version = IMG_Linked_Version();

    WHBLogPrintf(
        "Covers: SDL2_image %d.%d.%d",
        version->major,
        version->minor,
        version->patch
    );

    int requested =
        IMG_INIT_PNG |
        IMG_INIT_JPG |
        IMG_INIT_WEBP;

    int available = IMG_Init(requested);

    image_initialized = true;

    WHBLogPrintf(
        "Covers: PNG support: %s",
        (available & IMG_INIT_PNG) ? "OK" : "Unavailable"
    );

    WHBLogPrintf(
        "Covers: JPEG support: %s",
        (available & IMG_INIT_JPG) ? "OK" : "Unavailable"
    );

    WHBLogPrintf(
        "Covers: WebP support: %s",
        (available & IMG_INIT_WEBP) ? "OK" : "Unavailable"
    );

    if (!(available & IMG_INIT_PNG))
    {
        WHBLogPrintf(
            "Covers: PNG initialization failed: %s",
            IMG_GetError()
        );

        wiiu_covers_shutdown();

        return 0;
    }

    return 1;
}

void wiiu_covers_shutdown(void)
{
    if (image_initialized)
    {
        IMG_Quit();

        image_initialized = false;

        WHBLogPrintf("Covers: SDL2_image shutdown");
    }
}

#include "ui.h"

void wiiu_cover_free(cover_t *cover)
{
    if (!cover)
        return;

    if (cover->texture)
        SDL_DestroyTexture(cover->texture);

    cover->texture = NULL;
    cover->width = 0;
    cover->height = 0;
}

int wiiu_cover_load(
    SDL_Renderer *renderer,
    const char *path,
    cover_t *cover)
{
    if (!renderer || !path || !cover)
        return 0;

    wiiu_cover_free(cover);

    SDL_Surface *surface = IMG_Load(path);

    if (!surface)
    {
        WHBLogPrintf(
            "Cover loading failed: %s (%s)",
            path,
            IMG_GetError()
        );

        return 0;
    }

    cover->width = surface->w;
    cover->height = surface->h;

    cover->texture =
        SDL_CreateTextureFromSurface(renderer, surface);

    SDL_FreeSurface(surface);

    if (!cover->texture)
    {
        WHBLogPrintf(
            "Cover texture failed: %s",
            SDL_GetError()
        );

        wiiu_cover_free(cover);

        return 0;
    }

    SDL_SetTextureScaleMode(
        cover->texture,
        SDL_ScaleModeLinear
    );

    WHBLogPrintf(
        "Cover loaded: %s (%d x %d)",
        path,
        cover->width,
        cover->height
    );

    return 1;
}

int wiiu_cover_draw(
    SDL_Renderer *renderer,
    const cover_t *cover,
    const SDL_Rect *area)
{
    if (!renderer || !cover || !area ||
        !cover->texture ||
        cover->width <= 0 ||
        cover->height <= 0 ||
        area->w <= 0 ||
        area->h <= 0)
    {
        return 0;
    }

    float scale_x =
        (float)area->w / cover->width;

    float scale_y =
        (float)area->h / cover->height;

    float scale =
        scale_x < scale_y ? scale_x : scale_y;

    SDL_Rect destination;

    destination.w = (int)(cover->width * scale);
    destination.h = (int)(cover->height * scale);

    if (destination.w < 1)
        destination.w = 1;

    if (destination.h < 1)
        destination.h = 1;

    destination.x =
        area->x + (area->w - destination.w) / 2;

    destination.y =
        area->y + (area->h - destination.h) / 2;

    return SDL_RenderCopy(
        renderer,
        cover->texture,
        NULL,
        &destination
    ) == 0;
}


/* Find matching cover for a ROM */

int wiiu_cover_find(
    SDL_Renderer *renderer,
    const char *relative_directory,
    const char *rom_name,
    cover_t *cover)
{
    if (!renderer || !relative_directory ||
        !rom_name || !cover)
        return 0;

    wiiu_cover_free(cover);

    if (!image_initialized)
        return 0;

    static const char *extensions[] =
    {
        ".png", ".PNG",
        ".jpg", ".JPG",
        ".jpeg", ".JPEG",
        ".webp", ".WEBP"
    };

    char stem[STORAGE_NAME_MAX];

    if (strlen(rom_name) >= sizeof(stem))
        return 0;

    strcpy(stem, rom_name);

    char *dot = strrchr(stem, '.');

    if (dot && dot != stem)
        *dot = '\0';

    char path[STORAGE_PATH_MAX];

    for (size_t i = 0;
         i < sizeof(extensions) / sizeof(extensions[0]);
         i++)
    {
        int length = snprintf(
            path,
            sizeof(path),
            "%s%s%s%s",
            COVERS_ROOT,
            relative_directory,
            stem,
            extensions[i]
        );

        if (length < 0 ||
            (size_t)length >= sizeof(path))
            continue;

        struct stat info;

        if (stat(path, &info) != 0 ||
            !S_ISREG(info.st_mode))
            continue;

        if (wiiu_cover_load(renderer, path, cover))
            return 1;
    }

    WHBLogPrintf(
        "Cover not found or unreadable: %s%s",
        relative_directory,
        rom_name
    );

    return 0;
}

/* Temporary cover rendering test */

static cover_t test_covers[3];
static bool test_loaded = false;

void wiiu_covers_test_free(void)
{
    for (int i = 0; i < 3; i++)
        wiiu_cover_free(&test_covers[i]);

    test_loaded = false;
}

int wiiu_covers_test(SDL_Renderer *renderer)
{
    static const char *paths[3] =
    {
        COVERS_ROOT "Mega Drive/test.png",
        COVERS_ROOT "Game Gear/test.jpg",
        COVERS_ROOT "Mega CD/test.webp"
    };

    static const char *names[3] =
    {
        "Mega Drive",
        "Game Gear",
        "Mega CD"
    };

    static const char *formats[3] =
    {
        "PNG",
        "JPEG",
        "WebP"
    };

    SDL_Color background = {16, 22, 32, 255};
    SDL_Color accent = {105, 183, 255, 255};
    SDL_Color text = {240, 244, 250, 255};
    SDL_Color muted = {166, 184, 207, 255};
    SDL_Color panel = {25, 35, 50, 255};
    SDL_Color success = {134, 220, 150, 255};
    SDL_Color failure = {255, 120, 120, 255};

    if (!test_loaded)
    {
        for (int i = 0; i < 3; i++)
        {
            wiiu_cover_load(
                renderer,
                paths[i],
                &test_covers[i]
            );
        }

        test_loaded = true;
    }

    SDL_RenderSetLogicalSize(
        renderer,
        UI_WIDTH,
        UI_HEIGHT
    );

    SDL_SetRenderDrawColor(
        renderer,
        background.r,
        background.g,
        background.b,
        background.a
    );

    SDL_RenderClear(renderer);

    wiiu_ui_rect(0, 0, 854, 5, accent);

    wiiu_ui_text(
        "GENESIS PLUS GX",
        24, 12, accent, true
    );

    wiiu_ui_text(
        "AROMA EDITION - Cover rendering test",
        24, 52, muted, false
    );

    for (int i = 0; i < 3; i++)
    {
        int x = 24 + i * 275;

        wiiu_ui_rect(
            x, 100, 256, 320, panel
        );

        wiiu_ui_text(
            names[i],
            x + 12, 108, text, true
        );

        SDL_Rect area =
        {
            x + 10,
            150,
            236,
            230
        };

        wiiu_ui_rect(
            area.x,
            area.y,
            area.w,
            area.h,
            background
        );

        int ok = wiiu_cover_draw(
            renderer,
            &test_covers[i],
            &area
        );

        if (!ok)
        {
            wiiu_ui_text(
                "Image unavailable",
                x + 12, 245, failure, false
            );
        }

        wiiu_ui_text(
            formats[i],
            x + 12, 387,
            ok ? success : failure,
            false
        );
    }

    wiiu_ui_text(
        "HOME : Quitter",
        24, 440, muted, false
    );

    SDL_RenderPresent(renderer);

    return 1;
}
