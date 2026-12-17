param(
    [string]$LogPath = 'C:\DevWiiU\WiiU-Debug.log',
    [ValidateRange(1, 100000)][int]$Tail = 2000,
    [ValidateRange(1, 500)][int]$Events = 15
)

$ErrorActionPreference = 'Stop'
git -C "$PSScriptRoot\.." status --short --branch
if ($LASTEXITCODE) { exit $LASTEXITCODE }
Write-Host "Wii U | $LogPath"
if (!(Test-Path -LiteralPath $LogPath -PathType Leaf)) {
    Write-Warning 'Journal introuvable'
    exit 1
}
$alerts = 'error|fail|warn|fatal|exception|crash|panic|corrupt|timeout|assert'
$activity = 'Application state|Controller channel|HOME:|shutdown complete|loading ROM|SRAM|BRAM|BIOS|Genesis Plus GX'
$lines = Get-Content -LiteralPath $LogPath -Tail $Tail | Where-Object {
    $_ -match $alerts -or ($_ -notmatch 'DEBUG:' -and $_ -match $activity)
} | Select-Object -Last $Events
if ($lines) { $lines } else { Write-Host 'Aucun evenement recent' }
