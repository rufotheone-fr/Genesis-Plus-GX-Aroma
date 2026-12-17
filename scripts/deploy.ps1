param([ValidateRange(1, 64)][int]$Jobs = 8)

$ErrorActionPreference = 'Stop'
# The deploy recipe runs $(MAKE) first and stops on build failure.
& 'C:\devkitPro\msys2\usr\bin\bash.exe' -lc "cd /c/DevWiiU/Genesis-Plus-GX-Aroma && mkdir -p build && export TMPDIR=`$PWD/build TEMP=`$PWD/build TMP=`$PWD/build && make deploy WIILOAD=tcp:192.168.1.62 -j$Jobs"
exit $LASTEXITCODE
