#ifndef WIIU_BROWSER_H
#define WIIU_BROWSER_H

#include <SDL2/SDL.h>

#define BROWSER_ROOT STORAGE_ROOT "genplusgx/roms/"

#include "storage.h"

int wiiu_browser_init(SDL_Renderer *renderer);

void wiiu_browser_update(void);

void wiiu_browser_reset_input(void);

int wiiu_browser_take_rom(
    char *path,
    size_t capacity
);

int wiiu_browser_draw(void);

void wiiu_browser_shutdown(void);

#endif
