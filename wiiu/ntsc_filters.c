#include <stdlib.h>
#include <whb/log.h>

#include "shared.h"
#include "md_ntsc.h"
#include "sms_ntsc.h"
#include "ntsc_filters.h"

extern md_ntsc_t *md_ntsc;
extern sms_ntsc_t *sms_ntsc;

int wiiu_ntsc_set(int mode)
{
    if (mode < 0 || mode > 3)
        return 0;

    if (!mode)
    {
        config.ntsc = 0;
        return 1;
    }

    if (!md_ntsc)
        md_ntsc = malloc(sizeof(*md_ntsc));

    if (!sms_ntsc)
        sms_ntsc = malloc(sizeof(*sms_ntsc));

    if (!md_ntsc || !sms_ntsc)
    {
        wiiu_ntsc_shutdown();
        return 0;
    }

    const md_ntsc_setup_t *md[] = {
        NULL, &md_ntsc_composite,
        &md_ntsc_svideo, &md_ntsc_rgb
    };

    const sms_ntsc_setup_t *sms[] = {
        NULL, &sms_ntsc_composite,
        &sms_ntsc_svideo, &sms_ntsc_rgb
    };

    md_ntsc_init(md_ntsc, md[mode]);
    sms_ntsc_init(sms_ntsc, sms[mode]);

    config.ntsc = mode;
    WHBLogPrintf("NTSC: mode=%d", mode);
    return 1;
}

int wiiu_ntsc_width(int width)
{
    if (!config.ntsc)
        return width;

    return (reg[12] & 1)
        ? MD_NTSC_OUT_WIDTH(width)
        : SMS_NTSC_OUT_WIDTH(width);
}

void wiiu_ntsc_shutdown(void)
{
    config.ntsc = 0;
    free(md_ntsc);
    free(sms_ntsc);
    md_ntsc = NULL;
    sms_ntsc = NULL;
}
