#ifndef WIIU_VIDEO_SETTINGS_H
#define WIIU_VIDEO_SETTINGS_H

#include <SDL2/SDL.h>

void wiiu_video_settings_open(SDL_Renderer *renderer);
int wiiu_video_settings_update(void);
int wiiu_video_settings_draw(void);

#endif
