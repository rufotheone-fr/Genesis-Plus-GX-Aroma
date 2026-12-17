# Genesis Plus GX - Aroma Edition

## Project
- Native Wii U Aroma port of Genesis Plus GX.
- Author: RuFo_ThE_oNe.
- Branch: wiiu-aroma.
- Stable version: v0.12-controllers.
- Analog devices and light guns remain experimental and unvalidated on hardware.
- Communicate with the user in French.
- Read PROJECT-CONTEXT.md when relevant.
- Treat current source code as the source of truth.

## Build environment
- Windows 11, devkitPro, MSYS2, WUT, SDL2.
- Repository: C:\DevWiiU\Genesis-Plus-GX-Aroma
- Bash: C:\devkitPro\msys2\usr\bin\bash.exe
- Run from the repository root in PowerShell. Use 8 jobs by default (override with -Jobs).
- Incremental build with timing and make exit code
  `powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\scripts\build.ps1 -Jobs 8`
- Git status and recent Wii U events
  `powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\scripts\diagnostics.ps1`
- Manual user invocation only. Never run as an automated check. The deploy target builds before sending.
  `powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\scripts\deploy.ps1`
- Keep TEMP, TMP and TMPDIR under build/ for sandboxed GCC builds.
- Outputs: genesis_plus_gx.elf, .rpx, .wuhb.
- Wii U IP: 192.168.1.62.
- Hardware log: C:\DevWiiU\WiiU-Debug.log

## Efficiency
- Use wiiu_ui_footer for full-screen menus and wiiu_ui_panel_footer for the 400 x 456 pause overlay. Keep navigation hints in localization.c (FR/EN, key|action entries separated by semicolons). Use ↑ ↓ ← → for directions. Check both languages at 854 x 480 and reserve space for two centered rows above the panel bottom.
- Work autonomously on coherent feature blocks.
- Inspect only relevant files.
- Avoid redundant audits and verbose reports.
- Prefer incremental builds.
- Fix compilation errors autonomously.
- Reuse existing APIs and frontend mechanisms.
- Automate deterministic tasks without AI.
- Group modifications before hardware validation.
- Report changed files, build status and remaining tests.

## Safety
- Preserve all existing uncommitted changes.
- Never use destructive Git commands.
- Never modify the original core unnecessarily.
- Preserve SRAM and BRAM integrity.
- Preserve original licenses and attribution.
- Do not install dependencies without approval.
- Do not deploy, commit, tag or push without approval.
- Never access unrelated personal files.
- Never claim hardware tests have passed without user confirmation.
- Keep existing working features and regression protections.
