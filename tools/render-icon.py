#!/usr/bin/env python3
# Copyright (c) 2026 Frank Paul Silye
# SPDX-License-Identifier: GPL-3.0-or-later
#
# Draws FjordBoard's icon: a board with three lists of cards, FjordBoard's own design.
# Writes icons/harbour-fjordboard.svg and the PNGs Sailfish OS needs. Needs Pillow.

import os
from PIL import Image, ImageDraw

HERE = os.path.dirname(os.path.abspath(__file__))
ICONS = os.path.join(HERE, "..", "icons")

# The design on a 256 x 256 grid: (x, y, w, h, radius, colour)
BACK = (16, 16, 224, 224, 52, "#1f5f8b")
COLUMNS = [(40, 52, 52, 152, 10, "#e8eef4"), (102, 52, 52, 152, 10, "#e8eef4"), (164, 52, 52, 152, 10, "#e8eef4")]
CARDS = [
    (46, 60, 40, 30, 6, "#f2a93b"), (46, 96, 40, 30, 6, "#5aa9e6"), (46, 132, 40, 30, 6, "#5aa9e6"),
    (108, 60, 40, 30, 6, "#e2607a"), (108, 96, 40, 30, 6, "#5aa9e6"),
    (170, 60, 40, 30, 6, "#4fbf85"),
]
SHAPES = [BACK] + COLUMNS + CARDS


def svg():
    rects = "\n".join(
        f'  <rect x="{x}" y="{y}" width="{w}" height="{h}" rx="{r}" fill="{c}"/>' for x, y, w, h, r, c in SHAPES)
    return ('<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 256 256" width="256" height="256">\n'
            "  <title>FjordBoard</title>\n"
            "  <!-- FjordBoard's icon: a board with three lists of cards. GPL-3.0-or-later. -->\n"
            f"{rects}\n</svg>\n")


def png(size):
    scale = 8  # draw large, then shrink, for smooth edges
    s = size * scale / 256
    img = Image.new("RGBA", (size * scale, size * scale), (0, 0, 0, 0))
    d = ImageDraw.Draw(img)
    for x, y, w, h, r, c in SHAPES:
        d.rounded_rectangle([x * s, y * s, (x + w) * s, (y + h) * s], radius=r * s, fill=c)
    return img.resize((size, size), Image.LANCZOS)


if __name__ == "__main__":
    with open(os.path.join(ICONS, "harbour-fjordboard.svg"), "w") as f:
        f.write(svg())
    for size in (86, 108, 128, 172):
        folder = os.path.join(ICONS, f"{size}x{size}")
        os.makedirs(folder, exist_ok=True)
        png(size).save(os.path.join(folder, "harbour-fjordboard.png"))
    print("ok")
