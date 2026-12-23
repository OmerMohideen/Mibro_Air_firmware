"""The side button, the count of failed starts, and the wish for the original, after power on and after a restart."""

import struct

from watch import BUTTON, STARTED, TOO_MANY_FAILS, WISH, boot, store

COLD, WARM = 0x8C0, 0x888  # register 400E00EC after a real power on, and after a restart
THREE_FAILS = 0x54520003
ORIGINAL_ONCE = [(WISH, struct.pack("<I", 0x4F524947))]

store("store")
boot("plain", STARTED)
boot("held 3 s then released", STARTED, seconds=8, holdt=(0, 3))
boot("held 8 s", BUTTON, seconds=9, holdt=(0, 8))
boot("cold, old counter says 3", STARTED, tries=THREE_FAILS, ec=COLD)
boot("warm, counter says 3", TOO_MANY_FAILS, tries=THREE_FAILS, ec=WARM)
boot("cold, old wish", STARTED, ec=COLD, pre=ORIGINAL_ONCE)
boot("warm, wish", BUTTON, ec=WARM, pre=ORIGINAL_ONCE)
