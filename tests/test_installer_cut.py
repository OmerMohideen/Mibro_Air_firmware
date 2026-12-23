"""Power lost during an install or an undo: one copy must always start, and running it again must finish the job.

Use:  python3 installer_cut.py random    cuts at 14 places in the long middle part
      python3 installer_cut.py edges     cuts at every critical step at the start and the end, and during undo
"""

import random
import sys

from test_installer import NEW, UNDO, F, boots, run

AGAIN = 0x41474149
BYTES = (0, 3, 100, 132, 200, 254, 255)  # how much of a page was written before the power went


def check_install(steps, seed):
    rnd = random.Random(seed)
    if steps is None:
        steps = rnd.sample(range(8, 752), 14)
    for k in steps:
        chip, cut = bytearray(F), rnd.choice(BYTES)
        result, state, _ = run(chip, NEW, cut=k, cutbytes=cut)
        assert result == "cut"
        starts = boots(chip)
        assert starts != "none"
        strict = run(chip, NEW)[0] if k % 5 == 0 else None
        final = strict if strict in (1, 2) else run(chip, AGAIN)[0]
        op, at = state["log"][-1]
        print(
            f"{k} op {op:x} at {at:x} cut after {cut} | starts {starts}"
            f" | strict {strict and hex(strict)} | again {final:#x} {boots(chip)}",
            flush=True,
        )
        assert final in (1, 2) and boots(chip) == "self start"
        assert chip[0x3000:0x35000] == F[0x3000:0x35000]


def check_undo(installed):
    for k in (1, 2):
        for cut in (0, 100, 140, 200, 255):
            chip = bytearray(installed)
            run(chip, UNDO, cut=k, cutbytes=cut)
            starts = boots(chip)
            result = run(chip, UNDO)[0]
            print(f"undo cut {k} {cut} {starts} {result:#x} {boots(chip)}", flush=True)
            assert boots(chip) == "original"


def main():
    if sys.argv[1:] == ["random"]:
        check_install(None, seed=1)
    elif sys.argv[1:] == ["edges"]:
        installed = bytearray(F)
        last = run(installed, NEW)[1]["n"]
        check_install([1, 2, 3, 4, 5, 6, 7, 30, 52, 53, 54, *range(last - 8, last + 1)], seed=0)
        check_undo(installed)
    else:
        sys.exit(__doc__)


if __name__ == "__main__":
    main()
