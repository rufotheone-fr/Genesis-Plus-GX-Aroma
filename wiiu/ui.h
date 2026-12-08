#ifndef WIIU_UI_H
#define WIIU_UI_H

#include <SDL2/SDL.h>
#include <stdbool.h>

#define UI_WIDTH  854
#define UI_HEIGHT 480

int wiiu_ui_init(SDL_Renderer *renderer);

void wiiu_ui_shutdown(void);

int wiiu_ui_text(
    const char *text,
    int x,
    int y,
    SDL_Color color,
    bool bold
);

void wiiu_ui_rect(
    int x,
    int y,
    int w,
    int h,
    SDL_Color color
);

int wiiu_ui_test(void);

#endif
