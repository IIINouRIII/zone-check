#!/usr/bin/env python3
"""Draw the 1200 x 630 social card for Zone Check."""

import math
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont

OUT = Path(__file__).resolve().parent.parent / "docs" / "og.png"

BG = (11, 15, 26)
PANEL = (18, 24, 40)
LINE = (38, 49, 74)
TEXT = (231, 236, 246)
MUTED = (148, 163, 192)
ACCENT = (129, 140, 248)
SOFT = (34, 40, 72)
GOOD = (52, 211, 153)
BAD = (251, 113, 133)

BOLD = [
    "C:/Windows/Fonts/segoeuib.ttf",
    "C:/Windows/Fonts/arialbd.ttf",
    "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf",
]
REG = [
    "C:/Windows/Fonts/segoeui.ttf",
    "C:/Windows/Fonts/arial.ttf",
    "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
]


def font(size, bold=True):
    for path in (BOLD if bold else REG):
        try:
            return ImageFont.truetype(path, size)
        except OSError:
            continue
    return ImageFont.load_default()


def cell(d, box, fill, outline=None):
    d.rounded_rectangle(box, radius=4, fill=fill, outline=outline, width=2)


def main():
    img = Image.new("RGB", (1200, 630), BG)
    d = ImageDraw.Draw(img)

    for x in range(0, 1200, 60):
        d.line([(x, 0), (x, 630)], fill=(14, 19, 32))
    for y in range(0, 630, 60):
        d.line([(0, y), (1200, y)], fill=(14, 19, 32))

    title_font = font(74)
    d.text((78, 104), "Zone ", font=title_font, fill=TEXT)
    w = d.textlength("Zone ", font=title_font)
    d.text((78 + w, 104), "Check", font=title_font, fill=ACCENT)

    body = font(27, bold=False)
    for i, line in enumerate([
        "Pick the cities, pick the hours people",
        "work, and see every hour of the day in",
        "local time, plus the one hour that fits",
        "the most people.",
    ]):
        d.text((80, 218 + i * 38), line, font=body, fill=TEXT if i < 2 else MUTED)

    d.text((80, 512), "iiinouriii.github.io/zone-check", font=font(21, bold=False), fill=ACCENT)
    d.text((80, 550), "C++  ·  WebAssembly  ·  MIT  ·  no upload",
           font=font(19, bold=False), fill=MUTED)

    # The card: three cities over 24 UTC hours, best hour 14.
    d.rounded_rectangle([600, 120, 1140, 512], radius=22, fill=PANEL, outline=LINE, width=2)
    d.text((632, 148), "UTC", font=font(15, bold=False), fill=MUTED)
    d.text((700, 144), "Berlin · New York · Tokyo", font=font(19), fill=TEXT)

    cities = [("Berlin", 1), ("New York", -5), ("Tokyo", 9)]
    work_from, work_to = 9, 18
    best = 14
    x0, y0 = 706, 196
    cw, ch, gap = 14, 40, 4

    for h in range(0, 24, 3):
        d.text((x0 + h * (cw + gap) - 2, y0 - 20), f"{h:02d}", font=font(12, bold=False), fill=MUTED)

    # The chosen hour: one frame behind the three rows.
    bx = x0 + best * (cw + gap)
    d.rounded_rectangle([bx - 3, y0 - 6, bx + cw + 3, y0 + 3 * (ch + 14) - 6],
                        radius=6, fill=(30, 34, 72), outline=ACCENT, width=2)

    for r, (name, shift) in enumerate(cities):
        y = y0 + r * (ch + 14)
        d.text((632, y + 11), name, font=font(15, bold=False), fill=MUTED)
        for h in range(24):
            local = (h + shift) % 24
            work = work_from <= local < work_to
            bx = x0 + h * (cw + gap)
            fill = (44, 46, 96) if h == best else SOFT if work else (26, 32, 52)
            cell(d, [bx, y, bx + cw, y + ch], fill)
            if work:
                d.text((bx + 2, y + 12), f"{local:02d}", font=font(10, bold=False), fill=TEXT)

    d.text((632, 390), "14:00 UTC", font=font(34), fill=TEXT)
    d.text((820, 398), "2 of 3 at work", font=font(22, bold=False), fill=GOOD)
    d.text((632, 440), "Berlin 15:00 · New York 09:00 · Tokyo 23:00",
           font=font(15, bold=False), fill=MUTED)
    d.text((632, 468), "Every hour is computed in C++, not by the browser",
           font=font(14, bold=False), fill=MUTED)

    OUT.parent.mkdir(parents=True, exist_ok=True)
    img.save(OUT, "PNG")
    print(f"{OUT}  {OUT.stat().st_size / 1024:.0f} KB")


if __name__ == "__main__":
    main()
