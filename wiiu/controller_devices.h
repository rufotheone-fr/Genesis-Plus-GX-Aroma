#ifndef WIIU_CONTROLLER_DEVICES_H
#define WIIU_CONTROLLER_DEVICES_H

typedef enum {
    SEGA_PAD_AUTO,
    SEGA_PAD_2B,
    SEGA_PAD_3B,
    SEGA_PAD_6B,
    SEGA_PAD_COUNT
} sega_pad_mode_t;

int wiiu_device_mode_allowed(sega_pad_mode_t mode);
sega_pad_mode_t wiiu_device_get_mode(int player);
int wiiu_device_set_mode(int player, sega_pad_mode_t mode);
const char *wiiu_device_mode_name(sega_pad_mode_t mode);

#endif
