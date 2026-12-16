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
#include "bram.h"

#define SAVES_ROOT STORAGE_ROOT "genplusgx/saves"



static void bram_slot_shutdown(void);
static int bram_slot_save(void);

typedef struct
{
    bool ready;
    bool recovery;
    char path[STORAGE_PATH_MAX];
    char backup[STORAGE_PATH_MAX];
    char temp[STORAGE_PATH_MAX];
    unsigned char *data;
    unsigned int size;
    uint32_t crc;
} bram_context_t;

static bram_context_t internal_ram;
static bram_context_t cartridge_ram;
static bram_context_t *active = &internal_ram;

static unsigned char save_buffer[0x80000];

#define saves_ready      (active->ready)
#define recovery_pending (active->recovery)
#define save_path        (active->path)
#define backup_path      (active->backup)
#define temp_path        (active->temp)
#define bram_data        (active->data)
#define bram_size        (active->size)
#define saved_crc        (active->crc)

/* Calculate current backup RAM CRC */

static uint32_t current_crc(void)
{
    return (uint32_t)crc32(
        0L,
        bram_data,
        bram_size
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

/* Read a complete BRAM file without changing live RAM */

static int read_save(const char *path)
{
    FILE *fp = fopen(path, "rb");

    if (!fp)
        return errno == ENOENT ? 0 : -1;

    size_t count = fread(
        save_buffer,
        1,
        bram_size,
        fp
    );

    int extra = fgetc(fp);

    int valid =
        count == bram_size &&
        extra == EOF &&
        !ferror(fp);

    if (fclose(fp) != 0)
        valid = 0;

    return valid ? 1 : -1;
}

/* Initialize save paths for the current ROM */

static int bram_slot_init(
    unsigned char *data,
    unsigned int size,
    const char *filename)
{
    bram_slot_shutdown();

    if (!data || size < 64 || size > sizeof(save_buffer))
        return 0;

    bram_data = data;
    bram_size = size;

    const char *directory = SAVES_ROOT "/Mega-CD";

    if (!ensure_directory(
            STORAGE_ROOT "genplusgx") ||
        !ensure_directory(SAVES_ROOT) ||
        !ensure_directory(directory))
    {
        WHBLogPrintf(
            "BRAM: directory creation failed"
        );

        return 0;
    }

    int n = snprintf(
        save_path,
        sizeof(save_path),
        "%s/%s",
        directory,
        filename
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
        "BRAM: path=%s",
        save_path
    );

    return 1;
}

/* Load existing backup RAM */

static int bram_slot_load(void)
{
    if (!saves_ready)
        return 1;

    int primary = read_save(save_path);

    if (primary == 1)
    {
        memcpy(
            bram_data,
            save_buffer,
            bram_size
        );

        saved_crc = current_crc();

        WHBLogPrintf(
            "BRAM: loaded, CRC=%08lX",
            (unsigned long)saved_crc
        );
        wiiu_osd_push(OSD_SUCCESS, "BRAM loaded");

        return 1;
    }

    int backup = read_save(backup_path);

    if (backup == 1)
    {
        memcpy(
            bram_data,
            save_buffer,
            bram_size
        );

        saved_crc = current_crc();

        WHBLogPrintf(
            "BRAM: recovered from backup, CRC=%08lX",
            (unsigned long)saved_crc
        );

        recovery_pending = true;

        if (!bram_slot_save())
        {
            WHBLogPrintf(
                "BRAM: primary reconstruction failed"
            );

            return 0;
        }

        WHBLogPrintf(
            "BRAM: primary reconstructed successfully"
        );
        wiiu_osd_push(OSD_SUCCESS, "BRAM backup restored");

        return 1;
    }

    if (primary == 0 && backup == 0)
    {
        WHBLogPrintf(
            "BRAM: no existing save"
        );

        return 1;
    }

    WHBLogPrintf(
        "BRAM: existing save could not be loaded"
    );
    wiiu_osd_push(OSD_ERROR, "BRAM load failed");

    return 0;
}

/* Save backup RAM only when modified */

static int bram_slot_save(void)
{
    if (!saves_ready)
        return 1;

    uint32_t crc = current_crc();

    if (crc == saved_crc && !recovery_pending)
    {
        WHBLogPrintf(
            "BRAM: unchanged, write skipped"
        );

        return 1;
    }

    FILE *fp = fopen(temp_path, "wb");

    if (!fp)
    {
        WHBLogPrintf(
            "BRAM: temporary file open failed"
        );
        wiiu_osd_push(OSD_ERROR, "BRAM save failed");

        return 0;
    }

    size_t count = fwrite(
        bram_data,
        1,
        bram_size,
        fp
    );

    int valid = count == bram_size;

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
            bram_data,
            bram_size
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
                "BRAM: unexpected valid primary, recovery refused"
            );

            goto failure;
        }

        if (previous < 0)
        {
            struct stat st;

            if (stat(save_path, &st) != 0 ||
                !S_ISREG(st.st_mode) ||
                st.st_size == bram_size)
            {
                WHBLogPrintf(
                    "BRAM: primary cannot be safely archived"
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
                "BRAM: invalid primary archived: %s",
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
            "BRAM: existing save invalid, write refused"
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
                "BRAM: restore failed, backup retained"
            );
        }

        goto failure;
    }

    saved_crc = crc;
    recovery_pending = false;

    WHBLogPrintf(
        "BRAM: saved %u bytes, CRC=%08lX",
        bram_size,
        (unsigned long)crc
    );
    wiiu_osd_push(OSD_SUCCESS, "BRAM saved");

    return 1;

failure:

    remove(temp_path);

    WHBLogPrintf(
        "BRAM: save failed"
    );
    wiiu_osd_push(OSD_ERROR, "BRAM save failed");

    return 0;
}

