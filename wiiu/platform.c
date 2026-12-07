#include <stdio.h>
#include <stdarg.h>
#include <whb/log.h>

#include "main.h"
#include "error.h"

int debug_on = 0;
int log_error = 0;

void error_init(void)
{
}

void error_shutdown(void)
{
}

void error(char *format, ...)
{
    char buffer[1024];

    va_list args;
    va_start(args, format);
    vsnprintf(buffer, sizeof(buffer), format, args);
    va_end(args);

    WHBLogPrintf("%s", buffer);
}

int wiiu_input_update(void)
{
    return 0;
}

/* NTSC video filters */
#include "md_ntsc.h"
#include "sms_ntsc.h"

md_ntsc_t *md_ntsc = NULL;
sms_ntsc_t *sms_ntsc = NULL;
