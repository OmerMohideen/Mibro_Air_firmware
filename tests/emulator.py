"""The simulated watch: runs the built system on an emulated Cortex-M4 with screen, touch, sensors and both flash chips.

W holds the outside world (time, finger, button, battery...) and the options of a run. run() returns pictures.
Run this file alone for a quick look: it draws build/emulator.png.
"""

import ctypes
import math
import random
import struct
from pathlib import Path

import numpy as np
from PIL import Image
from simulator import face, rgb
from unicorn import *
from unicorn.arm_const import *

ROOT = Path(__file__).resolve().parents[1]
BUILD = ROOT / "build"
PRIVATE = ROOT / "backup_PRIVATE"
FLASH = (PRIVATE / "flash_a.bin").read_bytes()
fw = FLASH[0x3000:0x35000]


class Bus:  # an I2C chip set on one pair of wires
    def __init__(s, devs):
        s.d = devs
        s.sda = s.scl = 1
        s.oe = 1
        s.pull = 1
        s.st = "idle"
        s.n = s.sh = 0
        s.reg = 0
        s.dev = None
        s.log = []

    def line(s):
        return (s.sda if s.oe else 1) & s.pull

    def set(s, **k):
        o, c0 = s.line(), s.scl
        for a, v in k.items():
            setattr(s, a, v)
        l, c = s.line(), s.scl
        if c and c0:
            if o != l and s.pull:
                s.st = "addr" if not l else "idle"
                s.n = s.sh = 0
            return
        if c and not c0:
            if s.n < 8 and s.st in ("addr", "reg", "data"):
                s.sh = (s.sh << 1 | l) & 255
            if s.n == 8 and s.st == "read":
                s.nak = l
            s.n += 1
            return
        if c0 and not c:
            if s.st in ("addr", "reg", "data"):
                if s.n == 8:
                    ok = 1
                    nx = "idle"
                    if s.st == "addr":
                        s.dev = s.d.get(s.sh >> 1)
                        ok = s.dev is not None and s.dev.awake()
                        nx = "read" if s.sh & 1 else "reg"
                    elif s.st == "reg":
                        s.reg = s.sh
                        nx = "data"
                    else:
                        s.dev.write(s.reg & 0x7F, s.sh)
                        s.log.append((s.reg, s.sh))
                        s.reg += 1
                        nx = "data"
                    s.nx = nx if ok else "idle"
                    s.pull = 0 if ok else 1
                elif s.n == 9:
                    s.pull = 1
                    s.st = s.nx
                    s.n = s.sh = 0
                    s.load() if s.st == "read" else None
            elif s.st == "read":
                if s.n < 8:
                    s.pull = s.v >> (7 - s.n) & 1
                elif s.n == 8:
                    s.pull = 1
                elif s.nak:
                    s.st = "idle"
                else:
                    s.n = 0
                    s.load()

    def load(s):
        s.v = s.dev.read(s.reg) & 255
        s.reg = s.dev.next(s.reg)
        s.pull = s.v >> 7 & 1


W = dict(t=0.0, walk=0, hr=76, touch=(0, 0, 0), btn=0, raw=2400)


class Touch:
    def ok(s):
        q = W.get("drop", 0)
        return W["touch"][0] and (
            not q or random.Random(int(W["t"] / 0.010) * 7 + W.get("seed", 1)).random() >= q
        )  # the chip misses some 10 ms reports

    def awake(s):
        return W["touch"][0]

    def read(s, r):
        return {
            2: int(bool(s.ok())),
            4: max(0, round((W["touch"][1] - 19.9) / 1.095)),
            6: round((W["touch"][2] + 7.5) / 1.0107),
        }.get(r, 0)

    def next(s, r):
        return r + 1

    def write(s, r, v):
        pass


