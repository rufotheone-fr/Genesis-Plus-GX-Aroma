#ifndef WIIU_SAVES_H
#define WIIU_SAVES_H

#include <stdint.h>

int wiiu_saves_init(
    uint32_t rom_crc,
    uint32_t rom_size
);

int wiiu_saves_load(void);
int wiiu_saves_save(void);

void wiiu_saves_shutdown(void);

#endif
