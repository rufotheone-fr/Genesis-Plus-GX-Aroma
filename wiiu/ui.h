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


int wiiu_ui_text_centered(
    const char *text,
    int x, int y, int height,
    SDL_Color color,
    bool bold
);

int wiiu_ui_text_width(
    const char *text,
    bool bold
);

int wiiu_ui_text_fit(
    const char *text,
    int x,
    int y,
    int max_width,
    SDL_Color color,
    bool bold
);

int wiiu_ui_text_scroll(
    const char *text,
    int x,
    int y,
    int max_width,
    SDL_Color color,
    bool bold,
    Uint32 elapsed
);

void wiiu_ui_rect(
    int x,
    int y,
    int w,
    int h,
    SDL_Color color
);

int wiiu_ui_test(void);
void wiiu_ui_panel_footer(const char *instructions);
void wiiu_ui_footer(const char *instructions, const char *status,
                               SDL_Color color, int progress);

#endif
