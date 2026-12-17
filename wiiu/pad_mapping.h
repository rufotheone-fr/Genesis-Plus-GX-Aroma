#ifndef WIIU_PAD_MAPPING_H
#define WIIU_PAD_MAPPING_H
#include <stdint.h>
#include "controller_devices.h"
#include "controls.h"

enum { PAD_BUTTONS = 16, PAD_AXES = 4, PAD_SOURCES = PAD_BUTTONS + 2*PAD_AXES,
       STICK_DEADZONE = 6553 };
typedef enum { PAD_GAMEPAD, PAD_WIIMOTE, PAD_NUNCHUK, PAD_CLASSIC, PAD_PRO,
               PAD_FAMILIES } pad_family_t;

typedef struct {
    uint32_t held;
    int16_t axis[PAD_AXES];
    int axes;
} pad_sample_t;

/* Each source may drive several digital lines. Keep raw axes separately. */
typedef struct { uint16_t lines[PAD_SOURCES]; } pad_mapping_t;

pad_mapping_t pad_defaults(pad_family_t family);
pad_mapping_t *pad_profile(int channel, pad_family_t family, sega_pad_mode_t mode);
uint32_t pad_directions(const pad_sample_t *sample);
uint16_t pad_translate(const pad_mapping_t *map, uint32_t held);
uint32_t pad_sources(const pad_mapping_t *map, uint16_t line);
void pad_bind(pad_mapping_t *map, uint16_t line, uint32_t sources);
typedef enum { CAPTURE_PENDING, CAPTURE_REARM, CAPTURE_READY } capture_result_t;
capture_result_t pad_capture(uint32_t *candidate, uint32_t held);
uint16_t pad_conflicts(const pad_mapping_t *map, uint16_t visible, uint16_t line,
                       uint32_t source, int toggle);
uint16_t pad_gate(int *waiting, int connected, uint32_t held, uint16_t lines);

int wiiu_pad_instance(int channel);
pad_family_t wiiu_pad_family(int channel);
int wiiu_pad_sample(int channel, pad_sample_t *sample);
sega_pad_mode_t wiiu_active_pad(int player);
#endif
