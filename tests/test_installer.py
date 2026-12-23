"""Runs the start chip writer against a simulated start chip: install, undo, and everything that can go wrong."""

import random
import struct
import sys
from pathlib import Path

from unicorn import *
from unicorn.arm_const import *

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "installer"))
from flash_layout import BUILD, T1, A, F, crc, img

code = (BUILD / "flash_writer.bin").read_bytes()
NEW = 0x494E5354
UNDO = 0x554E444F
LOOK = 0x4C4F4F4B


class Cut(Exception):
    pass


def run(chip, cmd, cut=None, cutbytes=0, prot=0, off=0, flip=None, idv=0x856014, power=0):
    u = Uc(UC_ARCH_ARM, UC_MODE_THUMB | UC_MODE_MCLASS)
    u.ctl_set_cpu_model(UC_CPU_ARM_CORTEX_M4)
    u.mem_map(0x20000000, 0x40000)
    u.mem_write(0x20000000, random.Random(1).randbytes(0x40000))
    u.mem_write(0x20010000, code)
    u.mem_write(0x2001F000, struct.pack("<III", cmd, 0, 0))
    st = dict(t=0, done=0, ans=0, wel=0, busy=0, n=0, er=0, pr=0, log=[])
    reg = {
        0x40000084: 0x80,
        0x40001010: 0x206 | off,
        0x400E0018: 0x26D71F90 if power == 0 else 0x26D71F80,
        0x400E0058: 0 if power == 0 else 0x3F00,
    }

    def rd(u, a_, a, s, v, _):
        if a == 0xE000E018:
            st["t"] += 400
            val = 0xFFFFFF - (st["t"] & 0xFFFFFF)
        elif a == 0x51000004:
            st["t"] += 50
            val = int(st["t"] >= st["done"])
        elif a == 0x51000018:
            val = st["ans"]
        else:
            val = reg.get(a, 0)
        u.mem_write(a, struct.pack("<I", val & 0xFFFFFFFF))

    def wr(u, a_, a, s, v, _):
        v &= 0xFFFFFFFF
        reg[a] = v
        if a != 0x5100000C:
            return
        assert not reg[0x40000084] & 0x80, "picture chip selected"
        if reg[0x400E0018] & 0x10 or not reg[0x400E0058] & 0x3F00:
            st["ans"] = 0
            st["done"] = st["t"] + 100
            return
        c = reg[0x51000010]
        op = c >> 24
        at = c & 0xFFFFFF
        n = v >> 16
        how = v & 0xFFFF
        p = reg[0x51000020]
        busy = st["t"] < st["busy"]
        st["done"] = st["t"] + 100 + n
        if op == 5:
            assert how == 0x1001
            st["ans"] = int(busy) | st["wel"] << 1 | prot
            return
        assert not busy, "busy"
        if op == 0xAB:
            pass
        elif op == 0x35:
            st["ans"] = 0
        elif op == 0x9F:
            st["ans"] = idv
        elif op == 6:
            st["wel"] = 1
        elif op == 0x0B:
            assert how == 0x2801 and at + n <= 0x100000
            d = bytearray(chip[at : at + n])
            u.mem_write(p, bytes(d))
        elif op in (0x20, 2):
            assert how == 0x2002 and st["wel"] and not at & 255
            st["n"] += 1
            st["wel"] = 0
            ok = at >> 12 in (1, 2, 0x66) or 0x35 <= at >> 12 <= 0x61
            assert ok, hex(at)
            st["log"].append((op, at))
            if cut == st["n"]:
                if op == 0x20:
                    for i in range(at, at + 2048):
                        chip[i] = 0xFF  # half done
                else:
                    d = u.mem_read(p, n)
                    for i in range(cutbytes):
                        chip[at + i] &= d[i]
                raise Cut()
            if op == 0x20:
                assert not at & 4095
                chip[at : at + 4096] = b"\xff" * 4096
                st["er"] += 1
                st["busy"] = st["t"] + 3000000
            else:
                d = u.mem_read(p, n)
                st["pr"] += 1
                st["busy"] = st["t"] + 60000
                for i in range(n):
                    chip[at + i] &= d[i]
                if flip == st["n"]:
                    chip[at + 9] ^= 4
        else:
            raise Exception("op %x" % op)

    for lo, sz in ((0x40000000, 0x100000),):
        if sz:
            u.mem_map(lo, sz)
            u.hook_add(UC_HOOK_MEM_READ, rd, begin=lo, end=lo + sz - 1)
            u.hook_add(UC_HOOK_MEM_WRITE, wr, begin=lo, end=lo + sz - 1)
    for lo, sz in ((0x51000000, 0x1000), (0xE000E000, 0x1000)):
        u.mem_map(lo, sz)
        u.hook_add(UC_HOOK_MEM_READ, rd, begin=lo, end=lo + sz - 1)
        u.hook_add(UC_HOOK_MEM_WRITE, wr, begin=lo, end=lo + sz - 1)

    def dn(u, a_, a, s, v, _):
        if v:
            u.emu_stop()

    u.hook_add(UC_HOOK_MEM_WRITE, dn, begin=0x2001F008, end=0x2001F00B)
    u.reg_write(UC_ARM_REG_SP, 0x20030000)
    try:
        u.emu_start(0x20010001, 0)
    except (Cut, UcError):
        if not (cut and st["n"] == cut):
            raise
        return "cut", st, None
    x = struct.unpack("<12I", u.mem_read(0x2001F000, 48))
    return x[2], st, x[4:]


