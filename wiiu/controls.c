#include <SDL2/SDL.h>
#include <whb/log.h>

#include "shared.h"
#include "controls.h"

#define STICK_DEADZONE 6553

static SDL_GameController *controller = NULL;

int wiiu_controls_init(void)
{
    int count = SDL_NumJoysticks();

    WHBLogPrintf("Detected joysticks: %d", count);

    for (int i = 0; i < count; i++)
    {
        WHBLogPrintf("Joystick %d: %s",
                     i, SDL_JoystickNameForIndex(i));

        if (SDL_IsGameController(i))
        {
            controller = SDL_GameControllerOpen(i);

            if (controller)
            {
                WHBLogPrintf("Controller opened: %s",
                    SDL_GameControllerName(controller));

                return 1;
            }
        }
    }

    WHBLogPrintf("No compatible controller found");

    return 0;
}

static int button(SDL_GameControllerButton id)
{
    return SDL_GameControllerGetButton(controller, id);
}

int wiiu_input_update(void)
{
    input.pad[0] = 0;

    if (!controller ||
        !SDL_GameControllerGetAttached(controller))
    {
        return 1;
    }

    SDL_GameControllerUpdate();

    Sint16 axis_x = SDL_GameControllerGetAxis(
        controller, SDL_CONTROLLER_AXIS_LEFTX);

    Sint16 axis_y = SDL_GameControllerGetAxis(
        controller, SDL_CONTROLLER_AXIS_LEFTY);

    /* Directional pad and left analog stick */

    if (button(SDL_CONTROLLER_BUTTON_DPAD_UP) ||
        axis_y < -STICK_DEADZONE)
        input.pad[0] |= INPUT_UP;

    if (button(SDL_CONTROLLER_BUTTON_DPAD_DOWN) ||
        axis_y > STICK_DEADZONE)
        input.pad[0] |= INPUT_DOWN;

    if (button(SDL_CONTROLLER_BUTTON_DPAD_LEFT) ||
        axis_x < -STICK_DEADZONE)
        input.pad[0] |= INPUT_LEFT;

    if (button(SDL_CONTROLLER_BUTTON_DPAD_RIGHT) ||
        axis_x > STICK_DEADZONE)
        input.pad[0] |= INPUT_RIGHT;

    /* Mega Drive A, B, C */

    if (button(SDL_CONTROLLER_BUTTON_Y))
        input.pad[0] |= INPUT_A;

    if (button(SDL_CONTROLLER_BUTTON_B))
        input.pad[0] |= INPUT_B;

    if (button(SDL_CONTROLLER_BUTTON_A))
        input.pad[0] |= INPUT_C;

    /* Mega Drive X, Y, Z */

    if (button(SDL_CONTROLLER_BUTTON_LEFTSHOULDER))
        input.pad[0] |= INPUT_X;

    if (button(SDL_CONTROLLER_BUTTON_X))
        input.pad[0] |= INPUT_Y;

    if (button(SDL_CONTROLLER_BUTTON_RIGHTSHOULDER))
        input.pad[0] |= INPUT_Z;

    /* START and MODE */

    if (button(SDL_CONTROLLER_BUTTON_START))
        input.pad[0] |= INPUT_START;

    if (button(SDL_CONTROLLER_BUTTON_BACK))
        input.pad[0] |= INPUT_MODE;

    return 1;
}

void wiiu_controls_shutdown(void)
{
    if (controller)
    {
        SDL_GameControllerClose(controller);
        controller = NULL;
    }

    input.pad[0] = 0;
}
