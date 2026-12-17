#ifndef WIIU_PAUSE_MENU_H
#define WIIU_PAUSE_MENU_H

#include <SDL2/SDL.h>

typedef enum
{
    PAUSE_ACTION_NONE = 0,
    PAUSE_ACTION_RESUME,
    PAUSE_ACTION_RESTART,
    PAUSE_ACTION_BROWSER,
    PAUSE_ACTION_EXIT,
    PAUSE_ACTION_VIDEO,
    PAUSE_ACTION_CONTROLLERS

} pause_menu_action_t;

void wiiu_pause_menu_open(
    SDL_Renderer *renderer,
    const char *game_name
);

pause_menu_action_t wiiu_pause_menu_update(void);

int wiiu_pause_menu_draw(void);

void wiiu_pause_menu_set_error(const char *message);
void wiiu_pause_menu_close(void);

#endif
