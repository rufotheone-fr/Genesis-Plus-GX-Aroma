#include "bezel_images.h"
#include "shared.h"
#include "bezels.h"
#include "video_effects.h"
#include <math.h>

static SDL_Texture *frame;
static SDL_Rect previous;
static int previous_mode = -1;
static int previous_system = -1;

void wiiu_bezels_shutdown(void)
{
    if (frame) SDL_DestroyTexture(frame);
    frame = NULL;
}

static double distance_to_frame(int x, int y,
    const SDL_Rect *r, int radius)
{
    double dx = fabs(x + 0.5 - (r->x + r->w / 2.0))
        - (r->w / 2.0 + radius);
    double dy = fabs(y + 0.5 - (r->y + r->h / 2.0))
        - (r->h / 2.0 + radius);

    if (radius == 0) return fmax(dx, dy);

    return hypot(fmax(dx + radius, 0.0),
                 fmax(dy + radius, 0.0)) - radius;
}

static int build_frame(SDL_Renderer *renderer,
    const SDL_Rect *game)
{
    wiiu_bezels_shutdown();

    previous_system = system_hw;
    frame = wiiu_bezel_image_load(
        renderer, video_effects.bezel);

    if (frame)
    {
        previous = *game;
        previous_mode = video_effects.bezel;
        return 1;
    }

    SDL_Surface *s = SDL_CreateRGBSurfaceWithFormat(
        0, 854, 480, 32, SDL_PIXELFORMAT_RGBA32);
    if (!s) return 0;
    if (SDL_LockSurface(s) != 0)
    {
        SDL_FreeSurface(s);
        return 0;
    }
    int radius = video_effects.bezel == BEZEL_ROUNDED
        ? 22 : 0;

    for (int y = 0; y < 480; y++)
    {
        Uint8 *p = (Uint8 *)s->pixels + y * s->pitch;
        for (int x = 0; x < 854; x++, p += 4)
        {
            double d = distance_to_frame(x, y, game, radius);
            int shade = 48 - y * 22 / 480;

            if (d < 0) shade = 8;
            else if (d < 3) shade = 85;
            else if (d < 12) shade = 18 + (int)d * 3;
            else if (d < 14) shade = 65;

            p[0] = shade;
            p[1] = shade;
            p[2] = shade + 2;
            p[3] = 255;
        }
    }

    SDL_UnlockSurface(s);
    frame = SDL_CreateTextureFromSurface(renderer, s);
    SDL_FreeSurface(s);
    if (!frame) return 0;

    previous = *game;
    previous_mode = video_effects.bezel;
    return 1;
}

int wiiu_bezels_draw(SDL_Renderer *renderer,
    const SDL_Rect *game)
{
    if (video_effects.bezel == BEZEL_NONE) return 1;
    if (!frame || previous_system != system_hw ||
        previous_mode != video_effects.bezel ||
        !SDL_RectEquals(&previous, game))
        if (!build_frame(renderer, game)) return 0;

    return SDL_RenderCopy(renderer, frame, NULL, NULL) == 0;
}
