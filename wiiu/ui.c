#include <SDL2/SDL.h>
#include <SDL2/SDL_ttf.h>
#include <whb/log.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

#include "ui.h"

#include "DejaVuSans_ttf.h"
#include "DejaVuSans-Bold_ttf.h"

static SDL_Renderer *ui_renderer = NULL;

static TTF_Font *font_regular = NULL;
static TTF_Font *font_bold = NULL;

static bool ttf_ready = false;

#define UI_CACHE_SIZE 128

typedef struct
{
    char *text;
    SDL_Color color;
    bool bold;
    SDL_Texture *texture;
    int width;
    int height;
    uint64_t last_used;
} ui_cache_entry_t;

static ui_cache_entry_t text_cache[UI_CACHE_SIZE];

static uint64_t cache_clock = 0;
static uint64_t cache_hits = 0;
static uint64_t cache_misses = 0;
static uint64_t cache_evictions = 0;

static void ui_cache_release(ui_cache_entry_t *entry)
{
    if (entry->texture)
        SDL_DestroyTexture(entry->texture);

    free(entry->text);

    memset(entry, 0, sizeof(*entry));
}

static void ui_cache_clear(void)
{
    for (int i = 0; i < UI_CACHE_SIZE; i++)
        ui_cache_release(&text_cache[i]);
}

static bool ui_color_equal(SDL_Color a, SDL_Color b)
{
    return a.r == b.r &&
           a.g == b.g &&
           a.b == b.b &&
           a.a == b.a;
}


/* Interface colors */

static const SDL_Color color_background =
    {16, 22, 32, 255};

static const SDL_Color color_accent =
    {105, 183, 255, 255};

static const SDL_Color color_text =
    {240, 244, 250, 255};

static const SDL_Color color_muted =
    {166, 184, 207, 255};

static const SDL_Color color_success =
    {134, 220, 150, 255};

static const SDL_Color color_panel =
    {25, 35, 50, 255};

static const SDL_Color color_selection =
    {36, 87, 138, 255};

/* Initialize fonts from embedded resources */

int wiiu_ui_init(SDL_Renderer *renderer)
{
    if (!renderer)
        return 0;

    ui_renderer = renderer;

    cache_clock = 0;
    cache_hits = 0;
    cache_misses = 0;
    cache_evictions = 0;

    if (TTF_Init() != 0)
    {
        WHBLogPrintf(
            "UI: TTF_Init failed: %s",
            TTF_GetError()
        );

        goto failed;
    }

    ttf_ready = true;

    SDL_RWops *regular_data =
        SDL_RWFromConstMem(
            DejaVuSans_ttf,
            (int)DejaVuSans_ttf_size
        );

    if (!regular_data)
        goto failed;

    font_regular = TTF_OpenFontRW(
        regular_data,
        1,
        20
    );

    if (!font_regular)
        goto failed;

    SDL_RWops *bold_data =
        SDL_RWFromConstMem(
            DejaVuSans_Bold_ttf,
            (int)DejaVuSans_Bold_ttf_size
        );

    if (!bold_data)
        goto failed;

    font_bold = TTF_OpenFontRW(
        bold_data,
        1,
        28
    );

    if (!font_bold)
        goto failed;

    WHBLogPrintf("UI: SDL2_ttf initialized");
    WHBLogPrintf("UI: Regular font loaded");
    WHBLogPrintf("UI: Bold font loaded");

    return 1;

failed:

    WHBLogPrintf(
        "UI: initialization failed: %s",
        TTF_GetError()
    );

    wiiu_ui_shutdown();

    return 0;
}

/* Release UI resources */

void wiiu_ui_shutdown(void)
{
    if (cache_hits || cache_misses)
    {
        WHBLogPrintf(
            "UI cache: hits=%llu misses=%llu evictions=%llu",
            (unsigned long long)cache_hits,
            (unsigned long long)cache_misses,
            (unsigned long long)cache_evictions
        );
    }

    ui_cache_clear();

    if (font_regular)
    {
        TTF_CloseFont(font_regular);
        font_regular = NULL;
    }

    if (font_bold)
    {
        TTF_CloseFont(font_bold);
        font_bold = NULL;
    }

    if (ttf_ready)
    {
        TTF_Quit();
        ttf_ready = false;
    }

    ui_renderer = NULL;
}

/* Draw UTF-8 text */

