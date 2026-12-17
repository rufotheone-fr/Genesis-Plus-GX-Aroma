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
#define MENU_MINUS     0x0200

uint32_t wiiu_controls_menu(void);
void wiiu_controls_reset_pause(void);
void wiiu_controls_reset_gameplay(void);
int wiiu_controls_take_pause(void);

#define WIIU_PHYSICAL_COUNT 5
#define WIIU_PLAYER_COUNT 2
#define WIIU_CONTROLLER_NONE -1
#define WIIU_CONTROLLER_AUTO -2

int wiiu_controls_connected(int channel);
const char *wiiu_controls_name(int channel);
int wiiu_controls_assignment(int player);
int wiiu_controls_assign(int player, int channel);

int wiiu_controls_init(void);
void wiiu_controls_shutdown(void);
int wiiu_input_update(void);

#endif
