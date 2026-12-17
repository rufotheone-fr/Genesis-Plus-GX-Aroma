#include "shared.h"
#include "controls.h"
#include "controller_devices.h"
#include "localization.h"
#include <whb/log.h>

int wiiu_device_mode_allowed(sega_pad_mode_t mode)
{
    if (input.dev[0]==DEVICE_TEREBI) return 0;

    switch (system_hw) {
        case SYSTEM_MD:
        case SYSTEM_MCD:
            return mode == SEGA_PAD_AUTO ||
                   mode == SEGA_PAD_3B ||
                   mode == SEGA_PAD_6B;
        case SYSTEM_SMS:
        case SYSTEM_SMS2:
        case SYSTEM_MARKIII:
        case SYSTEM_GG:
        case SYSTEM_SG:
        case SYSTEM_SGII:
        case SYSTEM_SGII_RAM_EXT:
            return mode == SEGA_PAD_AUTO ||
                   mode == SEGA_PAD_2B;
        default:
            return 0;
    }
}

sega_pad_mode_t wiiu_device_get_mode(int player)
{
    if (player < 0 || player >= WIIU_PLAYER_COUNT)
        return SEGA_PAD_AUTO;

    switch (config.input[player].padtype) {
        case DEVICE_PAD2B: return SEGA_PAD_2B;
        case DEVICE_PAD3B: return SEGA_PAD_3B;
        case DEVICE_PAD6B: return SEGA_PAD_6B;
        default: return SEGA_PAD_AUTO;
    }
}

const char *wiiu_device_mode_name(sega_pad_mode_t mode)
{
    switch (mode) {
        case SEGA_PAD_2B: return TR("PAD_2B");
        case SEGA_PAD_3B: return TR("PAD_3B");
        case SEGA_PAD_6B: return TR("PAD_6B");
        default: return TR("AUTOMATIC");
    }
}

int wiiu_device_set_mode(int player, sega_pad_mode_t mode)
{
    if (player < 0 || player >= WIIU_PLAYER_COUNT ||
        input.system[player]!=SYSTEM_GAMEPAD || !wiiu_device_mode_allowed(mode))
        return 0;

    if (wiiu_device_get_mode(player) == mode)
        return 1;

    switch (mode) {
        case SEGA_PAD_2B:
            config.input[player].padtype = DEVICE_PAD2B;
            break;
        case SEGA_PAD_3B:
            config.input[player].padtype = DEVICE_PAD3B;
            break;
        case SEGA_PAD_6B:
            config.input[player].padtype = DEVICE_PAD6B;
            break;
        default:
            config.input[player].padtype =
                DEVICE_PAD2B | DEVICE_PAD3B | DEVICE_PAD6B;
            break;
    }

    io_init();
    input_reset();
    wiiu_controls_reset_gameplay();
    wiiu_controls_reset_pause();

    WHBLogPrintf("Sega pad P%d: mode=%d, device=%d",
        player+1, mode, input.dev[player*4]);
    return 1;
}
