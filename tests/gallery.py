"""Draws the pictures in the README from the current system: docs/images/watch_faces.png and docs/images/screens.png.

Use:  python3 tests/gallery.py [folder]      without a folder: docs/images
"""

import sys

from PIL import Image, ImageDraw, ImageFont
from simulator import ROOT, screen

FOLDER = sys.argv[1] if len(sys.argv) > 1 else "docs/images"
SIZE, COLUMNS = 300, 5
TODAY = {"steps": 5460, "active": 22, "water": 1500}
NIGHT = {"light": 312, "deep": 96}
FACES = ("Classic", "Digital", "Activity", "Chrono", "Diver", "Pilot", "Info", "Bold", "Night")
SCREENS = (  # name, page, settings
    ("App menu", 17, {}),
    ("Quick panel", 20, {}),
    ("Heart rate", 2, {"seconds": 15}),
    ("Heart history", 2, {"past": 78, "roll": 1}),
    ("Steps", 7, {}),
    ("Hydration", 3, {}),
    ("Sleep", 15, NIGHT),
    ("Workout", 14, {}),
    ("Timer", 5, {}),
    ("Alarm", 6, {}),
    ("Stopwatch", 10, {}),
    ("Calculator", 9, {}),
    ("Level", 8, {"ax": 0.1}),
    ("Dice", 13, {}),
    ("Battery", 4, {}),
    ("Bluetooth", 16, {"bt": 2}),
    ("Messages", 1, {"notice": 10}),
    ("Settings", 12, {}),
    ("Display", 22, {}),
    ("Goals", 24, {}),
    ("Clock", 25, {}),
    ("Power", 26, {}),
)


def sheet(name, pictures):
    font = ImageFont.truetype(str(ROOT / "firmware/fonts/Outfit-Medium.ttf"), 20)
    rows = -(-len(pictures) // COLUMNS)
    out = Image.new("RGB", (COLUMNS * (SIZE + 10) + 10, rows * (SIZE + 40) + 10), (14, 14, 17))
    draw = ImageDraw.Draw(out)
    for i, (title, picture) in enumerate(pictures):
        x, y = 10 + i % COLUMNS * (SIZE + 10), 10 + i // COLUMNS * (SIZE + 40)
        out.paste(picture, (x, y))
        draw.text((x + SIZE / 2, y + SIZE + 12), title, font=font, fill=(200, 200, 205), anchor="mm")
    out.save(ROOT / FOLDER / name, optimize=True)
    print(f"{FOLDER}/{name}")


sheet("watch_faces.png", [(name, screen(0, face=i, **TODAY)) for i, name in enumerate(FACES)])
sheet("screens.png", [(name, screen(page, **TODAY, **options)) for name, page, options in SCREENS])
