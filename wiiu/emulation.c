#include <SDL2/SDL.h>
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include <zlib.h>
#include <whb/log.h>

#include "shared.h"
#include "emulation.h"
#include "peripherals.h"
#include "video.h"
#include "audio.h"
#include "timing.h"
#include "saves.h"
#include "bram.h"
#include "video_profiles.h"

#define VIDEO_WIDTH     1024
#define VIDEO_HEIGHT    576
#define SOUND_FREQUENCY 48000

static uint16_t framebuffer[VIDEO_WIDTH * VIDEO_HEIGHT]
    __attribute__((aligned(64)));

static bool core_audio_ready = false;
static bool platform_audio_ready = false;
static bool timing_ready = false;
static bool emulation_ready = false;
static bool emulation_paused = false;
static bool video_invalidated = true;

/* Identity of the currently loaded ROM */
static uint32_t rom_crc = 0;
static uint32_t rom_size = 0;

int wiiu_emulation_start(char *path)
{
    if (!path || !path[0] || emulation_ready)
        return 0;

    if (strlen(path) >= sizeof(rompath))
    {
        WHBLogPrintf(
            "Emulation: ROM path exceeds %u bytes",
            (unsigned int)(sizeof(rompath) - 1)
        );

        return 0;
    }

    WHBLogPrintf("Emulation: loading %s", path);

    cdd_unload();
    set_config_defaults();
    old_system[0]=old_system[1]=-1;

    system_bios = 0;
    memset(boot_rom, 0xFF, sizeof(boot_rom));

    memset(&bitmap, 0, sizeof(t_bitmap));
    memset(framebuffer, 0, sizeof(framebuffer));
    video_invalidated = true;

    bitmap.width = VIDEO_WIDTH;
    bitmap.height = VIDEO_HEIGHT;
    bitmap.pitch = VIDEO_WIDTH * sizeof(uint16_t);
    bitmap.data = (unsigned char *)framebuffer;
    bitmap.viewport.changed = 3;

    if (!load_rom(path))
    {
        WHBLogPrintf("Emulation: ROM loading failed");
        cdd_unload();
        return 0;
    }

    if (system_hw != SYSTEM_MCD &&
        system_hw != SYSTEM_MD &&
        system_hw != SYSTEM_SMS &&
        system_hw != SYSTEM_SMS2 &&
        system_hw != SYSTEM_GG &&
        system_hw != SYSTEM_SG &&
        system_hw != SYSTEM_SGII &&
        system_hw != SYSTEM_SGII_RAM_EXT &&
        system_hw != SYSTEM_MARKIII)
    {
        WHBLogPrintf(
            "Emulation: hardware not yet enabled: 0x%02X",
            system_hw
        );

        goto failure;
    }

    WHBLogPrintf(
        "Emulation: game: %.48s",
        rominfo.international
    );

    if (system_hw != SYSTEM_MCD)
    {
        /* Identify ROM before cartridge hardware initialization */

        if (cart.romsize <= 0 || cart.romsize > MAXROMSIZE)
        {
            WHBLogPrintf("Emulation: invalid ROM size");
            goto failure;
        }

        rom_size = (uint32_t)cart.romsize;

        rom_crc = (uint32_t)crc32(
            crc32(0L, Z_NULL, 0),
            cart.rom,
            rom_size
        );

        WHBLogPrintf(
            "ROM identity: CRC32=%08lX SIZE=%lu",
            (unsigned long)rom_crc,
            (unsigned long)rom_size
        );

    }

    if (audio_init(SOUND_FREQUENCY, 0) != 0)
    {
        WHBLogPrintf("Emulation: core audio init failed");
        goto failure;
    }

    core_audio_ready = true;

    system_init();
    system_reset();
    peripheral_start();

    /* Initialize and load persistent backup RAM */

    if (system_hw == SYSTEM_MCD)
    {
        if (!wiiu_bram_load())
            goto failure;
    }
    else if (!wiiu_saves_init(rom_crc, rom_size))
    {
        WHBLogPrintf(
            "Emulation: SRAM initialization failed"
        );

        goto failure;
    }

    if (!wiiu_saves_load())
    {
        WHBLogPrintf(
            "Emulation: SRAM loading failed"
        );

        goto failure;
    }

    if (!wiiu_audio_init())
    {
        WHBLogPrintf("Emulation: audio init failed");
        goto failure;
    }

    platform_audio_ready = true;

    if (SDL_RenderSetLogicalSize(
            wiiu_video_get_renderer(),
            854, 480) != 0)
    {
        WHBLogPrintf(
            "Emulation: logical size error: %s",
            SDL_GetError()
        );

        goto failure;
    }

    wiiu_video_profile_load();
    wiiu_timing_init();

    timing_ready = true;
    emulation_ready = true;
    emulation_paused = false;

    WHBLogPrintf("Emulation: started");

    return 1;

failure:

    wiiu_emulation_shutdown();

    return 0;
}


