#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <dirent.h>
#include <errno.h>
#include <sys/stat.h>
#include <whb/log.h>

#include "storage.h"

/* Supported cartridge and archive extensions */

static const char *rom_extensions[] =
{
    ".md",
    ".gen",
    ".bin",
    ".smd",
    ".sms",
    ".gg",
    ".sg",
    ".pico",
    ".cue",
    ".iso", ".chd",
    ".zip"
};

bool wiiu_storage_is_rom(const char *name)
{
    const char *ext = strrchr(name, '.');

    if (!ext)
        return false;

    for (size_t i = 0;
         i < sizeof(rom_extensions) /
             sizeof(rom_extensions[0]);
         i++)
    {
        if (strcasecmp(ext, rom_extensions[i]) == 0)
            return true;
    }

    return false;
}

/* Directories first, then alphabetical order */

static int compare_entries(
    const void *a,
    const void *b)
{
    const storage_entry_t *ea = a;
    const storage_entry_t *eb = b;

    if (ea->is_directory != eb->is_directory)
        return ea->is_directory ? -1 : 1;

    int result = strcasecmp(ea->name, eb->name);

    if (result == 0)
        result = strcmp(ea->name, eb->name);

    return result;
}

/* Release directory list */

void wiiu_storage_free(storage_list_t *list)
{
    if (!list)
        return;

    free(list->entries);

    list->entries = NULL;
    list->count = 0;
}


/* Hide BIN tracks referenced by CUE sheets */

static void hide_cue_tracks(
    const char *path, storage_list_t *list)
{
    for (size_t i = 0; i < list->count; i++)
    {
        storage_entry_t *cue = &list->entries[i];
        const char *ext = strrchr(cue->name, '.');

        if (cue->is_directory || !ext ||
            strcasecmp(ext, ".cue"))
            continue;

        char fullpath[STORAGE_PATH_MAX];
        int n = snprintf(fullpath, sizeof(fullpath),
                         "%s/%s", path, cue->name);

        if (n < 0 || (size_t)n >= sizeof(fullpath))
            continue;

        FILE *fp = fopen(fullpath, "r");
        if (!fp)
            continue;

        char line[2048], name[STORAGE_NAME_MAX];

        while (fgets(line, sizeof(line), fp))
        {
            char *q = line + strspn(line, " \t");

            if (strncasecmp(q, "FILE", 4) ||
                (q[4] != ' ' && q[4] != '\t'))
                continue;

            q += 4;
            q += strspn(q, " \t");

            if (sscanf(q, "\"%255[^\"]\"", name) != 1 &&
                sscanf(q, "%255s", name) != 1)
                continue;

            for (size_t j = 0; j < list->count; j++)
            {
                storage_entry_t *track = &list->entries[j];
                const char *e = strrchr(track->name, '.');

                if (!track->is_directory && e &&
                    !strcasecmp(e, ".bin") &&
                    !strcasecmp(track->name, name))
                    track->name[0] = '\0';
            }
        }

        fclose(fp);
    }

    size_t count = 0;
    for (size_t i = 0; i < list->count; i++)
        if (list->entries[i].name[0])
            list->entries[count++] = list->entries[i];

    list->count = count;
}

/* Read directory */

int wiiu_storage_list(
    const char *path,
    storage_list_t *list)
{
    if (!path || !list)
        return 0;

    wiiu_storage_free(list);

    DIR *dir = opendir(path);

    if (!dir)
    {
        WHBLogPrintf(
            "Storage: cannot open %s (%d)",
            path,
            errno
        );

        return 0;
    }

    size_t capacity = 0;
    struct dirent *entry;

    while (1)
    {
        errno = 0;
        entry = readdir(dir);

        if (!entry)
        {
            if (errno != 0)
                goto failed;

            break;
        }

        /* Ignore hidden entries */

        if (entry->d_name[0] == '.')
            continue;

        if (strlen(entry->d_name) >= STORAGE_NAME_MAX)
            continue;

        bool is_directory =
            entry->d_type == DT_DIR;

        /* Fallback when file type is unknown */

        if (entry->d_type == DT_UNKNOWN)
        {
            char fullpath[STORAGE_PATH_MAX];

            int length = snprintf(
                fullpath,
                sizeof(fullpath),
                "%s/%s",
                path,
                entry->d_name
            );

            if (length < 0 ||
                (size_t)length >= sizeof(fullpath))
                continue;

            struct stat info;

            if (stat(fullpath, &info) != 0)
                continue;

            is_directory = S_ISDIR(info.st_mode);

            if (!is_directory &&
                !S_ISREG(info.st_mode))
                continue;
        }
        else if (!is_directory &&
                 entry->d_type != DT_REG)
        {
            continue;
        }

        /* Keep directories and supported ROMs */

        if (!is_directory &&
            !wiiu_storage_is_rom(entry->d_name))
            continue;

        /* Grow list dynamically */

        if (list->count == capacity)
        {
            size_t new_capacity =
                capacity ? capacity * 2 : 64;

            if (new_capacity < capacity ||
                new_capacity >
                (size_t)-1 / sizeof(storage_entry_t))
                goto failed;

            storage_entry_t *new_entries =
                realloc(
                    list->entries,
                    new_capacity *
                    sizeof(storage_entry_t)
                );

            if (!new_entries)
                goto failed;

            list->entries = new_entries;
            capacity = new_capacity;
        }

        storage_entry_t *item =
            &list->entries[list->count];

        strcpy(item->name, entry->d_name);
        item->is_directory = is_directory;

        list->count++;
    }

    closedir(dir);

    hide_cue_tracks(path, list);

    if (list->count > 1)
    {
        qsort(
            list->entries,
            list->count,
            sizeof(storage_entry_t),
            compare_entries
        );
    }

    return 1;

failed:

    WHBLogPrintf(
        "Storage: directory listing failed"
    );

    closedir(dir);
    wiiu_storage_free(list);

    return 0;
}

/* Temporary diagnostic */

void wiiu_storage_probe(void)
{
    const char *paths[] =
    {
        STORAGE_ROOT,
        STORAGE_ROOT "genplusgx/roms/",
        STORAGE_ROOT "genplusgx/roms/Mega Drive/"
    };

    storage_list_t list = {0};

    WHBLogPrintf("=== Storage list test ===");

    for (size_t p = 0;
         p < sizeof(paths) / sizeof(paths[0]);
         p++)
    {
        WHBLogPrintf("Storage: %s", paths[p]);

        if (!wiiu_storage_list(paths[p], &list))
            continue;

        WHBLogPrintf(
            "Storage: %u compatible entries",
            (unsigned int)list.count
        );

        for (size_t i = 0; i < list.count; i++)
        {
            WHBLogPrintf(
                "Storage: [%s] %s",
                list.entries[i].is_directory ?
                    "DIR" : "ROM",
                list.entries[i].name
            );
        }

        wiiu_storage_free(&list);
    }

    WHBLogPrintf("=== Storage list test complete ===");
}
