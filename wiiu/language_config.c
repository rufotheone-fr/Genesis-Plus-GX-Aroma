#include "localization.h"
#include "storage.h"
#include <stdio.h>
#include <errno.h>
#include <string.h>
#include <sys/stat.h>
#include <whb/log.h>

#define LANG_DIR STORAGE_ROOT "genplusgx/config"
#define LANG_FILE LANG_DIR "/language.ini"

static language_mode_t mode = LANGUAGE_AUTO;
static const char *codes[] = {"auto", "en", "fr"};

static void apply_language(void)
{
    wiiu_language_set(mode == LANGUAGE_AUTO ?
        wiiu_language_detect() :
        mode == LANGUAGE_FR ? LANG_FRENCH : LANG_ENGLISH);
}

language_mode_t wiiu_language_mode(void)
{
    return mode;
}

static int read_mode(const char *path)
{
    FILE *f = fopen(path, "r");
    if (!f) return 0;
    char value[16];
    int ok = fscanf(f, "language=%15s", value) == 1;
    fclose(f);
    if (ok)
        for (int i = 0; i < LANGUAGE_MODE_COUNT; i++)
            if (!strcmp(value, codes[i])) {
                mode = i;
                return 1;
            }
    return 0;
}

void wiiu_language_load(void)
{
    mode = LANGUAGE_AUTO;
    if (!read_mode(LANG_FILE))
        read_mode(LANG_FILE ".bak");
    apply_language();
}

int wiiu_language_save(language_mode_t selected)
{
    if (selected < 0 || selected >= LANGUAGE_MODE_COUNT)
        return 0;

    mkdir(STORAGE_ROOT "genplusgx", 0777);
    mkdir(LANG_DIR, 0777);

    FILE *f = fopen(LANG_FILE ".tmp", "w");
    if (!f)
        return 0;

    int ok = fprintf(f, "language=%s\n", codes[selected]) > 0;
    if (!ok)
        WHBLogPrintf("Language fprintf: %d %s", errno, strerror(errno));
    if (fflush(f) != 0) {
        WHBLogPrintf("Language fflush: %d %s", errno, strerror(errno));
        ok = 0;
    }
    if (fclose(f) != 0) {
        WHBLogPrintf("Language fclose: %d %s", errno, strerror(errno));
        ok = 0;
    }
    if (!ok) {
        remove(LANG_FILE ".tmp");
        return 0;
    }

    struct stat st;
    int previous = stat(LANG_FILE, &st) == 0;

    if (previous) {
        if (!S_ISREG(st.st_mode))
            return 0;
        if (remove(LANG_FILE ".bak") != 0 && errno != ENOENT)
            return 0;
        if (rename(LANG_FILE, LANG_FILE ".bak") != 0)
            return 0;
    } else if (errno != ENOENT)
        return 0;

    if (rename(LANG_FILE ".tmp", LANG_FILE) != 0) {
        WHBLogPrintf("Language rename failed: %d", errno);
        if (previous && rename(LANG_FILE ".bak", LANG_FILE) != 0)
            WHBLogPrintf("Language rollback failed: %d", errno);
        remove(LANG_FILE ".tmp");
        return 0;
    }

    WHBLogPrintf("Language preference saved: %s", codes[selected]);
    mode = selected;
    apply_language();
    return 1;
}
