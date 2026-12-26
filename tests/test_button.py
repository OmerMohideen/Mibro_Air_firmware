"""The side button: short press, long hold, and both from a dark or dimmed screen. And the double tap that wakes it."""

import subprocess
import sys

from simulator import build_simulator

CLOCK, HEART = 0, 2
SHORT, LONG, VERY_LONG = 6, 60, 170  # pictures of 33 ms


def after(*holds, page=CLOCK, **settings):
    """(page, asleep) after each time the button was held."""
    lines = ["s skipcal 1", "s batt 3950", *(f"s {k} {v}" for k, v in settings.items()), f"s page {page}"]
    lines += ["f 33 0 0 0 0 0"] * 10
    for frames in holds:
        lines += ["f 33 0 0 0 1 0"] * frames + ["f 33 0 0 0 0 0"] * 30 + ["f 33 0 0 0 0 2"]
    result = subprocess.run(
        [build_simulator()], input="\n".join(lines).encode(), capture_output=True, check=True
    )
    words = [line.split() for line in result.stderr.decode().splitlines()]
    return [(int(w[w.index("page") + 1]), int(w[w.index("asleep") + 1])) for w in words]


def dimmed(*parts, **settings):
    """Always-on, then touches: (touching or not, pictures of 33 ms, x). Is the watch still asleep?"""
    lines = [
        "s skipcal 1",
        "s batt 3950",
        "s aod 1",
        *(f"s {k} {v}" for k, v in settings.items()),
        "f 90000 0 0 0 0 0",
    ]
    lines += ["f 33 0 0 0 0 0"] * 5 + ["f 33 0 0 0 0 2"]
    for touching, frames, x in parts:
        lines += [f"f 33 {touching} {x} 120 0 0"] * frames
    result = subprocess.run(
        [build_simulator()],
        input="\n".join([*lines, "f 33 0 0 0 0 2"]).encode(),
        capture_output=True,
        check=True,
    )
    before, now = (line.split() for line in result.stderr.decode().splitlines())
    assert before[before.index("asleep") + 1] == "1"
    return int(now[now.index("asleep") + 1])


TAP, GAP = (1, 3, 120), (0, 5, 0)
POWER = after(LONG)[0][0]
CALIB = after(VERY_LONG)[0][0]
bad = 0
for name, got, want in (
    ("the pages differ", len({CLOCK, HEART, POWER, CALIB}), 4),
    ("short press: dark, then awake", after(SHORT, SHORT), [(CLOCK, 1), (CLOCK, 0)]),
    ("short press on a page: clock", after(SHORT, page=HEART), [(CLOCK, 0)]),
    ("long hold from dark: power page", after(SHORT, LONG), [(CLOCK, 1), (POWER, 0)]),
    ("double tap wakes", dimmed(TAP, GAP, TAP), 0),
    ("one tap does not", dimmed(TAP, GAP), 1),
    ("slow taps do not", dimmed(TAP, (0, 25, 0), TAP), 1),
    ("a resting finger, then a tap: no", dimmed((1, 30, 120), GAP, TAP), 1),
    ("taps far apart do not", dimmed((1, 3, 30), GAP, (1, 3, 200)), 1),
    ("very long hold from dark: touch", after(SHORT, VERY_LONG), [(CLOCK, 1), (CALIB, 0)]),
):
    bad += got != want
    print("ok " if got == want else "BAD", name, got)
sys.exit(bad > 0)
