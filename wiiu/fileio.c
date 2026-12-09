/*
 *  fileio.c
 *
 *  Load a normal file, or ZIP/GZ archive into ROM buffer.
 *  Returns loaded ROM size (zero if an error occured)
 *
 *
 *  Copyright (C) 1998, 1999, 2000, 2001, 2002, 2003  Charles Mac Donald
 *  modified by Eke-Eke (Genesis Plus GX)
 *
 *  Redistribution and use of this code or any derivative works are permitted
 *  provided that the following conditions are met:
 *
 *   - Redistributions may not be sold, nor may they be used in a commercial
 *     product or activity.
 *
 *   - Redistributions that are modified from the original source must include the
 *     complete source code, including the source code for all components used by a
 *     binary built from the modified sources. However, as a special exception, the
 *     source code distributed need not include anything that is normally distributed
 *     (in either source or binary form) with the major components (compiler, kernel,
 *     and so on) of the operating system on which the executable runs, unless that
 *     component itself accompanies the executable.
 *
 *   - Redistributions must reproduce the above copyright notice, this list of
 *     conditions and the following disclaimer in the documentation and/or other
 *     materials provided with the distribution.
 *
 *  THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS"
 *  AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
 *  IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE
 *  ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT OWNER OR CONTRIBUTORS BE
 *  LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR
 *  CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF
 *  SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS
 *  INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN
 *  CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE)
 *  ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE
 *  POSSIBILITY OF SUCH DAMAGE.
 *
 ****************************************************************************************/

#include "shared.h"
#include <zlib.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <whb/log.h>

/* Report a loading error */

static int load_error(
    const char *filename,
    const char *reason)
{
    WHBLogPrintf(
        "FileIO: %s: %s",
        reason,
        filename
    );

    return 0;
}

/* Supported cartridge extensions */

static int is_cartridge(const char *name)
{
    static const char *extensions[] =
    {
        ".md", ".gen", ".bin", ".smd",
        ".sms", ".gg", ".sg", ".pico",
        ".mdx"
    };

    const char *dot = strrchr(name, '.');

    if (!dot)
        return 0;

    for (size_t i = 0;
         i < sizeof(extensions) / sizeof(extensions[0]);
         i++)
    {
        if (strcasecmp(dot, extensions[i]) == 0)
            return 1;
    }

    return 0;
}

/* Preserve the extension format expected by the core */

static void get_extension(
    const char *name,
    char *extension)
{
    if (!extension)
        return;

    size_t length = strlen(name);

    memset(extension, 0, 4);

    if (length >= 3)
        memcpy(extension, name + length - 3, 3);
}

/* Detect ZIP files safely */

static int check_zip(const char *filename)
{
    unsigned char magic[4];

    FILE *fd = fopen(filename, "rb");

    if (!fd)
        return 0;

    size_t count = fread(magic, 1, sizeof(magic), fd);

    fclose(fd);

    if (count != sizeof(magic))
        return 0;

    return magic[0] == 'P' &&
           magic[1] == 'K' &&
           (
               (magic[2] == 3 && magic[3] == 4) ||
               (magic[2] == 5 && magic[3] == 6) ||
               (magic[2] == 7 && magic[3] == 8)
           );
}


/* Public ZIP detection */

int wiiu_file_is_zip(const char *filename)
{
    if (!filename || !filename[0])
        return 0;

    const char *dot = strrchr(filename, '.');

    return check_zip(filename) ||
           (dot && strcasecmp(dot, ".zip") == 0);
}

/* Release ZIP inventory */

void wiiu_zip_free(zip_list_t *list)
{
    if (!list)
        return;

    free(list->entries);

    list->entries = NULL;
    list->count = 0;
}

/* Compare entries by name, then archive index */

static int compare_zip_entries(
    const void *a,
    const void *b)
{
    const zip_entry_t *ea = a;
    const zip_entry_t *eb = b;

    int result = strcasecmp(ea->name, eb->name);

    if (result)
        return result;

    return (ea->index > eb->index) -
           (ea->index < eb->index);
}

/* Read ZIP directory without decompressing ROMs */

