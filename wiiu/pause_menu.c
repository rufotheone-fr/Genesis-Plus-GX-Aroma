#include "video.h"
#include "menu_overlay.h"
#include "notifications.h"
#include "pause_menu.h"
#include "video_settings.h"
#include "ui.h"
#include "controls.h"

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

#define PAUSE_ITEMS 5
#define PAUSE_ROW_HEIGHT 42

static SDL_Renderer *renderer = NULL;
static char game_name[512];
static char error_message[256];

static int selected = 0;
static bool video_open = false;
static bool confirm_restart = false;
static int confirm_selected = 0;
static uint32_t previous_keys = 0;
static bool wait_release = true;

static const char *const items[PAUSE_ITEMS] =
{
    "Resume game",
    "Restart game",
    "Video settings",
    "ROM browser",
    "Exit emulator"
};

static const pause_menu_action_t actions[PAUSE_ITEMS] =
{
    PAUSE_ACTION_RESUME,
    PAUSE_ACTION_RESTART,
    PAUSE_ACTION_VIDEO,
    PAUSE_ACTION_BROWSER,
    PAUSE_ACTION_EXIT
};

static const SDL_Color background = {17, 21, 28, 255};
static const SDL_Color panel      = {27, 34, 45, 255};
static const SDL_Color selection  = {41, 75, 114, 255};
static const SDL_Color accent     = {139, 194, 255, 255};
static const SDL_Color text       = {232, 237, 245, 255};
static const SDL_Color muted      = {154, 168, 186, 255};
static const SDL_Color border     = {52, 65, 82, 255};

void wiiu_pause_menu_open(
    SDL_Renderer *target,
    const char *name)
{
    renderer = target;
    video_open = false;
    confirm_restart = false;
    confirm_selected = 0;
    error_message[0] = 0;

    snprintf(
        game_name,
        sizeof(game_name),
        "%s",
        name ? name : ""
    );

    selected = 0;
    previous_keys = 0;
    wait_release = true;
}

void wiiu_pause_menu_set_error(const char *message)
{
    snprintf(error_message, sizeof(error_message),
             "%s", message ? message : "");
}

void wiiu_pause_menu_close(void)
{
    renderer = NULL;
    video_open = false;
    game_name[0] = '\0';
    selected = 0;
    previous_keys = 0;
    wait_release = true;
}

pause_menu_action_t wiiu_pause_menu_update(void)
{
    if (!renderer)
        return PAUSE_ACTION_NONE;

    if (video_open)
    {
        if (wiiu_video_settings_update())
        {
            video_open = false;
            wait_release = true;
        }
        return PAUSE_ACTION_NONE;
    }

    uint32_t keys = wiiu_controls_menu();

    if (wait_release)
    {
        previous_keys = keys;

        if (!keys)
            wait_release = false;

        return PAUSE_ACTION_NONE;
    }

    uint32_t pressed = keys & ~previous_keys;
    previous_keys = keys;

    if (confirm_restart)
    {
        if (pressed & MENU_BACK)
        {
            confirm_restart = false;
            wait_release = true;
            return PAUSE_ACTION_NONE;
        }

        if (pressed & (MENU_UP | MENU_DOWN))
            confirm_selected = 1 - confirm_selected;

        if (pressed & MENU_CONFIRM)
        {
            confirm_restart = false;
            wait_release = true;

            if (confirm_selected == 1)
                return PAUSE_ACTION_RESTART;
        }

        return PAUSE_ACTION_NONE;
    }

    if (pressed & MENU_BACK)
        return PAUSE_ACTION_RESUME;

    if (pressed & MENU_UP)
        selected = (selected + PAUSE_ITEMS - 1) % PAUSE_ITEMS;
    else if (pressed & MENU_DOWN)
        selected = (selected + 1) % PAUSE_ITEMS;

    if (pressed & MENU_CONFIRM)
    {
        if (actions[selected] == PAUSE_ACTION_RESTART)
        {
            confirm_restart = true;
            confirm_selected = 0;
            error_message[0] = 0;
            wait_release = true;
            return PAUSE_ACTION_NONE;
        }

        if (actions[selected] == PAUSE_ACTION_VIDEO)
        {
            video_open = true;
            wiiu_video_settings_open(renderer);
            return PAUSE_ACTION_NONE;
        }

        return actions[selected];
    }

    return PAUSE_ACTION_NONE;
}

