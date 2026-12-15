#include "notifications.h"
#include "ui.h"
#include <stdio.h>
#include <string.h>

#define OSD_MAX 3
#define OSD_MARGIN 12
#define OSD_HEIGHT 36

typedef struct
{
    char message[192];
    osd_type_t type;
    Uint32 expires;
} notification_t;

static notification_t entries[OSD_MAX];
static int count = 0;
static bool enabled = true;

static void prune(void)
{
    Uint32 now = SDL_GetTicks();
    int n = 0;

    for (int i = 0; i < count; i++)
        if (!SDL_TICKS_PASSED(now, entries[i].expires))
            entries[n++] = entries[i];

    count = n;
}

void wiiu_osd_clear(void)
{
    count = 0;
}

void wiiu_osd_set_enabled(bool value)
{
    enabled = value;

    if (!enabled)
    {
        int n = 0;
        for (int i = 0; i < count; i++)
            if (entries[i].type == OSD_ERROR)
                entries[n++] = entries[i];
        count = n;
    }
}

bool wiiu_osd_is_enabled(void)
{
    return enabled;
}

void wiiu_osd_push(osd_type_t type, const char *message)
{
    if (!message || !*message ||
        (!enabled && type != OSD_ERROR))
        return;

    prune();

    Uint32 expires = SDL_GetTicks() +
        (type == OSD_ERROR ? 5000 : 3000);

    for (int i = 0; i < count; i++)
    {
        if (entries[i].type == type &&
            strcmp(entries[i].message, message) == 0)
        {
            entries[i].expires = expires;
            return;
        }
    }

    if (count == OSD_MAX)
    {
        int victim = 0;
        while (victim < count &&
               entries[victim].type == OSD_ERROR)
            victim++;

        if (victim == count)
        {
            if (type != OSD_ERROR) return;
            victim = 0;
        }

        memmove(&entries[victim], &entries[victim + 1],
            (count - victim - 1) * sizeof(entries[0]));
        count--;
    }

    notification_t *entry = &entries[count++];
    snprintf(entry->message, sizeof(entry->message),
             "%s", message);
    entry->type = type;
    entry->expires = expires;
}

void wiiu_osd_draw(SDL_Renderer *renderer)
{
    if (!renderer) return;

    prune();
    if (!count) return;

    int width, height;
    SDL_RenderGetLogicalSize(renderer, &width, &height);

    if (width <= 0 || height <= 0) return;

    SDL_BlendMode old_blend;
    Uint8 r, g, b, a;

    if (SDL_GetRenderDrawBlendMode(renderer, &old_blend) != 0 ||
        SDL_GetRenderDrawColor(renderer, &r, &g, &b, &a) != 0)
        return;

    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);

    static const SDL_Color colors[] =
    {
        {235, 240, 248, 255},
        {110, 220, 150, 255},
        {255, 190,  90, 255},
        {255, 110, 110, 255}
    };

    for (int i = 0; i < count; i++)
    {
        notification_t *entry = &entries[i];
        SDL_Color color = colors[entry->type];

        int w = wiiu_ui_text_width(entry->message, false) + 28;
        int max_w = width - OSD_MARGIN * 2;
        if (w > max_w) w = max_w;

        int y = height - OSD_MARGIN -
            (count - i) * (OSD_HEIGHT + 5);

        SDL_Rect rect = {OSD_MARGIN, y, w, OSD_HEIGHT};

        SDL_SetRenderDrawColor(renderer, 8, 12, 17, 220);
        SDL_RenderFillRect(renderer, &rect);

        SDL_Rect bar = {OSD_MARGIN, y, 4, OSD_HEIGHT};

        SDL_SetRenderDrawColor(renderer,
            color.r, color.g, color.b, color.a);
        SDL_RenderFillRect(renderer, &bar);

        wiiu_ui_text_fit(entry->message,
            OSD_MARGIN + 14, y + 7, w - 24, color, false);
    }

    SDL_SetRenderDrawBlendMode(renderer, old_blend);
    SDL_SetRenderDrawColor(renderer, r, g, b, a);
}
