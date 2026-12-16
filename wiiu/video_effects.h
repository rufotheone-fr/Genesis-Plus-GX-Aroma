#ifndef WIIU_VIDEO_EFFECTS_H
#define WIIU_VIDEO_EFFECTS_H

#include <SDL2/SDL.h>

typedef enum
{
    MASK_NONE,
    MASK_APERTURE,
    MASK_SHADOW,
    MASK_LCD,
    MASK_COUNT
} video_mask_t;

typedef enum
{
    ASPECT_AUTO,
    ASPECT_PIXEL,
    ASPECT_4_3,
    ASPECT_16_9,
    ASPECT_COUNT
} video_aspect_t;

typedef enum
{
    BEZEL_NONE,
    BEZEL_SQUARE,
    BEZEL_ROUNDED,
    BEZEL_COUNT
} video_bezel_t;

typedef struct
{
    int linear;
    int scanlines;
    video_mask_t mask;
    int mask_intensity;
    video_aspect_t aspect;
    int integer_scaling;
    video_bezel_t bezel;
    int curvature;
} video_effects_t;

extern video_effects_t video_effects;

int wiiu_video_effects_draw(
    SDL_Renderer *renderer,
    const SDL_Rect *destination,
    int source_width,
    int source_height);

void wiiu_video_effects_shutdown(void);

#endif
