#include "notifications.h"
#include <SDL2/SDL.h>
#include <whb/log.h>
#include <string.h>

#include "shared.h"
#include "controls.h"

#define STICK_DEADZONE 6553
#define PLAYER_COUNT 2

typedef enum
{
    PAD_STANDARD,
    PAD_WIIMOTE,
    PAD_NUNCHUK
} pad_type_t;

typedef struct
{
    SDL_Joystick *joystick;
    pad_type_t type;
    int pause_held;
} player_t;

static player_t players[PLAYER_COUNT];
static int gameplay_wait_release[PLAYER_COUNT];

/* Mega Drive controller ports */
static const int ports[PLAYER_COUNT] = {0, 4};

static int button(SDL_Joystick *joy, int index)
{
    if (index >= SDL_JoystickNumButtons(joy))
        return 0;

    return SDL_JoystickGetButton(joy, index);
}

static pad_type_t detect_type(const char *name)
{
    if (name && strstr(name, "Nunchuk"))
        return PAD_NUNCHUK;

    if (name && strstr(name, "Wii Remote"))
        return PAD_WIIMOTE;

    return PAD_STANDARD;
}

static void refresh_controllers(void)
{
    /* Release disconnected controllers */

    for (int p = 0; p < PLAYER_COUNT; p++)
    {
        if (players[p].joystick &&
            !SDL_JoystickGetAttached(players[p].joystick))
        {
            SDL_JoystickClose(players[p].joystick);
            players[p].joystick = NULL;

            input.pad[ports[p]] = 0;

            WHBLogPrintf("Player %d disconnected", p + 1);
            wiiu_osd_push(OSD_WARNING, p == 0 ?
                "Player 1 controller disconnected" :
                "Player 2 controller disconnected");
        }
    }

    /* Detect and assign connected controllers */

    int count = SDL_NumJoysticks();

    for (int i = 0; i < count; i++)
    {
        int player_index =
            SDL_JoystickGetDevicePlayerIndex(i);

        int p;

        if (player_index == 0)
            p = 0;
        else if (player_index > 0)
            p = 1;
        else
            continue;

        if (players[p].joystick)
            continue;

        SDL_Joystick *joy = SDL_JoystickOpen(i);

        if (!joy)
            continue;

        const char *name = SDL_JoystickName(joy);

        players[p].joystick = joy;
        players[p].type = detect_type(name);
        players[p].pause_held = 1;

        WHBLogPrintf("Player %d: %s",
                     p + 1,
                     name ? name : "Unknown");
        wiiu_osd_push(OSD_INFO, p == 0 ?
            "Player 1 controller connected" :
            "Player 2 controller connected");
    }
}

int wiiu_controls_init(void)
{
    memset(players, 0, sizeof(players));

    refresh_controllers();

    return 1;
}

static uint16_t read_controller(player_t *player)
{
    SDL_Joystick *joy = player->joystick;

    uint16_t pad = 0;

    if (!joy || !SDL_JoystickGetAttached(joy))
        return 0;

    /* Analog stick */

    if (SDL_JoystickNumAxes(joy) >= 2)
    {
        Sint16 x = SDL_JoystickGetAxis(joy, 0);
        Sint16 y = SDL_JoystickGetAxis(joy, 1);

        if (x < -STICK_DEADZONE)
            pad |= INPUT_LEFT;

        if (x > STICK_DEADZONE)
            pad |= INPUT_RIGHT;

        if (y < -STICK_DEADZONE)
            pad |= INPUT_UP;

        if (y > STICK_DEADZONE)
            pad |= INPUT_DOWN;
    }

    if (player->type == PAD_WIIMOTE)
    {
        /* Wii Remote held horizontally */

        if (button(joy, 12)) pad |= INPUT_DOWN;
        if (button(joy, 13)) pad |= INPUT_LEFT;
        if (button(joy, 14)) pad |= INPUT_UP;
        if (button(joy, 15)) pad |= INPUT_RIGHT;

        if (button(joy, 0)) pad |= INPUT_A;
        if (button(joy, 6)) pad |= INPUT_B;
        if (button(joy, 7)) pad |= INPUT_C;
    }
    else
    {
        /* Normal directional pad */

        if (button(joy, 12)) pad |= INPUT_LEFT;
        if (button(joy, 13)) pad |= INPUT_UP;
        if (button(joy, 14)) pad |= INPUT_RIGHT;
        if (button(joy, 15)) pad |= INPUT_DOWN;

        if (player->type == PAD_NUNCHUK)
        {
            /* Wii Remote + Nunchuk */

            if (button(joy, 0)) pad |= INPUT_A;
            if (button(joy, 1)) pad |= INPUT_B;
            if (button(joy, 3)) pad |= INPUT_C;

            if (button(joy, 6)) pad |= INPUT_X;
            if (button(joy, 7)) pad |= INPUT_Y;
            if (button(joy, 2)) pad |= INPUT_Z;
        }
        else
        {
            /* GamePad / Pro / Classic Controller */

            if (button(joy, 3)) pad |= INPUT_A;
            if (button(joy, 1)) pad |= INPUT_B;
            if (button(joy, 0)) pad |= INPUT_C;

            if (button(joy, 6)) pad |= INPUT_X;
            if (button(joy, 2)) pad |= INPUT_Y;
            if (button(joy, 7)) pad |= INPUT_Z;
        }
    }

    /* START and MODE */

    if (button(joy, 10)) pad |= INPUT_START;
    if (button(joy, 11)) pad |= INPUT_MODE;

    return pad;
}

