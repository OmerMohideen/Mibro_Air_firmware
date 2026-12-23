"""Storing copies in the picture chip, and the starter choosing the newest good one."""

from watch import BUTTON, CHIP, NO_COPY, ORIGINAL, STARTED, TOO_MANY_FAILS, boot, header, store

store("1 store it")
print("  copy 1", [hex(x) for x in header(0)[:16]])
boot("2 starts by itself", STARTED, shot="self.png")
store("3 store again")
print("  numbers", header(0)[1], hex(header(1)[1]))
assert (header(0)[1], header(1)[1]) == (1, 2)
boot("4 starts newest", STARTED)

good = bytes(CHIP)
CHIP[0x775000] ^= 1
boot("5 newest damaged: uses other", STARTED)
CHIP[0x755000] ^= 1
boot("6 both damaged: original stays", NO_COPY)
CHIP[:] = good
boot("7 three failed starts: original", TOO_MANY_FAILS, tries=0x54520003)
boot("8 button held: original", BUTTON, btn=1)

store("9 store a third time")
print("  numbers", header(0)[1], header(1)[1])
assert (header(0)[1], header(1)[1]) == (3, 2)
boot("10 starts", STARTED)

CHIP[:] = ORIGINAL
CHIP[0x760000] = 0x12
store("11 foreign data: refuses", stored=0xE3)
