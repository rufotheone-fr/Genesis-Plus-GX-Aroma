#include "bezel_images.h"
#include "video_effects.h"
#include "storage.h"
#include "shared.h"
#include <SDL2/SDL_image.h>
#include <stdio.h>
#include <whb/log.h>

static const char *system_folder(void)
{
    switch (system_hw)
    {
        case SYSTEM_MD: return "Mega Drive";
        case SYSTEM_MCD: return "Mega-CD";
        case SYSTEM_GG: return "Game Gear";
        case SYSTEM_SMS:
        case SYSTEM_SMS2:
        case SYSTEM_MARKIII: return "Master System";
        case SYSTEM_SG:
        case SYSTEM_SGII:
        case SYSTEM_SGII_RAM_EXT: return "SG-1000";
        default: return NULL;
    }
}

SDL_Texture *wiiu_bezel_image_load(
    SDL_Renderer *renderer, int mode)
{
    const char *folder = system_folder();
    if (!folder || mode == BEZEL_NONE) return NULL;

    char path[STORAGE_PATH_MAX];
    snprintf(path, sizeof(path),
        STORAGE_ROOT "genplusgx/bezels/%s/%s.png",
        folder, mode == BEZEL_ROUNDED
            ? "rounded" : "square");

    SDL_Surface *surface = IMG_Load(path);
    if (!surface) return NULL;

    if (surface->w > 4096 || surface->h > 4096)
    {
        SDL_FreeSurface(surface);
        WHBLogPrintf("Bezel image too large: %s", path);
        return NULL;
    }

    SDL_Texture *texture =
        SDL_CreateTextureFromSurface(renderer, surface);
    SDL_FreeSurface(surface);

    if (texture)
    {
        SDL_SetTextureBlendMode(texture, SDL_BLENDMODE_BLEND);
        SDL_SetTextureScaleMode(texture, SDL_ScaleModeLinear);
        WHBLogPrintf("Custom bezel loaded: %s", path);
    }
    return texture;
}
