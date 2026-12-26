"""A message from the phone pops up, buzzes and goes away; the last seven can be read again."""

import subprocess

from simulator import build_simulator

CLOCK, NOTES, WATER, ALERT = 0, 1, 3, 18
WAIT = ["f 33 0 0 0 0 0"] * 30
LOOK = ["f 33 0 0 0 0 2"]
TAP = ["f 33 1 120 120 0 0"] * 3 + WAIT


def drag(dx, dy):
    return [f"f 33 1 {120 + dx * i // 6} {120 + dy * i // 6} 0 0" for i in range(7)] + WAIT


def run(*lines):
    """What the watch says at every LOOK: {name: number}."""
    start = ["s skipcal 1", "s batt 3950", *WAIT]
    result = subprocess.run(
        [build_simulator()], input="\n".join([*start, *lines]).encode(), capture_output=True, check=True
    )
    rows = [line.split() for line in result.stderr.decode().splitlines()]
    return [
        {name: float(row[row.index(name) + 1]) for name in ("page", "asleep", "alert", "motor")}
        for row in rows
    ]


def pages(*lines):
    return [int(row["page"]) for row in run(*lines)]


HELLO = ["s notice 10"]
SHORT_WAIT = ["f 33 0 0 0 0 0"] * 2
asleep, buzz = run("s sleep 1", "f 90000 0 0 0 0 0", *LOOK, *HELLO, *SHORT_WAIT, *LOOK)
quiet = run("s dnd 1", *HELLO, *SHORT_WAIT, *LOOK, *WAIT, *LOOK)
soon = ["f 33 0 0 0 0 0"] * 5
bad = 0
for name, ok in (
    ("wakes the watch and buzzes", asleep["asleep"] and not buzz["asleep"] and buzz["motor"]),
    ("pops up", pages(*HELLO, *WAIT, *LOOK) == [ALERT]),
    ("goes away by itself", pages(*HELLO, *WAIT * 9, *LOOK) == [CLOCK]),
    (
        "a tap closes it, back to the page before",
        pages("s page 3", *WAIT, *HELLO, *WAIT, *TAP, *LOOK) == [WATER],
    ),
    ("do not disturb: kept, but silent", all(r["page"] == CLOCK and not r["motor"] for r in quiet)),
    ("an alarm goes first", [r["alert"] for r in run("s alert 2", *WAIT, *HELLO, *WAIT, *LOOK)] == [2]),
    ("drag right on the clock: messages", pages(*drag(90, 0), *LOOK) == [NOTES]),
    ("drag right again: clock", pages(*drag(90, 0), *drag(90, 0), *LOOK) == [CLOCK]),
    ("drag left on the clock: nothing", pages(*drag(-90, 0), *LOOK) == [CLOCK]),
    (
        "up: older, down: newer, then the clock",
        pages(
            *(HELLO + soon) * 3,
            *TAP,
            *drag(90, 0),
            *drag(0, -80) * 4,
            *LOOK,
            *drag(0, 80) * 2,
            *LOOK,
            *drag(0, 80),
            *LOOK,
        )
        == [NOTES, NOTES, CLOCK],
    ),
):
    print("  ok " if ok else "WRONG", name)
    bad += not ok
raise SystemExit(bad)
