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

static SDL_AudioDeviceID device = 0;

static int16_t soundframe[4096]
    __attribute__((aligned(64)));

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

    SDL_PauseAudioDevice(device, 0);

    return 1;
}

int wiiu_audio_update(void)
{
    /* Generate one emulated frame of stereo audio */

    int samples = audio_update(soundframe);

    if (samples <= 0 || !device)
        return 1;

    Uint32 bytes =
        samples * AUDIO_CHANNELS * sizeof(int16_t);

    /* Prevent excessive audio latency */

    if (SDL_GetQueuedAudioSize(device) + bytes >
        AUDIO_MAX_QUEUE)
    {
        return 1;
    }

    if (SDL_QueueAudio(device, soundframe, bytes) != 0)
    {
        WHBLogPrintf("Audio queue error: %s",
                     SDL_GetError());

        return 0;
    }

    return 1;
}

void wiiu_audio_shutdown(void)
{
    if (device)
    {
        SDL_PauseAudioDevice(device, 1);
        SDL_ClearQueuedAudio(device);
        SDL_CloseAudioDevice(device);

        device = 0;
    }
}
