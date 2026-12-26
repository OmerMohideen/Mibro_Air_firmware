"""The buttons of the quick panel are easy to hit: no gaps, and a finger may shake a little."""

import re
import subprocess

from simulator import ROOT, build_simulator

NAMES = re.findall(r"^    (\w+),", (ROOT / "firmware/src/ui/pages.h").read_text(encoding="utf-8"), re.M)
CLOCK, PANEL, TORCH, PHONE, SETTINGS = map(NAMES.index, ("CLOCK", "PANEL", "TORCH", "PHONE", "SETTINGS"))
FIX = {
    name: float(number)
    for name, number in re.findall(
        r"#define MY_(\w)\s+(-?[\d.]+)",
        (ROOT / "firmware/src/apps/calibration.c").read_text(encoding="utf-8"),
    )
}
WAIT = ["f 33 0 0 0 0 0"] * 30


def raw(x, y):
    """What the touch chip says for this place on the screen (the watch corrects it)."""
    return f"{round((x - FIX['X']) / FIX['A'])} {round((y - FIX['Y']) / FIX['D'])}"


def touch(*points, page=PANEL):
    """The page we are on after a finger went along these points."""
    lines = ["s skipcal 1", "s batt 3950", *WAIT, f"s page {page}", *WAIT]
    lines += [f"f 33 1 {raw(x, y)} 0 0" for x, y in points] + WAIT + ["f 33 0 0 0 0 2"]
    out = subprocess.run(
        [build_simulator()], input="\n".join(lines).encode(), capture_output=True, check=True
    )
    return int(re.search(rb"page (\d+)", out.stderr)[1])


def main():
    bad = 0
    for name, ok in (
        ("the middle of a button", touch(*[(44, 120)] * 3) == TORCH),
        ("its edge, and beyond", touch(*[(12, 108)] * 3) == touch(*[(60, 90)] * 3) == TORCH),
        ("between two buttons", (touch(*[(118, 186)] * 3), touch(*[(122, 190)] * 3)) == (PHONE, SETTINGS)),
        ("a finger that shakes", touch((158, 180), (166, 190), (172, 194)) == SETTINGS),
        ("a switch stays on the panel", touch(*[(158, 54)] * 3) == PANEL),
        ("up closes it", touch(*[(120, 150 - 12 * i) for i in range(7)]) == CLOCK),
        ("down from the clock opens it", touch(*[(120, 60 + 12 * i) for i in range(7)], page=CLOCK) == PANEL),
    ):
        print("  ok " if ok else "WRONG", name)
        bad += not ok
    raise SystemExit(bad)


if __name__ == "__main__":
    main()