void wiiu_controls_reset_pause(void)
{
    for (int p = 0; p < PLAYER_COUNT; p++)
        players[p].pause_held = 1;
}

int wiiu_controls_take_pause(void)
{
    int requested = 0;

    refresh_controllers();

    for (int p = 0; p < PLAYER_COUNT; p++)
    {
        player_t *player = &players[p];
        SDL_Joystick *joy = player->joystick;

        if (!joy || !SDL_JoystickGetAttached(joy))
            continue;

        int first = player->type == PAD_STANDARD ? 8 : 10;
        int left = button(joy, first);
        int right = button(joy, first + 1);

        if (left && right && !player->pause_held)
        {
            requested = 1;
            player->pause_held = 1;
        }
        else if (!left && !right)
        {
            player->pause_held = 0;
        }
    }

    return requested;
}

void wiiu_controls_reset_gameplay(void)
{
    for (int p = 0; p < PLAYER_COUNT; p++)
    {
        gameplay_wait_release[p] = 1;
        input.pad[ports[p]] = 0;
    }
}

int wiiu_input_update(void)
{
    refresh_controllers();

    for (int p = 0; p < PLAYER_COUNT; p++)
    {
        uint16_t pad = read_controller(&players[p]);

        if (gameplay_wait_release[p])
        {
            if (pad == 0)
                gameplay_wait_release[p] = 0;

            pad = 0;
        }

        input.pad[ports[p]] = pad;
    }

    return 1;
}

void wiiu_controls_shutdown(void)
{
    for (int p = 0; p < PLAYER_COUNT; p++)
    {
        if (players[p].joystick)
        {
            SDL_JoystickClose(players[p].joystick);
            players[p].joystick = NULL;
        }

        input.pad[ports[p]] = 0;
    }
}

/* Read physical controls for menu navigation */

uint32_t wiiu_controls_menu(void)
{
    refresh_controllers();

    uint32_t keys = 0;

    for (int p = 0; p < PLAYER_COUNT; p++)
    {
        player_t *player = &players[p];

        SDL_Joystick *joy = player->joystick;

        if (!joy || !SDL_JoystickGetAttached(joy))
            continue;

        if (button(joy, 10))
            keys |= MENU_PREVIEW;

        if (SDL_JoystickNumAxes(joy) >= 2)
        {
            Sint16 y = SDL_JoystickGetAxis(joy, 1);

            Sint16 x = SDL_JoystickGetAxis(joy, 0);

            if (x < -STICK_DEADZONE)
                keys |= MENU_LEFT;

            if (x > STICK_DEADZONE)
                keys |= MENU_RIGHT;

            if (y < -STICK_DEADZONE)
                keys |= MENU_UP;

            if (y > STICK_DEADZONE)
                keys |= MENU_DOWN;
        }

        if (player->type == PAD_WIIMOTE)
        {
            if (button(joy, 14))
                keys |= MENU_UP;

            if (button(joy, 12))
                keys |= MENU_DOWN;

            if (button(joy, 7))
                keys |= MENU_CONFIRM;

            if (button(joy, 6))
                keys |= MENU_BACK;

            if (button(joy, 13))
                keys |= MENU_PAGE_UP | MENU_LEFT;

            if (button(joy, 15))
                keys |= MENU_PAGE_DOWN | MENU_RIGHT;
        }
        else
        {
            if (button(joy, 12))
                keys |= MENU_LEFT;

            if (button(joy, 14))
                keys |= MENU_RIGHT;

            if (button(joy, 13))
                keys |= MENU_UP;

            if (button(joy, 15))
                keys |= MENU_DOWN;

            if (button(joy, 0))
                keys |= MENU_CONFIRM;

            if (button(joy, 1))
                keys |= MENU_BACK;

            if (player->type == PAD_NUNCHUK)
            {
                if (button(joy, 12))
                    keys |= MENU_PAGE_UP;

                if (button(joy, 14))
                    keys |= MENU_PAGE_DOWN;
            }
            else
            {
                if (button(joy, 6))
                    keys |= MENU_PAGE_UP;

                if (button(joy, 7))
                    keys |= MENU_PAGE_DOWN;
            }
        }
    }

    return keys;
}
