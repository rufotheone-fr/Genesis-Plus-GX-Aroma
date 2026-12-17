#include "notifications.h"
#include <SDL2/SDL.h>
#include <whb/log.h>
#include <string.h>

#include "shared.h"
#include "controls.h"

#include "pad_mapping.h"
#include "peripherals.h"
#include "controller_store.h"
#include "localization.h"
#include <stdio.h>
#define PLAYER_COUNT WIIU_PLAYER_COUNT
#define PHYSICAL_COUNT WIIU_PHYSICAL_COUNT

typedef struct
{
    SDL_Joystick *joystick;
    pad_family_t type;
    int pause_held;
    int announced;
    Uint32 changed;
} physical_pad_t;

static physical_pad_t physical[PHYSICAL_COUNT];
static int gameplay_wait_release[PLAYER_COUNT];
static int assignment[PLAYER_COUNT] = {0, WIIU_CONTROLLER_AUTO};

/* Mega Drive controller ports */
static const int ports[PLAYER_COUNT] = {0, 4};

static int button(SDL_Joystick *joy, int index)
{
    if (index >= SDL_JoystickNumButtons(joy))
        return 0;

    return SDL_JoystickGetButton(joy, index);
}

static pad_family_t detect_type(const char *name)
{
    if (name && strstr(name, "Nunchuk"))
        return PAD_NUNCHUK;

    if (name && strstr(name, "Wii Remote"))
        return PAD_WIIMOTE;

    if (name && strstr(name, "Classic")) return PAD_CLASSIC;
    if (name && strstr(name, "Pro Controller")) return PAD_PRO;
    return PAD_GAMEPAD;
}

static void refresh_controllers(void)
{
    for (int c = 0; c < PHYSICAL_COUNT; c++) {
        if (physical[c].joystick &&
            !SDL_JoystickGetAttached(physical[c].joystick)) {
            SDL_JoystickClose(physical[c].joystick);
            physical[c].joystick = NULL;
            peripheral_disconnect(c);
            physical[c].changed = SDL_GetTicks();
            WHBLogPrintf("Controller channel %d disconnected", c);
            for (int p = 0; p < PLAYER_COUNT; p++)
                if (assignment[p] == c) {
                    input.pad[ports[p]] = 0;
                    gameplay_wait_release[p] = 1;
                }
        }
    }

    int count = SDL_NumJoysticks();
    for (int i = 0; i < count; i++) {
        int c = SDL_JoystickGetDevicePlayerIndex(i);
        if (c < 0 || c >= PHYSICAL_COUNT || physical[c].joystick)
            continue;
        SDL_Joystick *joy = SDL_JoystickOpen(i);
        if (!joy) continue;
        physical[c].joystick = joy;
        physical[c].changed = SDL_GetTicks();
        for (int p = 0; p < PLAYER_COUNT; p++)
            if (assignment[p] == c) gameplay_wait_release[p] = 1;
        physical[c].type = detect_type(SDL_JoystickName(joy));
        physical[c].pause_held = 1;
        WHBLogPrintf("Controller channel %d: %s (instance %d)",
            c, SDL_JoystickName(joy), SDL_JoystickInstanceID(joy));
        if (c > 0 && assignment[1] == WIIU_CONTROLLER_AUTO && assignment[0] != c)
        {
            assignment[1] = c;
            gameplay_wait_release[1] = 1;
        }
    }

    /* Extension swaps can close and reopen the same channel in one poll. */
    for (int c = 0; c < PHYSICAL_COUNT; c++) {
        physical_pad_t *p = &physical[c];
        int online = wiiu_controls_connected(c);
        if (p->announced == online || SDL_GetTicks() - p->changed < 300) continue;
        p->announced = online;
        char msg[96];
        snprintf(msg, sizeof(msg), "%s %d - %s", TR("CHANNEL"), c,
                 TR(online ? "CONNECTED" : "DISCONNECTED"));
        wiiu_osd_push(online ? OSD_SUCCESS : OSD_WARNING, msg);
    }
}

void controls_restore(void)
{
    memcpy(assignment,controller_prefs.players,sizeof(assignment));
    if (assignment[1]==WIIU_CONTROLLER_AUTO)
        for (int c=1;c<PHYSICAL_COUNT;c++)
            if (assignment[0]!=c && wiiu_controls_connected(c)) {
                assignment[1]=c;
                break;
            }
    wiiu_controls_reset_gameplay();
    wiiu_controls_reset_pause();
}

int wiiu_controls_init(void)
{
    memset(physical, 0, sizeof(physical));

    refresh_controllers();
    for (int c = 0; c < PHYSICAL_COUNT; c++)
        physical[c].announced = wiiu_controls_connected(c);
    return 1;
}

int wiiu_pad_instance(int channel)
{
    return wiiu_controls_connected(channel) ?
        SDL_JoystickInstanceID(physical[channel].joystick) : -1;
}

pad_family_t wiiu_pad_family(int channel)
{
    return (unsigned)channel < PHYSICAL_COUNT ? physical[channel].type : PAD_GAMEPAD;
}

