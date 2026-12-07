#include <stdio.h>
#include <whb/proc.h>
#include <whb/log.h>
#include <whb/log_console.h>

int main(int argc, char **argv)
{
    WHBProcInit();
    WHBLogConsoleInit();

    WHBLogPrintf("Genesis Plus GX - Wii U");
    WHBLogPrintf("Version 0.01 - Prototype");
    WHBLogPrintf("RuFo - Aroma native port");
    WHBLogPrintf("");
    WHBLogPrintf("Environnement Wii U initialise.");

    while (WHBProcIsRunning())
    {
        WHBLogConsoleDraw();
    }

    WHBLogConsoleFree();
    WHBProcShutdown();

    return 0;
}
