#include "version.h"
#include "localization.h"
#include "notifications.h"
#define SDL_MAIN_HANDLED

#include <SDL2/SDL.h>
#include <stdio.h>
#include <stdbool.h>
#include <stdint.h>
#include "home.h"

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
#include "zip_browser.h"
#include "pause_menu.h"
#include "mapping_menu.h"
#include "peripherals.h"
#include "controller_store.h"
#include "fileio.h"

typedef enum
{
    APP_BROWSER,
    APP_ZIP_BROWSER,
    APP_EMULATION,
    APP_PAUSED,
    APP_ERROR

} app_state_t;

/* Error screen state */

static const char *error_message = NULL;

static bool error_wait_release = true;

static app_state_t error_return_state = APP_BROWSER;

/* Display an error */

static void show_error(
    app_state_t *state,
    const char *message,
    app_state_t return_state)
{
    error_message = message;

    error_wait_release = true;
    error_return_state = return_state;

    *state = APP_ERROR;

    WHBLogPrintf(
        "Application error: %s",
        message
    );
}

/* Draw error screen */

static void draw_error(SDL_Renderer *renderer)
{
    const SDL_Color background =
        {16, 22, 32, 255};

    const SDL_Color warning =
        {255, 130, 130, 255};

    const SDL_Color text =
        {240, 244, 250, 255};

    const SDL_Color muted =
        {166, 184, 207, 255};

    wiiu_ui_rect(
        0, 0,
        UI_WIDTH, UI_HEIGHT,
        background
    );

    const char *title =
        "Unable to launch ROM";

    int width =
        wiiu_ui_text_width(title, true);

    wiiu_ui_text(
        title,
        (UI_WIDTH - width) / 2,
        150,
        warning, true
    );

    const char *message =
        error_message ?
        error_message : "Unknown error";

    width =
        wiiu_ui_text_width(message, false);

    wiiu_ui_text_fit(
        message,
        width < 806 ?
            (UI_WIDTH - width) / 2 : 24,
        215,
        806,
        text, false
    );

    wiiu_ui_footer(TR("ERROR_HELP"),NULL,muted,0);

    wiiu_osd_draw(renderer);
    SDL_RenderPresent(renderer);
}

/* Process error screen input */

static bool dismiss_error(void)
{
    uint32_t keys = wiiu_controls_menu();

    if (error_wait_release)
    {
        if (keys == 0)
            error_wait_release = false;

        return false;
    }

    return (keys & (MENU_CONFIRM | MENU_BACK)) != 0;
}

/* Main application */

