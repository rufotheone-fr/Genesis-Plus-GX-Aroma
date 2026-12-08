#ifndef WIIU_STORAGE_H
#define WIIU_STORAGE_H

#include <stddef.h>
#include <stdbool.h>

#define STORAGE_ROOT "fs:/vol/external01/"
#define STORAGE_PATH_MAX 1024
#define STORAGE_NAME_MAX 256

typedef struct
{
    char name[STORAGE_NAME_MAX];
    bool is_directory;
} storage_entry_t;

typedef struct
{
    storage_entry_t *entries;
    size_t count;
} storage_list_t;

int wiiu_storage_list(
    const char *path,
    storage_list_t *list
);

void wiiu_storage_free(storage_list_t *list);

bool wiiu_storage_is_rom(const char *name);

void wiiu_storage_probe(void);

#endif
