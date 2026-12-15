#include <SDL2/SDL.h>
#include <stdint.h>
#include <whb/log.h>

#include "shared.h"
#include "audio.h"

#define AUDIO_FREQUENCY 48000
#define AUDIO_CHANNELS  2
#define AUDIO_SAMPLES   1024

#define AUDIO_BYTES_PER_SECOND \
    (AUDIO_FREQUENCY * AUDIO_CHANNELS * sizeof(int16_t))

#define AUDIO_MAX_QUEUE \
    (AUDIO_BYTES_PER_SECOND / 10)

#define AUDIO_REPORT_INTERVAL 5000

static SDL_AudioDeviceID device = 0;

static int16_t soundframe[4096]
    __attribute__((aligned(64)));

/* Audio diagnostics */

static Uint64 generated_samples;
static Uint64 queued_samples;
static Uint64 dropped_samples;

static unsigned int dropped_blocks;
static unsigned int queue_errors;
static unsigned int empty_checks;

static Uint32 queue_min;
static Uint32 queue_max;

static Uint64 report_time;

static double queue_to_ms(Uint32 bytes)
{
    return (double)bytes * 1000.0 /
           AUDIO_BYTES_PER_SECOND;
}

static void audio_report(Uint32 current_queue)
{
    Uint64 now = SDL_GetTicks64();

    if (now - report_time < AUDIO_REPORT_INTERVAL)
        return;

    WHBLogPrintf(
        "Audio queue: %.2f ms | Min: %.2f ms | Max: %.2f ms",
        queue_to_ms(current_queue),
        queue_to_ms(queue_min),
        queue_to_ms(queue_max)
    );

    WHBLogPrintf(
        "Audio stats: Generated=%llu | Queued=%llu | Dropped=%llu",
        (unsigned long long)generated_samples,
        (unsigned long long)queued_samples,
        (unsigned long long)dropped_samples
    );

    WHBLogPrintf(
        "Audio health: Dropped blocks=%u | Empty checks=%u | Errors=%u",
        dropped_blocks,
        empty_checks,
        queue_errors
    );

    report_time = now;

    queue_min = UINT32_MAX;
    queue_max = 0;
}

int wiiu_audio_init(void)
{
    SDL_AudioSpec desired;
    SDL_AudioSpec obtained;

    SDL_zero(desired);
    SDL_zero(obtained);

    desired.freq = AUDIO_FREQUENCY;
    desired.format = AUDIO_S16SYS;
    desired.channels = AUDIO_CHANNELS;
    desired.samples = AUDIO_SAMPLES;
    desired.callback = NULL;

    device = SDL_OpenAudioDevice(
        NULL,
        0,
        &desired,
        &obtained,
        0
    );

    if (!device)
    {
        WHBLogPrintf("Audio open error: %s",
                     SDL_GetError());

        return 0;
    }

    WHBLogPrintf("Audio driver: %s",
                 SDL_GetCurrentAudioDriver());

    WHBLogPrintf("Audio frequency: %d",
                 obtained.freq);

    WHBLogPrintf("Audio format: 0x%04X",
                 obtained.format);

    WHBLogPrintf("Audio channels: %d",
                 obtained.channels);

    WHBLogPrintf("Audio buffer: %d samples",
                 obtained.samples);

    /* Initialize diagnostics */

    generated_samples = 0;
    queued_samples = 0;
    dropped_samples = 0;

    dropped_blocks = 0;
    queue_errors = 0;
    empty_checks = 0;

    queue_min = UINT32_MAX;
    queue_max = 0;

    report_time = SDL_GetTicks64();

    WHBLogPrintf("Audio diagnostics: enabled");
    WHBLogPrintf("Audio queue limit: %.2f ms",
                 queue_to_ms(AUDIO_MAX_QUEUE));

    SDL_PauseAudioDevice(device, 0);

    return 1;
}

int wiiu_audio_update(void)
{
    /* Generate one emulated frame of stereo audio */

    int samples = audio_update(soundframe);

    if (samples <= 0 || !device)
        return 1;

    generated_samples += samples;

    Uint32 bytes =
        samples * AUDIO_CHANNELS * sizeof(int16_t);

    Uint32 queued = SDL_GetQueuedAudioSize(device);

    /* Observe queue before adding new audio */

    if (queued < queue_min)
        queue_min = queued;

    if (queued > queue_max)
        queue_max = queued;

    if (queued == 0)
        empty_checks++;

    /* Preserve existing queue protection */

    if (queued + bytes > AUDIO_MAX_QUEUE)
    {
        dropped_blocks++;
        dropped_samples += samples;

        audio_report(queued);

        return 1;
    }

    if (SDL_QueueAudio(device, soundframe, bytes) != 0)
    {
        queue_errors++;

        WHBLogPrintf("Audio queue error: %s",
                     SDL_GetError());

        return 0;
    }

    queued_samples += samples;

    queued = SDL_GetQueuedAudioSize(device);

    if (queued > queue_max)
        queue_max = queued;

    audio_report(queued);

    return 1;
}

void wiiu_audio_pause(void)
{
    if (!device)
        return;

    SDL_PauseAudioDevice(device, 1);
    SDL_ClearQueuedAudio(device);
}

void wiiu_audio_resume(void)
{
    if (!device)
        return;

    SDL_ClearQueuedAudio(device);

    report_time = SDL_GetTicks64();
    queue_min = UINT32_MAX;
    queue_max = 0;

    SDL_PauseAudioDevice(device, 0);
}

void wiiu_audio_shutdown(void)
{
    if (device)
    {
        WHBLogPrintf("Audio diagnostics summary");

        WHBLogPrintf(
            "Audio total generated: %llu",
            (unsigned long long)generated_samples
        );

        WHBLogPrintf(
            "Audio total queued: %llu",
            (unsigned long long)queued_samples
        );

        WHBLogPrintf(
            "Audio total dropped: %llu",
            (unsigned long long)dropped_samples
        );

        WHBLogPrintf(
            "Audio total dropped blocks: %u",
            dropped_blocks
        );

        WHBLogPrintf(
            "Audio total empty checks: %u",
            empty_checks
        );

        WHBLogPrintf(
            "Audio total errors: %u",
            queue_errors
        );

        SDL_PauseAudioDevice(device, 1);
        SDL_ClearQueuedAudio(device);
        SDL_CloseAudioDevice(device);

        device = 0;
    }
}