int wiiu_zip_list(
    const char *filename,
    zip_list_t *list)
{
    if (!filename || !list)
        return 0;

    wiiu_zip_free(list);

    unzFile fd = unzOpen(filename);

    if (!fd)
        return load_error(filename, "Invalid ZIP");

    unz_global_info global;

    if (unzGetGlobalInfo(fd, &global) != UNZ_OK)
        goto failure;

    if (global.number_entry == 0)
    {
        unzClose(fd);
        return 1;
    }

    size_t capacity = 0;
    unsigned long index = 0;

    unz_file_info info;
    char name[ZIP_NAME_MAX];

    int ret = unzGoToFirstFile(fd);

    while (ret == UNZ_OK)
    {
        memset(name, 0, sizeof(name));

        ret = unzGetCurrentFileInfo(
            fd, &info,
            name, sizeof(name),
            NULL, 0,
            NULL, 0
        );

        if (ret != UNZ_OK)
            goto failure;

        if (info.size_filename >= sizeof(name))
            goto failure;

        size_t length = strlen(name);

        if (length != info.size_filename)
            goto failure;

        if (length > 0 &&
            name[length - 1] != '/' &&
            name[length - 1] != '\\' &&
            is_cartridge(name))
        {
            if (list->count >= ZIP_MAX_ROMS)
                goto failure;

            if (list->count == capacity)
            {
                size_t new_capacity =
                    capacity ? capacity * 2 : 16;

                if (new_capacity > ZIP_MAX_ROMS)
                    new_capacity = ZIP_MAX_ROMS;

                zip_entry_t *entries = realloc(
                    list->entries,
                    new_capacity * sizeof(zip_entry_t)
                );

                if (!entries)
                    goto failure;

                list->entries = entries;
                capacity = new_capacity;
            }

            zip_entry_t *entry =
                &list->entries[list->count];

            memset(entry, 0, sizeof(*entry));

            memcpy(entry->name, name, length + 1);

            entry->index = index;
            entry->size = info.uncompressed_size;
            entry->crc = info.crc;
            entry->method = info.compression_method;
            entry->flags = info.flag;

            list->count++;
        }

        index++;

        ret = unzGoToNextFile(fd);
    }

    if (ret != UNZ_END_OF_LIST_OF_FILE ||
        index != global.number_entry)
        goto failure;

    if (unzClose(fd) != UNZ_OK)
    {
        wiiu_zip_free(list);
        return load_error(filename, "ZIP close failed");
    }

    if (list->count > 1)
    {
        qsort(
            list->entries,
            list->count,
            sizeof(zip_entry_t),
            compare_zip_entries
        );
    }

    WHBLogPrintf(
        "ZIP inventory: %u ROMs in %s",
        (unsigned int)list->count,
        filename
    );

    return 1;

failure:

    unzClose(fd);
    wiiu_zip_free(list);

    return load_error(
        filename,
        "ZIP inventory failed"
    );
}


/* Explicit ZIP entry selection */

static int zip_selection_active = 0;
static char zip_selection_path[1024];
static zip_entry_t zip_selection_entry;

void wiiu_zip_clear_selection(void)
{
    zip_selection_active = 0;

    memset(
        zip_selection_path,
        0,
        sizeof(zip_selection_path)
    );

    memset(
        &zip_selection_entry,
        0,
        sizeof(zip_selection_entry)
    );
}

int wiiu_zip_select(
    const char *filename,
    const zip_entry_t *entry)
{
    wiiu_zip_clear_selection();

    if (!filename || !filename[0] || !entry)
        return 0;

    if (strlen(filename) >= sizeof(zip_selection_path))
        return 0;

    if (!memchr(entry->name, '\0', sizeof(entry->name)))
        return 0;

    if (!is_cartridge(entry->name))
        return 0;

    if (entry->size == 0)
        return 0;

    /* Encrypted entries are not supported */

    if (entry->flags & 1)
        return 0;

    /* Stored or Deflate compression only */

    if (entry->method != 0 && entry->method != 8)
        return 0;

    strcpy(zip_selection_path, filename);

    zip_selection_entry = *entry;
    zip_selection_active = 1;

    WHBLogPrintf(
        "ZIP selection: index %lu, CRC %08lX, %s",
        entry->index,
        entry->crc,
        entry->name
    );

    return 1;
}

/* Load a single compatible file from a ZIP archive */

