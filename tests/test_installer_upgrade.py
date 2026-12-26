"""Installing over the starter of release 1.0.0, as the owner's watch has it, also with the power lost on the way."""

import re
import struct
import subprocess
from concurrent.futures import ProcessPoolExecutor

import test_installer
from flash_layout import ROOT, F
from test_installer import NEW, UNDO, boots, run

AGAIN = 0x41474149
CUTS = (1, 2, 3, 4, 5, 6, 7, 8, 30, 53, 54, 55, 300, 600)


def old_install():
    """The start chip after the installer of release 1.0.0."""
    script = subprocess.run(
        ["git", "show", "v1.0.0:prebuilt/mibro_install.bat"],
        cwd=ROOT,
        capture_output=True,
        text=True,
        check=True,
    ).stdout
    rows = re.findall(r"^::W ([0-9A-F]{8}) ([0-9A-F]{8})", script, re.M)
    assert [int(a, 16) for a, _ in rows] == [0x20010000 + 4 * i for i in range(len(rows))]
    new_writer = test_installer.code
    test_installer.code = struct.pack(f"<{len(rows)}I", *(int(v, 16) for _, v in rows))
    chip = bytearray(F)
    assert run(chip, NEW)[0] == 1
    test_installer.code = new_writer
    return chip


def starts(chip):
    """Which copy the chip starts. The old starter's copy counts as "?" in boots(), but its CRC is checked."""
    return {"?": "old starter"}.get(boots(chip), boots(chip))


def power_lost(job):
    old, k = job
    for cut in (0, 132, 255):
        chip = bytearray(old)
        assert run(chip, NEW, cut=k, cutbytes=cut)[0] == "cut"
        between = starts(chip)
        assert between != "none"
        strict = run(chip, NEW)[0]
        final = strict if strict in (1, 2) else run(chip, AGAIN)[0]
        assert final in (1, 2) and starts(chip) == "self start", (k, cut, hex(final))
        assert chip[0x3000:0x35000] == F[0x3000:0x35000] and chip[0x66000:] == F[0x66000:]
    return f"  ok  power lost at change {k}: starts the {between}, and installing again works"


def main():
    old = old_install()
    assert starts(old) == "old starter"

    chip = bytearray(old)
    result, state, _ = run(chip, NEW)
    assert result == 1 and starts(chip) == "self start"
    fresh = bytearray(F)
    run(fresh, NEW)
    assert chip == fresh, "an upgrade must leave the same chip as a new install"
    last = state["n"]
    print(f"  ok  upgrade: {last} changes, the same as a new install")

    with ProcessPoolExecutor(5) as pool:
        for line in pool.map(power_lost, [(old, k) for k in (*CUTS, *range(last - 8, last + 1))]):
            print(line, flush=True)

    assert run(chip, UNDO)[0] == 1 and starts(chip) == "original"
    print("  ok  back to the original")


if __name__ == "__main__":
    main()