class Acc:
    r = {0xF: 0x11}

    def awake(s):
        return 1

    def write(s, r, v):
        s.r[r] = v

    def next(s, r):
        return r + 1 if r & 0x80 else r

    def read(s, r):
        r &= 0x7F
        if 0x28 <= r < 0x2E:
            if r == 0x28:
                w = 0.28 * math.sin(W["t"] * 2 * math.pi * 1.8) if W["walk"] else 0
                s.v = [
                    random.randint(-80, 80),
                    random.randint(-80, 80),
                    max(-32768, min(32767, int(16384 * (1 + w)) + random.randint(-80, 80))),
                ]
            q = s.v[(r - 0x28) // 2] & 0xFFFF
            return q >> 8 if r & 1 else q & 255
        return s.r.get(r, 0)


class Pulse:
    def __init__(s):
        s.r = {}
        s.t = 0
        s.log = []
        s.k = 0

    def awake(s):
        return 1

    def write(s, r, v):
        s.r[r] = v
        s.log.append(f"{r:02x}={v:02x}")
        s.t = W["t"] if r == 0x31 and v == 0x12 else s.t

    def next(s, r):
        return r  # not proven for the real chip: the original asks for one register at a time

    def read(s, r):
        if r == 0:
            return 0x11
        if r == 0x30:
            return 1
        if r == 0x3F:
            return min(32, max(0, int((W["t"] - s.t) * 25)))
        if r == 0x20:
            if s.r.get(0x31) == 0x12:
                p = (s.t * W["hr"] / 60) % 1
                s.v = 15500 + int(-170 * math.exp(-(((p - 0.3) / 0.1) ** 2))) + random.randint(-6, 6)
                s.t += 0.04
            else:
                s.v = min(32767, 600 * ((s.r[8] & 31) + 1) * (1 << (s.r[3] >> 4 & 3)))
            return s.v >> 8
        if r == 0x21:
            return s.v & 255
        return 0


def run(script, frames_max, shots, separate):
    if W.get("chip") is None:
        W["chip"] = bytearray((PRIVATE / "images_a.bin").read_bytes())
    chip = W["chip"]
    sf = dict(done=0, ans=0, wel=0, busy=0, reg={})
    LO, HI = 0x7F0000, 0x7F2000

    def sfw(a, v):
        sf["reg"][a & 255] = v
        if a != 0x5100000C:
            return
        if not reg.get(0x40000084, 0) & 0x80:  # the start chip: reading only
            c = sf["reg"][0x10]
            n = v >> 16
            assert c >> 24 in (0x0B, 0xAB), hex(c)
            sf["done"] = cyc[0] + 200 + n * 8
            st["start"] = st.get("start", 0) + 1
            if reg.get(0x400E0018, 0) & 0x10:
                return  # its power is off
            if c >> 24 == 0x0B:
                uc.mem_write(sf["reg"][0x20], FLASH[c & 0xFFFFFF :][:n])
            return
        if st.get("cfg", 1) and W.get("cfg"):
            assert reg.get(0x51000028) == 0x4402, "picture chip read at the wrong speed"
        if W.get("fetch") and cyc[0] / 128e6 < W["fetch"]:
            raise Exception("collided with a picture fetch")
        c = sf["reg"][0x10]
        op = c >> 24
        at = c & 0xFFFFFF
        n = v >> 16
        p = sf["reg"].get(0x20, 0)
        how = v & 0xFFFF
        busy = cyc[0] < sf["busy"]
        sf["done"] = cyc[0] + 200 + n * 8
        st["cmds"] = st.get("cmds", 0) + 1
        if op == 0x05:
            assert how == 0x1001
            sf["ans"] = 1 if busy else 0
            return
        assert not busy, "command while busy"
        if op == 0xAB:
            assert how == 0x0802
        elif op == 0x9F:
            assert how == 0x2001
            sf["ans"] = 0x5E4017
        elif op == 0x06:
            assert how == 0x0802
            sf["wel"] = 1
        elif op == 0x0B:
            assert how == 0x2801
            uc.mem_write(p, bytes(chip[at : at + n]))
        elif op == 0x20:
            assert (
                how == 0x2002
                and sf["wel"]
                and (LO <= at < HI or (W.get("store") and 0x750000 <= at < 0x790000))
            ), hex(at)
            a0 = at & ~4095
            chip[a0 : a0 + 4096] = b"\xff" * 4096
            sf["wel"] = 0
            sf["busy"] = cyc[0] + 128000 * 80
            st["erase"] = st.get("erase", 0) + 1
        elif op == 0x02:
            assert (
                how == 0x2002
                and sf["wel"]
                and (
                    (LO <= at and at + n <= HI) or (W.get("store") and 0x750000 <= at and at + n <= 0x790000)
                )
                and at // 256 == (at + n - 1) // 256
            ), hex(at)
            d = uc.mem_read(p, n)
            for i in range(n):
                chip[at + i] &= d[i]
            sf["wel"] = 0
            sf["busy"] = cyc[0] + 128000
            st["prog"] = st.get("prog", 0) + 1
            if W.get("cut") and st["prog"] == W["cut"]:
                for i in range(100, n):
                    chip[at + i] = 0xFF  # power lost in the middle of a save
        else:
            raise Exception("unknown flash command %x" % op)

    tk = dict(load=0xFFFFFF, base=0, ctrl=0, clr=0)
    uc = Uc(UC_ARCH_ARM, UC_MODE_THUMB | UC_MODE_MCLASS)
    uc.ctl_set_cpu_model(UC_CPU_ARM_CORTEX_M4)
    ram = (ctypes.c_ubyte * 0x40000)()
    rom0 = (ctypes.c_ubyte * 0x40000)()
    base = rom0 if separate else ram
    uc.mem_map_ptr(0, 0x40000, UC_PROT_ALL, base)
    uc.mem_map_ptr(0x20000000, 0x40000, UC_PROT_ALL, ram)
    uc.mem_map(0x08000000, 0x40000)
    for m in (rom0, ram):
        ctypes.memmove(m, bytes(fw), 0x32000)
    uc.mem_write(0x2002BD0F, b"\0\1")
    uc.mem_write(0x2003EB4C, bytes(0x40))
    uc.mem_write(0x2003EB4C + 24, struct.pack("<II", 0xD5302, 0x0A0A0A00))
    uc.mem_write(0x20000400, (BUILD / "data.bin").read_bytes())
    uc.mem_write(0x20028C00, (BUILD / "code.bin").read_bytes())
    uc.mem_write(0x20038B00, (BUILD / "far.bin").read_bytes())
    uc.reg_write(UC_ARM_REG_FPEXC, 0x40000000)
    uc.mem_write(
        0x20037C80, struct.pack("<IIII", 0x66000000, 0x22334455, 0x11, 0x53415645 if W.get("save") else 0)
    )
    uc.mem_write(0x20037CA0, struct.pack("<III", 0x53544F52 if W.get("store") else 0, 0, 0))
    uc.mem_write(0x20037C00, struct.pack("<III", 10 * 3600 + 9 * 60 + 36, 3 * 256 + 23, W.get("fmv", 3820)))
    reg = {
        0x41200004: 0xFFFFFFFF,
        0x41240004: 1,
        0x40001034: 0x206,
        0x400E0024: 0x31808805,
        0x61000028: 0xD5302,
        0x40000040: 0,
        0x40001074: 1,
        0x4000107C: 1,
        0x40001070: 0xFFFF,
        0x400E00D4: 1000,
        0x400E00EC: W.get("ec", 0x888),
        0x400E0018: 0x26D71F90,
        0x400E0058: 0,
    }
    P = Pulse()
    T = Bus({0x15: Touch()})
    S = Bus({0x19: Acc(), 0x38: P})
    cyc = [0]
    fb = np.zeros((240, 240), np.uint16)
    lcd = dict(par=b"", x0=0, x1=239, y0=0, y1=0, cmd=0)
    st = dict(flash=0, up=0, frames=0)
    out = []
    adc = []
    ev = []
    cmds = []

    def rd(u, a_, a, s, v, _):
        if a == 0xE000E018:
            cyc[0] += 60
            val = tk["load"] - ((cyc[0] - tk["base"]) % (tk["load"] + 1))
        elif a == 0xE000ED04:
            val = (1 << 26) if tk["ctrl"] & 2 and cyc[0] - tk["base"] > tk["load"] and not tk["clr"] else 0
        elif a == 0x400E00D4:
            cyc[0] += 4000 if W.get("boot") else 60
            val = W.get("rtc0", 1000) + int(cyc[0] / 128e6 * 33000)
        elif a == 0xE0001004:
            assert not W.get("boot")
            cyc[0] += 60
            val = cyc[0]
        elif a == 0x51000008:
            val = 1 if W.get("fetch") and cyc[0] / 128e6 < W["fetch"] else 0
        elif a == 0x51000004:
            val = 1 if cyc[0] >= sf["done"] else 0
        elif a == 0x51000018:
            val = sf["ans"]
        elif a == 0x40001010:
            val = 0x206
        elif a == 0x41200000:
            val = (
                T.line() << 30
                | S.line() << 27
                | (
                    0
                    if W["btn"] or (W.get("holdt") and W["holdt"][0] <= cyc[0] / 128e6 < W["holdt"][1])
                    else 1
                )
                << 5
            )
        elif a == 0x4000100C:
            val = 0 if reg.get(a) == 8 else 0x11
        elif a == 0x400A2000:
            val = (
                0x400
                if reg.get(0x40001074, 1) == 0 and reg.get(0x4000107C, 1) == 0 and reg.get(0x400A00D0, 0) & 1
                else 0
            )
        elif 0x400A2070 <= a < 0x400A20B0:
            val = W["raw"] if a == 0x400A2098 else 7
        else:
            val = reg.get(a, 0)
        u.mem_write(a, struct.pack("<I", val & 0xFFFFFFFF)[:s])

    def data(b):
        lcd["par"] += b
        if lcd["cmd"] in (0x2A, 0x2B) and len(lcd["par"]) == 4:
            k = "x" if lcd["cmd"] == 0x2A else "y"
            lcd[k + "0"], lcd[k + "1"] = struct.unpack(">HH", lcd["par"])
        w = lcd["x1"] - lcd["x0"] + 1
        if lcd["cmd"] == 0x2C and len(lcd["par"]) == w * 20:
            fb[lcd["y0"] : lcd["y1"] + 1, lcd["x0"] : lcd["x1"] + 1] = np.frombuffer(
                lcd["par"], "<u2"
            ).reshape(10, w)
            st["up"] += 1
            cyc[0] += 63500 * w // 240
        elif lcd["cmd"] == 0x2C:
            raise Exception("bad size %d for %s" % (len(lcd["par"]), lcd))

    def wr(u, a_, a, s, v, _):
        v &= 0xFFFFFFFF
        if a >> 12 == 0x51000:
            sfw(a, v)
        elif a >> 28 == 5:
            st["flash"] += 1
        if a == 0xE000E014:
            tk["load"] = v
        if a == 0xE000E018:
            tk["base"] = cyc[0]
            tk["clr"] = 0
        if a == 0xE000E010:
            tk["ctrl"] = v
        if a == 0x400E0018 and v & 1:
            st["off"] = round(cyc[0] / 128e6, 2)
            u.emu_stop()
            raise Exception("switched off")
        if a == 0xE000ED0C and not W.get("deaf"):  # deaf: a restart request without effect
            st["restart"] = hex(v)
            u.emu_stop()
            raise Exception("restart")
        if a == 0x41200004:
            T.set(sda=v >> 30 & 1)
            S.set(
                sda=v >> 27 & 1,
            ) if (v >> 27 & 1) != S.sda else None
            S.set(scl=v >> 26 & 1) if (v >> 26 & 1) != S.scl else None
        elif a == 0x41240004:
            T.set(scl=v & 1)
        elif a in (0x41200010, 0x41200014):
            o = int(a == 0x41200010)
            if v >> 30 & 1:
                T.set(oe=o)
            if v >> 27 & 1:
                S.set(oe=o)
        elif a >> 12 == 0x400A2:
            adc.append((hex(a), hex(v)))
        elif a in (0x400C0034, 0x400C0134):
            ev.append(("motor" if a == 0x400C0034 else "light", v, round(W["t"], 2)))
        reg[a] = v if a != 0x61000004 else reg.get(a, 0) & ~v
        if a == 0x6100000C:
            n = v >> 16
            mode = reg[0x61000028] >> 18 & 7
            lcd["cmd"] = (reg[0x61000010] >> (23 if mode == 3 else 24)) & 255
            lcd["par"] = b""
            cmds.append(lcd["cmd"]) if lcd["cmd"] not in (0x2B, 0x2C) else None
            if n:
                data(bytes(u.mem_read(reg[0x61000020], n)))
            reg[0x61000004] = 1

    for lo, sz in (
        (0x40000000, 0x1400000),
        (0x51000000, 0x1000),
        (0x61000000, 0x1000),
        (0xE0000000, 0x100000),
    ):
        uc.mem_map(lo, sz)
        uc.hook_add(UC_HOOK_MEM_READ, rd, begin=lo, end=lo + sz - 1)
        uc.hook_add(UC_HOOK_MEM_WRITE, wr, begin=lo, end=lo + sz - 1)
    roms = []

    def romc(u, a, s, _):
        if a == 0x8007C16:
            u.emu_stop()
            raise Exception("restarts, ec %x" % reg.get(0x400E00EC, 0))
        roms.append((hex(a), u.reg_read(UC_ARM_REG_R0), u.reg_read(UC_ARM_REG_R1)))
        u.reg_write(UC_ARM_REG_PC, u.reg_read(UC_ARM_REG_LR))

    uc.hook_add(UC_HOOK_CODE, romc, begin=0x08000000, end=0x0803FFFF)

    def blk(u, a, s, _):
        cyc[0] += int(s / 2.6 * 2.5)

    uc.hook_add(UC_HOOK_BLOCK, blk)
    code = (BUILD / "code.bin").read_bytes()
    k = code.find(b"\xbf\xf3\x4f\x8f\x30\xbf")
    if k >= 0:
        w = 0x20028C00 + k + 4
        uc.mem_write(w, b"\x00\xbf")

        def wfi(u, a, s, _):
            st["naps"] = st.get("naps", 0) + 1
            assert tk["ctrl"] == 7
            if W.get("stuck"):
                cyc[0] += 128000 * 400
                tk["ctrl"] = 5
                return  # the chip only woke because J-Link stopped it
            n = max(0, tk["base"] + tk["load"] + 1 - cyc[0])
            cyc[0] += n
            st["rest"] = st.get("rest", 0) + n

        uc.hook_add(UC_HOOK_CODE, wfi, begin=w, end=w + 1)

    def tick(u, a_, a, s, v, _):
        W["t"] = cyc[0] / 128e6
        st["frames"] += 1
        t = W["t"]
        W["touch"] = (0, 0, 0)
        W["btn"] = 0
        for e in script:
            if e[0] <= t < e[1]:
                if e[2] == "touch":
                    k = (t - e[0]) / (e[1] - e[0])
                    W["touch"] = (1, int(e[3] + (e[5] - e[3]) * k), int(e[4] + (e[6] - e[4]) * k))
                elif e[2] == "btn":
                    W["btn"] = 1
                else:
                    W[e[2]] = e[3]
        while shots and t >= shots[0]:
            out.append((shots.pop(0), fb.copy()))

    uc.hook_add(UC_HOOK_MEM_WRITE, tick, begin=0x20037C10, end=0x20037C13)
    uc.reg_write(UC_ARM_REG_SP, 0x200389A0)
    pc = 0x20028C01
    err = None
    W["uc"] = uc
    W["memory"] = (ram, rom0)  # the emulator uses these directly: keep them while the tests still read
    if W.get("update"):
        for lo, hi in ((0, 0x400), (0x9900, 0x28C00)):
            uc.mem_write(0x20000000 + lo, b"\xde" * (hi - lo)) if lo == 0 else None
        uc.mem_write(0x20037CA8, struct.pack("<IIII", 0x57415243, 0, 0xD5302, 0x4D594F53))
        bad = lambda *a: (_ for _ in ()).throw(Exception("original code used"))
        uc.hook_add(UC_HOOK_CODE, bad, begin=0x22C00, end=0x27000)
    if W.get("cfg"):
        uc.mem_write(0x2003EB54, struct.pack("<4I", 2, 0xA0A0A00, 0x4402, 0xA0A0A00))
    for a_, d_ in W.get("pre", []):
        uc.mem_write(a_, d_)
    if W.get("boot"):
        L = W["boot"]
        uc.mem_write(0, bytes(fw[:0x32000]))
        uc.mem_write(0x20000000, bytes(fw[:0x32000]))
        uc.mem_write(0x20028C00, bytes(fw[0x28C00:0x32000]) + b"\0" * (0x20035600 - 0x20032000))
        uc.mem_write(0x20038B00, b"\xa5" * 0x5000)
        uc.mem_write(0x2003DE80, b"\x5a" * 0x80)
        uc.mem_write(0x2003FFF0, struct.pack("<I", W.get("tries", 0x12345678)))
        uc.mem_write(0x2003DF00, L)
        off = 0x3DF10 - (0x23490 + 4)
        bl = struct.pack("<HH", 0xF000 | off >> 12 & 0x3FF, 0xF800 | off >> 1 & 0x7FF)
        # the original's routines that set up the parts only return here; test_direct_start.py runs the real ones
        for at in (
            0x7AF4,
            0x5C00,
            0x41C4,
            0xB034,
            0x1620,
            0x14D04,
            0xA5F8,
            0x15044,
            0x7B50,
            0x14E60,
            0x1896C,
            0x257DC,
        ):
            uc.mem_write(at, b"\x70\x47")
            uc.mem_write(0x20000000 + at, b"\x70\x47")
        # 5C00 also sets the reading speed of the picture chip
        speed = struct.pack(
            "<6H3I", 0x4802, 0x4903, 0x6001, 0x4903, 0x6041, 0x4770, 0x51000028, 0x4402, 0xA0A0A00
        )
        uc.mem_write(0x5C00, speed)
        uc.mem_write(0x20005C00, speed)
        for at in (0x1B9F8, 0x2001B9F8):
            uc.mem_write(at, b"\x00\x20\x70\x47")
        uc.mem_write(0x23490, bl)
        uc.mem_write(0x20023490, bl)
        uc.mem_write(0x2002B08C, b"\1")
        uc.mem_write(0x2002BD0C, b"\0\0\0\0\1\0\0\0")
        uc.mem_write(0x2002B358, struct.pack("<I", 3722))
        uc.mem_write(0x20035004, struct.pack("<III", 0x66000000, 0x22334455, 0x11))
        uc.reg_write(UC_ARM_REG_SP, 0x20038AF0)
        pc = 0x23491
        W["uc"] = uc
        lim = [0]

        def spin(u, a, s, _):
            lim[0] += 1
            if u.mem_read(0x2003DF00, 1)[0] in (1, 2, 3):
                u.emu_stop()
                raise Exception("stayed in the original")

        uc.hook_add(UC_HOOK_CODE, spin, begin=0x23498, end=0x23499)
    try:
        while shots and st["frames"] < frames_max:
            uc.emu_start(pc, 0, count=300000)
            pc = uc.reg_read(UC_ARM_REG_PC) | 1
    except Exception as e:
        err = (e, hex(uc.reg_read(UC_ARM_REG_PC)), hex(uc.reg_read(UC_ARM_REG_LR)))
    print(
        "separate" if separate else "shared",
        "time %.1f frames %d err %s" % (W["t"], st["frames"], err),
        st,
        "roms",
        set(roms),
    )
    print(
        " parts",
        struct.unpack("<4i", uc.mem_read(0x20037C30, 16)),
        "speed",
        struct.unpack("<4i", uc.mem_read(0x20037C10, 16)),
        "cmds",
        [hex(c) for c in cmds][:12],
    )
    print(" cal", struct.unpack("<12i", uc.mem_read(0x20037C40, 48)))
    print(" events", ev[:40])
    print(" pulse", " ".join(P.log))
    print(
        " low stack",
        hex(min([i for i in range(0x37D00, 0x38AF0) if ram[i] != (fw[i] if i < len(fw) else 0)] or [0])),
    )
    return out, adc


if __name__ == "__main__":
    tch = lambda t, x, y, x2=None, y2=None, d=0.12: (
        t,
        t + d,
        "touch",
        x,
        y,
        x if x2 is None else x2,
        y if y2 is None else y2,
    )
    sc = (
        [tch(1, 120, 120), tch(2.2, 84, 57)]
        + [tch(3.4 + i * 0.35, 120, 183, d=0.12) for i in range(5)]
        + [tch(5.6, 120, 183, d=1)]
    )
    for sep in (False, True):
        out, adc = run(sc, 100000, [3.2, 5.5, 7.4], sep)
        if not sep:
            (BUILD / "adc.txt").write_text("\n".join(" ".join(a) for a in adc[:60]))
    s = Image.new("RGB", (4 * 310 + 10, 630), (14, 14, 17))
    for i, (t, f) in enumerate(out):
        s.paste(face(Image.fromarray(rgb(f))), (10 + i % 4 * 310, 10 + i // 4 * 310))
    s.save(BUILD / "emulator.png")
