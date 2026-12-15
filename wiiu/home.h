#ifndef WIIU_HOME_H
#define WIIU_HOME_H

#include <stdbool.h>

bool wiiu_home_init(void);
bool wiiu_home_capture(void);
void wiiu_home_release(void);
bool wiiu_home_take_request(void);
void wiiu_home_shutdown(void);

#endif
