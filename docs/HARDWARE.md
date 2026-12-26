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

- The picture chip only answers while pin 15 (and pins 2 and 3 of the second group, 4124xxxx) is high. 41C4 switches these on, 37E6 off. The original switches them on together with the screen (7B50); its set-up (5C00) leaves them off. Seen on the watch on 26 December 2026.
- Each chip has its own speed setting. The original keeps them at 2003EB5C and 2003EB60 (picture chip) and 2003EB54 and 2003EB58 (start chip). Copy them to 51000028 and 5100002C.
- The original switches the start chip's power off. To switch it on: set bits 3F00 in 400E0058, then clear bit 4 of 400E0018.
- If bit 0 of 51000008 is set, the original is fetching a picture. Wait, or both reads fail. This was the last bug before the self-start worked.

## 5. Memory

| RAM address | Used for |
|---|---|
| 20000400 | my data and variables |
| 20028C00 | my code |
| 20035600 | two screen strips |
| 20037B80 to 20037BFF | the paired phone's key and a mark, then some iPhone tables. Never loaded or cleared by us, so it survives a new TRY |
| 20037C00 to 20037CBF | messages between the PC scripts and my system |
| 20038AF0 | top of the stack |
| 20038B00 | interrupt table and extra code, then 9 KB for Bluetooth, up to 2003DEFF |
| 2003E740 to 2003FB00 or so | the ROM's own variables. Do not touch |
| 2003DF00 | the starter |
| 2003FFD0 to 2003FFFF | kept through a restart |

- The start-up code inside the chip (08000000) **clears 20027354 to 2003E740 at every restart.** Only the end of RAM is kept.
- Kept there: a time record (2003FFD0), crash place and count (2003FFE8), number of failed starts (2003FFF0) and the wish for the original (2003FFF4 = 4F524947, "ORIG").

## 6. Power, clocks and restart

- **Off:** set bit 0 of 400E0018. The side button switches it on again.
- **Restart:** the normal ARM reset request, and `r` in J-Link, do nothing on this chip. The original has a routine for it at 20023E28. My system now does the same steps by itself (`restart()` in `power.c`, compared write by write in `tests/test_restart.py`, not yet tried on the watch). If that has no effect, it reads the original back from the start chip, checks it and calls that routine, as before.
- **Watchdog:** bit 27 of 400E0024 pauses it. The ROM starts it (0800B164, r0 = seconds, 0 = off); its block is 400F0000: bit 7 = ready for a new number, +14 = on (bit 0) and reload (bit 3), +18 = the number to load, +1C = what is left, 32768 a second. The original takes 5 seconds and lets the ROM feed it (0800B128). Mine takes 16 seconds and uses 0800B128 once a second. Writing only +18 does not reload the counter: read on the watch on 26 December 2026, it ran out 16 seconds after the start and restarted the watch. After that restart bit 6 of 400E00EC was set, as after a power on (the J-Link was connecting at that moment, so it may have caused this).
- **Low battery:** the original warns at 15% and switches off after two measurements at 3050 mV or lower (14EC). It measures every 5 minutes, or every minute from 3620 mV down. Mine does the same, and warns at 15, 10 and 5%.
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

- Sleep: 28, wait 120 ms, 10, wait 110 ms. Wake: 11, wait 80 ms, 29.

## 8. Sensors

- Both two-wire buses are worked by hand through the pins. Port 0 is 41200000 and port 1 is 41240000: +0 read, +4 output, +10 make output, +14 make input.
- **Touch:** register 2 = number of fingers, 4 = x, 6 = y. It has news every 10 ms. Asking more often disturbs it.
- Ask for every register by itself, also when several follow each other. The original never reads more than one byte per request.
- **Motion:** set 20 to 47 and 23 to 88, then read 6 bytes from A8. 16384 = 1 g.
- **Pulse:** register 3F = samples waiting, 20 = high half of a sample, 21 = low half. The light strength is tuned first, in the same way as the original.

### What the original does and my system does not (yet)

- **Motion:** it lets the sensor collect 32 samples (24 = 40, 2E = 40, count in 2F) at 8 g, so the processor can sleep longer.
- **Touch:** while the screen is off it puts the touch chip to sleep (A5 = 03) and wakes it with a reset. My system keeps it awake, because a tap wakes the watch.
- **Raise to wake:** the app can limit it to some hours of the day (message 7F). My system does not listen to that.

## 9. How my system starts by itself

1. The chip starts copy B, which is the complete original with four words changed and the starter behind it.
2. The original's program sets up the chip: clocks, voltages, radio tuning, pins (about 0.6 s).
3. The changed instruction at 23490, in the original's main(), calls the starter instead of the original's system (1896C).
4. The starter checks both places in the picture chip and picks the newest good one.
5. It lets the original's routines set up the parts of the watch (section 12), copies my system into RAM, checks it once more, and starts it at 20028C00.

