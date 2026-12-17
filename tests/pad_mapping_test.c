#include <assert.h>
#include <stdio.h>
#include "../wiiu/pad_mapping.h"
typedef uint8_t uint8;
typedef uint16_t uint16;
typedef int16_t int16;
#include "../core/input_hw/input.h"

static void legacy(void)
{
    /* Independent reference indexed by Sega line, in core bit order. */
    const int standard[] = {13,15,12,14,1,0,3,10,7,2,6,11};
    const int remote[] = {14,12,13,15,6,7,0,10,-1,-1,-1,11};
    const int nunchuk[] = {13,15,12,14,1,3,0,10,2,7,6,11};
    for (int c=0; c<WIIU_PHYSICAL_COUNT; c++)
        for (int f=0; f<PAD_FAMILIES; f++)
            for (int mode=SEGA_PAD_2B; mode<=SEGA_PAD_6B; mode++) {
                const int *ref = f==PAD_WIIMOTE ? remote : f==PAD_NUNCHUK ? nunchuk : standard;
                pad_mapping_t *m = pad_profile(c,f,mode);
                for (int k=0; k<PAD_BUTTONS; k++) {
                    uint16_t expected = 0;
                    for (int j=0; j<12; j++)
                        if (ref[j]==k) expected |= 1u<<j;
                    assert(pad_translate(m,1u<<k)==expected);
                }
                assert(pad_translate(m,1u<<16)==INPUT_LEFT);
                assert(pad_translate(m,1u<<17)==INPUT_RIGHT);
                assert(pad_translate(m,1u<<18)==INPUT_UP);
                assert(pad_translate(m,1u<<19)==INPUT_DOWN);
                assert(!pad_translate(m,0xf00000));
            }
}

static void bindings(void)
{
    assert(!pad_profile(-1,PAD_PRO,SEGA_PAD_6B));
    assert(!pad_profile(0,PAD_FAMILIES,SEGA_PAD_6B));
    assert(!pad_profile(0,PAD_GAMEPAD,SEGA_PAD_AUTO));
    pad_mapping_t *m = pad_profile(1,PAD_PRO,SEGA_PAD_6B);
    pad_bind(m,INPUT_A,1u | (1u<<23));
    assert(pad_sources(m,INPUT_A)==(1u | (1u<<23)));
    assert(pad_translate(m,1)==(INPUT_A|INPUT_C));
    assert(pad_conflicts(m,0xfff,INPUT_B,1,0)==(INPUT_A|INPUT_C));
    assert(!pad_conflicts(m,0xfff,INPUT_A,1,1));
    assert(!pad_conflicts(m,INPUT_C,INPUT_C,1,0));
    assert(pad_translate(m,1u<<23)==INPUT_A);
    assert(pad_translate(m,3)==(INPUT_A|INPUT_B|INPUT_C));
    assert(!pad_translate(m,8));
    assert(pad_translate(pad_profile(2,PAD_PRO,SEGA_PAD_6B),8)==INPUT_A);
    assert(pad_translate(pad_profile(1,PAD_CLASSIC,SEGA_PAD_6B),8)==INPUT_A);
    assert(pad_translate(pad_profile(1,PAD_PRO,SEGA_PAD_3B),8)==INPUT_A);
    assert(pad_profile(1,PAD_PRO,SEGA_PAD_6B)==m);
    pad_bind(m,INPUT_A,0);
    assert(!pad_sources(m,INPUT_A) && pad_translate(m,1)==INPUT_C);
    *m = pad_defaults(PAD_PRO);
    assert(pad_translate(m,8)==INPUT_A);
}

int main(void)
{
    legacy();
    bindings();
    uint32_t candidate = 0;
    assert(pad_capture(&candidate,0)==CAPTURE_PENDING);
    assert(pad_capture(&candidate,1)==CAPTURE_PENDING);
    assert(pad_capture(&candidate,3)==CAPTURE_REARM && !candidate);
    assert(pad_capture(&candidate,4)==CAPTURE_PENDING);
    assert(pad_capture(&candidate,8)==CAPTURE_REARM && !candidate);
    assert(pad_capture(&candidate,8)==CAPTURE_PENDING);
    assert(pad_capture(&candidate,8)==CAPTURE_PENDING);
    assert(pad_capture(&candidate,0)==CAPTURE_READY && candidate==8);
    pad_sample_t s = {.axes=4, .axis={-6553,6553,-6554,6554}};
    assert(pad_directions(&s)==((1u<<20)|(1u<<23)));
    s.axes=2;
    assert(!pad_directions(&s));
    s.axis[0]=-32768;
    s.axis[1]=32767;
    assert(pad_directions(&s)==((1u<<16)|(1u<<19)));
    int wait=0;
    assert(!pad_gate(&wait,0,0,0) && wait);
    assert(!pad_gate(&wait,0,0,0) && wait);
    assert(!pad_gate(&wait,1,1,INPUT_C) && wait);
    assert(!pad_gate(&wait,1,8,0) && wait);
    assert(!pad_gate(&wait,1,0,0) && !wait);
    assert(pad_gate(&wait,1,1,INPUT_C)==INPUT_C);
    puts("OK: 75 profiles, legacy controls, bindings, axes, reconnect");
    return 0;
}
