#ifndef WIIU_PAD_DIAGRAM_H
#define WIIU_PAD_DIAGRAM_H
#include "pad_mapping.h"
const char *pad_label(pad_family_t family, int source);
void draw_physical_pad(pad_family_t family, const pad_sample_t *sample, uint32_t focus);
void draw_sega_pad(sega_pad_mode_t mode, uint16_t lines, uint16_t focus);
#endif
