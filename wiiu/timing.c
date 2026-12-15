#include <SDL2/SDL.h>
#include <whb/log.h>

#include "shared.h"
#include "timing.h"

static Uint64 counter_frequency;
static Uint64 start_counter;
static Uint64 report_counter;
static Uint64 pause_counter;
static int timing_paused;

static unsigned int total_frames;
static unsigned int report_frames;

static double target_fps;
static double frame_period;
static double next_frame;

void wiiu_timing_init(void)
{
    counter_frequency = SDL_GetPerformanceFrequency();

    target_fps =
        (double)system_clock /
        (MCYCLES_PER_LINE * (vdp_pal ? 313 : 262));

    frame_period =
        (double)counter_frequency / target_fps;

    start_counter = SDL_GetPerformanceCounter();
    report_counter = start_counter;

    next_frame = 0.0;
    pause_counter = 0;
    timing_paused = 0;

    total_frames = 0;
    report_frames = 0;

    WHBLogPrintf("Timing initialization");
    WHBLogPrintf("Video standard: %s",
                 vdp_pal ? "PAL" : "NTSC");

    WHBLogPrintf("Master clock: %u Hz",
                 (unsigned int)system_clock);

    WHBLogPrintf("Target FPS: %.4f", target_fps);
    WHBLogPrintf("Frame duration: %.4f ms",
                 1000.0 / target_fps);

    WHBLogPrintf("Frame pacing: enabled");
}

int wiiu_timing_should_emulate(void)
{
    if (timing_paused || !counter_frequency)
        return 0;

    double now =
        (double)(SDL_GetPerformanceCounter() -
                 start_counter);

    /* Resynchronize after a long interruption */
    if (now - next_frame > frame_period * 4.0)
    {
        next_frame = now;
    }

    /* The next emulated frame is not due yet */
    if (now < next_frame)
    {
        return 0;
    }

    /* Schedule the next emulated frame */
    next_frame += frame_period;

    return 1;
}

void wiiu_timing_frame(void)
{
    Uint64 now = SDL_GetPerformanceCounter();

    total_frames++;
    report_frames++;

    double elapsed =
        (double)(now - report_counter) /
        counter_frequency;

    if (elapsed >= 5.0)
    {
        double measured_fps =
            report_frames / elapsed;

        double speed =
            measured_fps / target_fps * 100.0;

        WHBLogPrintf(
            "Timing: %s | FPS: %.3f / %.3f | Speed: %.2f%%",
            vdp_pal ? "PAL" : "NTSC",
            measured_fps,
            target_fps,
            speed
        );

        report_counter = now;
        report_frames = 0;
    }
}

void wiiu_timing_pause(void)
{
    if (!counter_frequency || timing_paused)
        return;

    pause_counter = SDL_GetPerformanceCounter();
    timing_paused = 1;
}

void wiiu_timing_resume(void)
{
    if (!counter_frequency || !timing_paused)
        return;

    Uint64 now = SDL_GetPerformanceCounter();
    Uint64 paused_ticks = now - pause_counter;

    start_counter += paused_ticks;
    report_counter += paused_ticks;

    next_frame = (double)(now - start_counter);

    pause_counter = 0;
    timing_paused = 0;
}

void wiiu_timing_shutdown(void)
{
    if (!counter_frequency)
        return;

    Uint64 end_counter = timing_paused
        ? pause_counter
        : SDL_GetPerformanceCounter();

    double elapsed =
        (double)(end_counter - start_counter) /
        counter_frequency;

    if (elapsed > 0.0)
    {
        WHBLogPrintf(
            "Timing summary: %u frames in %.2f seconds",
            total_frames,
            elapsed
        );

        WHBLogPrintf(
            "Average FPS: %.3f",
            total_frames / elapsed
        );
    }

    counter_frequency = 0;
    pause_counter = 0;
    timing_paused = 0;
}
