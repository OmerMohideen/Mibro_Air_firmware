"""Shut down, restart, restart into the original, the time record, and an update while running."""

import contextlib
import io
import struct
import subprocess

import emulator

A = {
    l.split()[2]: int(l.split()[0], 16)
    for l in subprocess.run(
        ["llvm-nm", str(emulator.BUILD / "os.elf")], capture_output=True, text=True
    ).stdout.splitlines()
    if len(l.split()) == 3
}


def go(name, T, sets=None, script=None, **k):
    emulator.W.update(dict(save=True, store=False, boot=None, btn=0, t=0.0, pre=[], update=False, rtc0=1000))
    emulator.W.update(k)
    done = [0]

    class S:
        def __iter__(s):
            if emulator.W["t"] > 0.6 and not done[0]:
                done[0] = 1
                for a, v in (sets or {}).items():
                    emulator.W["uc"].mem_write(A[a], struct.pack("<i", v))
            return iter(script or [])

    with contextlib.redirect_stdout(io.StringIO()) as o:
        out, _ = emulator.run(S(), 100000, [T], True)
    l = [x for x in o.getvalue().splitlines() if "time" in x][0]
    c = [x for x in o.getvalue().splitlines() if "cmds" in x][0]
    u = emulator.W["uc"]
    g = lambda a: struct.unpack("<I", u.mem_read(A.get(a, a), 4))[0]
    print(
        f"{name:22s}",
        l[9:330],
        "\n     lcd",
        c[c.index("cmds") :],
        "wish",
        hex(g(0x2003FFF4)),
        "tod",
        g("tod"),
        "day",
        g("day"),
        "page",
        g("page"),
        flush=True,
    )
    return u, out


go("shut down", 4, {"leave_to": 1, "leave_at": 0})
u, _ = go("restart", 4, {"leave_to": 2, "leave_at": 0, "tod": 3600 * 23 + 59 * 60 + 50})
rec = bytes(u.mem_read(0x2003FFD0, 40))
go("original", 4, {"leave_to": 3, "leave_at": 0})
go("our restart has no effect", 4, {"leave_to": 2, "leave_at": 0}, deaf=True)
emulator.W["deaf"] = False
r = struct.unpack("<I", rec[12:16])[0]
print("time record", struct.unpack("<6I", rec[:24]))
z = struct.pack("<I", 0xFFFFFFFF)
go("time after 20 s away", 1.2, pre=[(0x2003FFD0, rec), (0x20037C00, z)], rtc0=r + 32768 * 20)
go("time record broken", 1.2, pre=[(0x2003FFD0, rec[:4] + b"\1" + rec[5:]), (0x20037C00, z)])
u, out = go("update while running", 1.2, update=True)
emulator.Image.fromarray(emulator.rgb(out[-1][1])).save(emulator.BUILD / "update.png")
