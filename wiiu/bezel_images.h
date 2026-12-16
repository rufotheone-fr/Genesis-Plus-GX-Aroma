#ifndef WIIU_BEZEL_IMAGES_H
#define WIIU_BEZEL_IMAGES_H

#include <SDL2/SDL.h>

SDL_Texture *wiiu_bezel_image_load(
    SDL_Renderer *renderer, int mode);

#endif