If the starter gives up, it calls 1896C, and the original runs as usual. The starter of release 1.0.0 stood in the main loop (23494) and waited until the original's screen had been on for 2 seconds.

**The starter's state**, at 2003DF00. `mibro_status.bat` shows it:

| State | Meaning |
|---|---|
| 0 | busy |
| 1 | stays in the original: button held for 6 seconds, or Original chosen |
| 2 | stays in the original: three failed starts |
| 3 | no good copy found. Word 2003DF0C: 1 = the chip did not answer in time, 2 = wrong chip, 4 = the Bluetooth address could not be read |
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

## 11. Bluetooth

All Bluetooth software up to the connection level is in the ROM. The original only gives it memory and settings and starts it. `firmware/src/drivers/bluetooth.c` does the same. Tested with the real ROM, a pretend radio and a pretend phone (`tests/test_bluetooth.py`), **not yet on the watch**.

| Address | What |
|---|---|
| 41300000 | the radio's controller: 0 control (bit 31 = reset, clears itself), 0C interrupts on, 10 waiting, 18 done, 1C clock in steps of 312.5 us (set bit 31, wait until it clears, read), EC timer |
| 41310000 | the radio's memory: 16 orders of 16 bytes, then packets |
| 08025F7A | routine for interrupt 0, the radio |
| 08007F44 | routine for interrupt 7, the slow timer. The start-up switches this one on by itself |
| 2003EBCC | four pointers and more for memory: the first takes (pool, address, size). Pools: 0 names, 1 database, 2 messages, 3 scratch |
| 2003EC10 | three pointers for stored settings. "Not found" (1) is a good answer |
| 40001074, 4000107C | clock of the analog part 400A0000 (0 = on), applied through 4000100C. The radio and the battery converter share it. The original switches it off only when neither runs (23B68, users counted in 2003EAD4). Switching it off after a battery measurement silences Bluetooth |
| 2003ECE8 | helpers for the radio. The ROM has its own at 08016B24 to 08016B8B. 08016B8C (r0 = 2003ECE8) installs them, writes the channel table (41310100) and tunes the radio (08004738). Not used: the original's tuning is still there, a few settings differ from the original's (19F78, 1958C), and its results go to 2003FDFC to 2003FFF8, over our own notes. On the watch it gave the same table as the original (200368C0) |
| 2003EC1F | 1 after the first start. Without it the reset skips half of its work |
| 2003EFDC | events waiting. While it is not 0, call 08016A7C. We do that in the lowest interrupt (PendSV) |
| 080163C0, 080163FE | make a message (number, to, from, length) and send it |
| 40008000 | repairs of the ROM: the original installs five, which point into its own code. Switch them off before using the ROM. They change the planning of a connection when the watch skips turns (08036AC4), its receiving (08036E32), the sleep (08010C8A), the start of an encryption (08017176) and one check of a control packet (0801BC10). A plain connection works without them in the test |
| 080193F2 | add a service to the database |

- **Order of the start:** 08016AA4, the four pools, then with 0: 080142EC, 08015798, 08010E62, then 08010D34, then with 0: 08025F28, 08025F48, 08016F34, and 0800BF88.
- **Messages to the manager (7), from us (3):** D02 reset, D04 settings with the watch's address at byte 4, DA0 make an advert, DA6 its data (A9) and the answer to a scan (AA), DA1 start. After each one D00 comes back with the request and a result, 0 = good. Results of 90 and up are the Bluetooth standard's error numbers plus 90.
- An advert that phones may ask about (type 2) must have an answer (AA), otherwise the start fails with A2.
- Interrupts must be on while Bluetooth is on. SysTick has no routine, so resting switches them off for a moment; they still wake the processor.
- **Codes on the screen:** 1 = no address, 2 = the radio's clock does not run, 3 = no answer within 3 seconds, 4 = the ROM repairs cannot be switched off, 5 = the service was not accepted, other numbers = request x 256 + result.

**A connected phone.** The advert has the name and a block `09 FF F0 FF` with the address, highest byte first; the answer to a scan lists services FEE7, 1812 and the one of iPhone notifications. The original's app talks over the "Nordic UART" service, 6E400001-B5A3-F393-E0A9-E50E24DCCA9E: the phone writes to 6E400002, the watch notifies from 6E400003.

