"""One start of the simulated watch, shared by the tests of the starter and of the stored copies."""

import contextlib
import io
import struct

import emulator
from PIL import Image

ORIGINAL = (emulator.PRIVATE / "images_a.bin").read_bytes()  # the picture chip as in the backup
STARTER = (emulator.BUILD / "bootloader.bin").read_bytes()
CHIP = emulator.W["chip"] = bytearray(ORIGINAL)

PLACES = (0x750000, 0x770000)
WISH = 0x2003FFF4

# What the starter reports at 0x2003DF00, see docs/HARDWARE.md
WAITING, BUTTON, TOO_MANY_FAILS, NO_COPY, STARTED = range(5)


def word(address):
    return struct.unpack("<I", emulator.W["uc"].mem_read(address, 4))[0]


def go(name, seconds=None, shot=None, state=None, stored=None, **options):
    """Runs the watch once and prints a line about it. state and stored are what must come out."""
    seconds = seconds or (3.6 if options.get("boot") else 1.2)
    emulator.W.update(save=True, store=False, boot=None, btn=0, tries=0x12345678, cut=0, t=0.0, holdt=None)
    emulator.W.update(options)
    with contextlib.redirect_stdout(io.StringIO()) as output:
        pictures, _ = emulator.run([], 100000, [seconds], False)
    line = next(x for x in output.getvalue().splitlines() if "time" in x)

    got_state, got_stored = emulator.W["uc"].mem_read(0x2003DF00, 1)[0], word(0x20037CA4)
    print(
        f"{name:36s} pictures {word(0x20037C10)} store {got_stored:#x} no {word(0x20037CA8)}"
        f" loader state {got_state} why {word(0x2003DF0C)} tries {word(0x2003FFF0):#x}"
        f" keep {word(0x20037C98)} | {line[line.index('err') :][:200]}",
        flush=True,
    )
    assert state is None or got_state == state, f"{name}: starter state {got_state}, expected {state}"
    assert stored is None or got_stored == stored, f"{name}: store {got_stored:#x}, expected {stored:#x}"
    # nothing outside my own places may ever change
    assert CHIP[:0x750000] == ORIGINAL[:0x750000]
    assert CHIP[0x790000:0x7F0000] == ORIGINAL[0x790000:0x7F0000]
    assert CHIP[0x7F2000:] == ORIGINAL[0x7F2000:]
    if shot and pictures:
        Image.fromarray(emulator.rgb(pictures[-1][1])).save(emulator.BUILD / shot)


def store(name, stored=1):
    go(name, store=True, stored=stored)


def boot(name, state, seconds=None, **options):
    go(name, seconds, boot=STARTER, state=state, **options)


def header(place):
    """The first words of the header of a stored copy; word 1 is its number."""
    return struct.unpack_from("<17I", CHIP, PLACES[place])
