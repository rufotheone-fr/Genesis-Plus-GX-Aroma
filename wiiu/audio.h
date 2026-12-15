#ifndef WIIU_AUDIO_H
#define WIIU_AUDIO_H

int wiiu_audio_init(void);
int wiiu_audio_update(void);
void wiiu_audio_pause(void);
void wiiu_audio_resume(void);
void wiiu_audio_shutdown(void);

#endif
