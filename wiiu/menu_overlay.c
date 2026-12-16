#include "menu_overlay.h"

int menu_opacity = 75;

void wiiu_menu_overlay_draw(SDL_Renderer *renderer,
    int x, int y, int w, int h)
{
    SDL_BlendMode previous;
    SDL_GetRenderDrawBlendMode(renderer, &previous);
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);

    SDL_Rect rect = {x, y, w, h};
    SDL_SetRenderDrawColor(renderer, 17, 21, 28,
        menu_opacity * 255 / 100);
    SDL_RenderFillRect(renderer, &rect);

    SDL_SetRenderDrawColor(renderer, 139, 194, 255, 220);
    SDL_RenderDrawRect(renderer, &rect);

    SDL_SetRenderDrawBlendMode(renderer, previous);
}
