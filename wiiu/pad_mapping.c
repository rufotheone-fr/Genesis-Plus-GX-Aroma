#include "pad_mapping.h"
#ifdef PAD_HOST_TEST
typedef uint8_t uint8;
typedef uint16_t uint16;
typedef int16_t int16;
#include "../core/input_hw/input.h"
#else
#include "shared.h"
#endif

pad_mapping_t pad_defaults(pad_family_t family)
{
    /* Preserve all legacy lines, including START for SMS/GG and special ports. */
    pad_mapping_t m = {{INPUT_C, INPUT_B, INPUT_Y, INPUT_A, 0, 0, INPUT_X, INPUT_Z,
        0, 0, INPUT_START, INPUT_MODE, INPUT_LEFT, INPUT_UP, INPUT_RIGHT, INPUT_DOWN,
        INPUT_LEFT, INPUT_RIGHT, INPUT_UP, INPUT_DOWN}};
    if (family == PAD_WIIMOTE) {
        m.lines[0] = INPUT_A;
        m.lines[1] = m.lines[2] = m.lines[3] = 0;
        m.lines[6] = INPUT_B;
        m.lines[7] = INPUT_C;
        m.lines[12] = INPUT_DOWN;
        m.lines[13] = INPUT_LEFT;
        m.lines[14] = INPUT_UP;
        m.lines[15] = INPUT_RIGHT;
    } else if (family == PAD_NUNCHUK) {
        m.lines[0] = INPUT_A;
        m.lines[2] = INPUT_Z;
        m.lines[3] = INPUT_C;
        m.lines[7] = INPUT_Y;
    }
    return m;
}

pad_mapping_t *pad_profile(int channel, pad_family_t family, sega_pad_mode_t mode)
{
    static pad_mapping_t profiles[WIIU_PHYSICAL_COUNT][PAD_FAMILIES][SEGA_PAD_COUNT];
    static uint8_t ready[WIIU_PHYSICAL_COUNT][PAD_FAMILIES][SEGA_PAD_COUNT];
    if ((unsigned)channel >= WIIU_PHYSICAL_COUNT || (unsigned)family >= PAD_FAMILIES ||
        mode <= SEGA_PAD_AUTO || mode >= SEGA_PAD_COUNT) return 0;
    pad_mapping_t *m = &profiles[channel][family][mode];
    if (!ready[channel][family][mode]) {
        *m = pad_defaults(family);
        ready[channel][family][mode] = 1;
    }
    return m;
}

uint32_t pad_directions(const pad_sample_t *s)
{
    uint32_t bits = 0;
    for (int i = 0; i < s->axes && i < PAD_AXES; ++i) {
        int value = s->axis[i];
        if (value < -STICK_DEADZONE || value > STICK_DEADZONE)
            bits |= 1u << (PAD_BUTTONS + 2*i + (value > 0));
    }
    return bits;
}

uint16_t pad_translate(const pad_mapping_t *m, uint32_t held)
{
    uint16_t lines = 0;
    for (int i = 0; i < PAD_SOURCES; ++i)
        if (held & (1u << i)) lines |= m->lines[i];
    return lines;
}

uint32_t pad_sources(const pad_mapping_t *m, uint16_t line)
{
    uint32_t bits = 0;
    for (int i = 0; i < PAD_SOURCES; ++i)
        if (m->lines[i] & line) bits |= 1u << i;
    return bits;
}

void pad_bind(pad_mapping_t *m, uint16_t line, uint32_t sources)
{
    for (int i = 0; i < PAD_SOURCES; ++i)
        m->lines[i] = (m->lines[i] & ~line) | ((sources & (1u << i)) ? line : 0);
}

capture_result_t pad_capture(uint32_t *candidate, uint32_t held)
{
    if (!held) return *candidate ? CAPTURE_READY : CAPTURE_PENDING;
    if ((held & (held-1)) || (*candidate && *candidate != held)) {
        *candidate = 0;
        return CAPTURE_REARM;
    }
    *candidate = held;
    return CAPTURE_PENDING;
}

uint16_t pad_conflicts(const pad_mapping_t *map, uint16_t visible, uint16_t line,
                       uint32_t source, int toggle)
{
    uint16_t old = pad_translate(map,source) & visible;
    if (toggle && (old & line)) return 0;
    return old & ~line;
}

uint16_t pad_gate(int *waiting, int connected, uint32_t held, uint16_t lines)
{
    if (!connected) *waiting = 1;
    if (*waiting) {
        if (connected && !held) *waiting = 0;
        return 0;
    }
    return lines;
}
