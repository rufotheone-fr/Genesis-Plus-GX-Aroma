#include <coreinit/userconfig.h>
#include <stdint.h>
#include <string.h>
#include <whb/log.h>
#include "localization.h"

language_t wiiu_language_detect(void)
{
    UCHandle handle = UCOpen();
    if (handle < 0)
        return LANG_ENGLISH;

    uint32_t value = UINT32_MAX;
    _Alignas(64) UCSysConfig arg = {0};

    strcpy(arg.name, "cafe.language");
    arg.dataType = UC_DATATYPE_UNSIGNED_INT;
    arg.dataSize = sizeof(value);
    arg.data = &value;

    UCError status = UCReadSysConfig(handle, 1, &arg);
    UCClose(handle);

    WHBLogPrintf("System language: %u (status=%d, error=%d)",
                 (unsigned)value, status, arg.error);

    if (status != UC_ERROR_OK || arg.error != UC_ERROR_OK)
        return LANG_ENGLISH;

    return value == 2 ? LANG_FRENCH : LANG_ENGLISH;
}
