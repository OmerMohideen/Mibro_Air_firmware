"""With a damaged older copy the newest one must still start and keep running, at the right reading speed."""

import emulator
from watch import CHIP, STARTED, boot, store

store("store")
emulator.W["cfg"] = 1  # from here on the picture chip must be read at its own speed
boot("plain", STARTED)
store("store twice")
CHIP[0x755000] ^= 1
boot("older copy damaged: newest starts", STARTED, seconds=20)
