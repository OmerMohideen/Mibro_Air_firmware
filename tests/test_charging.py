"""The watch says so when it is put on the charger, and shows it on the clock until it comes off."""

import subprocess

import numpy as np
from simulator import build_simulator

CLOCK, WATER, ALERT, CHARGING = 0, 3, 18, 7
SECOND = ["f 33 0 0 0 0 0"] * 30
LOOK = ["f 0 0 0 0 0 2"]
ON, OFF = ["s usb 1"], ["s usb 0"]


def run(*lines, start=("s usb 0",)):
    """What the watch says at every LOOK, and the pictures asked for."""
    lines = ["s skipcal 1", "s batt 3950", *start, *SECOND * 3, *lines]
    out = subprocess.run(
        [build_simulator()], input="\n".join(lines).encode(), capture_output=True, check=True
    )
    rows = [line.split() for line in out.stderr.decode().splitlines()]
    names = ("page", "alert", "asleep", "motor")
    return [tuple(int(row[row.index(n) + 1]) for n in names) for row in rows], np.frombuffer(
        out.stdout, "<u2"
    ).reshape(-1, 240, 240)


def ring(picture):
    """Pixels of the green ring: right of 1 o'clock to 5 o'clock, at the very edge."""
    return sum(bool(picture[y, 230:].any()) for y in range(90, 150))


asleep = ["s sleep 1", *SECOND * 25]
shown = run(*ON, *SECOND, *LOOK, *SECOND * 4, *LOOK)[0]
shaky = run(*ON, *SECOND * 5, *(OFF + SECOND + ON + SECOND) * 3, *LOOK)[0]
again = run(*ON, *SECOND * 5, *OFF, *SECOND * 3, *ON, *SECOND, *LOOK)[0]
at_start = run(*LOOK, start=("s usb 1",))[0]
quiet = run("s dnd 1", *ON, *(["f 33 0 0 0 0 0"] + LOOK) * 60)[0]
page = run(f"s page {WATER}", *SECOND, *ON, *SECOND, *LOOK, *SECOND * 5, *LOOK)[0]
alarm = run("s alert 2", *SECOND, *ON, *SECOND, *LOOK)[0]
sleeping = run(*asleep, *LOOK, *ON, *SECOND, *LOOK)[0]
SHOT = ["f 33 0 0 0 0 1"]
_, faces = run(*SHOT, *ON, *SECOND * 5, *SHOT, *OFF, *SECOND * 2, *SHOT)

_, popup = run(*ON, *SECOND * 2, *SHOT, *["f 33 0 0 0 0 0"] * 5, *SHOT)
_, clock = run("s face 1", *ON, *SECOND * 5, *SHOT * 40)


def same_as_whole(face):
    """Drawing only what changed gives the same picture as drawing everything."""
    before = [f"s face {face}", *ON, *SECOND * 5]
    return np.array_equal(run(*before, *SHOT)[1], run(*before, f"s page {CLOCK}", *SHOT)[1])


bad = 0
for name, ok in (
    ("pops up, and goes away", [r[:2] for r in shown] == [(ALERT, CHARGING), (CLOCK, 0)]),
    ("a loose contact counts once", shaky[0][:2] == (CLOCK, 0)),
    ("off for a while and on again: again", again[0][:2] == (ALERT, CHARGING)),
    ("on the charger from the start: no pop-up", at_start[0][:2] == (CLOCK, 0)),
    ("do not disturb: shown, but silent", quiet[-1][0] == ALERT and not any(r[3] for r in quiet)),
    ("back to the page before", [r[0] for r in page] == [ALERT, WATER]),
    ("an alarm goes first", alarm[0][1] == 2),
    ("wakes the watch", [r[2] for r in sleeping] == [1, 0]),
    ("a ring on the clock while it charges", [ring(p) > 50 for p in faces] == [False, True, False]),
    ("the pop-up moves", not np.array_equal(*popup)),
    ("the lightning on the clock beats", len({p[221:].tobytes() for p in clock}) > 5),
    ("and nothing else moves", len({p[:221].tobytes() for p in clock}) <= 2),
    ("every face: no traces", all(same_as_whole(face) for face in range(9))),
):
    print("  ok " if ok else "WRONG", name)
    bad += not ok
raise SystemExit(bad)