int wiiu_pad_sample(int channel, pad_sample_t *sample)
{
    *sample = (pad_sample_t){0};
    if (!wiiu_controls_connected(channel)) return 0;
    SDL_Joystick *joy = physical[channel].joystick;
    /* SDL also synthesizes buttons 16+ from sticks. Use raw axes only. */
    for (int i = 0; i < PAD_BUTTONS; i++)
        if (button(joy, i)) sample->held |= 1u << i;
    sample->axes = SDL_min(PAD_AXES, SDL_JoystickNumAxes(joy));
    for (int i = 0; i < sample->axes; ++i)
        sample->axis[i] = SDL_JoystickGetAxis(joy, i);
    sample->held |= pad_directions(sample);
    return 1;
}

sega_pad_mode_t wiiu_active_pad(int player)
{
    if ((unsigned)player >= PLAYER_COUNT) return SEGA_PAD_AUTO;
    switch (input.dev[ports[player]]) {
        case DEVICE_PAD2B: return SEGA_PAD_2B;
        case DEVICE_PAD3B: return SEGA_PAD_3B;
        case DEVICE_PAD6B: return SEGA_PAD_6B;
        default: return SEGA_PAD_AUTO;
    }
}

void wiiu_controls_reset_pause(void)
{
    for (int p = 0; p < PHYSICAL_COUNT; p++)
        physical[p].pause_held = 1;
}

int wiiu_controls_take_pause(void)
{
    int requested = 0;

    refresh_controllers();

    for (int p = 0; p < PHYSICAL_COUNT; p++)
    {
        physical_pad_t *player = &physical[p];
        SDL_Joystick *joy = player->joystick;

        if (!joy || !SDL_JoystickGetAttached(joy))
            continue;

        int first = (player->type == PAD_WIIMOTE || player->type == PAD_NUNCHUK) ? 10 : 8;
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
    peripheral_reset();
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
        if (peripheral_active(p)) {
            peripheral_update(p);
            continue;
        }
        int c = assignment[p];
        pad_sample_t sample;
        int connected = wiiu_pad_sample(c, &sample);
        uint16_t lines = 0;
        if (connected) {
            pad_family_t family = physical[c].type;
            pad_mapping_t *map = pad_profile(c, family, wiiu_active_pad(p));
            if (map) lines = pad_translate(map, sample.held);
            else {
                pad_mapping_t legacy = pad_defaults(family);
                lines = pad_translate(&legacy, sample.held);
            }
        }
        input.pad[ports[p]] = pad_gate(&gameplay_wait_release[p], connected,
                                       sample.held, lines);
    }
    if (peripheral_active(2)) peripheral_update(2);

    return 1;
}

void wiiu_controls_shutdown(void)
{
    for (int p = 0; p < PHYSICAL_COUNT; p++)
    {
        if (physical[p].joystick)
        {
            SDL_JoystickClose(physical[p].joystick);
            physical[p].joystick = NULL;
        }


    }
    for (int p = 0; p < PLAYER_COUNT; p++)
        input.pad[ports[p]] = 0;
}

/* Read physical controls for menu navigation */

uint32_t wiiu_controls_menu(void)
{
    refresh_controllers();

    uint32_t keys = 0;

    for (int p = 0; p < PHYSICAL_COUNT; p++)
    {
        physical_pad_t *player = &physical[p];

        SDL_Joystick *joy = player->joystick;

        if (!joy || !SDL_JoystickGetAttached(joy))
            continue;

        if (button(joy, 10))
            keys |= MENU_PREVIEW;
        if (button(joy, 11))
            keys |= MENU_MINUS;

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

int wiiu_controls_connected(int channel)
{
    return channel >= 0 && channel < PHYSICAL_COUNT &&
           physical[channel].joystick &&
           SDL_JoystickGetAttached(physical[channel].joystick);
}

const char *wiiu_controls_name(int channel)
{
    if (!wiiu_controls_connected(channel))
        return NULL;
    return SDL_JoystickName(physical[channel].joystick);
}

int wiiu_controls_assignment(int player)
{
    return player >= 0 && player < PLAYER_COUNT ?
        assignment[player] : WIIU_CONTROLLER_NONE;
}

int wiiu_controls_assign(int player, int channel)
{
    if (player < 0 || player >= PLAYER_COUNT ||
        channel < WIIU_CONTROLLER_NONE ||
        channel >= PHYSICAL_COUNT)
        return 0;

    int previous = assignment[player];
    if (previous == channel)
        return 1;

    if (channel >= 0) {
        for (int p = 0; p < PLAYER_COUNT; p++) {
            if (p != player && assignment[p] == channel)
                assignment[p] = previous >= 0 ?
                    previous : WIIU_CONTROLLER_NONE;
        }
    }

    assignment[player] = channel;
    memcpy(controller_prefs.players,assignment,sizeof(assignment));
    wiiu_controls_reset_gameplay();
    wiiu_controls_reset_pause();

    WHBLogPrintf("Controller assignment: P1=%d P2=%d",
                 assignment[0], assignment[1]);
    return 1;
}
