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
            (!extension || is_cartridge(name)))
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
