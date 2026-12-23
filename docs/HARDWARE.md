# What we found out about the Mibro Air

Model XPAW001, board T306Z_V10. All addresses are hexadecimal. "Original" means the maker's firmware.
Everything here was read from this watch or from its firmware, and is used by the working system, unless it says "not sure".

## 1. The parts

| Part | What it is | How it is connected |
|---|---|---|
| Main chip | HS6621AG, Cortex-M4F (r0p1), 256 KB RAM, runs at 128 MHz | |
| Start chip | 1 MB flash, ID EB6014 (as bytes) | controller at 51000000, picture chip not selected |
| Picture chip | 8 MB flash, ID 5E4017 (as bytes) | same controller, selected with bit 7 of 40000084 |
| Screen | 240 x 240, round, 16-bit colour | controller at 61000000 |
| Touch | CST716, bus address 15 | data pin 30, clock pin 32 |
| Motion sensor | bus address 19, register 0F answers 11 | data pin 27, clock pin 26 |
| Pulse sensor | bus address 38, register 00 answers 11. Exact type not sure | same wires as the motion sensor |
| Vibration motor | on timer 400C0000 | pin 36 |
| Screen light | on timer 400C0100 | |
| Side button | low when pressed | pin 5 |
| Battery voltage | converter at 400A2000, channel 10 | pin 7 |

J-Link: GND, DIO and CLK pads (see `docs/images/swd_pads.png`). Device name CORTEX-M4, SWD, 1000 kHz.
The watch goes to sleep and drops the connection, so keep the screen on or let the script try again.

## 2. The start chip (1 MB)

| Address | What is there |
|---|---|
| 1000 | start table 1 |
| 2000 | start table 2 |
| 3000 | copy A: the original firmware, 2BD58 bytes. **Never written** |
| 35000 | copy B: was an older original. Now the original plus my starter |
| 66000 | empty block, used by the installer to practise |
| FC000, FF000 | factory data. **Never touch** |

**Start table**, at table + 100:

| Offset from the table | Meaning |
|---|---|
| 182 | type of the entry, 60 = firmware |
| 184 | CRC-16 of the firmware (polynomial 1021, start value 0) |
| 186 | where it is, in blocks of 4 KB (3 = 3000, 35 = 35000) |
| 18A | size in bytes |
| 1FE | mark: AA55 = in use, 0000 = not in use |

Table 1 is used if its mark is good, otherwise table 2. So installing means: fill copy B, write table 2, check everything, and only then clear the two mark bytes of table 1. Going back means writing table 1 again. A power cut at any point leaves one copy that can start.

## 3. The picture chip (8 MB)

| Address | What is there |
|---|---|
| 0 to 74FFFF | the original's pictures and fonts |
| 750000 | my system, place 1 (128 KB) |
| 770000 | my system, place 2 (128 KB) |
| 790000 to 7EFFFF | empty |
| 7F0000, 7F1000 | my settings and today's counts, two blocks of 4 KB |

**My system's header**, 256 bytes: word 0 = 534F494D ("MIOS"), word 1 = number of this copy, word 2 = 3 parts, word 3 = start address, then address, length and check sum for each part, and word 63 = check sum of the header. The parts follow, each filled up to 256 bytes. The highest good number starts. An update replaces the older place, so one good copy always stays.

**Settings:** each save uses the next 256-byte page. When a block is full, the older one is cleared. That spreads the wear and survives a power cut.

## 4. Reading and writing flash (controller 51000000)

1. Select the chip: bit 7 of 40000084. 1 = picture chip, 0 = start chip.
2. Write 1 to 51000004 (clears "done").
3. Command and address to 51000010, 0 to 51000014, RAM address to 51000020.
4. Length x 10000 + mode to 5100000C. This starts it.
5. Wait for bit 0 of 51000004. A short answer is in 51000018.

| Command | Value for 51000010 | Mode |
|---|---|---|
| Wake up | AB000000 | 0802 |
| Read ID | 9F000000 | 2001 |
| Read status | 05000000 | 1001 |
| Allow writing | 06000000 | 0802 |
| Read | 0B000000 + address | 2801 |
| Write a page (256 bytes) | 02000000 + address | 2002 |
| Erase 4 KB | 20000000 + address | 2002 |

- Each chip has its own speed setting. The original keeps them at 2003EB5C and 2003EB60 (picture chip) and 2003EB54 and 2003EB58 (start chip). Copy them to 51000028 and 5100002C.
- The original switches the start chip's power off. To switch it on: set bits 3F00 in 400E0058, then clear bit 4 of 400E0018.
- If bit 0 of 51000008 is set, the original is fetching a picture. Wait, or both reads fail. This was the last bug before the self-start worked.

