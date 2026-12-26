"""The pairing code on the Bluetooth page: read back from the picture on the screen, the way a scanner does."""

import subprocess
import sys

import numpy as np
from simulator import build_simulator

SIZE, WORDS, CHECKS = 29, 55, 15
WANT = b'{"Mac":"11:22:33:44:55:66","Name":"Mibro Air"}'

lines = ["s skipcal 1", "s batt 3950", "s bt 2", "s page 16"] + ["f 33 0 0 0 0 0"] * 60 + ["f 33 0 0 0 0 1"]
shot = subprocess.run(
    [build_simulator()], input="\n".join(lines).encode(), stdout=subprocess.PIPE, check=True
)
pixels = np.frombuffer(shot.stdout, "<u2").reshape(-1, 240, 240)[-1]
area = pixels[62 : 62 + 4 * SIZE, 62 : 62 + 4 * SIZE]
bad = 0


def check(name, good):
    global bad
    bad += not good
    print("  ok " if good else "WRONG", name)


check("only pure black and white", set(np.unique(area)) == {0, 0xFFFF})
code = (area[1::4, 1::4] == 0).astype(int)  # code[y][x], 1 = black
check("every square is 4 x 4 points", ((area == 0) == np.kron(code, np.ones((4, 4), int))).all())
border = pixels[46:194, 46:194].copy()
border[16:-16, 16:-16] = 0xFFFF
check("a white border all around", (border[3:-3, 3:-3] == 0xFFFF).all())

corner = np.array([[max(abs(x - 3), abs(y - 3)) != 2 for x in range(7)] for y in range(7)], int)
check(
    "three corners", all((code[y : y + 7, x : x + 7] == corner).all() for x, y in ((0, 0), (22, 0), (0, 22)))
)
check("dotted lines", all(code[6][i] == code[i][6] == 1 - i % 2 for i in range(8, 21)))

# the kind of code, written twice: 5 bits and 10 checking bits
one = (
    [code[i][8] for i in range(6)]
    + [code[7][8], code[8][8], code[8][7]]
    + [code[8][14 - i] for i in range(9, 15)]
)
two = [code[8][SIZE - 1 - i] for i in range(8)] + [code[SIZE - 15 + i][8] for i in range(8, 15)]
kind = sum(b << i for i, b in enumerate(one)) ^ 0x5412
rest = kind
for i in range(14, 9, -1):
    rest ^= (0x537 << i - 10) * (rest >> i & 1)
check("the kind of code: level L, mask 0", one == two and rest == 0 and kind >> 10 == 0b01000)

frame = np.zeros((SIZE, SIZE), bool)
frame[:9, :9] = frame[:9, 21:] = frame[21:, :9] = frame[20:25, 20:25] = frame[6] = frame[:, 6] = True
bits, up = [], True
for right in (28, 26, 24, 22, 20, 18, 16, 14, 12, 10, 8, 5, 3, 1):
    for y in range(SIZE)[:: -1 if up else 1]:
        bits += [code[y][x] ^ (x + y + 1) % 2 for x in (right, right - 1) if not frame[y][x]]
    up = not up
words = [int("".join(map(str, bits[i : i + 8])), 2) for i in range(0, 8 * (WORDS + CHECKS), 8)]

power = [1]
for _ in range(254):
    power.append(power[-1] * 2 ^ (power[-1] >> 7) * 0x11D)
sums = []
for i in range(CHECKS):
    total = 0
    for place, word in enumerate(reversed(words)):
        total ^= power[(power.index(word) + i * place) % 255] if word else 0
    sums.append(total)
check("the error correction fits", not any(sums))
text = "".join(f"{w:08b}" for w in words[:WORDS])
length = int(text[4:12], 2)
got = bytes(int(text[12 + 8 * i : 20 + 8 * i], 2) for i in range(length))
check(f"it says {got.decode(errors='replace')}", text[:4] == "0100" and got == WANT)
sys.exit(bad > 0)
