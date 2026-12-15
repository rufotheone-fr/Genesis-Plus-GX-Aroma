#include "notifications.h"
#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include <errno.h>
#include <sys/stat.h>
#include <unistd.h>
#include <zlib.h>
#include <whb/log.h>

#include "shared.h"
#include "storage.h"
#include "saves.h"

#define SAVES_ROOT STORAGE_ROOT "genplusgx/saves"

#define SRAM_SIZE  0x10000

static bool saves_ready = false;
static bool recovery_pending = false;

static char save_path[STORAGE_PATH_MAX];
static char backup_path[STORAGE_PATH_MAX];
static char temp_path[STORAGE_PATH_MAX];

static unsigned char save_buffer[SRAM_SIZE];

static uint32_t saved_crc = 0;

/* Calculate current backup RAM CRC */

static uint32_t current_crc(void)
{
    return (uint32_t)crc32(
        0L,
        sram.sram,
        SRAM_SIZE
    );
}

/* Create a directory if necessary */

static int ensure_directory(const char *path)
{
    struct stat st;

    if (stat(path, &st) == 0)
        return S_ISDIR(st.st_mode);

    if (errno != ENOENT)
        return 0;

    if (mkdir(path, 0777) == 0)
        return 1;

    return stat(path, &st) == 0 &&
           S_ISDIR(st.st_mode);
}

/* Read a complete SRAM file without changing live RAM */

static int read_save(const char *path)
{
    FILE *fp = fopen(path, "rb");

    if (!fp)
        return errno == ENOENT ? 0 : -1;

    size_t count = fread(
        save_buffer,
        1,
        SRAM_SIZE,
        fp
    );

    int extra = fgetc(fp);

    int valid =
        count == SRAM_SIZE &&
        extra == EOF &&
        !ferror(fp);

    if (fclose(fp) != 0)
        valid = 0;

    return valid ? 1 : -1;
}

/* Initialize save paths for the current ROM */

int wiiu_saves_init(
    uint32_t rom_crc,
    uint32_t rom_size)
{
    wiiu_saves_shutdown();

    if (!sram.on)
    {
        WHBLogPrintf(
            "SRAM: disabled for this game"
        );

        return 1;
    }

    if (!rom_size)
        return 0;

    const char *directory;

    switch (system_hw)
    {
        case SYSTEM_MD:
            directory = SAVES_ROOT "/Mega Drive";
            break;

        case SYSTEM_SMS:
        case SYSTEM_SMS2:
        case SYSTEM_MARKIII:
            directory = SAVES_ROOT "/Master System";
            break;

        case SYSTEM_GG:
            directory = SAVES_ROOT "/Game Gear";
            break;

        case SYSTEM_SG:
        case SYSTEM_SGII:
        case SYSTEM_SGII_RAM_EXT:
            directory = SAVES_ROOT "/SG-1000";
            break;

        default:
            return 0;
    }

    if (!ensure_directory(
            STORAGE_ROOT "genplusgx") ||
        !ensure_directory(SAVES_ROOT) ||
        !ensure_directory(directory))
    {
        WHBLogPrintf(
            "SRAM: directory creation failed"
        );

        return 0;
    }

    int n = snprintf(
        save_path,
        sizeof(save_path),
        "%s/%08lX-%lu.srm",
        directory,
        (unsigned long)rom_crc,
        (unsigned long)rom_size
    );

    if (n < 0 ||
        (size_t)n >= sizeof(save_path))
        return 0;

    n = snprintf(
        backup_path,
        sizeof(backup_path),
        "%s.bak",
        save_path
    );

    if (n < 0 ||
        (size_t)n >= sizeof(backup_path))
        return 0;

    n = snprintf(
        temp_path,
        sizeof(temp_path),
        "%s.tmp",
        save_path
    );

    if (n < 0 ||
        (size_t)n >= sizeof(temp_path))
        return 0;

    saved_crc = current_crc();
    saves_ready = true;

    WHBLogPrintf(
        "SRAM: enabled, type=%u",
        (unsigned int)sram.type
    );

    WHBLogPrintf(
        "SRAM: path=%s",
        save_path
    );

    return 1;
}

/* Load existing backup RAM */

int wiiu_saves_load(void)
{
    if (!saves_ready)
        return 1;

    int primary = read_save(save_path);

    if (primary == 1)
    {
        memcpy(
            sram.sram,
            save_buffer,
            SRAM_SIZE
        );

        saved_crc = current_crc();
        sram.crc = saved_crc;

        WHBLogPrintf(
            "SRAM: loaded, CRC=%08lX",
            (unsigned long)saved_crc
        );
        wiiu_osd_push(OSD_SUCCESS, "SRAM loaded");

        return 1;
    }

    int backup = read_save(backup_path);

    if (backup == 1)
    {
        memcpy(
            sram.sram,
            save_buffer,
            SRAM_SIZE
        );

        saved_crc = current_crc();
        sram.crc = saved_crc;

        WHBLogPrintf(
            "SRAM: recovered from backup, CRC=%08lX",
            (unsigned long)saved_crc
        );

        recovery_pending = true;

        if (!wiiu_saves_save())
        {
            WHBLogPrintf(
                "SRAM: primary reconstruction failed"
            );

            return 0;
        }

        WHBLogPrintf(
            "SRAM: primary reconstructed successfully"
        );
        wiiu_osd_push(OSD_SUCCESS, "SRAM backup restored");

        return 1;
    }

    if (primary == 0 && backup == 0)
    {
        WHBLogPrintf(
            "SRAM: no existing save"
        );

        return 1;
    }

    WHBLogPrintf(
        "SRAM: existing save could not be loaded"
    );
    wiiu_osd_push(OSD_ERROR, "SRAM load failed");

    return 0;
}

