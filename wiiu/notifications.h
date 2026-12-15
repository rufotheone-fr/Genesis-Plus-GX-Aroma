#ifndef WIIU_NOTIFICATIONS_H
#define WIIU_NOTIFICATIONS_H

#include <SDL2/SDL.h>
#include <stdbool.h>

typedef enum
{
    OSD_INFO,
    OSD_SUCCESS,
    OSD_WARNING,
    OSD_ERROR
} osd_type_t;

void wiiu_osd_set_enabled(bool enabled);
bool wiiu_osd_is_enabled(void);
void wiiu_osd_push(osd_type_t type, const char *message);
void wiiu_osd_draw(SDL_Renderer *renderer);
void wiiu_osd_clear(void);

#endif
