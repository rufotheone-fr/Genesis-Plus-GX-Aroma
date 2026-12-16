#ifndef WIIU_VIDEO_PRESETS_H
#define WIIU_VIDEO_PRESETS_H

typedef enum
{
    PRESET_ORIGINAL,
    PRESET_PIXEL,
    PRESET_COMPOSITE,
    PRESET_SVIDEO,
    PRESET_RGB,
    PRESET_PVM,
    PRESET_LCD_CLASSIC,
    PRESET_LCD_MODERN,
    PRESET_COUNT,
    PRESET_CUSTOM = PRESET_COUNT
} video_preset_t;

const char *wiiu_preset_name(int preset);
int wiiu_preset_current(void);
int wiiu_preset_apply(int preset);

#endif
