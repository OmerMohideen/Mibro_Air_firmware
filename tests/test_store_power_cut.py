"""Power lost half way through storing a copy: the original stays, and storing again repairs it."""

import struct

from watch import CHIP, NO_COPY, STARTED, boot, store

CHIP[0x750000:0x750004] = struct.pack("<I", 0x534F494D)
for i in range(0x750100, 0x756000):
    CHIP[i] = i * 7 & 255

boot("store cut half way, then loader", NO_COPY)
store("store again after a cut")
boot("starts", STARTED)
