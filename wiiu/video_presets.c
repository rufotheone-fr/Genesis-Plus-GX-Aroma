#include "video_presets.h"
#include "video_effects.h"
#include "ntsc_filters.h"
#include "emulation.h"
#include "shared.h"

typedef struct
{
    const char *name;
    int ntsc, linear, scanlines;
    video_mask_t mask;
    int intensity, curvature, lcd;
    video_aspect_t aspect;
    int integer_scaling;
} preset_t;

static const preset_t presets[PRESET_COUNT] = {
    {"Original", 0,0,0,MASK_NONE,25,0,0,ASPECT_AUTO,0},
    {"Pixel Perfect", 0,0,0,MASK_NONE,25,0,0,ASPECT_PIXEL,1},
    {"CRT Composite", 1,1,35,MASK_SHADOW,15,35,0,ASPECT_AUTO,0},
    {"CRT S-Video", 2,1,35,MASK_SHADOW,20,25,0,ASPECT_AUTO,0},
    {"CRT RGB", 3,1,30,MASK_APERTURE,20,20,0,ASPECT_AUTO,0},
    {"CRT PVM", 3,0,45,MASK_APERTURE,25,5,0,ASPECT_AUTO,0},
    {"LCD Classic", 0,0,0,MASK_LCD,25,0,128,ASPECT_AUTO,0},
    {"LCD Modern", 0,1,0,MASK_NONE,25,0,0,ASPECT_AUTO,0}
};

const char *wiiu_preset_name(int preset)
{
    if (preset < 0 || preset >= PRESET_COUNT)
        return "Custom";
    return presets[preset].name;
}

int wiiu_preset_current(void)
{
    for (int i = 0; i < PRESET_COUNT; i++)
    {
        const preset_t *p = &presets[i];

        if (config.ntsc == p->ntsc &&
            config.lcd == p->lcd &&
            video_effects.linear == p->linear &&
            video_effects.scanlines == p->scanlines &&
            video_effects.mask == p->mask &&
            video_effects.mask_intensity == p->intensity &&
            video_effects.curvature == p->curvature &&
            video_effects.aspect == p->aspect &&
            video_effects.integer_scaling == p->integer_scaling)
            return i;
    }
    return PRESET_CUSTOM;
}

int wiiu_preset_apply(int preset)
{
    if (preset < 0 || preset >= PRESET_COUNT)
        return 0;

    const preset_t *p = &presets[preset];
    int old_ntsc = config.ntsc;
    int old_lcd = config.lcd;

    if (old_ntsc != p->ntsc)
    {
        if (!wiiu_ntsc_set(p->ntsc))
        {
            wiiu_emulation_invalidate_video();
            return 0;
        }
    }

    config.lcd = p->lcd;
    video_effects.linear = p->linear;
    video_effects.scanlines = p->scanlines;
    video_effects.mask = p->mask;
    video_effects.mask_intensity = p->intensity;
    video_effects.curvature = p->curvature;
    video_effects.aspect = p->aspect;
    video_effects.integer_scaling = p->integer_scaling;

    if (old_ntsc != config.ntsc || old_lcd != config.lcd)
        wiiu_emulation_invalidate_video();

    return 1;
}
