"""Draws one screen on the PC, without the watch.

Use:  python3 tests/preview.py 12          page 12 (page numbers: the enum in firmware/src/ui/pages.h)
      python3 tests/preview.py 0 face=3    page 0 with watch face 3. Other names: tod, steps, water, batt...
Needs gcc and the Python packages numpy and pillow. Result: build/preview.png
"""

import sys

from simulator import BUILD, screen

page = sys.argv[1] if len(sys.argv) > 1 else "0"
settings = dict(argument.split("=") for argument in sys.argv[2:])
screen(page, 480, **settings).save(BUILD / "preview.png")
print(BUILD / "preview.png")
