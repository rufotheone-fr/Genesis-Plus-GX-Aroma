#ifndef WIIU_CONTROLLER_MENU_H
#define WIIU_CONTROLLER_MENU_H

#include <SDL2/SDL.h>

void wiiu_controller_menu_open(SDL_Renderer *renderer);
int wiiu_controller_menu_update(void);
int wiiu_controller_menu_draw(void);

#endif
