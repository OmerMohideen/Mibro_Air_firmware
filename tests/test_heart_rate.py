"""The pulse: weak beats must give the right number, no beat must give no number, and readings are kept."""

import subprocess
import sys

from simulator import build_simulator

SECONDS = 25


def readings(rate, page=2, **settings):
    """The number on the screen (0 = none) after each second, and the simulator's last line."""
    lines = ["s skipcal 1", "s batt 3950", f"s hr {rate}", *(f"s {k} {v}" for k, v in settings.items())]
    lines += [f"s page {page}", *(["f 33 0 0 0 0 0"] * 29 + ["f 33 0 0 0 0 2"]) * SECONDS]
    result = subprocess.run(
        [build_simulator()], input="\n".join(lines).encode(), capture_output=True, check=True
    )
    out = []
    for line in result.stderr.decode().splitlines():
        word = line.split()
        good = int(word[word.index("good") + 1])
        out.append((int(word[word.index("bpm") + 1]) if good > 1 else 0, int(word[word.index("past") + 1])))
    return out


bad = 0
for level in (15744, 15800):  # the first is where the high half of a sample changes
    for rate in (50, 72, 95, 140):
        for beat, noise in ((160, 1), (40, 0.4), (15, 0.2)):
            shown = readings(rate, level=level, beat=beat, noise=noise)
            numbers = [n for n, _ in shown if n]
            ok = len(numbers) > SECONDS / 2 and all(abs(n - rate) < 6 for n in numbers)
            ok = ok and abs(shown[-1][1] - rate) < 6
            bad += not ok
            print("ok " if ok else "BAD", f"rate {rate} beat {beat} level {level}: {numbers[-1:]}")
    numbers = [n for n, _ in readings(72, level=level, beat=0) if n]
    bad += bool(numbers)
    print("BAD" if numbers else "ok ", f"no beat, level {level}: {numbers}")


def swipes(*moves):
    """The page and the scroll position after each swipe (dx, dy)."""
    lines = ["s skipcal 1", "s batt 3950", "s page 2", *["f 33 0 0 0 0 0"] * 10]
    for dx, dy in moves:
        lines += [f"f 33 1 {120 + dx * i // 6} {120 + dy * i // 6} 0 0" for i in range(7)]
        lines += ["f 33 0 0 0 0 0"] * 40 + ["f 33 0 0 0 0 2"]
    result = subprocess.run(
        [build_simulator()], input="\n".join(lines).encode(), capture_output=True, check=True
    )
    words = [line.split() for line in result.stderr.decode().splitlines()]
    return [(int(w[w.index("page") + 1]), float(w[w.index("scroll") + 1])) for w in words]


UP, DOWN, TAP, SMALL, RIGHT = (0, -80), (0, 80), (0, 0), (0, -20), (100, 0)
for moves, want in (
    ((UP, UP, DOWN, DOWN), [(2, 1), (2, 1), (2, 0), (0, 0)]),  # history, stays, back, clock
    ((TAP, SMALL), [(2, 0), (2, 0)]),  # neither opens the history
    ((UP, RIGHT), [(2, 1), (17, 1)]),  # to the menu
):
    got = swipes(*moves)
    bad += got != want
    print("ok " if got == want else "BAD", "swipes", got)
sys.exit(bad > 0)
