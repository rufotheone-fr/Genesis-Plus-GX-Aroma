param([ValidateRange(1, 64)][int]$Jobs = 8)

$ErrorActionPreference = 'Stop'
$timer = [Diagnostics.Stopwatch]::StartNew()
$code = 1
try {
    & 'C:\devkitPro\msys2\usr\bin\bash.exe' -lc "cd /c/DevWiiU/Genesis-Plus-GX-Aroma && mkdir -p build && export TMPDIR=`$PWD/build TEMP=`$PWD/build TMP=`$PWD/build && make -j$Jobs"
    $code = $LASTEXITCODE
} finally {
    Write-Host ('make -j{0} | {1:F3} s | code {2}' -f $Jobs, $timer.Elapsed.TotalSeconds, $code)
}
exit $code
