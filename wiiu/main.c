#define SDL_MAIN_HANDLED

#include <SDL2/SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>

#include <whb/log.h>
#include <whb/log_udp.h>

#include "shared.h"
#include "video.h"
#include "controls.h"

#define VIDEO_WIDTH     720
#define VIDEO_HEIGHT    576
#define SOUND_FREQUENCY 48000

static char rom_path[] =
    "fs:/vol/external01/wiiu/apps/genesis_plus_gx/test.md";

static uint16_t framebuffer[VIDEO_WIDTH * VIDEO_HEIGHT]
    __attribute__((aligned(64)));

static int16_t soundframe[4096];

int main(int argc, char **argv)
{
    int result = 1;
    bool audio_ready = false;
    bool running = true;

    WHBLogUdpInit();

    WHBLogPrintf("Genesis Plus GX Aroma");
    WHBLogPrintf("Version 0.04 - Controller test");
    WHBLogPrintf("RuFo - Native Wii U port");

    SDL_SetMainReady();

    if (SDL_Init(SDL_INIT_VIDEO |
                 SDL_INIT_EVENTS | SDL_INIT_GAMECONTROLLER) != 0)
    {
        WHBLogPrintf("SDL_Init error: %s", SDL_GetError());
        goto cleanup;
    }

    WHBLogPrintf("Video driver: %s",
                 SDL_GetCurrentVideoDriver());

    error_init();
    set_config_defaults();

    system_bios = 0;
    memset(boot_rom, 0xFF, sizeof(boot_rom));

    memset(&bitmap, 0, sizeof(t_bitmap));
    memset(framebuffer, 0, sizeof(framebuffer));

    bitmap.width = VIDEO_WIDTH;
    bitmap.height = VIDEO_HEIGHT;
    bitmap.pitch = VIDEO_WIDTH * sizeof(uint16_t);
    bitmap.data = (unsigned char *)framebuffer;
    bitmap.viewport.changed = 3;

    WHBLogPrintf("Loading test.md...");

    if (!load_rom(rom_path))
    {
        WHBLogPrintf("ROM loading failed");
        goto cleanup;
    }

    if (system_hw != SYSTEM_MD)
    {
        WHBLogPrintf("Expected Mega Drive ROM");
        goto cleanup;
    }

    WHBLogPrintf("Game: %.48s", rominfo.international);

    audio_init(SOUND_FREQUENCY, 0);
    audio_ready = true;

    system_init();
    system_reset();

    if (!wiiu_video_init())
    {
        WHBLogPrintf("Video initialization failed");
        goto cleanup;
    }

    wiiu_controls_init();

    WHBLogPrintf("Starting emulation");

    while (running)
    {
        SDL_Event event;

        while (SDL_PollEvent(&event))
        {
            if (event.type == SDL_QUIT)
            {
                running = false;
            }
        }

        if (!running)
            break;

        /* Emulate one frame */
        system_frame_gen(0);

        /* Generate audio without playing it yet */
        audio_update(soundframe);

        /* Display the emulated frame */
        if (!wiiu_video_draw())
        {
            goto cleanup;
        }
    }

    result = 0;

cleanup:

    WHBLogPrintf("Shutting down Genesis Plus GX");

    wiiu_controls_shutdown();
    wiiu_video_shutdown();

    if (audio_ready)
    {
        audio_shutdown();
    }

    error_shutdown();

    SDL_Quit();

    WHBLogPrintf("Shutdown complete");
    WHBLogUdpDeinit();

    return result;
}