/* Clear session information */

static void bram_slot_shutdown(void)
{
    saves_ready = false;
    recovery_pending = false;
    saved_crc = 0;

    save_path[0] = '\0';
    backup_path[0] = '\0';
    temp_path[0] = '\0';
}

static const unsigned char bram_format[64] =
{
    0x5f,0x5f,0x5f,0x5f,0x5f,0x5f,0x5f,0x5f,
    0x5f,0x5f,0x5f,0x00,0x00,0x00,0x00,0x40,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0x53,0x45,0x47,0x41,0x5f,0x43,0x44,0x5f,
    0x52,0x4f,0x4d,0x00,0x01,0x00,0x00,0x00,
    0x52,0x41,0x4d,0x5f,0x43,0x41,0x52,0x54,
    0x52,0x49,0x44,0x47,0x45,0x5f,0x5f,0x5f
};

static int prepare_slot(unsigned char *data,
                        unsigned int size,
                        const char *filename)
{
    if (!bram_slot_init(data, size, filename))
        return 0;

    int primary = read_save(save_path);
    int backup = read_save(backup_path);

    if (primary != 0 || backup != 0)
    {
        if (!bram_slot_load())
            return 0;

        if (memcmp(data + size - 32, bram_format + 32, 32))
        {
            WHBLogPrintf("BRAM: invalid format: %s", filename);
            wiiu_osd_push(OSD_ERROR, "Invalid BRAM format");
            return 0;
        }

        return 1;
    }

    memset(data, 0, size);
    unsigned char *footer = data + size - 64;
    memcpy(footer, bram_format, 64);

    unsigned int blocks = size / 64 - 3;

    for (int i = 16; i < 24; i += 2)
    {
        footer[i] = blocks >> 8;
        footer[i + 1] = blocks & 0xff;
    }

    saved_crc = current_crc() ^ 1U;
    WHBLogPrintf("BRAM: initialized %s", filename);
    return 1;
}

int wiiu_bram_load(void)
{
    wiiu_bram_shutdown();

    if (system_hw != SYSTEM_MCD)
        return 1;

    const char *filename =
        region_code == REGION_USA ? "bram_U.brm" :
        region_code == REGION_EUROPE ? "bram_E.brm" :
        "bram_J.brm";

    active = &internal_ram;
    if (!prepare_slot(scd.bram, sizeof(scd.bram), filename))
        return 0;

    if (scd.cartridge.id)
    {
        active = &cartridge_ram;
        if (!prepare_slot(scd.cartridge.area,
                          scd.cartridge.mask + 1,
                          "cart.brm"))
            return 0;
    }

    return 1;
}

int wiiu_bram_save(void)
{
    active = &internal_ram;
    int internal_ok = bram_slot_save();

    active = &cartridge_ram;
    int cartridge_ok = bram_slot_save();

    return internal_ok && cartridge_ok;
}

void wiiu_bram_shutdown(void)
{
    memset(&internal_ram, 0, sizeof(internal_ram));
    memset(&cartridge_ram, 0, sizeof(cartridge_ram));
    active = &internal_ram;
}
