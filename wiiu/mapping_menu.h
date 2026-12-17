#ifndef WIIU_MAPPING_MENU_H
#define WIIU_MAPPING_MENU_H
#include <stdint.h>
void mapping_open_menu(void);
int mapping_testing(void);
int mapping_update(uint32_t keys, uint32_t pressed);
void mapping_draw(void);
#endif
