#ifndef WIIU_COVERS_H
#define WIIU_COVERS_H

#include <SDL2/SDL.h>

#define COVERS_ROOT "fs:/vol/external01/genplusgx/covers/"

typedef struct
{
    SDL_Texture *texture;
    int width;
    int height;
} cover_t;

int wiiu_covers_init(void);

void wiiu_covers_shutdown(void);

int wiiu_cover_load(
    SDL_Renderer *renderer,
    const char *path,
    cover_t *cover
);

int wiiu_cover_draw(
    SDL_Renderer *renderer,
    const cover_t *cover,
    const SDL_Rect *area
);


int wiiu_cover_find(
    SDL_Renderer *renderer,
    const char *relative_directory,
    const char *rom_name,
    cover_t *cover
);

void wiiu_cover_free(cover_t *cover);

int wiiu_covers_test(SDL_Renderer *renderer);

void wiiu_covers_test_free(void);

#endif
