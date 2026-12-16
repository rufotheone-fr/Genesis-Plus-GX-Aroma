#ifndef WIIU_CONTROLS_H
#define WIIU_CONTROLS_H

#include <stdint.h>

#define MENU_UP        0x0001
#define MENU_DOWN      0x0002
#define MENU_CONFIRM   0x0004
#define MENU_BACK      0x0008
#define MENU_PAGE_UP   0x0010
#define MENU_PAGE_DOWN 0x0020
#define MENU_LEFT      0x0040
#define MENU_RIGHT     0x0080
#define MENU_PREVIEW   0x0100

uint32_t wiiu_controls_menu(void);
void wiiu_controls_reset_pause(void);
void wiiu_controls_reset_gameplay(void);
int wiiu_controls_take_pause(void);

int wiiu_controls_init(void);
void wiiu_controls_shutdown(void);
int wiiu_input_update(void);

#endif
