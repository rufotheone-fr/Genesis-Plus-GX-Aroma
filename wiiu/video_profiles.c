#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <sys/stat.h>
#include <whb/log.h>
#include "shared.h"
#include "storage.h"
#include "video_profiles.h"
#include "video_effects.h"
#include "ntsc_filters.h"
#include "menu_overlay.h"
#include "notifications.h"

#define ROOT STORAGE_ROOT "genplusgx/config"
#define COUNT 10

static const char *profile;
static int previous[COUNT];
static int previous_opacity = 75;
static int interface_loaded;

static const char *keys[COUNT] = {
    "ntsc", "linear", "scanlines", "mask",
    "mask_intensity", "lcd", "aspect",
    "integer_scaling", "curvature", "bezel"
};

static const int defaults[COUNT] =
    {0,0,0,0,25,0,0,0,0,0};

static const int limits[COUNT] =
    {3,1,100,MASK_COUNT-1,100,255,
     ASPECT_COUNT-1,1,100,BEZEL_COUNT-1};

static const char *system_profile(void)
{
    switch (system_hw)
    {
        case SYSTEM_MD: return "megadrive";
        case SYSTEM_MCD: return "megacd";
        case SYSTEM_GG: return "gamegear";
        case SYSTEM_SMS:
        case SYSTEM_SMS2:
        case SYSTEM_MARKIII: return "mastersystem";
        case SYSTEM_SG:
        case SYSTEM_SGII:
        case SYSTEM_SGII_RAM_EXT: return "sg1000";
        default: return NULL;
    }
}

static int read_ini(const char *path, const char **names,
    int *values, const int *maximum, int count)
{
    FILE *f = fopen(path, "r");
    if (!f) return errno == ENOENT ? 0 : -1;

    char line[128], key[64], extra;
    int data[COUNT], value;
    int ok = 1;

    for (int i = 0; i < count; i++)
    {
        if (!fgets(line, sizeof(line), f) ||
            sscanf(line, "%63[^=]=%d %c",
                key, &value, &extra) != 2 ||
            strcmp(key, names[i]) ||
            value < 0 || value > maximum[i])
        {
            ok = 0;
            break;
        }
        data[i] = value;
    }

    if (ferror(f)) ok = 0;
    fclose(f);
    if (!ok) return -1;

    memcpy(values, data, count * sizeof(int));
    return 1;
}

static int read_recovery(const char *path, const char **names,
    int *values, const int *maximum, int count)
{
    int result = read_ini(path, names, values, maximum, count);
    if (result == 1) return 1;

    char backup[STORAGE_PATH_MAX];
    snprintf(backup, sizeof(backup), "%s.bak", path);
    if (read_ini(backup, names, values, maximum, count) == 1)
    {
        WHBLogPrintf("Config: backup recovered: %s", path);
        return 1;
    }
    return result;
}

static int write_ini(const char *path, const char **names,
    const int *values, const int *maximum, int count)
{
    char temp[STORAGE_PATH_MAX], backup[STORAGE_PATH_MAX];
    int check[COUNT];

    mkdir(ROOT, 0777);
    mkdir(ROOT "/video", 0777);

    snprintf(temp, sizeof(temp), "%s.tmp", path);
    snprintf(backup, sizeof(backup), "%s.bak", path);

    FILE *f = fopen(temp, "w");
    if (!f) return 0;

    int ok = 1;
    for (int i = 0; i < count; i++)
        if (fprintf(f, "%s=%d\n", names[i], values[i]) < 0)
            ok = 0;

    if (fflush(f)) ok = 0;
    if (fclose(f)) ok = 0;

    if (!ok || read_ini(temp, names, check, maximum, count) != 1 ||
        memcmp(check, values, count * sizeof(int)))
    {
        remove(temp);
        return 0;
    }

    int rotated = 0;
    if (read_ini(path, names, check, maximum, count) == 1)
    {
        if (remove(backup) && errno != ENOENT) goto fail;
        if (rename(path, backup)) goto fail;
        rotated = 1;
    }
    else if (remove(path) && errno != ENOENT) goto fail;

    if (!rename(temp, path)) return 1;
    if (rotated) rename(backup, path);

fail:
    remove(temp);
    return 0;
}

static void capture(int *v)
{
    v[0] = config.ntsc;
    v[1] = video_effects.linear;
    v[2] = video_effects.scanlines;
    v[3] = video_effects.mask;
    v[4] = video_effects.mask_intensity;
    v[5] = config.lcd;
    v[6] = video_effects.aspect;
    v[7] = video_effects.integer_scaling;
    v[8] = video_effects.curvature;
    v[9] = video_effects.bezel;
}

static void apply(const int *v)
{
    if (!wiiu_ntsc_set(v[0]))
        wiiu_osd_push(OSD_ERROR, "NTSC initialization failed");

    config.lcd = v[5];
    video_effects.linear = v[1];
    video_effects.scanlines = v[2];
    video_effects.mask = v[3];
    video_effects.mask_intensity = v[4];
    video_effects.aspect = v[6];
    video_effects.integer_scaling = v[7];
    video_effects.curvature = v[8];
    video_effects.bezel = v[9];
}

static const char *interface_keys[] = {"menu_opacity"};
static const int interface_limits[] = {100};

void wiiu_video_profile_load(void)
{
    profile = system_profile();
    int v[COUNT];
    memcpy(v, defaults, sizeof(v));

    if (!interface_loaded)
    {
        int opacity = 75;
        read_recovery(ROOT "/interface.ini",
            interface_keys, &opacity, interface_limits, 1);
        menu_opacity = opacity < 20 ? 75 : opacity;
        previous_opacity = menu_opacity;
        interface_loaded = 1;
    }

    if (profile)
    {
        char path[STORAGE_PATH_MAX];
        snprintf(path, sizeof(path),
            ROOT "/video/%s.ini", profile);

        int result = read_recovery(path, keys, v, limits, COUNT);
        WHBLogPrintf("Video profile: %s (%s)", profile,
            result == 1 ? "loaded" : "defaults");

        if (result < 0)
            wiiu_osd_push(OSD_WARNING, "Invalid video profile");
    }

    apply(v);
    capture(previous);
}

void wiiu_video_profile_save(void)
{
    if (!profile) return;

    int v[COUNT];
    capture(v);

    if (memcmp(v, previous, sizeof(v)))
    {
        char path[STORAGE_PATH_MAX];
        snprintf(path, sizeof(path),
            ROOT "/video/%s.ini", profile);

        if (write_ini(path, keys, v, limits, COUNT))
        {
            memcpy(previous, v, sizeof(v));
            WHBLogPrintf("Video profile saved: %s", profile);
        }
        else
            wiiu_osd_push(OSD_ERROR, "Video profile save failed");
    }

    if (menu_opacity != previous_opacity)
    {
        if (write_ini(ROOT "/interface.ini", interface_keys,
            &menu_opacity, interface_limits, 1))
            previous_opacity = menu_opacity;
        else
            wiiu_osd_push(OSD_ERROR, "Interface settings save failed");
    }
}

void wiiu_video_profile_close(void)
{
    profile = NULL;
}
