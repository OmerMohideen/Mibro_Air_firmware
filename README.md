# A watch system for the Mibro Air

My own firmware for the Mibro Air smartwatch (XPAW001, chip HS6621AG, Cortex-M4F), written from scratch in C. It has its own screen, touch and sensor drivers, starts by itself after power on, and leaves the original firmware in the watch so you can always go back.

![Watch faces](docs/images/watch_faces.png)

![Screens](docs/images/screens.png)

These pictures are drawn by the real code on a PC (`python3 tests/gallery.py`).

## What works

Nine watch faces, always-on screen (double tap to wake), steps, heart rate, sleep, workouts, water, timer, alarm, stopwatch, calculator, level, dice, torch, settings, raise to wake, vibration. Settings and today's counts survive a power off.

**With a phone** (switch it on on the Bluetooth page): the Mibro Fit app adds the watch, and SMS from an iPhone shows up on the Messages page (in the menu, or drag right on the clock).

**Not there yet:** WhatsApp messages did not appear in our tests with an iPhone. Not yet tried on a real watch: notifications from Android, and alarms, do-not-disturb hours, the reminder to move and "Find phone" from the app. No music, weather or history in the app yet. Battery life has not been measured over several days.

## Before you try it

> **This can make your watch unusable. You do it at your own risk.** It was made and tested on one watch.

- You need a J-Link, the watch opened, and three wires on the pads in [this picture](docs/images/swd_pads.png). Do not connect 3V3.
- **Make a backup first**, with `tools/backup_start_chip.bat` and `tools/backup_picture_chip.bat`, and keep a second copy somewhere else. It is the only way back if a chip is ever damaged.
- Read [the safety rules](docs/SAFETY.md).
- The scripts check that your watch has the firmware they expect, and stop if it does not.

## Installing

The scripts are for Windows. Download them from the [newest release](../../releases/latest) and do them in this order:

| Step | Script |
|---|---|
| 1. Try it. It only runs from memory, a power cut removes it | `mibro_os.bat`, then type TRY |
| 2. Store it in the watch | the same script, then type UPDATE |
| 3. Let the watch start it by itself (writes the start chip) | `mibro_install.bat` |
| Go back to the original for good | `mibro_go_back_to_original.bat` |
| See what the watch is doing. Only reads | `mibro_status.bat` |

The scripts look for `JLink.exe` in the usual SEGGER folder. If yours is somewhere else, run `set "JLINK=C:\path\to\JLink.exe"` in a command window first and start the script from there. Logs go to `C:\Users\Public\mibro`. The install script needs the backup at `C:\Users\Public\mibro\backup_1\flash_a.bin`, where the backup script puts it the first time.

## Building

This makes `build/mibro_os.bat`:

    pip install -r requirements.txt
    sh firmware/build.sh

[How to build](docs/BUILDING.md) explains the rest: the bootloader, the installer, the simulated watch and the tests.

## Folders

| Folder | What is in it |
|---|---|
| `firmware` | the watch system: `src/apps` (one file for each app), `src/ui`, `src/gfx`, `src/system`, `src/drivers`, `src/storage` |
| `bootloader` | the small program that starts the system from the picture chip. The scripts call it the "starter" |
| `installer` | the program that writes the start chip |
| `prebuilt` | the install, go-back and status scripts. Building these needs a backup of the original firmware |
| `tests` | a simulated watch, the tests, and `preview.py` to draw screens on a PC |
| `tools` | scripts that make the backups. They only read |
| `docs` | [how the chip works](docs/HARDWARE.md), [SDK, data sheets and links](docs/REFERENCES.md), building, and safety rules |

GitHub builds every change. A release also has `SHA256SUMS.txt`, to check the downloads: `sha256sum -c SHA256SUMS.txt`.

## Legal

This is a hobby project. It is not made, supported or approved by Mibro or the makers of the chip, and the names belong to their owners. The original firmware is not part of this repository: the installer takes it from the watch itself. Never share your own backup, it holds the maker's firmware and data of your watch.

My own code is under the [MIT licence](LICENSE). The font is Outfit, under the licence in [OFL.txt](firmware/fonts/OFL.txt).
