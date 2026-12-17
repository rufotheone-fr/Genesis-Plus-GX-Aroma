#include "controller_store.h"
#include "notifications.h"
#include "localization.h"
#include <string.h>

static controller_prefs_t last;
static int retry;

static void maps(int restore)
{
    for (int c=0;c<WIIU_PHYSICAL_COUNT;c++)
        for (int f=0;f<PAD_FAMILIES;f++)
            for (int m=1;m<SEGA_PAD_COUNT;m++) {
                pad_mapping_t *live=pad_profile(c,f,m);
                pad_mapping_t *saved=&controller_prefs.map[c][f][m];
                if (restore) *live=*saved;
                else *saved=*live;
            }
}

void controllers_load(void)
{
    int result=controller_read(&controller_prefs);
    if (result<0 || result==2)
        wiiu_osd_push(OSD_WARNING,TR(result==2?"CTRL_BACKUP":"CTRL_INVALID"));
    last=controller_prefs;
    maps(1);
    controls_restore();
}

static void save(void)
{
    retry=!controller_write(&controller_prefs);
    if (retry) wiiu_osd_push(OSD_ERROR,TR("CTRL_ERROR"));
    last=controller_prefs;
}

void controllers_changed(void)
{
    maps(0);
    if (memcmp(&controller_prefs,&last,sizeof(last))) save();
}

void controllers_retry(void)
{
    if (retry) save();
}

void controllers_reset(void)
{
    controller_defaults(&controller_prefs);
    maps(1);
    controls_restore();
    peripheral_restore_defaults();
    save();
}
