# Notes for Claude Code

Own watch system for the Mibro Air (XPAW001, HS6621AG, Cortex-M4F). Read `docs/HARDWARE.md`, `docs/SAFETY.md` and `docs/BUILDING.md` first.

## State

- Released: 1.0.0 and 1.1.0 (26 December 2026). The next change to the firmware first raises `version.h`.
- The number goes up from the last release, not with every try: only when a release is out does `version.h` get the next one. Tries before 1.1.0 had their own numbers (up to 1.4.3); those were never released, so do not use them.
- The owner's watch holds the last try, 1.4.3 (UPDATE on 26 December 2026): the same code as 1.1.0 except for the number and the last lines of the .bat. The owner says it works fine, also with Bluetooth.
- The direct starter ("permanent install 5") is on the owner's watch since 26 December 2026. `backup_PRIVATE/mibro_os_v30.bat` is the script from before the split into files.
- Confirmed on the watch: Mibro Fit connects and adds it, SMS from the owner's iPhone, the quick panel, the charging pop-up, starting without the original.
- Not confirmed: Android notifications (message 72), alarms and "Find phone" from the app, the pulse number, battery life.
- WhatsApp: the iPhone never named it. The owner parked this. After pairing, the watch asks again every 8 seconds, because an iPhone says yes before its owner taps "Allow" and then stays silent. If the iPhone keeps a key that the watch lost, it must forget the watch once.
- The app also sends messages that begin with EA and 88; we ignore them and do not know what they are.
- The owner did not want confetti at a goal.
- `build/radio_check.bat` (only reads) has the addresses of one exact build: give it new ones before use.
- The side button of the owner's watch is broken (hardware). Give steps that only use touch.
- File names have no version. The number is only in `firmware/src/version.h`.
- GitHub (`.github/workflows/build.yml`) builds every push. A tag such as `v1.0.0` makes a release: only after the tests, TRY and UPDATE, and only when the owner asks.
- The build needs `-flto`: without it the code is too big. The bootloader is called "starter" in the .bat texts.
- The installer .bat files must stay byte for byte the same as in `prebuilt`, unless the bootloader or installer changes on purpose.

## How we work

- Building works in Git Bash on Windows (clang 18, gcc, python3) or in Linux. The tests also need `pip install -r requirements.txt`.
- The firmware reaches the watch through one .bat file. The owner does all hardware steps.
- Explain in short, plain words and give one clear next step. After a problem, read the logs in `C:\Users\Public\mibro` before guessing.
- Look: dark, round screen, smooth, like a modern smartwatch. Show a preview (`tests/preview.py`) before a new version.
- The number in `firmware/src/version.h` is that of the next release. Old versions live in git history and tags, not in folders.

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
- Code at 0x00000000 to 0x0003FFFF is fetched through a cache; the same memory at 0x20000000 seems not to be. After changing code there: cache off, empty, on (E0042004, E0042008, E0042020), or the processor runs the old code. The simulator has no cache.
- A restart clears RAM 0x20027354 to 0x2003E740.
- The processor's cycle counter stops without a debugger. Use 0x400E00D4 or SysTick.
- The original leaves the picture chip switched off until the screen comes on (41C4 on, 37E6 off), and lets a timer release the touch chip's reset (14E60).
- The original switches the start chip's power off, and may be reading the picture chip when the starter wants it.
- If a watchdog restart sets bit 6 of 400E00EC, the starter takes it for a power on and forgets the failed starts: a system that freezes at every start would then never fall back to the original. Not sure yet; look at it when the starter changes again.
- The simulated chips only do what we believe the real ones do. Compare every bus request with the original's code.
- The radio and the battery converter share one clock (40001074, 4000107C): it may only go off when neither runs.
- The watch sleeps and drops the J-Link connection: scripts must try again.
- The ROM's Bluetooth start switches on interrupt 7 by itself: every interrupt needs an entry in our table (`power.c`).
- The main code part is nearly full and so are the variables: a new feature must first free space. Put slow functions in `COLD` (`FAR` is full).
- Bluetooth work runs in the lowest interrupt (`bt_events`), not in the main loop: hand over anything that touches the screen or the clock to `phone_work()`.

## Next steps

0. From the comparison with the original (26 December 2026, `docs/HARDWARE.md`, sections 8 and 11), still missing: music, weather, camera and history.
1. Measure battery life, alarms, steps and freezes over a few days.
2. Battery saving: dimmer or timed always-on screen, fewer pulse checks, deeper sleep (extended sleep, see `docs/REFERENCES.md`; its registers are not known yet).
3. The watchdog does restart the watch (seen on 26 December 2026). With the ROM's own feeding it no longer restarts by itself, says the owner.
4. Start without the original (asked by the owner on 26 December 2026). It worked from RAM on the watch that day. The starter in `bootloader.c` is now this direct one, and `prebuilt` holds its installer ("permanent install 5"). **Installed on 26 December 2026** (answer 01, copy A intact): after a real power on our clock comes right away, without the original's screen. Copy A stays as rescue: the side button is broken, so three failed starts and the J-Link are the only ways back. Later, only if asked: replace the original's set-up code, which copy B still uses (`docs/HARDWARE.md`, section 12).
5. Bluetooth: confirm on the watch that a phone connects and what the Mibro app asks for (`docs/HARDWARE.md`, section 11). Confirm notifications (message 72). Then history and music.
