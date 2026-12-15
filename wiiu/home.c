#include <stdint.h>
#include <stddef.h>
#include <stdatomic.h>

#include <coreinit/systeminfo.h>
#include <proc_ui/procui.h>
#include <whb/log.h>

#include "home.h"

static bool initialized = false;
static BOOL original_enabled;

static atomic_bool capturing = false;
static atomic_bool requested = false;

static uint32_t home_callback(void *arg)
{
    (void)arg;

    if (atomic_load(&capturing))
        atomic_store(&requested, true);

    return 0;
}

bool wiiu_home_init(void)
{
    if (initialized)
        return true;

    if (!ProcUIIsRunning())
    {
        WHBLogPrintf("HOME: ProcUI unavailable");
        return false;
    }

    original_enabled = OSIsHomeButtonMenuEnabled();

    ProcUIRegisterCallback(
        PROCUI_CALLBACK_HOME_BUTTON_DENIED,
        home_callback,
        NULL,
        100
    );

    initialized = true;

    WHBLogPrintf("HOME: initialized");

    return true;
}

bool wiiu_home_capture(void)
{
    if (!initialized)
        return false;

    atomic_store(&requested, false);
    atomic_store(&capturing, true);

    OSEnableHomeButtonMenu(FALSE);

    if (OSIsHomeButtonMenuEnabled())
    {
        atomic_store(&capturing, false);
        atomic_store(&requested, false);

        OSEnableHomeButtonMenu(original_enabled);

        WHBLogPrintf("HOME: capture failed");
        return false;
    }

    WHBLogPrintf("HOME: captured");

    return true;
}

void wiiu_home_release(void)
{
    atomic_store(&capturing, false);
    atomic_store(&requested, false);

    if (!initialized)
        return;

    OSEnableHomeButtonMenu(original_enabled);

    WHBLogPrintf("HOME: released");
}

bool wiiu_home_take_request(void)
{
    return atomic_exchange(&requested, false);
}

void wiiu_home_shutdown(void)
{
    wiiu_home_release();
}
