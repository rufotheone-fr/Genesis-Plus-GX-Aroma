#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <whb/proc.h>
#include <whb/log.h>
#include <whb/log_console.h>

#include "shared.h"

#define VIDEO_WIDTH  720
#define VIDEO_HEIGHT 576
#define SOUND_FREQUENCY 48000
#define TEST_FRAMES 120

static char rom_path[] =
    "fs:/vol/external01/wiiu/apps/genesis_plus_gx/test.md";

static uint16_t framebuffer[VIDEO_WIDTH * VIDEO_HEIGHT]
    __attribute__((aligned(64)));

static int16_t soundframe[4096];

int main(int argc, char **argv)
{
    WHBProcInit();
    WHBLogConsoleInit();

    WHBLogPrintf("Genesis Plus GX - Wii U");
    WHBLogPrintf("Version 0.02 - Core test");
    WHBLogPrintf("RuFo - Aroma native port");
    WHBLogPrintf("------------------------------");

    error_init();
    set_config_defaults();

    WHBLogPrintf("[OK] Configuration");

    system_bios = 0;
    memset(boot_rom, 0xFF, sizeof(boot_rom));

    WHBLogPrintf("[OK] BIOS configuration");

    memset(&bitmap, 0, sizeof(t_bitmap));
    memset(framebuffer, 0, sizeof(framebuffer));

    bitmap.width = VIDEO_WIDTH;
    bitmap.height = VIDEO_HEIGHT;
    bitmap.pitch = VIDEO_WIDTH * 2;
    bitmap.data = (unsigned char *)framebuffer;
    bitmap.viewport.changed = 3;

    WHBLogPrintf("[OK] Video buffer");

    WHBLogPrintf("Loading test.md...");

    if (!load_rom(rom_path))
    {
        WHBLogPrintf("[ERROR] ROM loading failed");
    }
    else
    {
        WHBLogPrintf("[OK] ROM loaded");
        WHBLogPrintf("Game: %.48s", rominfo.international);

        if (system_hw == SYSTEM_MD)
        {
            audio_init(SOUND_FREQUENCY, 0);
            WHBLogPrintf("[OK] Audio engine");

            system_init();
            WHBLogPrintf("[OK] System initialization");

            system_reset();
            WHBLogPrintf("[OK] System reset");

            WHBLogPrintf("Running 120 frames...");

            int frames = 0;

            while (frames < TEST_FRAMES && WHBProcIsRunning())
            {
                system_frame_gen(0);
                audio_update(soundframe);

                frames++;

                if ((frames % 30) == 0)
                {
                    WHBLogPrintf("[OK] Frames: %d", frames);
                    WHBLogConsoleDraw();
                }
            }

            if (frames == TEST_FRAMES)
            {
                WHBLogPrintf("------------------------------");
                WHBLogPrintf("CORE TEST SUCCESSFUL!");
            }
        }
        else
        {
            WHBLogPrintf("[ERROR] Expected Mega Drive ROM");
        }
    }

    WHBLogPrintf("Press HOME to exit.");

    while (WHBProcIsRunning())
    {
        WHBLogConsoleDraw();
    }

    error_shutdown();
    WHBLogConsoleFree();
    WHBProcShutdown();

    return 0;
}