int wiiu_emulation_start_zip(
    char *path,
    const zip_entry_t *entry)
{
    if (!wiiu_zip_select(path, entry))
    {
        WHBLogPrintf(
            "Emulation: invalid ZIP selection"
        );

        return 0;
    }

    int result = wiiu_emulation_start(path);

    wiiu_zip_clear_selection();

    return result;
}

void wiiu_emulation_invalidate_video(void)
{
    memset(framebuffer, 0, sizeof(framebuffer));
    video_invalidated = true;
}

int wiiu_emulation_frame(void)
{
    if (!emulation_ready || emulation_paused)
        return 0;

    if (wiiu_timing_should_emulate())
    {
        if (system_hw == SYSTEM_MCD)
            system_frame_scd(0);
        else if (system_hw == SYSTEM_MD)
            system_frame_gen(0);
        else
            system_frame_sms(0);

        video_invalidated = false;
        wiiu_timing_frame();

        if (!wiiu_audio_update())
            return 0;
    }

    if (video_invalidated)
        return 1;

    return wiiu_video_draw();
}

const char *wiiu_emulation_game_name(void)
{
    return rominfo.international;
}

int wiiu_emulation_pause(void)
{
    if (!emulation_ready)
        return 0;

    if (emulation_paused)
        return 1;

    wiiu_audio_pause();
    wiiu_timing_pause();
    peripheral_reset();

    emulation_paused = true;

    WHBLogPrintf("Emulation: paused");

    return 1;
}

int wiiu_emulation_resume(void)
{
    if (!emulation_ready)
        return 0;

    if (!emulation_paused)
        return 1;

    wiiu_video_profile_save();
    wiiu_audio_resume();
    wiiu_timing_resume();

    emulation_paused = false;

    WHBLogPrintf("Emulation: resumed");

    return 1;
}

int wiiu_emulation_restart(void)
{
    if (!emulation_ready)
        return 0;

    if (!(system_hw == SYSTEM_MCD ? wiiu_bram_save() : wiiu_saves_save()))
    {
        WHBLogPrintf(
            "Emulation: restart refused - backup RAM save failed"
        );

        return 0;
    }

    wiiu_audio_pause();

    system_reset();

    bitmap.viewport.changed = 3;

    wiiu_timing_shutdown();
    wiiu_timing_init();

    if (emulation_paused)
        wiiu_timing_pause();
    else
        wiiu_audio_resume();

    WHBLogPrintf("Emulation: restarted");

    return 1;
}


static void release_session(void)
{
    if (emulation_ready)
        wiiu_video_profile_save();
    wiiu_video_profile_close();

    wiiu_bram_shutdown();
    wiiu_saves_shutdown();

    if (timing_ready)
    {
        wiiu_timing_shutdown();
        timing_ready = false;
    }

    if (platform_audio_ready)
    {
        wiiu_audio_shutdown();
        platform_audio_ready = false;
    }

    if (core_audio_ready)
    {
        audio_shutdown();
        core_audio_ready = false;
    }

    cdd_unload();

    emulation_ready = false;
    emulation_paused = false;

    rom_crc = 0;
    rom_size = 0;
}


/* Stop a game without losing unsaved SRAM on failure */

int wiiu_emulation_stop(void)
{
    if (emulation_ready && !(system_hw == SYSTEM_MCD ? wiiu_bram_save() : wiiu_saves_save()))
    {
        WHBLogPrintf(
            "Emulation: stop refused - backup RAM save failed"
        );

        return 0;
    }

    release_session();

    WHBLogPrintf("Emulation: stopped");

    return 1;
}


/* Final application cleanup */

void wiiu_emulation_shutdown(void)
{
    if (emulation_ready && !(system_hw == SYSTEM_MCD ? wiiu_bram_save() : wiiu_saves_save()))
    {
        WHBLogPrintf(
            "Emulation: WARNING - backup RAM save failed"
        );
    }

    release_session();
}