## 5. Memory

| RAM address | Used for |
|---|---|
| 20000400 | my data and variables |
| 20028C00 | my code |
| 20035600 | two screen strips |
| 20037C00 to 20037CBF | messages between the PC scripts and my system |
| 20038AF0 | top of the stack |
| 20038B00 | interrupt table and extra code |
| 2003DF00 | the starter |
| 2003FFD0 to 2003FFFF | kept through a restart |

- The start-up code inside the chip (08000000) **clears 20027354 to 2003E740 at every restart.** Only the end of RAM is kept.
- Kept there: a time record (2003FFD0), crash place and count (2003FFE8), number of failed starts (2003FFF0) and the wish for the original (2003FFF4 = 4F524947, "ORIG").

## 6. Power, clocks and restart

- **Off:** set bit 0 of 400E0018. The side button switches it on again.
- **Restart:** the normal ARM reset request, and `r` in J-Link, do nothing on this chip. The original's own routine at 20023E28 must be called. My system first reads the original back from the start chip into RAM, checks it, and then calls it.
- **Watchdog:** bit 27 of 400E0024 pauses it.
- **Real power on:** bit 6 of 400E00EC is set then, and not after a restart.
- **Slow clock:** 400E00D4 counts at about 32 kHz, also through a restart. My system measures the exact speed.
- The processor's own cycle counter only runs while a debugger is connected. Do not use it in code that must work alone. SysTick works.
- `wfi` rests the processor until SysTick wakes it. My system tries this once after starting and stays awake if it fails.
- **On the charger:** bit 2 of 40000040.
- The screen must be on before my system takes over: bit 0 of 40001010 set means the flash controller is off.

## 7. The screen (controller 61000000)

- Usual commands: 2A columns, 2B rows, 2C pixels, 11 wake, 10 sleep, 28 off, 29 on.
- 61000028 holds the transfer mode. My system takes the pixel mode from the original and makes the command mode from it: `(mode & ~9F0000) | 040000`.
- A command goes to 61000010 shifted left by 24, but the pixel command 2C by 23.
- Data address to 61000020, then length x 10000 + 0902 to 6100000C. Bit 0 of 61000004 = done.
- My system draws the whole picture in memory and sends only changed strips of ten rows. That makes it smooth.

## 8. Sensors

- Both two-wire buses are worked by hand through the pins. Port 0 is 41200000 and port 1 is 41240000: +0 read, +4 output, +10 make output, +14 make input.
- **Touch:** register 2 = number of fingers, 4 = x, 6 = y. It has news every 10 ms. Asking more often disturbs it.
- **Motion:** set 20 to 47 and 23 to 88, then read 6 bytes from A8. 16384 = 1 g.
- **Pulse:** register 3F = samples waiting, 20 = sample. The light strength is tuned first, in the same way as the original.

## 9. How my system starts by itself

1. The chip starts copy B, which is the complete original with four words changed and the starter behind it.
2. The changed instruction at 23494, in the original's main loop, calls the starter.
3. The starter waits until the original's screen has been on for 2 seconds.
4. It checks both places in the picture chip and picks the newest good one.
5. It stops the original, copies my system into RAM, checks it once more, and starts it at 20028C00.

**The starter's state**, at 2003DF00. `mibro_status.bat` shows it:

| State | Meaning |
|---|---|
| 0 | still waiting |
| 1 | stays in the original: button held for 6 seconds, or Original chosen |
| 2 | stays in the original: three failed starts |
| 3 | no good copy found. Word 2003DF0C: 1 = the chip did not answer in time, 2 = wrong chip |
| 4 | my system was started |

After 20 seconds of running, my system sets the count of failed starts back to 0.

## 10. Installer answers

| Code | Meaning |
|---|---|
| 01 | done |
| 02 | nothing to do |
| E1 | the screen was off |
| E2, E3 | the chip did not answer, or stayed busy |
| E4 | writing was not allowed by the chip |
| E5, E6 | erasing or writing did not read back right |
| E7 | wrong chip answered |
| E8 | write protection is on |
| E9 | copy A is not the original from the backup |
| EA, EB | the tables or copy B are not as expected |
| EC, ED, EE | the new copy, table 2 or table 1 did not check out |

## 11. Not done yet

- **Bluetooth:** notifications, setting the time, music, finding the phone. The Bluetooth code is in the chip's own memory (08000000), so it looks possible, but nothing has been tried. See [REFERENCES.md](REFERENCES.md) for the parts we found.
- **A complete freeze** still needs a power cut, because the watchdog is paused.
- **Battery life** with my system has not been measured over several days.
