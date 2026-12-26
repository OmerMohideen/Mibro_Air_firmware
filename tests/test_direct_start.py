"""The start after the permanent install: the original's program sets up the chip, but its own system never starts.

Runs the installed copy B from its first instruction on a pretend chip, until my system or the original's starts.
"""

import contextlib
import ctypes
import io
import struct
import sys
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path

from unicorn import *
from unicorn.arm_const import *

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "installer"))
PRIVATE = ROOT / "backup_PRIVATE"

ORIGINAL_SYSTEM, ORIGINAL_CLOCK, OURS, ASSERTION = 0x1896C, 0x1F00, 0x20028C00, 0x166FC
RESULT, TRIES = 0x2003DF00, 0x2003FFF0
SCREEN_BUSY = 0x2002B08D


def start(place, tries=0, flags=0x888, button=False):
    """Returns where it ended, the starter's report, the failed starts, and what came by."""
    from flash_layout import F, img

    uc = Uc(UC_ARCH_ARM, UC_MODE_THUMB | UC_MODE_MCLASS)
    uc.ctl_set_cpu_model(UC_CPU_ARM_CORTEX_M4)
    ram = (ctypes.c_ubyte * 0x40000)()
    uc.mem_map_ptr(0, 0x40000, UC_PROT_ALL, ram)
    uc.mem_map_ptr(0x20000000, 0x40000, UC_PROT_ALL, ram)
    uc.mem_map(0x08000000, 0x40000)
    uc.mem_map(0x40000000, 0x2000000)
    uc.mem_map(0x50000000, 0x12000000)
    uc.mem_map(0xE0000000, 0x100000)

    # resting would stop the pretend chip: do nothing instead
    def awake(code):
        code = bytearray(code)
        for i in range(0, len(code) - 1, 2):
            if code[i : i + 2] in (b"\x30\xbf", b"\x20\xbf"):
                code[i : i + 2] = b"\0\xbf"
        return bytes(code)

    uc.mem_write(0x08000000, awake((PRIVATE / "chip_rom.bin").read_bytes()))
    uc.reg_write(UC_ARM_REG_SP, 0x2003E740)
    uc.emu_start(0x08038F85, 0x080003CE)  # the ROM fills in its own variables
    uc.mem_write(0, awake(img))

    def get(at):
        return struct.unpack("<I", uc.mem_read(at, 4))[0]

    def put(at, value):
        uc.mem_write(at, struct.pack("<I", value & 0xFFFFFFFF))

    put(0xE000ED88, 0xF << 20)
    put(0x400E00EC, flags)
    put(TRIES, tries)
    pictures = bytearray((PRIVATE / "images_a.bin").read_bytes())
    pictures[0x750000 : 0x750000 + len(place)] = place
    chips = (F, bytes(pictures))
    ticks, asked, half, seen, picture_chip_on, touch_free = [0], {}, [None], [], [False], [False]

    def flash(how):
        command, n, to = get(0x51000010), how >> 16, get(0x51000020)
        which = get(0x40000084) >> 7 & 1
        op, at = command >> 24, command & 0xFFFFFF
        put(0x51000004, 1)
        if half[0] is not None and not which and how & 15 == 1 and not n:  # second part of a short read
            size = (how >> 8 & 63) // 8
            put(0x51000018, int.from_bytes(F[half[0] : half[0] + size], "big"))
            half[0] = None
            return
        assert op not in (0x20, 0x52, 0xD8, 0x02, 0x32), f"a flash chip would be written: {command:#x}"
        if which and not picture_chip_on[0]:
            put(0x51000018, 0)
            if to >= 0x20000000:
                uc.mem_write(to, bytes(n))
            return
        if op == 3 and how & 0x40:
            half[0] = at
        elif op in (0x03, 0x0B, 0x3B, 0x6B, 0xEB, 0xBB) and to >= 0x20000000:
            uc.mem_write(to, chips[which][at : at + n])
        put(0x51000018, (0x1460EB, 0x5E4017)[which] if op == 0x9F else 0)

    def read(uc, access, at, size, value, _):
        if at in (0x51000004, 0x61000004):
            put(at, 1)
        elif at in (0xE0001004, 0x400E00D4, 0xE000E018):
            ticks[0] += 20000
            put(at, {0xE0001004: ticks[0], 0x400E00D4: ticks[0] // 3900}.get(at, -ticks[0] & 0xFFFFFF))
        elif at == 0x41200000:
            put(at, ~(button << 5))
        elif at == 0x400E0024:
            put(at, get(at) & ~0x2000000)
        elif at == 0x40000040:
            put(at, 0)
        elif at >> 12 not in (0x61000, 0x51000, 0x41200) and at not in (0x400E0050, 0x40000084):
            key = uc.reg_read(UC_ARM_REG_PC), at
            asked[key] = k = asked.get(key, 0) + 1
            if k > 60 and k % 20 == 0:  # the code waits for something: offer other values
                put(at, (0, 0xFFFFFFFF, get(at) ^ 0xFFFFFFFF)[k // 20 % 3])

    def patched(uc, access, at, size, value, _):
        seen.append("old instruction in the cache")

    def write(uc, access, at, size, value, _):
        if at == 0x41241008:  # the reset pin of the touch chip: low holds it
            touch_free[0] = value != 0
        if at == 0x41201600:  # pin 15: the picture chip only answers while it is high
            picture_chip_on[0] = value != 0
        if at == 0xE0042020 and seen[-1:] == ["old instruction in the cache"]:
            seen.pop()
        if at == 0x5100000C:
            flash(value & 0xFFFFFFFF)

    def block(uc, at, size, _):
        if at == 0xA5F8:
            assert not seen, seen[-1]
        elif at in (0x7D82, 0x7E20) and get(0x61000008) & 1:  # the "picture sent" interrupt
            put(0x61000008, 0)
            uc.mem_write(SCREEN_BUSY, b"\0")
        elif at in (ORIGINAL_SYSTEM, ORIGINAL_CLOCK, OURS, ASSERTION):
            seen.append(at)
            uc.emu_stop()

    uc.hook_add(UC_HOOK_MEM_READ, read, begin=0x40000000, end=0xE00FFFFF)
    uc.hook_add(UC_HOOK_MEM_WRITE, write, begin=0x40000000, end=0xE00FFFFF)
    uc.hook_add(UC_HOOK_MEM_WRITE, patched, begin=0xA76E, end=0xA76F)
    uc.hook_add(UC_HOOK_BLOCK, block)
    uc.reg_write(UC_ARM_REG_SP, 0x20038AF0)
    uc.emu_start(0x155, 0xFFFFFFFF, timeout=60_000_000)
    lit = get(0x400C0134) > 0 and get(0x61000028) != 0
    address = any(uc.mem_read(0x20037C83, 6))
    return seen[-1], uc.mem_read(RESULT, 1)[0], get(TRIES), lit, address, touch_free[0]


CASES = {  # name: options, where it must end, report of the starter
    "power on": ({}, OURS, 4),
    "three failed starts": ({"tries": 0x54520003}, ORIGINAL_SYSTEM, 2),
    "power on after three failed starts": ({"tries": 0x54520003, "flags": 0x8C8}, OURS, 4),
    "button held": ({"button": True}, ORIGINAL_SYSTEM, 1),
    "no copy stored": ({"empty": True}, ORIGINAL_SYSTEM, 3),
}


def case(job):
    name, place = job
    options, end, report = CASES[name]
    if options.get("empty"):
        place = b"\xff" * len(place)
    got = start(place, **{k: v for k, v in options.items() if k != "empty"})
    good = got[:2] == (end, report)
    if end == OURS:
        good = good and got[2] == 0x54520001 and all(got[3:])
    return name, good, got


def main():
    with contextlib.redirect_stdout(io.StringIO()):
        import watch

        watch.store("store")
    place = bytes(watch.CHIP[0x750000:0x790000])
    bad = 0
    with ProcessPoolExecutor(3) as pool:
        for name, good, got in pool.map(case, [(name, place) for name in CASES]):
            bad += not good
            print("  ok " if good else "WRONG", name, "" if good else [hex(x) for x in got], flush=True)
    raise SystemExit(bad)


if __name__ == "__main__":
    main()