static int load_zip(
    const char *filename,
    unsigned char *buffer,
    int maxsize,
    char *extension)
{
    unzFile fd = unzOpen(filename);

    if (!fd)
        return load_error(filename, "Invalid ZIP");

    unz_file_info info;
    char name[1024];

    unsigned long index = 0;
    unsigned long selected_index = 0;

    int matches = 0;
    int size = 0;

    int explicit_selection =
        extension &&
        zip_selection_active &&
        strcmp(filename, zip_selection_path) == 0;

    int ret = unzGoToFirstFile(fd);

    while (ret == UNZ_OK)
    {
        memset(name, 0, sizeof(name));

        ret = unzGetCurrentFileInfo(
            fd, &info,
            name, sizeof(name),
            NULL, 0,
            NULL, 0
        );

        if (ret != UNZ_OK)
            goto failure;

        if (info.size_filename >= sizeof(name))
            goto failure;

        size_t length = strlen(name);

        if (length > 0 &&
            name[length - 1] != '/' &&
            name[length - 1] != '\\' &&
            (!extension || is_cartridge(name)) &&
            (!explicit_selection ||
             index == zip_selection_entry.index))
        {
            selected_index = index;
            matches++;

            if (matches > 1)
            {
                unzClose(fd);

                return load_error(
                    filename,
                    "Multiple compatible ZIP entries"
                );
            }
        }

        index++;

        ret = unzGoToNextFile(fd);
    }

    if (ret != UNZ_END_OF_LIST_OF_FILE)
        goto failure;

    if (matches != 1)
    {
        unzClose(fd);

        return load_error(
            filename,
            "No compatible ZIP entry"
        );
    }

    /* Return to the selected entry */

    if (unzGoToFirstFile(fd) != UNZ_OK)
        goto failure;

    for (unsigned long i = 0; i < selected_index; i++)
    {
        if (unzGoToNextFile(fd) != UNZ_OK)
            goto failure;
    }

    memset(name, 0, sizeof(name));

    if (unzGetCurrentFileInfo(
            fd, &info,
            name, sizeof(name),
            NULL, 0,
            NULL, 0) != UNZ_OK)
        goto failure;


    if (explicit_selection)
    {
        if (strcmp(name, zip_selection_entry.name) != 0 ||
            info.crc != zip_selection_entry.crc ||
            info.uncompressed_size != zip_selection_entry.size ||
            info.compression_method != zip_selection_entry.method ||
            info.flag != zip_selection_entry.flags)
        {
            unzClose(fd);

            return load_error(
                filename,
                "ZIP entry changed since selection"
            );
        }
    }

    if (info.flag & 1)
    {
        unzClose(fd);

        return load_error(
            filename,
            "Encrypted ZIP entry"
        );
    }

    if (info.compression_method != 0 &&
        info.compression_method != 8)
    {
        unzClose(fd);

        return load_error(
            filename,
            "Unsupported ZIP compression"
        );
    }

    if (info.uncompressed_size == 0 ||
        info.uncompressed_size > (uLong)maxsize)
    {
        unzClose(fd);

        return load_error(
            filename,
            "Invalid uncompressed size"
        );
    }

    size = (int)info.uncompressed_size;

    if (unzOpenCurrentFile(fd) != UNZ_OK)
        goto failure;

    int total = 0;

    while (total < size)
    {
        int count = unzReadCurrentFile(
            fd,
            buffer + total,
            size - total
        );

        if (count <= 0)
        {
            unzCloseCurrentFile(fd);
            goto failure;
        }

        total += count;
    }

    /* Verify end of stream */

    unsigned char extra;

    ret = unzReadCurrentFile(fd, &extra, 1);

    if (ret != 0)
    {
        unzCloseCurrentFile(fd);
        goto failure;
    }

    /* Verify CRC */

    if (unzCloseCurrentFile(fd) != UNZ_OK)
        goto failure;

    if (unzClose(fd) != UNZ_OK)
        return load_error(filename, "ZIP close failed");

    get_extension(name, extension);

    WHBLogPrintf(
        "FileIO: ZIP entry: %s (%d bytes)",
        name, size
    );

    return size;

failure:

    unzClose(fd);

    return load_error(
        filename,
        "ZIP read or CRC error"
    );
}

/* Load a regular file or GZIP stream */

static int load_regular(
    const char *filename,
    unsigned char *buffer,
    int maxsize,
    char *extension)
{
    gzFile fd = gzopen(filename, "rb");

    if (!fd)
        return load_error(filename, "Open failed");

    int total = 0;
    int count = 0;

    while (total < maxsize)
    {
        count = gzread(
            fd,
            buffer + total,
            maxsize - total
        );

        if (count < 0)
        {
            gzclose(fd);

            return load_error(
                filename,
                "Read error"
            );
        }

        if (count == 0)
            break;

        total += count;
    }

    /* Reject oversized files instead of truncating them */

    if (total == maxsize)
    {
        unsigned char extra;

        count = gzread(fd, &extra, 1);

        if (count != 0)
        {
            gzclose(fd);

            return load_error(
                filename,
                "File too large or unreadable"
            );
        }
    }

    int zerror = Z_OK;

    gzerror(fd, &zerror);

    int close_result = gzclose(fd);

    if ((zerror != Z_OK && zerror != Z_STREAM_END) ||
        close_result != Z_OK)
    {
        return load_error(
            filename,
            "Invalid file stream"
        );
    }

    if (total == 0)
        return load_error(filename, "Empty file");

    get_extension(filename, extension);

    WHBLogPrintf(
        "FileIO: loaded %s (%d bytes)",
        filename, total
    );

    return total;
}

/* Main core file loading interface */

int load_archive(
    char *filename,
    unsigned char *buffer,
    int maxsize,
    char *extension)
{
    if (!filename || !filename[0] ||
        !buffer || maxsize <= 0)
        return 0;

    if (extension)
        memset(extension, 0, 4);

    const char *dot = strrchr(filename, '.');

    int zip = check_zip(filename) ||
              (dot && strcasecmp(dot, ".zip") == 0);

    if (zip)
        return load_zip(
            filename, buffer, maxsize, extension
        );

    return load_regular(
        filename, buffer, maxsize, extension
    );
}
