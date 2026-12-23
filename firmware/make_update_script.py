"""Packs the built system (data.bin, code.bin, far.bin) into one Windows script for the J-Link.

Use:  python3 make_update_script.py      -> build/mibro_os.bat
"""

import re
import struct
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
BUILD = HERE.parent / "build"
PARTS = ((0x20000400, "data.bin"), (0x20028C00, "code.bin"), (0x20038B00, "far.bin"))
END_OF_FAR = 0x2003DD00


def words(base, data):
    """(address, value) for each 32-bit word, filled up with zeros."""
    data += b"\0" * (-len(data) % 4)
    return [(base + 4 * i, value) for i, (value,) in enumerate(struct.iter_unpack("<I", data))]


def main():
    version = "v" + re.search(r'VERSION "([\d.]+)"', (HERE / "src/version.h").read_text())[1]
    rows = [row for base, name in PARTS for row in words(base, (BUILD / name).read_bytes())]
    if max(address for address, _ in rows) >= END_OF_FAR:
        sys.exit("The system is too big.")

    script = (HERE / "update_script_template.txt").read_text(encoding="ascii").replace("@VERSION@", version)
    script += "".join(f"::W {address:08X} {value:08X}\n" for address, value in rows)
    out = BUILD / "mibro_os.bat"
    out.write_text(script, encoding="ascii", newline="\r\n")
    print(out.name, version, len(rows), "words")


if __name__ == "__main__":
    main()
