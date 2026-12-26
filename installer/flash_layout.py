"""Works out what the installer writes, from the backup of the start chip and the built starter.

Run it to write build/flash_layout.h for flash_writer.c. The tests import it for the same values.
"""

import struct
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
BUILD = ROOT / "build"

ORIGINAL_AT, ORIGINAL_SIZE = 0x3000, 0x2BD58
ORIGINAL_CRC = 0x4DDD
COPY_B_PAGE = 0x35  # in blocks of 4 KB
STARTER_AT = 0x2003DF00
HOOK_FROM, HOOK_TO = 0x23490, 0x3DF10  # main() starts the original's system here; the starter's hook()
PATCHED = (0x1D8, 0x1DC, 0x1E0, HOOK_FROM)


def crc(data):
    """CRC-16, polynomial 1021, start value 0: what the chip checks."""
    c = 0
    for x in data:
        c ^= x << 8
        for _ in range(8):
            c = (c << 1 ^ 0x1021) & 0xFFFF if c & 0x8000 else c << 1 & 0xFFFF
    return c


def words(data):
    return struct.unpack(f"<{len(data) // 4}I", data)


def checksum(data):
    """The same sum as hash() in flash_writer.c."""
    s = 0x1234567
    for w in words(data):
        s = (s ^ w) * 16777619 & 0xFFFFFFFF
        s ^= s >> 15
    return s


def branch(source, target):
    """A Thumb BL instruction from source to target."""
    off = target - (source + 4)
    return struct.pack("<HH", 0xF000 | off >> 12 & 0x3FF, 0xF800 | off >> 1 & 0x7FF)


def pad16(data, fill):
    return data + fill * (-len(data) % 16)


F = (ROOT / "backup_PRIVATE/flash_a.bin").read_bytes()  # the whole start chip
A = F[ORIGINAL_AT : ORIGINAL_AT + ORIGINAL_SIZE]  # the original firmware
assert crc(A) == ORIGINAL_CRC, "flash_a.bin does not hold the expected original firmware"

LOADER = pad16((BUILD / "bootloader.bin").read_bytes(), b"\0")


def new_copy():
    """Copy B: the original with four changed words and the starter behind it."""
    image = bytearray(A) + LOADER
    struct.pack_into("<4I", image, PATCHED[0], ORIGINAL_SIZE, STARTER_AT, len(LOADER), 0x1B8)
    image[HOOK_FROM : HOOK_FROM + 4] = branch(HOOK_FROM, HOOK_TO)
    return bytes(pad16(image, b"\xff"))


img = new_copy()

# The start tables, 4 KB each: 1 and 2 as in the backup, and the new table 2 for copy B.
T1, T2 = F[0x1000:0x2000], F[0x2000:0x3000]
assert T1[0x1FE:0x200] == b"\x55\xaa" and T1[0x182] == 0x60, "start table 1 is not in use"
assert set(T1[:0x100]) | set(T1[0x200:]) == {0xFF}, "start table 1 holds more than expected"
_new = bytearray(T1)
struct.pack_into("<HII", _new, 0x184, crc(img), COPY_B_PAGE, len(img))
N2 = bytes(_new)


def c_array(name, data):
    return (
        f"static const unsigned {name}[{len(data) // 4}]={{{','.join(f'0x{w:x}' for w in words(data))}}};\n"
    )


def main():
    patches = ",".join(f"{{0x{at:x},0x{struct.unpack_from('<I', img, at)[0]:x}}}" for at in PATCHED)
    header = (
        f"#define IMG_SIZE {len(img)}\n"
        f"#define IMG_CRC 0x{crc(img):04x}\n"
        f"#define A_HASH 0x{checksum(F[0x3000:0x2ED00]):08x}u\n"
        f"#define B_OLD 0x{checksum(F[0x35000:0x66000]):08x}u\n"
        f"#define LOADER_WORDS {len(LOADER) // 4}\n"
        + c_array("LOADER", LOADER)
        + c_array("T1", T1[0x100:0x200])
        + c_array("T2OLD", T2[0x100:0x200])
        + c_array("T2NEW", N2[0x100:0x200])
        + f"static const struct{{unsigned at,v;}}PATCH[4]={{{patches}}};\n"
    )
    (BUILD / "flash_layout.h").write_text(header, encoding="ascii", newline="\n")
    print(f"flash_layout.h: new copy {len(img)} bytes, CRC {crc(img):04x}")


if __name__ == "__main__":
    main()
