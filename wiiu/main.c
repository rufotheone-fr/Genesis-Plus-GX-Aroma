#define SDL_MAIN_HANDLED

#include <SDL2/SDL.h>
#include <stdio.h>
#include <stdbool.h>

#include <whb/log.h>
#include <whb/log_udp.h>

#include "shared.h"
#include "video.h"
#include "controls.h"
#include "storage.h"
#include "ui.h"
#include "covers.h"
#include "browser.h"
#include "emulation.h"

typedef enum
{
    APP_BROWSER,
    APP_EMULATION
} app_state_t;

int main(int argc, char **argv)
{
    int result = 1;

    bool running = true;
    bool error_ready = false;

    app_state_t state = APP_BROWSER;

    char rom_path[STORAGE_PATH_MAX] = {0};

    Uint32 error_time = 0;
    bool launch_error = false;

    WHBLogUdpInit();

    WHBLogPrintf("Genesis Plus GX Aroma");
    WHBLogPrintf("Version 0.06 - ROM launch test");
    WHBLogPrintf("RuFo - Native Wii U port");

    SDL_SetMainReady();

    if (SDL_Init(
            SDL_INIT_VIDEO |
            SDL_INIT_EVENTS |
            SDL_INIT_JOYSTICK |
            SDL_INIT_AUDIO) != 0)
    {
        WHBLogPrintf(
            "SDL_Init error: %s",
            SDL_GetError()
        );

        goto cleanup;
    }

    WHBLogPrintf(
        "Video driver: %s",
        SDL_GetCurrentVideoDriver()
    );

    error_init();
    error_ready = true;

    if (!wiiu_video_init())
    {
        WHBLogPrintf("Video initialization failed");
        goto cleanup;
    }

    SDL_Renderer *renderer =
        wiiu_video_get_renderer();

    if (!wiiu_ui_init(renderer))
    {
        WHBLogPrintf("UI initialization failed");
        goto cleanup;
    }

    if (!wiiu_covers_init())
    {
        WHBLogPrintf("Covers initialization failed");
    }

    if (!wiiu_browser_init(renderer))
    {
        WHBLogPrintf("Browser initialization failed");
        goto cleanup;
    }

    wiiu_controls_init();

    WHBLogPrintf("Application state: BROWSER");

    while (running)
    {
        SDL_Event event;

        while (SDL_PollEvent(&event))
        {
            if (event.type == SDL_QUIT)
                running = false;
        }

        if (!running)
            break;

        switch (state)
        {
            case APP_BROWSER:
            {
                wiiu_browser_update();

                if (wiiu_browser_take_rom(
                        rom_path,
                        sizeof(rom_path)))
                {
                    WHBLogPrintf(
                        "Application: launching ROM"
                    );

                    launch_error = false;

                    if (wiiu_emulation_start(rom_path))
                    {
                        state = APP_EMULATION;

                        WHBLogPrintf(
                            "Application state: EMULATION"
                        );

                        break;
                    }

                    wiiu_emulation_shutdown();

                    if (SDL_RenderSetLogicalSize(
                            renderer,
                            UI_WIDTH,
                            UI_HEIGHT) != 0)
                    {
                        goto cleanup;
                    }

                    WHBLogPrintf(
                        "Application: launch failed"
                    );

                    WHBLogPrintf(
                        "Application state: BROWSER"
                    );

                    launch_error = true;
                    error_time = SDL_GetTicks();
                }

                if (launch_error)
                {
                    if (SDL_GetTicks() - error_time < 2000)
                    {
                        SDL_Color background =
                            {16, 22, 32, 255};

                        SDL_Color warning =
                            {255, 130, 130, 255};

                        SDL_Color text =
                            {240, 244, 250, 255};

                        wiiu_ui_rect(
                            0, 0,
                            UI_WIDTH, UI_HEIGHT,
                            background
                        );

                        wiiu_ui_text(
                            "Unable to launch ROM",
                            240, 190,
                            warning, true
                        );

                        wiiu_ui_text(
                            "Returning to browser...",
                            290, 240,
                            text, false
                        );

                        SDL_RenderPresent(renderer);

                        break;
                    }

                    launch_error = false;
                }

                if (!wiiu_browser_draw())
                {
                    WHBLogPrintf(
                        "Browser rendering failed"
                    );

                    goto cleanup;
                }

                break;
            }

            case APP_EMULATION:
            {
                if (!wiiu_emulation_frame())
                {
                    WHBLogPrintf(
                        "Emulation frame failed"
                    );

                    goto cleanup;
                }

                break;
            }
        }
    }

    result = 0;

cleanup:

    WHBLogPrintf("Shutting down Genesis Plus GX");

    wiiu_emulation_shutdown();
    wiiu_controls_shutdown();
    wiiu_browser_shutdown();
    wiiu_covers_shutdown();
    wiiu_ui_shutdown();
    wiiu_video_shutdown();

    if (error_ready)
        error_shutdown();

    SDL_Quit();

    WHBLogPrintf("Shutdown complete");
    WHBLogUdpDeinit();

    return result;
}
