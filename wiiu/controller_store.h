#ifndef WIIU_CONTROLLER_STORE_H
#define WIIU_CONTROLLER_STORE_H
#include "analog_input.h"
enum { PREF_SYSTEMS=11 };
typedef struct {
    int players[2], second;
    int system[3][2], type[3][2];
    pad_mapping_t map[WIIU_PHYSICAL_COUNT][PAD_FAMILIES][SEGA_PAD_COUNT];
    aim_config_t aim[WIIU_PHYSICAL_COUNT][PAD_FAMILIES][PREF_SYSTEMS];
} controller_prefs_t;
extern controller_prefs_t controller_prefs;
extern const aim_config_t aim_defaults;
void controller_defaults(controller_prefs_t *p);
int controller_read(controller_prefs_t *p);
int controller_write(controller_prefs_t *p);
void controllers_load(void);
void controllers_changed(void);
void controllers_retry(void);
void controllers_reset(void);
void controls_restore(void);
void peripheral_restore_defaults(void);
#endif
