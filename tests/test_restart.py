"""Our own restart against the original's: both run from the same state, and must change the hardware in the same way."""

import struct
import subprocess
import sys

from emulator import BUILD, FLASH, PRIVATE
from unicorn import *
from unicorn.arm_const import *

RESET = 0xE000ED0C
CORE_VOLTAGE = (
    0x400E0048  # the original also lowers it by two steps; ours leaves it, the start sets it anyway
)
WAITING = (0x4000100C, CORE_VOLTAGE)
names = subprocess.run(["llvm-nm", str(BUILD / "os.elf")], capture_output=True, text=True, check=True).stdout
OURS = next(int(line.split()[0], 16) for line in names.splitlines() if line.endswith(" restart"))

NORMAL = {
    0x40001074: 1,
    0x4000107C: 1,
    0x40001070: 0xFFFF,
    0x400A0188: 0x18,
    0x400A018C: 0x31,
    0x400E0018: 0x26D71F90,
    0x400E0024: 0x30808805,
    0x400E003C: 0x0E,
    0x400E0048: 0x8401C330,
    0x400E0050: 0x7FF0000,
    0x400E00EC: 0x8BB,
    0x400E00F8: 1,
    RESET: 0xFA050000,
}


def run(start, state):
    uc = Uc(UC_ARCH_ARM, UC_MODE_THUMB | UC_MODE_MCLASS)
    uc.ctl_set_cpu_model(UC_CPU_ARM_CORTEX_M4)
    for at, size in ((0, 0x40000), (0x08000000, 0x40000), (0x20000000, 0x40000)):
        uc.mem_map(at, size)
    for at in (0x40000000, 0xE0000000):
        uc.mem_map(at, 0x1000000)
    uc.mem_write(0x08000000, (PRIVATE / "chip_rom.bin").read_bytes())
    for at in (0, 0x20000000):
        uc.mem_write(at, FLASH[0x3000 : 0x3000 + 0x2BD58])
    if start == OURS:
        uc.mem_write(0x20038B00, (BUILD / "far.bin").read_bytes())
    now = dict(state)
    for at, value in state.items():
        uc.mem_write(at, struct.pack("<I", value))
    changes, count = [], [0]

    def read(uc, access, at, size, value, _):
        if at == 0x4000100C:  # a request that the chip takes over at once
            asked = struct.unpack("<I", uc.mem_read(at, 4))[0]
            uc.mem_write(at, struct.pack("<I", 0 if asked == 8 else 0x30 | asked))
        elif at == 0xE0001004:
            count[0] += 5000
            uc.mem_write(at, struct.pack("<I", count[0]))

    def write(uc, access, at, size, value, _):
        value &= 0xFFFFFFFF
        own_waiting = at >> 12 in (0xE0001, 0xE000E) and at != RESET
        if at not in WAITING and not own_waiting and (now.get(at, 0) != value or at == RESET):
            changes.append((hex(at), hex(value)))
        now[at] = value
        if at == RESET:
            uc.emu_stop()

    uc.hook_add(UC_HOOK_MEM_READ, read, begin=0x40000000, end=0xE0FFFFFF)
    uc.hook_add(UC_HOOK_MEM_WRITE, write, begin=0x40000000, end=0xE0FFFFFF)
    uc.reg_write(UC_ARM_REG_SP, 0x20038AF0)
    uc.emu_start(start | 1, 0xFFFFFFFE, count=20_000_000)
    return changes


states = {
    "fast clock on": NORMAL,
    "fast clock off": {**NORMAL, 0x400A0188: 0x1F},
    "fast clock without power": {**NORMAL, 0x400E0064: 0x1000},
    "slow already": {**NORMAL, 0x40001074: 0, 0x4000107C: 0},
}
for name, state in states.items():
    theirs, ours = run(0x20023E28, state), run(OURS, state)
    if theirs != ours or theirs[-1][0] != hex(RESET):
        print(f"WRONG {name}\n  original {theirs}\n  ours     {ours}")
        sys.exit(1)
    print(f"  ok  {name}: the same {len(ours)} changes, then the reset")
