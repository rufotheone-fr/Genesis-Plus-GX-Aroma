#ifndef WIIU_EMULATION_H
#define WIIU_EMULATION_H

int wiiu_emulation_start(char *path);
int wiiu_emulation_frame(void);
void wiiu_emulation_shutdown(void);

#endif
