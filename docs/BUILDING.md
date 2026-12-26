# How to build

## What is needed

Linux, or Ubuntu inside Windows (WSL):

    sudo apt install clang lld llvm python3 python3-pip gcc
    pip install -r requirements.txt

Made with clang 18.1.8. Another version of clang can place the code differently, and then it may not fit.

The scripts also run on Windows without WSL, in Git Bash, if `clang`, `llvm-objcopy`, `python3` and `gcc` can be found.

Everything that is built goes to `build`. That folder can be deleted at any time.

## The watch system

1. Change the part you need in `firmware/src`, see the table below. The colours are in `gfx/colours.h`.
2. Look at a screen on the PC: `python3 tests/preview.py 0 face=3`, then open `build/preview.png`.
3. Build (`version.h` has the number of the next release: raise it once after each release): `sh firmware/build.sh`. This makes `build/mibro_os.bat`.
4. Build the bootloader and installer too if `build` is empty (see below): the tests need them.
5. Check: `sh tests/run_all.sh`. It takes about two minutes and must end with `All tests passed.` The details are in `build/test-logs`.
6. On the Windows PC run the new .bat. Type TRY first, and UPDATE when it is good.
7. Push a tag with the same number, such as `v1.1.0`. GitHub then builds it and makes the release (`.github/workflows/build.yml`).

GitHub cannot run the tests of step 5: they need your private backup. So always do steps 5 and 6 before the tag.

Every `.c` file is compiled by itself. Its `.h` file lists what other files may use. A new `.c` file is found by the build without any list.

| Folder in `firmware/src` | What is in it |
|---|---|
| `main.c` | start-up and the main loop |
| `apps` | one file for each app or screen |
| `ui` | watch faces, icons, shared parts, moving between pages, finger input, drawing only what changed |
| `gfx` | shapes, text, fonts, colours |
| `system` | settings and counts, time, motion, heart rate, background work, sleeping and waking |
| `drivers` | screen, touch, sensor wires, motor, light, battery, picture chip, power. `memory_map.h` has the fixed addresses that are shared |
| `storage` | keeping settings, the system itself and the time |

The permanent install does not have to be repeated for a new version. The bootloader (called "starter" in the scripts) always takes the newest good copy.

## The bootloader and installer

Only needed if `bootloader/bootloader.c` or `installer/flash_writer.c` changes:

    sh bootloader/build.sh
    sh installer/build.sh

This makes `build/mibro_install.bat` and `build/mibro_go_back_to_original.bat`. Copy them to `prebuilt`: GitHub cannot build these, because they need the backup.

The installer and the tests need a backup of your own watch, which is not in this repository. Make it with the scripts in `tools`, and put `flash_a.bin` (start chip) and `images_a.bin` (picture chip) in `backup_PRIVATE`. Git ignores that folder.

The installer needs `backup_PRIVATE/flash_a.bin`. It builds the start copy from the original in that backup.
**This part writes the chip the watch starts from. Run all the tests first.**

## How big may it be?

| Part | Address in RAM | Room | Used |
|---|---|---|---|
| Fixed data and variables | 0x20000400 to 0x20028BFF | 165,888 bytes | 39,756 bytes of data and 125,344 bytes of variables |
| Code | 0x20028C00 to 0x200355FF | 51,712 bytes | 51,468 bytes |
| Extra code ("FAR") | 0x20038B00 to 0x2003DCFF | 20,992 bytes | 12,076 bytes; Bluetooth's 8,960 bytes follow, up to 0x2003DEFF |

The code part is nearly full. Put `FAR` in front of functions that do not need to be fast; they then go in the third part.

## The font

`python3 firmware/fonts/make_fonts.py` makes `src/gfx/fonts.c` from the Outfit file. Add characters or sizes at the end of `make_fonts.py`.
Another version of Pillow can draw the letters slightly differently, so `fonts.c` is kept in the repository. Only run this when the font must change.

## The pictures in the README

`python3 tests/gallery.py` draws them again after a change in the design.

## Before a commit

    clang-format -i $(find . -name '*.[ch]' ! -name fonts.c ! -path './build/*')
    ruff format . && ruff check .