int main(int argc, char **argv)
{
    int result = 1;

    bool running = true;
    bool error_ready = false;

    app_state_t state = APP_BROWSER;

    char rom_path[STORAGE_PATH_MAX] = {0};

    WHBLogUdpInit();

    WHBLogPrintf(APP_DISPLAY_NAME);
    WHBLogPrintf("Version " APP_VERSION " - " APP_STATUS);
    WHBLogPrintf("RuFo_ThE_oNe - Native Wii U port");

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
        goto cleanup;

    SDL_Renderer *renderer =
        wiiu_video_get_renderer();

    if (!wiiu_ui_init(renderer))
        goto cleanup;

    wiiu_language_load();
    WHBLogPrintf("Interface language: %s",
                 wiiu_language_name(wiiu_language_get()));

    if (!wiiu_covers_init())
    {
        WHBLogPrintf(
            "Covers initialization failed"
        );
    }

    if (!wiiu_browser_init(renderer))
        goto cleanup;

    wiiu_controls_init();
    controllers_load();

    if (!wiiu_home_init())
        WHBLogPrintf("HOME initialization failed: fallback enabled");

    WHBLogPrintf(
        "Application state: BROWSER"
    );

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
            /* Main ROM browser */

            case APP_BROWSER:
            {
                wiiu_browser_update();

                if (wiiu_browser_take_rom(
                        rom_path,
                        sizeof(rom_path)))
                {
                    int started = 0;

                    if (wiiu_file_is_zip(rom_path))
                    {
                        zip_browser_result_t status =
                            wiiu_zip_browser_open(
                                renderer,
                                rom_path
                            );

                        if (status == ZIP_BROWSER_ERROR)
                        {
                            wiiu_zip_browser_close();

                            show_error(
                                &state,
                                "Cannot read ZIP archive.",
                                APP_BROWSER
                            );

                            break;
                        }

                        if (status == ZIP_BROWSER_EMPTY)
                        {
                            wiiu_zip_browser_close();

                            show_error(
                                &state,
                                "No compatible ROM in ZIP archive.",
                                APP_BROWSER
                            );

                            break;
                        }

                        if (status == ZIP_BROWSER_MULTIPLE)
                        {
                            state = APP_ZIP_BROWSER;

                            WHBLogPrintf(
                                "Application state: ZIP_BROWSER"
                            );

                            break;
                        }

                        const zip_entry_t *entry =
                            wiiu_zip_browser_selected();

                        started =
                            wiiu_emulation_start_zip(
                                rom_path,
                                entry
                            );

                        wiiu_zip_browser_close();
                    }
                    else
                    {
                        started =
                            wiiu_emulation_start(rom_path);
                    }

                    if (started)
                    {
                        state = APP_EMULATION;

                        wiiu_controls_reset_pause();
                        wiiu_controls_reset_gameplay();

                        if (!wiiu_home_capture())
                        {
                            WHBLogPrintf("HOME unavailable: use fallback combo");
                            wiiu_osd_push(OSD_WARNING,
                                "Pause: ZL + ZR / PLUS + MINUS");
                        }
                        else
                        {
                            wiiu_osd_push(OSD_INFO,
                                "HOME: Pause menu");
                        }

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
                        goto cleanup;

                    show_error(
                        &state,
                        "ROM loading failed.",
                        APP_BROWSER
                    );

                    break;
                }

                if (!wiiu_browser_draw())
                    goto cleanup;

                break;
            }

            /* ZIP ROM selector */

            case APP_ZIP_BROWSER:
            {
                zip_browser_action_t action =
                    wiiu_zip_browser_update();

                if (action == ZIP_ACTION_BACK)
                {
                    wiiu_zip_browser_close();

                    wiiu_browser_reset_input();

                    state = APP_BROWSER;

                    WHBLogPrintf(
                        "Application state: BROWSER"
                    );

                    break;
                }

                if (action == ZIP_ACTION_LAUNCH)
                {
                    const zip_entry_t *entry =
                        wiiu_zip_browser_selected();

                    int started =
                        wiiu_emulation_start_zip(
                            rom_path,
                            entry
                        );

                    wiiu_zip_browser_close();

                    if (started)
                    {
                        state = APP_EMULATION;

                        wiiu_controls_reset_pause();
                        wiiu_controls_reset_gameplay();

                        if (!wiiu_home_capture())
                        {
                            WHBLogPrintf("HOME unavailable: use fallback combo");
                            wiiu_osd_push(OSD_WARNING,
                                "Pause: ZL + ZR / PLUS + MINUS");
                        }
                        else
                        {
                            wiiu_osd_push(OSD_INFO,
                                "HOME: Pause menu");
                        }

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
                        goto cleanup;

                    show_error(
                        &state,
                        "Selected ZIP ROM could not be loaded.",
                        APP_BROWSER
                    );

                    break;
                }

                if (!wiiu_zip_browser_draw())
                    goto cleanup;

                break;
            }

            /* Running game */

            case APP_EMULATION:
            {
                int home_request = wiiu_home_take_request();
                int fallback_request = wiiu_controls_take_pause();

                if (home_request || fallback_request)
                {
                    WHBLogPrintf(
                        "Pause requested: %s",
                        home_request ? "HOME" : "fallback"
                    );

                    if (wiiu_emulation_pause())
                    {
                        wiiu_pause_menu_open(
                            renderer,
                            wiiu_emulation_game_name()
                        );

                        state = APP_PAUSED;

                        WHBLogPrintf(
                            "Application state: PAUSED"
                        );

                        break;
                    }

                    WHBLogPrintf("Pause refused");
                }

                if (!wiiu_emulation_frame())
                {
                    WHBLogPrintf(
                        "Emulation frame failed"
                    );

                    goto cleanup;
                }

                break;
            }

            /* Paused game */

            case APP_PAUSED:
            {
                int testing = mapping_testing() || peripheral_testing();
                int home_request = wiiu_home_take_request();
                int fallback_request = wiiu_controls_take_pause();

                pause_menu_action_t action =
                    wiiu_pause_menu_update();

                if (!testing && !mapping_testing() && !peripheral_testing() && (home_request || fallback_request))
                    action = PAUSE_ACTION_RESUME;

                if (action == PAUSE_ACTION_RESTART)
                {
                    if (wiiu_emulation_restart())
                    {
                        wiiu_pause_menu_set_error(NULL);
                        action = PAUSE_ACTION_RESUME;
                    }
                    else
                    {
                        wiiu_pause_menu_set_error(
                            "Restart refused - SRAM save failed."
                        );
                        action = PAUSE_ACTION_NONE;
                    }
                }

                if (action == PAUSE_ACTION_RESUME)
                {
                    if (SDL_RenderSetLogicalSize(renderer, 854, 480) == 0 &&
                        wiiu_emulation_resume())
                    {
                        wiiu_pause_menu_close();
                        wiiu_controls_reset_pause();
                        wiiu_controls_reset_gameplay();

                        state = APP_EMULATION;

                        WHBLogPrintf(
                            "Application state: EMULATION (resumed)"
                        );

                        break;
                    }

                    WHBLogPrintf("Resume refused");
                    wiiu_pause_menu_set_error(
                        "Unable to resume game."
                    );
                }
                else if (action == PAUSE_ACTION_BROWSER ||
                         action == PAUSE_ACTION_EXIT)
                {
                    if (wiiu_emulation_stop())
                    {
                        wiiu_pause_menu_close();
                        wiiu_home_release();

                        if (action == PAUSE_ACTION_EXIT)
                        {
                            running = false;
                            break;
                        }

                        if (SDL_RenderSetLogicalSize(
                                renderer, UI_WIDTH, UI_HEIGHT) != 0)
                            goto cleanup;

                        wiiu_browser_reset_input();
                        state = APP_BROWSER;

                        WHBLogPrintf("Application state: BROWSER");
                        break;
                    }

                    wiiu_pause_menu_set_error(
                        "Exit refused - SRAM save failed."
                    );
                }

                if (!wiiu_pause_menu_draw())
                    goto cleanup;

                break;
            }

            /* Error screen */

            case APP_ERROR:
            {
                if (dismiss_error())
                {
                    wiiu_browser_reset_input();

                    state = error_return_state;

                    WHBLogPrintf(
                        "Application state: BROWSER"
                    );

                    break;
                }

                draw_error(renderer);

                break;
            }
        }
    }

    result = 0;

cleanup:

    WHBLogPrintf(
        "Shutting down Genesis Plus GX"
    );

    wiiu_home_shutdown();

    wiiu_emulation_shutdown();
    controllers_retry();
    wiiu_controls_shutdown();

    wiiu_pause_menu_close();
    wiiu_zip_browser_close();
    wiiu_browser_shutdown();

    wiiu_covers_shutdown();
    WHBLogPrintf("DEBUG: before wiiu_ui_shutdown();");
    wiiu_ui_shutdown();
    WHBLogPrintf("DEBUG: after wiiu_ui_shutdown();");
    WHBLogPrintf("DEBUG: before wiiu_video_shutdown();");
    wiiu_video_shutdown();
    WHBLogPrintf("DEBUG: after wiiu_video_shutdown();");

    if (error_ready)
        error_shutdown();

    WHBLogPrintf("DEBUG: before SDL_Quit();");
    SDL_Quit();
    WHBLogPrintf("DEBUG: after SDL_Quit();");

    WHBLogPrintf("Shutdown complete");

    WHBLogUdpDeinit();

    return result;
}
