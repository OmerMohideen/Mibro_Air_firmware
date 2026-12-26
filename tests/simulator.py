"""Runs the system on the PC and turns its screen memory into pictures of a round watch."""

import subprocess
import sys
from functools import cache
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw

ROOT = Path(__file__).resolve().parents[1]
BUILD = ROOT / "build"


@cache
def build_simulator():
    """Compiles the system for this computer. Returns the program."""
    BUILD.mkdir(exist_ok=True)
    # each script has its own copy, so they can run side by side
    program = str(BUILD / f"simulator_{Path(sys.argv[0]).stem}{'.exe' if sys.platform == 'win32' else ''}")
    src = ROOT / "firmware/src"
    # everything except the hardware: simulator.c takes its place
    parts = [p for folder in ("gfx", "system", "ui", "apps") for p in sorted((src / folder).glob("*.c"))]
    files = [str(p) for p in (ROOT / "tests/simulator.c", *parts)]
    subprocess.run(
        ["gcc", "-O1", "-w", "-DSIMULATOR", "-I", str(src), "-o", program, *files, "-lm"], check=True
    )
    return program


def rgb(pixels):
    """16-bit colours to red, green, blue."""
    v = pixels.astype(int)
    parts = [(v >> 11) * 255 // 31, ((v >> 5) & 63) * 255 // 63, (v & 31) * 255 // 31]
    return np.stack(parts, -1).astype(np.uint8)


def face(image, size=300):
    """The picture inside a round watch."""
    big = image.resize((480, 480), Image.Resampling.BICUBIC)
    mask = Image.new("L", (480, 480))
    ImageDraw.Draw(mask).ellipse((2, 2, 477, 477), fill=255)
    out = Image.new("RGB", (520, 520), (14, 14, 17))
    draw = ImageDraw.Draw(out)
    draw.ellipse((6, 6, 513, 513), fill=(44, 45, 50))
    draw.ellipse((14, 14, 505, 505), fill=0)
    out.paste(big, (20, 20), mask)
    return out.resize((size, size), Image.Resampling.LANCZOS)


def screen(page, size=300, seconds=2, **settings):
    """One page as a picture. settings are the names that simulator.c knows: face, tod, steps, water, batt..."""
    lines = ["s skipcal 1", "s batt 3950", *(f"s {k} {v}" for k, v in settings.items()), f"s page {page}"]
    lines += ["f 33 0 0 0 0 0"] * (seconds * 30) + ["f 33 0 0 0 0 1"]
    result = subprocess.run(
        [build_simulator()], input="\n".join(lines).encode(), stdout=subprocess.PIPE, check=True
    )
    pixels = np.frombuffer(result.stdout, "<u2").reshape(-1, 240, 240)[-1]
    return face(Image.fromarray(rgb(pixels)), size)