- **The code to scan:** the original shows a QR code with the text `{"Mac":"11:22:33:44:55:66","Name":"Mibro Air"}`, the address with its highest byte first. Ours (`apps/pair_code.c`) says the same.
- **Not solved:** the original puts the radio to sleep between adverts (18E5C). It saves 40 registers of 41300000, clears bits 0 and 4 of 400E000C (the radio's power; bits 2 and 6 answer) and afterwards restores everything, also the tuning in 400A0000 (18ED8, 1AA60). If it sleeps when our system takes over, nobody restores this. It is not known yet whether that happens.
- **Messages:** E01 connected, answer with E02; E03 gone (start the advert again); E0A, E0C, E0F, E13, E17 are questions about the name, the timing and pairing, each answered with the next number. C15 written, answer C16; C13 read, C14; C17 size, C18. C10 to task 6 sends a notification.
- **Kinds of message 72** (from the original's list of iPhone apps, 2002B364): 1 call, 2 missed call, 3 SMS, 4 mail, 5 calendar, 6 FaceTime, 7 QQ, 8 Skype, 9 WeChat, 10 WhatsApp, 11 Gmail, 12 Hangouts, 13 Inbox, 14 LINE, 15 Twitter, 16 Facebook, 17 Messenger, 18 Instagram, 19 Weibo, 20 KakaoTalk, 21 Viber, 22 VK, 23 Telegram, else other. The app on an iPhone does not send message 72.
- **Notifications of an iPhone:** the watch asks the phone itself, through Apple's notification service (ANCS), as in the original (17B90, 1F8A4). `firmware/src/system/iphone.c`. Messages to task 6: C03 search (3 = a service by name, 7 = its parts; answers C04, C07), C0A write, C0F listen, news comes as C0C, C00 = done. The iPhone refuses with error 5 until the watch is paired; then E1A to task 8 (12, 1) asks it to pair, or to use the key it has. E19 = encrypted. Listening switched on before the owner taps "Allow" is accepted but ignored, so it is repeated until the first news (confirmed on the watch, 26 December 2026: 14 news after the second time, flags 35 and 15: already there, silent). Those go on the Messages page without a pop-up. A second C0F gives error 40. Tested with the real ROM and a pretend iPhone; on the watch the pairing works and news comes. In the event log: A0 = step (1 searching, 3 and 4 switching on, 5 ready), AE = request and error, E9 = asked to pair, C0 = news (0 new, 1 changed, 2 gone; flags, 4 = an old one; category), C3 = length of sender and text, and the hash of the app. The Messages page shows the step, how many times the iPhone told us something (last number) and the last error (255 = the iPhone uses a key we do not have) until the first message comes.
- **The hello:** 100 ms after the phone switches on the notifications, the original sends 91, 92 and 9B without being asked (28838, 10E8C). A version of mine that did not Mibro Fit connected and sent message 20, but did not add the watch.
- **Pairing:** E13 kind 0 = a phone asks; the answer E14 is 1, 1, 3 (no buttons to compare numbers), 0, 5, 16, 2, 1, the same as the original's. E13 kind 7 = the ROM wants the key: answer 7, 1, key (16 bytes), its name (2 and 8 bytes). E15 kind 2 = done. On a later visit E17 brings the name and E18 gives the key back (1, key, 16). There is no confirmation on the watch, in the original either. The key is saved with the settings.
- The radio encrypts by itself. Its AES part: key at 413000B4, place of the block at 413000C4, start 413000B0, interrupt 7. Encrypted packets are 4 bytes longer.
- **A message of the app:** `AB`, length (2 bytes, high first), then `FF`, a number, a mark and values. In packets of 20 bytes; every packet after the first begins with a counter from 0.

| Number | What | We |
|---|---|---|
| 20 | the app's first message (`FF 20 80 02 00`). The original does not answer | no answer |
| 51 | today. Answer FF 51 08, steps (3 bytes), kcal (3), light sleep (hours, minutes), deep sleep (hours, minutes), one more. The original then sends the history | answer, no history |
| 52 | the history of sleep | not yet |
| 71 | find the watch | vibrate |
| 72 | a notification: kind, state (2 = with text; else a setting for that kind), text in UTF-8 | shown, with the last seven kept |
| 73 | an alarm: which (0 to 7), on, hour, minute, repeat (bit 0 = Monday ... 6 = Sunday, 7 = only once). The first one after the phone connects replaces all eight (1DF22, 173C4) | done |
| 74 | six values about the owner, probably sex, age, height, weight and goals | not yet |
| 75 | the reminder to move: on, from (hour, minute), until (hour, minute) | done |
| 76 | do not disturb: on, from, until, the same way | done, but the app's alarms still ring; the original keeps them quiet |
| 77, 78, 7B, 7C, 87 | one switch each; 87 changes the timing of the connection, the others are not worked out | not yet |
| 79 | open or close the camera page. The button sends FF 79 80 01 | not yet |
| 7D | only from the watch: FF 7D 80, 1 or 0 = let the phone ring, or stop (61A0) | done |
| 7E | weather for seven days | not yet |
| 7F | a time window: on, from, until, probably for raise to wake (12430) | not yet |
| 9C | the look of the watch face that the app can change | not yet |
| 91 | battery. Answer FF 91 80, on the charger, percent | answer |
| 92 | version. Two answers, 92 and 9B, 17 bytes each | the original's answer |
| 93 | set the time: one byte, year (2, high first), month, day, hour, minute, second | done |
| B2 | battery voltage | not yet |
| 23, FF | restart | ignored |

**Music** does not use these messages: the watch is a Bluetooth keyboard for the phone (service 1812, task 26) and presses play, next and previous.

**The timing of the connection:** ten seconds after a phone connects, the original asks it for a visit every 37.5 to 45 ms, of which the watch may skip 30, and gives up after 5 seconds (E0E, 18AAC). For quick work it asks for 20 ms and skips none. Mine asks for a visit every 180 to 195 ms and skips none, because skipping turns is also what one of the ROM's repairs changes (08036AC4), and those are off. In the test 333 visits in ten seconds became 52.

Packets that begin with AD or AE are a software update from the app. **Never answer them.**

## 12. Starting without the original (first part installed and working)

Found by running the original in an emulator from its first instruction to its main loop and noting every hardware write. The emulator's registers start at 0, so real start values still have to be read from the watch.

The ROM loads whatever program the start table names to 20000000 and jumps to its start address. So our own program could stand there. It would have to do this:

| Step | Where in the original | What |
|---|---|---|
| 1 | 23E58 | power block 400E0000: wake-up sources off, voltages |
| 2 | 28190 | memory cache on, ROM repairs, clocks measured and switched to 128 MHz (400E0024, 400A0188, 40001074, 4000107C, then 4000100C to apply) |
| 3 | 281E4 | flash controllers, then voltage corrections from the factory data (400E0048, 400E0060) |
| 4 | 194B8 | clocks for the parts, button wake-up, 32 kHz clock |
| 5 | A690 and on | screen: pin 9 high 5 ms, low 10 ms, high 120 ms, controller 61000000, then about 60 settings (22560). They look like those of a GC9A01 |
| 6 | 7B50 | screen on: 11, wait 80 ms, 29, wait, then the light on timer 400C0100 |
| 7 | 25678 | radio tuning, 400A0000. Only for Bluetooth |

- Our system also calls three routines of the original once, at its start (`fw_` in `memory_map.h`), and uses its flash speeds from 2003EB54 to 2003EB60, the battery value and the Bluetooth address. These need a replacement too.
- **First part, built:** the direct starter (`bootloader.c`). The original's program sets up the chip (steps 1 to 4 and 7, about 0.6 s) and would then start its own system: 23490 calls 1896C. The starter stands there instead. It calls the routines that set up the parts, in the original's order (7180): button 7AF4, picture chip 5C00, motor B034, battery 1620, touch 14D04, screen A5F8 and 7B50, sensors 15044. Then it starts my system. The end of A5F8 (A76E) would draw the original's clock, so it returns there. The original's screens, menus and services never run. In the simulation this takes 1.2 s from the first instruction.
- The starter changes the instruction at A76E, so it must empty the instruction cache (ROM 0800A6E2 switches it, 0800A702 empties it). On the watch, a breakpoint at 23490 set before Restart is reached, and the J-Link stays connected (26 December 2026).
- 7B50 holds the touch chip in reset (pin 1 of the second group) and lets a timer of the original release it after 10 ms (14E60). The starter stops that timer, so it calls 14E60 itself.
- The Bluetooth address comes from the original's settings store: 1B9F8 with tag 2.
- Three failed starts, no good copy, or the button held for 6 seconds: the original starts as usual.
- Tried from RAM on the watch on 26 December 2026: it starts, and the owner says it works fine. Installed the same day: after a power on my clock comes right away. `tests/test_direct_start.py` runs copy B from its first instruction.
- **Still from the original:** its set-up code, inside copy B. Replacing that with my own code is the second part.
- Rescue: copy A stays in the start chip. Table 1 can bring it back, but the ROM only looks at the tables, not at whether a program works. So our own start program needs the count of failed starts and the 6 second button before anything else.

## 13. Not done yet

- **Bluetooth:** history, weather, music and the camera come later. Pairing and notifications of an iPhone work on the watch.
- **Battery life** with my system has not been measured over several days.