int wiiu_ui_text(
    const char *text,
    int x,
    int y,
    SDL_Color color,
    bool bold)
{
    TTF_Font *font =
        bold ? font_bold : font_regular;

    if (!ui_renderer || !font || !text)
        return 0;

    if (!text[0])
        return 1;

    cache_clock++;

    int free_slot = -1;
    int oldest_slot = 0;

    for (int i = 0; i < UI_CACHE_SIZE; i++)
    {
        ui_cache_entry_t *entry = &text_cache[i];

        if (!entry->texture)
        {
            if (free_slot < 0)
                free_slot = i;

            continue;
        }

        if (entry->bold == bold &&
            ui_color_equal(entry->color, color) &&
            strcmp(entry->text, text) == 0)
        {
            cache_hits++;

            entry->last_used = cache_clock;

            SDL_Rect destination =
            {
                x, y,
                entry->width,
                entry->height
            };

            return SDL_RenderCopy(
                ui_renderer,
                entry->texture,
                NULL,
                &destination
            ) == 0;
        }

        if (entry->last_used <
            text_cache[oldest_slot].last_used)
        {
            oldest_slot = i;
        }
    }

    cache_misses++;

    SDL_Surface *surface =
        TTF_RenderUTF8_Blended(font, text, color);

    if (!surface)
    {
        WHBLogPrintf(
            "UI: text rendering failed: %s",
            TTF_GetError()
        );

        return 0;
    }

    int width = surface->w;
    int height = surface->h;

    SDL_Texture *texture =
        SDL_CreateTextureFromSurface(
            ui_renderer,
            surface
        );

    SDL_FreeSurface(surface);

    if (!texture)
        return 0;

    char *copy = malloc(strlen(text) + 1);

    if (!copy)
    {
        SDL_DestroyTexture(texture);
        return 0;
    }

    strcpy(copy, text);

    int slot = free_slot >= 0
        ? free_slot
        : oldest_slot;

    ui_cache_entry_t *entry = &text_cache[slot];

    if (entry->texture)
    {
        cache_evictions++;
        ui_cache_release(entry);
    }

    entry->text = copy;
    entry->color = color;
    entry->bold = bold;
    entry->texture = texture;
    entry->width = width;
    entry->height = height;
    entry->last_used = cache_clock;

    SDL_Rect destination =
    {
        x, y, width, height
    };

    return SDL_RenderCopy(
        ui_renderer,
        texture,
        NULL,
        &destination
    ) == 0;
}

/* Draw filled rectangle */

void wiiu_ui_rect(
    int x,
    int y,
    int w,
    int h,
    SDL_Color color)
{
    SDL_Rect rect = {x, y, w, h};

    SDL_SetRenderDrawColor(
        ui_renderer,
        color.r,
        color.g,
        color.b,
        color.a
    );

    SDL_RenderFillRect(
        ui_renderer,
        &rect
    );
}

/* Temporary graphical test */

int wiiu_ui_test(void)
{
    if (SDL_RenderSetLogicalSize(
            ui_renderer,
            UI_WIDTH,
            UI_HEIGHT) != 0)
    {
        return 0;
    }

    SDL_SetRenderDrawColor(
        ui_renderer,
        color_background.r,
        color_background.g,
        color_background.b,
        255
    );

    SDL_RenderClear(ui_renderer);

    wiiu_ui_rect(
        0, 0, UI_WIDTH, 6,
        color_accent
    );

    wiiu_ui_rect(
        30, 115, 794, 290,
        color_panel
    );

    wiiu_ui_rect(
        50, 340, 754, 45,
        color_selection
    );

    if (!wiiu_ui_text(
        "GENESIS PLUS GX",
        30, 25, color_accent, true))
        return 0;

    if (!wiiu_ui_text(
        "AROMA EDITION - RuFo - v0.06",
        32, 70, color_muted, false))
        return 0;

    if (!wiiu_ui_text(
        "SDL2_ttf - Test graphique",
        50, 135, color_text, true))
        return 0;

    if (!wiiu_ui_text(
        "DejaVu Sans Regular",
        50, 190, color_success, false))
        return 0;

    if (!wiiu_ui_text(
        "DejaVu Sans Bold",
        50, 225, color_success, true))
        return 0;

    if (!wiiu_ui_text(
        "é è ê ë à â ç ù ô î ï œ",
        50, 275, color_text, false))
        return 0;

    if (!wiiu_ui_text(
        "0123456789",
        50, 305, color_text, false))
        return 0;

    if (!wiiu_ui_text(
        "Test d'affichage",
        65, 347, color_text, true))
        return 0;

    if (!wiiu_ui_text(
        "HOME : Quitter",
        30, 440, color_muted, false))
        return 0;

    SDL_RenderPresent(ui_renderer);

    return 1;
}
