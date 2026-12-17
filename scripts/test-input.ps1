$ErrorActionPreference = 'Stop'
# Native MSYS2 GCC. Do not link the Wii U core or SDL on the host.
$commands = @(
    'cd /c/DevWiiU/Genesis-Plus-GX-Aroma'
    'mkdir -p build'
    'export TMPDIR=$PWD/build TEMP=$PWD/build TMP=$PWD/build'
)
foreach ($test in 'pad_mapping', 'mapping_menu', 'analog_input', 'controller_store') {
    $module = if ($test -in 'mapping_menu', 'controller_store') { 'pad_mapping' } else { $test }
    $extra = if ($test -eq 'controller_store') { 'wiiu/analog_input.c' } else { '' }
    $commands += "gcc -std=c11 -Wall -Wextra -Werror -DPAD_HOST_TEST tests/${test}_test.c wiiu/$module.c $extra -o build/${test}_test.exe"
    $commands += "build/${test}_test.exe"
}
& 'C:\devkitPro\msys2\usr\bin\bash.exe' -lc ($commands -join ' && ')
exit $LASTEXITCODE
