#ifndef WIIU_CURVATURE_H
#define WIIU_CURVATURE_H

#include <SDL2/SDL.h>

int wiiu_curvature_draw(SDL_Renderer *renderer,
    SDL_Texture *texture, const SDL_Rect *destination);

#endif
