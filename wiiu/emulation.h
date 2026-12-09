#ifndef WIIU_EMULATION_H
#define WIIU_EMULATION_H


#include "fileio.h"

int wiiu_emulation_start(char *path);

int wiiu_emulation_start_zip(
    char *path,
    const zip_entry_t *entry
);

int wiiu_emulation_frame(void);
void wiiu_emulation_shutdown(void);

#endif