/* Save backup RAM only when modified */

int wiiu_saves_save(void)
{
    if (!saves_ready)
        return 1;

    uint32_t crc = current_crc();

    if (crc == saved_crc && !recovery_pending)
    {
        WHBLogPrintf(
            "SRAM: unchanged, write skipped"
        );

        return 1;
    }

    FILE *fp = fopen(temp_path, "wb");

    if (!fp)
    {
        WHBLogPrintf(
            "SRAM: temporary file open failed"
        );
        wiiu_osd_push(OSD_ERROR, "SRAM save failed");

        return 0;
    }

    size_t count = fwrite(
        sram.sram,
        1,
        SRAM_SIZE,
        fp
    );

    int valid = count == SRAM_SIZE;

    if (fflush(fp) != 0)
        valid = 0;

    if (fclose(fp) != 0)
        valid = 0;

    if (!valid)
        goto failure;

    /* Verify the temporary file */

    if (read_save(temp_path) != 1 ||
        memcmp(
            save_buffer,
            sram.sram,
            SRAM_SIZE
        ) != 0)
        goto failure;

    /* Preserve the previous valid save */

    int previous = read_save(save_path);
    bool rotated = false;

    if (recovery_pending)
    {
        /*
         * Preserve the backup during reconstruction.
         * Never rotate an invalid primary into it.
         */

        if (previous == 1)
        {
            WHBLogPrintf(
                "SRAM: unexpected valid primary, recovery refused"
            );

            goto failure;
        }

        if (previous < 0)
        {
            struct stat st;

            if (stat(save_path, &st) != 0 ||
                !S_ISREG(st.st_mode) ||
                st.st_size == SRAM_SIZE)
            {
                WHBLogPrintf(
                    "SRAM: primary cannot be safely archived"
                );

                goto failure;
            }

            char corrupt_path[STORAGE_PATH_MAX];
            bool available = false;

            for (unsigned int i = 0; i < 1000; i++)
            {
                int n;

                if (i == 0)
                    n = snprintf(
                        corrupt_path,
                        sizeof(corrupt_path),
                        "%s.corrupt",
                        save_path
                    );
                else
                    n = snprintf(
                        corrupt_path,
                        sizeof(corrupt_path),
                        "%s.corrupt.%u",
                        save_path,
                        i
                    );

                if (n < 0 ||
                    (size_t)n >= sizeof(corrupt_path))
                    goto failure;

                if (stat(corrupt_path, &st) != 0)
                {
                    if (errno != ENOENT)
                        goto failure;

                    available = true;
                    break;
                }
            }

            if (!available)
                goto failure;

            if (rename(
                    save_path,
                    corrupt_path) != 0)
                goto failure;

            WHBLogPrintf(
                "SRAM: invalid primary archived: %s",
                corrupt_path
            );
        }
    }
    else if (previous == 1)
    {
        if (remove(backup_path) != 0 &&
            errno != ENOENT)
            goto failure;

        if (rename(
                save_path,
                backup_path) != 0)
            goto failure;

        rotated = true;
    }
    else if (previous < 0)
    {
        /* Do not overwrite an unreadable save */
        WHBLogPrintf(
            "SRAM: existing save invalid, write refused"
        );

        goto failure;
    }

    /* Install the verified temporary file */

    if (rename(temp_path, save_path) != 0)
    {
        if (rotated &&
            rename(backup_path, save_path) != 0)
        {
            WHBLogPrintf(
                "SRAM: restore failed, backup retained"
            );
        }

        goto failure;
    }

    saved_crc = crc;
    sram.crc = crc;
    recovery_pending = false;

    WHBLogPrintf(
        "SRAM: saved %u bytes, CRC=%08lX",
        SRAM_SIZE,
        (unsigned long)crc
    );
    wiiu_osd_push(OSD_SUCCESS, "SRAM saved");

    return 1;

failure:

    remove(temp_path);

    WHBLogPrintf(
        "SRAM: save failed"
    );
    wiiu_osd_push(OSD_ERROR, "SRAM save failed");

    return 0;
}

/* Clear session information */

void wiiu_saves_shutdown(void)
{
    saves_ready = false;
    recovery_pending = false;
    saved_crc = 0;

    save_path[0] = '\0';
    backup_path[0] = '\0';
    temp_path[0] = '\0';
}
