#include "version.h"
#include "localization.h"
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

/* Translations pair each physical button label with its action: key|action;... */
typedef struct {
    char *key, *action;
    int badge, width;
} footer_item_t;

static int footer_width(const footer_item_t *items,int first,int end,int gap)
{
    int width=0;
    for (int i=first;i<end;i++) width+=items[i].width+(i==first ? 0 : gap);
    return width;
}

static void footer_row(const footer_item_t *items,int first,int end,int y,SDL_Rect area,int gap)
{
    const SDL_Color badge={41,75,114,255}, key={185,220,255,255}, text={232,237,245,255};
    int x=area.x+(area.w-footer_width(items,first,end,gap))/2;
    for (int i=first;i<end;i++) {
        wiiu_ui_rect(x,y,items[i].badge,25,badge);
        wiiu_ui_text_centered(items[i].key,x+7,y,25,key,false);
        wiiu_ui_text_centered(items[i].action,x+items[i].badge+7,y,25,text,false);
        x+=items[i].width+gap;
    }
}

static void draw_footer(SDL_Rect area,const char *instructions,const char *status,
                               SDL_Color color,int progress)
{
    char buf[256];
    SDL_strlcpy(buf,instructions,sizeof(buf));
    footer_item_t items[6];
    int count=0;
    for (char *p=buf;p && count<6;) {
        char *next=strchr(p,';');
        if (next) *next++=0;
        char *action=strchr(p,'|');
        if (!action) break;
        *action++=0;
        int badge=wiiu_ui_text_width(p,false)+14;
        items[count++]=(footer_item_t){p,action,badge,badge+7+wiiu_ui_text_width(action,false)};
        p=next;
    }
    int gap=area.w<400 ? 12 : 24;
    int split=count, width=footer_width(items,0,count,gap);
    if (width>area.w) {
        for (int i=1;i<count;i++) {
            int longest=SDL_max(footer_width(items,0,i,gap),footer_width(items,i,count,gap));
            if (longest<width) { width=longest; split=i; }
        }
    }
    int bottom=area.y+area.h;
    int line=bottom-(split<count ? 56 : 38);
    if (area.w==UI_WIDTH-48)
        wiiu_ui_rect(0,line,UI_WIDTH,bottom-line,(SDL_Color){17,21,28,255});
    wiiu_ui_rect(area.x,line,area.w,1,(SDL_Color){52,65,82,255});
    if (progress>0) wiiu_ui_rect(area.x,line,progress,2,(SDL_Color){102,236,170,255});
    if (status) {
        int x=area.x+SDL_max(0,(area.w-wiiu_ui_text_width(status,false))/2);
        wiiu_ui_text_fit(status,x,line-25,area.w,color,false);
    }
    footer_row(items,0,split,line+(split<count ? 3 : 6),area,gap);
    if (split<count) footer_row(items,split,count,bottom-26,area,gap);
}

void wiiu_ui_footer(const char *instructions,const char *status,SDL_Color color,int progress)
{
    draw_footer((SDL_Rect){24,0,UI_WIDTH-48,UI_HEIGHT},instructions,status,color,progress);
}

void wiiu_ui_panel_footer(const char *instructions)
{
    /* Inset within the 400 x 456 pause and video overlay. */
    draw_footer((SDL_Rect){24,12,376,450},instructions,NULL,(SDL_Color){0},0);
}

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


/* Measure UTF-8 text */

int wiiu_ui_text_width(
    const char *text,
    bool bold)
{
    TTF_Font *font =
        bold ? font_bold : font_regular;

    if (!font || !text)
        return -1;

    if (!text[0])
        return 0;

    /* Reuse dimensions from cached textures */

    for (int i = 0; i < UI_CACHE_SIZE; i++)
    {
        ui_cache_entry_t *entry = &text_cache[i];

        if (entry->texture &&
            entry->bold == bold &&
            strcmp(entry->text, text) == 0)
        {
            return entry->width;
        }
    }

    int width = 0;

    if (TTF_SizeUTF8(font, text, &width, NULL) != 0)
        return -1;

    return width;
}

