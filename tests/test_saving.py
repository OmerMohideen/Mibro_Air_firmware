"""Settings and today's counts must survive a power off, a cut in the middle of a save, and foreign data.
"key": the key of the paired phone must also survive a new TRY, which saves nothing."""

import contextlib
import io
import struct
import subprocess
import sys

import emulator

orig = (emulator.PRIVATE / "images_a.bin").read_bytes()
emulator.W["chip"] = bytearray(orig)
A = {
    l.split()[2]: int(l.split()[0], 16)
    for l in subprocess.run(
        ["llvm-nm", str(emulator.BUILD / "os.elf")], capture_output=True, text=True
    ).stdout.splitlines()
    if len(l.split()) == 3
}

A["phone_alarm_last"] = A["phone_alarm"] + 16


def session(
    name,
    save=True,
    sets=None,
    T=1.3,
    saves=0,
    cut=0,
    show=("face", "goal", "steps", "water", "al_h", "bright"),
):
    emulator.W["save"] = save
    emulator.W["cut"] = cut
    k = {"n": 0, "s": 0}
    g = lambda a: struct.unpack("<i", emulator.W["uc"].mem_read(A.get(a, a) if isinstance(a, str) else a, 4))[
        0
    ]
    first = {}

    class S:
        def __iter__(s):
            t = emulator.W["t"]
            u = emulator.W["uc"]
            if t > 0.3 and k["n"] == 0:
                k["n"] = 1
                first.update({x: g(x) for x in show}, log=hex(g(0x20037C98)), no=g(0x20037C9C))
            if t > 0.7 and k["n"] == 1:
                k["n"] = 2
                for a, v in (sets or {}).items():
                    u.mem_write(A[a], struct.pack("<i", v))
            if (
                t > 0.75 and k["s"] <= saves * 2 and k["n"] == 2
            ):  # sleep and wake: each time it dims it may save
                k["s"] += 1
                u.mem_write(A["asleep"], struct.pack("<i", k["s"] & 1))
                if k["s"] & 1:
                    u.mem_write(A["water"], struct.pack("<i", g("water") + 1))
            return iter([])

    with contextlib.redirect_stdout(io.StringIO()) as o:
        emulator.run(S(), 100000, [T], True)
    l = [x for x in o.getvalue().splitlines() if "time" in x][0]
    print(
        f"{name:34s} at start {first} | end log {hex(g(0x20037C98))} no {g(0x20037C9C)} |",
        l[l.index("err") : l.index("roms")],
        flush=True,
    )
    c = emulator.W["chip"]
    assert bytes(c[:0x7F0000]) == orig[:0x7F0000] and bytes(c[0x7F2000:]) == orig[0x7F2000:]
    return g


if sys.argv[1:] == ["key"]:
    KEY = 0x20037B80  # not cleared and not loaded: a key that is marked as new wins, anything else does not
    assert A["bt_bond"] == KEY and A["code_end"] <= 0x20035600
    MARK = 0x444E4F42
    old, new, junk = ([n + i for i in range(7)] for n in (100, 200, 300))
    key = lambda g: [g(KEY + 4 * i) for i in range(7)]
    start = lambda words: [(KEY, struct.pack("<8i", *words))]
    emulator.W["pre"] = start([*old, MARK])
    assert key(session("a key is saved", saves=1, T=1.6)) == old
    emulator.W["pre"] = start([*junk, 0])
    assert key(session("after power off: the saved key")) == old
    emulator.W["pre"] = start([*new, MARK])
    assert key(session("TRY again: the newer key", save=False)) == new, "a new TRY lost the key"
    emulator.W["pre"] = []
    sys.exit()

session("1 not allowed", save=False, sets={"face": 4})
session("2 first allowed")
session(
    "3 change things",
    sets={
        "face": 4,
        "goal": 12000,
        "steps": 3210,
        "water": 1250,
        "al_h": 5,
        "bright": 1,
        "past": 72 | 609 << 8,
        "phone_alarm": 0x1234567,
        "phone_alarm_last": 0x89ABCD,
    },
    saves=1,
    T=1.6,
)
g = session("4 after power off")
assert g("past") == 72 | 609 << 8 and g("face") == 4 and g("steps") == 3210, "not kept"
assert (g("phone_alarm"), g("phone_alarm_last")) == (0x1234567, 0x89ABCD), "alarms not kept"
session("5 forty saves", saves=40, T=3.4)
session("6 after power off")
session("7 power cut while saving", sets={"goal": 9000}, saves=1, cut=1, T=1.6)
session("8 after the cut")
emulator.W["chip"][0x7F1000:0x7F1010] = b"someone elses da"
session("9 foreign data there", sets={"face": 2}, saves=20, T=2.4)
print("last 2 blocks only: everything else identical to your backup")