def boots(chip):  # what the chip's own start-up does
    m = [chip[0x11FE] | chip[0x11FF] << 8, chip[0x21FE] | chip[0x21FF] << 8]
    t = 0x1000 if m[0] == 0xAA55 else 0x2000 if m[1] == 0xAA55 else None
    if t is None:
        return "none"
    assert chip[t + 0x182] == 0x60, "entry"
    c, pg, sz = struct.unpack_from("<HII", chip, t + 0x184)
    d = bytes(chip[pg * 4096 : pg * 4096 + sz])
    assert crc(d) == c, "CRC"
    return "original" if d == A else "self start" if d == img else "?"


if __name__ == "__main__":
    c = bytearray(F)

    def show(n, c, r):
        print(
            f"{n:38s} result {r[0] if isinstance(r[0], str) else hex(r[0])} info {[hex(i) for i in r[2]] if r[2] else None} erases {r[1]['er']} writes {r[1]['pr']} | starts: {boots(c)}",
            flush=True,
        )

    r = run(c, LOOK)
    assert c == F
    show("look only", c, r)
    r = run(c, NEW)
    show("install", c, r)
    K = r[1]["n"]
    assert r[0] == 1 and boots(c) == "self start"
    keep = lambda c: (
        bytes(c[:0x1000]) == F[:0x1000]
        and bytes(c[0x3000:0x35000]) == F[0x3000:0x35000]
        and bytes(c[0x66000:]) == F[0x66000:]
    )
    assert keep(c)
    I = bytearray(c)
    r = run(c, NEW)
    show("install again", c, r)
    r = run(c, UNDO)
    show("undo", c, r)
    assert boots(c) == "original" and keep(c) and bytes(c[0x1000:0x2000]) == T1
    r = run(c, UNDO)
    show("undo again", c, r)
    r = run(c, NEW)
    show("install after undo", c, r)
    assert c == I
    for n, kw in (
        ("write protection", dict(prot=0x1C)),
        ("screen off", dict(off=1)),
        ("picture chip id", dict(idv=0x5E4017)),
        ("no chip", dict(idv=0xFFFFFF)),
        ("one bit wrong while filling", dict(flip=300)),
        ("one bit wrong in table 2", dict(flip=K - 1)),
    ):
        c = bytearray(F)
        r = run(c, NEW, **kw)
        show(n, c, r)
        assert boots(c) == "original"
    c = bytearray(F)
    c[0x9000] ^= 1
    r = run(c, NEW)
    print("original changed: ", hex(r[0]), "writes", r[1]["n"])
    print("changes in one install", K)
