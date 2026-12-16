#ifndef WIIU_BEZELS_H
#define WIIU_BEZELS_H

#include <SDL2/SDL.h>

int wiiu_bezels_draw(SDL_Renderer *renderer,
    const SDL_Rect *game);

void wiiu_bezels_shutdown(void);

#endif
