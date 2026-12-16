#ifndef WIIU_EMULATION_H
#define WIIU_EMULATION_H


#include "fileio.h"

int wiiu_emulation_start(char *path);

int wiiu_emulation_start_zip(
    char *path,
    const zip_entry_t *entry
);

const char *wiiu_emulation_game_name(void);
int wiiu_emulation_frame(void);
void wiiu_emulation_invalidate_video(void);
int wiiu_emulation_pause(void);
int wiiu_emulation_resume(void);
int wiiu_emulation_restart(void);
int wiiu_emulation_stop(void);
void wiiu_emulation_shutdown(void);

#endif
