#ifndef WIIU_MENU_OVERLAY_H
#define WIIU_MENU_OVERLAY_H

#include <SDL2/SDL.h>

extern int menu_opacity;

void wiiu_menu_overlay_draw(SDL_Renderer *renderer,
    int x, int y, int w, int h);

#endif