int wiiu_pause_menu_draw(void)
{
    if (video_open)
        return wiiu_video_settings_draw();

    if (!renderer)
        return 0;

    SDL_RenderSetLogicalSize(
        renderer, UI_WIDTH, UI_HEIGHT
    );

    SDL_SetRenderDrawColor(
        renderer,
        background.r,
        background.g,
        background.b,
        background.a
    );

    SDL_RenderClear(renderer);

    if (!confirm_restart)
    {
        wiiu_video_draw_preview();
        wiiu_menu_overlay_draw(renderer, 12, 12, 400, 456);
    }

    if (confirm_restart)
    {
        const char *title = "RESTART GAME?";
        const char *message = "Current unsaved progress will be lost.";
        const char *notice = "SRAM will be saved before restarting.";
        const char *help = "Up / Down: Navigate    A: Select    B: Cancel";

        wiiu_ui_text(title,
            (UI_WIDTH - wiiu_ui_text_width(title, true)) / 2,
            40, accent, true);

        wiiu_ui_text(message,
            (UI_WIDTH - wiiu_ui_text_width(message, false)) / 2,
            110, text, false);

        wiiu_ui_text(notice,
            (UI_WIDTH - wiiu_ui_text_width(notice, false)) / 2,
            150, muted, false);

        for (int i = 0; i < 2; i++)
        {
            int y = 220 + i * 64;
            bool active = i == confirm_selected;

            wiiu_ui_rect(227, y, 400, 48,
                active ? selection : panel);

            if (active)
                wiiu_ui_rect(227, y, 4, 48, accent);

            wiiu_ui_text_centered(
                i == 0 ? "Cancel" : "Restart game",
                252, y, 48,
                active ? accent : text, active);
        }

        wiiu_ui_rect(50, 407, 754, 2, border);

        wiiu_ui_text(help,
            (UI_WIDTH - wiiu_ui_text_width(help, false)) / 2,
            430, muted, false);

        wiiu_osd_draw(renderer);
    SDL_RenderPresent(renderer);
        return 1;
    }

    wiiu_ui_text(
        "PAUSED",
        212 - wiiu_ui_text_width("PAUSED", true) / 2,
        30, accent, true
    );

    int name_width = wiiu_ui_text_width(game_name, false);

    if (name_width > 368)
        name_width = 368;

    wiiu_ui_text_fit(
        game_name,
        212 - name_width / 2,
        80, 368, muted, false
    );

    wiiu_ui_rect(28, 120, 368, 2, border);

    for (int i = 0; i < PAUSE_ITEMS; i++)
    {
        int y = 135 + i * (PAUSE_ROW_HEIGHT + 8);
        bool active = i == selected;

        wiiu_ui_rect(
            24, y, 376, PAUSE_ROW_HEIGHT,
            active ? selection : panel
        );

        if (active)
            wiiu_ui_rect(24, y, 4, PAUSE_ROW_HEIGHT, accent);

        wiiu_ui_text_centered(
            items[i],
            212 - wiiu_ui_text_width(items[i], active) / 2,
            y, PAUSE_ROW_HEIGHT,
            active ? accent : text,
            active
        );
    }

    wiiu_ui_rect(28, 407, 368, 2, border);

    if (error_message[0])
    {
        const SDL_Color warning = {255, 130, 130, 255};

        wiiu_ui_text_fit(
            error_message,
            28, 416, 368, warning, false
        );

        wiiu_osd_draw(renderer);
    SDL_RenderPresent(renderer);
        return 1;
    }

    const char *help =
        "A: Select    B: Resume";

    wiiu_ui_text(
        help,
        212 - wiiu_ui_text_width(help, false) / 2,
        430, muted, false
    );

    wiiu_osd_draw(renderer);
    SDL_RenderPresent(renderer);

    return 1;
}
