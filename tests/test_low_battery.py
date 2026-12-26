"""A nearly empty battery: warned in time, then switched off. And the screen goes dark when the arm goes down."""

import subprocess

import numpy as np
from simulator import build_simulator

CLOCK, WATER, ALERT, LOW = 0, 3, 18, 8
SECOND = ["f 33 0 0 0 0 0"] * 30
MINUTE = ["f 200 0 0 0 0 0"] * 300
LOOK = ["f 0 0 0 0 0 2"]
SHOT = ["f 33 0 0 0 0 1"]


def run(*lines, millivolts=3950, setup=()):
    """What the watch says at every LOOK, and the pictures asked for."""
    lines = ["s skipcal 1", "s sleep 4", f"s batt {millivolts}", *setup, *SECOND, *lines]
    out = subprocess.run(
        [build_simulator()], input="\n".join(lines).encode(), capture_output=True, check=True
    )
    rows = [line.split() for line in out.stderr.decode().splitlines()]
    names = ("page", "alert", "asleep", "motor", "leave", "measured")
    return [{n: int(row[row.index(n) + 1]) for n in names} for row in rows], np.frombuffer(
        out.stdout, "<u2"
    ).reshape(-1, 240, 240)


def alerts(rows):
    """How often a warning began."""
    now = [r["alert"] == LOW for r in rows]
    return sum(b and not a for a, b in zip([False] + now, now, strict=False))


EACH = (SECOND + LOOK) * 5
low = run(*LOOK, *SECOND * 5, *LOOK, millivolts=3670)[0]
later = run(*SECOND * 5, *(SECOND * 2 + LOOK) * 60, millivolts=3670)[0]
fine = run(*LOOK, *(SECOND * 2 + LOOK) * 60, millivolts=3800)[0]
seldom = run(*LOOK, *MINUTE * 11, *LOOK, millivolts=3900)[0]
often = run(*LOOK, *MINUTE * 11, *LOOK, millivolts=3600)[0]
charging = run(*LOOK, *MINUTE, *LOOK, millivolts=3900, setup=["s usb 1"])[0]
empty = run(*LOOK, *MINUTE, *EACH, millivolts=3040)[0]
one_dip = run("s batt 3950", *MINUTE * 3, *LOOK, millivolts=3040)[0]
on_charger = run(*MINUTE * 3, *LOOK, millivolts=3040, setup=["s usb 1"])[0]
silent = run(*(["f 33 0 0 0 0 0"] + LOOK) * 60, millivolts=3670, setup=["s dnd 1"])[0]
_, picture = run(*SHOT, millivolts=3670)

UP, DOWN = ["s ax 0", "s az 1"], ["s ax 1", "s az 0"]
TOUCH = ["s sleep 3", *["f 33 1 120 200 0 0"] * 3, *SECOND, f"s page {CLOCK}", *SECOND * 2]


def arm(*lines, setup=()):
    return [r["asleep"] for r in run(*UP, *SECOND * 3, *TOUCH, *lines, setup=setup)[0]]


bad = 0
for name, ok in (
    ("15% or less: a warning, and it goes away", [r["alert"] for r in low] == [LOW, 0]),
    ("not again at the same percentage", alerts(later) == 0),
    ("above it: none", alerts(fine) == 0),
    ("measures every 5 minutes", 1 <= seldom[1]["measured"] - seldom[0]["measured"] <= 3),
    ("every minute when it is low", 9 <= often[1]["measured"] - often[0]["measured"] <= 12),
    ("often on the charger", charging[1]["measured"] - charging[0]["measured"] >= 10),
    ("empty: warned first, then off", empty[0]["leave"] == 0 and empty[-1]["leave"] == 1),
    ("one low measurement is not enough", one_dip[0]["leave"] == 0),
    ("never off on the charger", on_charger[0]["leave"] == 0),
    ("do not disturb: shown, but silent", silent[0]["alert"] == LOW and not any(r["motor"] for r in silent)),
    ("the warning is a picture", len(np.unique(picture)) > 5),
    ("arm down: dark", arm(*DOWN, *SECOND * 3, *LOOK) == [1]),
    ("arm up again: awake", arm(*DOWN, *SECOND * 3, *UP, *SECOND * 3, *LOOK) == [0]),
    ("a short swing changes nothing", arm(*DOWN, *["f 33 0 0 0 0 0"] * 9, *UP, *SECOND, *LOOK) == [0]),
    ("on another page it stays on", arm(f"s page {WATER}", *DOWN, *SECOND * 3, *LOOK) == [0]),
    ("not if raise to wake is off", arm("s wake 0", *DOWN, *SECOND * 3, *LOOK) == [0]),
):
    print("  ok " if ok else "WRONG", name)
    bad += not ok
raise SystemExit(bad)
