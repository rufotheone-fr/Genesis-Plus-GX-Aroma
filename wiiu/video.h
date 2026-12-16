#ifndef WIIU_VIDEO_H
#define WIIU_VIDEO_H

#include <SDL2/SDL.h>

SDL_Renderer *wiiu_video_get_renderer(void);

int wiiu_video_init(void);
int wiiu_video_draw(void);
int wiiu_video_draw_preview(void);
void wiiu_video_shutdown(void);

#endif
