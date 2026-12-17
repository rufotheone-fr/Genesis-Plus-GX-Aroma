#ifndef WIIU_PERIPHERALS_H
#define WIIU_PERIPHERALS_H
#include "analog_input.h"
void peripheral_start(void);
void peripheral_reset(void);
void peripheral_disconnect(int channel);
int peripheral_active(int slot);
void peripheral_update(int slot);
void peripheral_view(int x,int y,int w,int h,int curve);
void peripheral_draw(void);
void peripheral_cycle(int player,int direction);
const char *peripheral_name(int player);
int peripheral_locked(int player);
void peripheral_open(int slot);
int peripheral_menu(uint32_t keys,uint32_t pressed);
void peripheral_panel(void);
int peripheral_testing(void);
#endif