/* Fit text without breaking UTF-8 characters */

int wiiu_ui_text_fit(
    const char *text,
    int x,
    int y,
    int max_width,
    SDL_Color color,
    bool bold)
{
    if (!text || max_width <= 0)
        return 0;

    int width = wiiu_ui_text_width(text, bold);

    if (width < 0)
        return 0;

    if (width <= max_width)
        return wiiu_ui_text(
            text, x, y, color, bold
        );

    const char *ellipsis = "\xE2\x80\xA6";

    if (wiiu_ui_text_width(ellipsis, bold) > max_width)
        return 1;

    size_t length = strlen(text);

    char *buffer = malloc(length + 4);

    if (!buffer)
        return 0;

    memcpy(buffer, text, length + 1);

    while (length > 0)
    {
        length--;

        /* Skip UTF-8 continuation bytes */

        while (length > 0 &&
               ((unsigned char)buffer[length] & 0xC0) == 0x80)
        {
            length--;
        }

        memcpy(buffer + length, ellipsis, 4);

        int fitted_width =
            wiiu_ui_text_width(buffer, bold);

        if (fitted_width >= 0 &&
            fitted_width <= max_width)
        {
            int result = wiiu_ui_text(
                buffer, x, y, color, bold
            );

            free(buffer);

            return result;
        }
    }

    free(buffer);

    return wiiu_ui_text(
        ellipsis, x, y, color, bold
    );
}

/* Scroll cached text inside a clipped area */

int wiiu_ui_text_scroll(
    const char *text,
    int x,
    int y,
    int max_width,
    SDL_Color color,
    bool bold,
    Uint32 elapsed)
{
    int width = wiiu_ui_text_width(text, bold);

    if (width < 0 || max_width <= 0)
        return 0;

    if (width <= max_width)
        return wiiu_ui_text(
            text, x, y, color, bold
        );

    const Uint32 start_pause = 1000;
    const Uint32 end_pause = 1500;
    const Uint32 speed = 60;

    int distance = width - max_width;

    Uint32 travel_time =
        ((Uint32)distance * 1000 + speed - 1) / speed;

    Uint32 cycle =
        start_pause + travel_time + end_pause;

    Uint32 position = elapsed % cycle;

    int offset = 0;

    if (position >= start_pause + travel_time)
    {
        offset = distance;
    }
    else if (position > start_pause)
    {
        offset =
            (int)((position - start_pause) * speed / 1000);
    }

    if (offset > distance)
        offset = distance;

    SDL_Rect old_clip;
    SDL_bool had_clip =
        SDL_RenderIsClipEnabled(ui_renderer);

    SDL_RenderGetClipRect(
        ui_renderer, &old_clip
    );

    TTF_Font *font =
        bold ? font_bold : font_regular;

    SDL_Rect clip =
    {
        x, y,
        max_width,
        TTF_FontHeight(font) + 4
    };

    if (had_clip)
    {
        SDL_Rect intersection;

        if (!SDL_IntersectRect(
                &clip, &old_clip, &intersection))
            return 1;

        clip = intersection;
    }

    SDL_RenderSetClipRect(
        ui_renderer, &clip
    );

    int result = wiiu_ui_text(
        text,
        x - offset,
        y,
        color,
        bold
    );

    SDL_RenderSetClipRect(
        ui_renderer,
        had_clip ? &old_clip : NULL
    );

    return result;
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
        APP_BUILD_LABEL,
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

    wiiu_ui_footer(TR("QUIT_HELP"),NULL,color_muted,0);

    SDL_RenderPresent(ui_renderer);

    return 1;
}

int wiiu_ui_text_centered(
    const char *text,
    int x, int y, int height,
    SDL_Color color,
    bool bold)
{
    TTF_Font *font = bold ? font_bold : font_regular;
    int text_height = 0;

    if (!font || !text)
        return 0;

    if (!text[0])
        return 1;

    if (TTF_SizeUTF8(font, text, NULL, &text_height) != 0)
        return 0;

    return wiiu_ui_text(text, x,
        y + (height - text_height) / 2, color, bold);
}
