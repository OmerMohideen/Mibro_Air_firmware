"""Things move smoothly: the light fades, a short flick is enough, the menu swings to rest on an icon."""

import re
import subprocess

import numpy as np
from simulator import ROOT, build_simulator
from test_quick_panel import NAMES, raw

CLOCK, MENU, STEPS = map(NAMES.index, ("CLOCK", "MENU", "STEPS"))
SEE = "f {} 0 0 0 0 2"


def watch(*lines):
    """What the simulated watch says at every line that ends in 2, as a list of dictionaries."""
    text = "\n".join(["s skipcal 1", "s batt 3950", *["f 16 0 0 0 0 0"] * 80, *lines])
    out = subprocess.run([build_simulator()], input=text.encode(), capture_output=True, check=True).stderr
    return [
        {k: float(v) for k, v in re.findall(r"(\w+) (-?[\d.]+)", line)} for line in out.decode().splitlines()
    ]


def drag(points, ms=16):
    return [f"f {ms} 1 {raw(x, y)} 0 0" for x, y in points]


def check(name, ok):
    global bad
    print("  ok " if ok else "WRONG", name)
    bad += not ok


bad = 0
assert (ROOT / "firmware").exists()

light = [w["light"] for w in watch("s sleep 0", "s aod 0", *[SEE.format(16)] * 750)]
fall = light[light.index(8) :]
check(
    "the light goes out in steps, never up again", sorted(fall, reverse=True) == fall and len(set(fall)) > 4
)
light = [
    w["light"]
    for w in watch(
        "s sleep 0", "s aod 0", *["f 16 0 0 0 0 0"] * 800, *drag([(120, 120)] * 3), *[SEE.format(16)] * 60
    )
]
check("and comes back in steps", light == sorted(light) and len(set(light)) > 5 and light[-1] == 78)


def flick(points, ms):
    lines = [f"s page {STEPS}", *["f 16 0 0 0 0 0"] * 70, *drag(points, ms), *["f 16 0 0 0 0 0"] * 60]
    return watch(*lines, SEE.format(16))[0]["page"]


check("a short quick flick goes back", flick([(100 + 9 * i, 120) for i in range(5)], 16) == MENU)
check("a short slow one does not", flick([(100 + 9 * i, 120) for i in range(5)], 90) == STEPS)
there_and_back = [(60 + 12 * i, 120) for i in range(9)] + [(156 - 20 * i, 120) for i in range(1, 4)]
check("flicking back cancels", flick(there_and_back, 16) == STEPS)

for ms in (16, 33, 100):
    seen = [
        w["menu"]
        for w in watch(
            f"s page {MENU}",
            *["f 16 0 0 0 0 0"] * 20,
            *drag([(170 - 14 * i, 120) for i in range(7)]),
            *[SEE.format(ms)] * (3000 // ms),
        )
    ]
    beyond = max(abs(x) for x in seen) - abs(seen[-1])
    check(f"the menu rests on an icon ({ms} ms a picture)", seen[-1] % 36 == 0 and seen[-1] and beyond < 25)

# the faces with a gliding hand draw only what changed; the result must be the same as drawing everything
for face in (0, 2, 3, 4, 5):
    walk = [f"s steps {900 + 7 * i}\nf 16 0 0 0 0 0" for i in range(60)]
    lines = ["s skipcal 1", "s batt 3950", f"s face {face}", *["f 16 0 0 0 0 0"] * 80, *walk]
    pictures = subprocess.run(
        [build_simulator()],
        input="\n".join([*lines, "f 0 0 0 0 0 1", "s page 0", "f 0 0 0 0 0 1"]).encode(),
        stdout=subprocess.PIPE,
        check=True,
    ).stdout
    a, b = (np.frombuffer(pictures[i * 115200 :][:115200], "<u2") for i in (0, 1))
    # a ring may be up to 1/250 behind
    check(f"face {face}: walking leaves no wrong pixels", np.count_nonzero(a != b) < 150)
raise SystemExit(bad)
