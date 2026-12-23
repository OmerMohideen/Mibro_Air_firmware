# Notes for Claude Code

Own watch system for the Mibro Air (XPAW001, HS6621AG, Cortex-M4F). Read `docs/HARDWARE.md`, `docs/SAFETY.md` and `docs/BUILDING.md` first.

## State

- System v30 and starter v4 are installed and work: start, restart and shut down (23 December 2026). The owner keeps that script as `backup_PRIVATE/mibro_os_v30.bat`.
- The source is 1.0.0 (called v31 before the first release): the same code as v30, split into separately compiled files. All tests pass; the owner has not yet reported a run on the watch.
- File names have no version. The number is only in `firmware/src/version.h`.
- GitHub (`.github/workflows/build.yml`) builds every push. A tag such as `v1.0.0` makes a release: only after the tests, TRY and UPDATE, and only when the owner asks.
- The build needs `-flto`: without it the code is too big. The bootloader is called "starter" in the .bat texts.
- The installer .bat files must stay byte for byte the same as in `prebuilt`, unless the bootloader or installer changes on purpose.

## How we work

- Building works in Git Bash on Windows (clang 18, gcc, python3) or in Linux. The tests also need `pip install -r requirements.txt`.
- The firmware reaches the watch through one .bat file. The owner does all hardware steps.
- Explain in short, plain words and give one clear next step. After a problem, read the logs in `C:\Users\Public\mibro` before guessing.
- Look: dark, round screen, smooth, like a modern smartwatch. Show a preview (`tests/preview.py`) before a new version.
- Every version gets a new number, in `firmware/src/version.h`. Old versions live in git history and tags, not in folders.

## Rules that must not be broken

1. Never write copy A of the original (start chip 0x3000 to 0x2ED58) or the factory data (0xFC000, 0xFF000).
2. The start chip is written only by the install and go-back scripts, by the owner, after a typed confirmation. Never run them without asking.
3. Picture chip: write only 0x750000 to 0x78FFFF and 0x7F0000 to 0x7F1FFF.
4. No `erase`, `loadbin`, `loadfile` or `unlock` in any J-Link script. Answer No to J-Link firmware updates.
5. Before a new build goes on the watch: `sh tests/run_all.sh`, then TRY, then UPDATE.
6. This repository is public. Never commit `backup_PRIVATE`, anything from `build`, a watch's Bluetooth address, or pieces of the original firmware.
7. Never power the watch from a bench supply and a battery at the same time.

## Traps we already fell into

- `r` in J-Link and the normal ARM reset do nothing on this chip.
- A restart clears RAM 0x20027354 to 0x2003E740.
- The processor's cycle counter stops without a debugger. Use 0x400E00D4 or SysTick.
- The original switches the start chip's power off, and may be reading the picture chip when the starter wants it.
- The watch sleeps and drops the J-Link connection: scripts must try again.
- The main code part is nearly full (51,060 of 51,712 bytes). Put slow functions in `FAR`.

## Next steps

1. Measure battery life, alarms, steps and freezes over a few days.
2. Battery saving: dimmer or timed always-on screen, fewer pulse checks, deeper sleep (extended sleep, see `docs/REFERENCES.md`; its registers are not known yet).
3. Use the watchdog: it is paused, so a complete freeze still needs a power cut.
4. Bluetooth: notifications, time, music, find phone. The Bluetooth code is in the chip's own memory at 0x08000000. Nothing tried yet.
