# Safety rules

These rules are why the watch can always be brought back.

1. **Copy A of the original firmware is never written** (start chip 0x3000 to 0x2ED58).
2. The start chip is written only by the install and go-back scripts, after typing the confirmation.
   Allowed there: 0x1000, 0x2000, 0x35000 to 0x61FFF, and the test block 0x66000.
3. On the picture chip, only 0x750000 to 0x78FFFF (two copies of my system) and 0x7F0000 to 0x7F1FFF (settings) are written.
4. Never touch the factory data at 0xFC000 and 0xFF000 in the start chip.
5. Do not use `erase`, `loadbin`, `loadfile` or `unlock` in J-Link.
6. Answer No if J-Link offers to update its own firmware.
7. Do not update the watch from the Mibro app. It could write over copy B or the start tables.
8. Do not switch the power off while a script says it is writing.
9. Do not connect the 3V3 pad to the J-Link.
10. Before trying changed code on the watch: build, run `tests/run_all.sh`, start it with TRY, and only then use UPDATE.

## If something goes wrong

- **My system crashes when starting:** after three failed starts the original stays on. Then run UPDATE with a good version. If the watch freezes and restarts again and again instead, use `mibro_go_back_to_original.bat`: a restart by the watchdog may not count as a failed start.
- **I want the original once:** hold the side button for 2 seconds and choose Original, or hold it for 6 seconds at power on.
- **I want the original for good:** `mibro_go_back_to_original.bat`.
- **The screen freezes completely:** switch the power off and on.
- **The original stays and I do not know why:** `mibro_status.bat` shows the reason.
