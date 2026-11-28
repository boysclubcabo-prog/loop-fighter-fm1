#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Slim sprite frames for the FM-1 fighter, and say what they will cost in the firmware.

  python3 tools/sprite_slim.py FRAMES... [--cell 64] [--colors 12] [--height 48] [--out slim]

FRAMES   PNG files: single frames, or strips of equal square frames side by side (--cell: the frame size;
         by default the strip's height).
--colors the colours for the whole character (default 12; the firmware allows up to 15 + transparent).
--height scale every frame so the character stands this tall (pixels, nearest neighbour). Optional.
--out    the folder for the slimmed PNGs (default: slim/). Each frame is written cropped to its pixels.

What it does, in order: hard transparency (no half-transparent edge pixels), one shared palette for all frames
(the near-identical shades that soft edges and dithering make are merged into one), each frame cropped to its
pixels. Then it measures every frame the way the firmware stores it (RLE: one byte per run of up to 16 pixels of
one colour) and prints the cost. Rough guide: ~250-400 B a frame is good, over 1 KB a frame is heavy.

Needs Python 3 with Pillow:  pip3 install pillow
"""
import argparse
import sys
from pathlib import Path

from PIL import Image


def pixels(im):
    """an image's pixels as a list (Pillow 12+ renamed getdata)"""
    return list(im.get_flattened_data() if hasattr(im, "get_flattened_data") else im.getdata())


def frames_of(path, cell):
    im = Image.open(path).convert("RGBA")
    size = cell or im.height
    if im.width <= size:
        return [(f"{path.stem}", im)]
    n = im.width // size
    return [(f"{path.stem}_{k:02d}", im.crop((k * size, 0, (k + 1) * size, im.height))) for k in range(n)]


def hard_alpha(im):
    """half-transparent edge pixels: either solid or gone"""
    px = im.load()
    for y in range(im.height):
        for x in range(im.width):
            r, g, b, a = px[x, y]
            px[x, y] = (r, g, b, 255) if a >= 128 else (0, 0, 0, 0)
    return im


def rle_bytes(idx, w, h):
    """bytes the firmware needs for this frame: one per run of <= 16 equal pixels (0 = transparent)"""
    n = i = 0
    total = w * h
    while i < total:
        j = i
        while j < total and idx[j] == idx[i] and j - i < 16:
            j += 1
        n += 1
        i = j
    return n


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("frames", nargs="+", type=Path)
    ap.add_argument("--cell", type=int, default=0, help="frame size in a strip (default: the strip's height)")
    ap.add_argument("--colors", type=int, default=12, help="colours for the whole character (max 15)")
    ap.add_argument("--height", type=int, default=0, help="scale so the character is this tall (pixels)")
    ap.add_argument("--out", type=Path, default=Path("slim"))
    a = ap.parse_args()
    colors = max(2, min(15, a.colors))

    frames = []
    for p in a.frames:
        for name, im in frames_of(p, a.cell):
            im = hard_alpha(im)
            box = im.getbbox()
            if box:
                frames.append((name, im.crop(box)))
    if not frames:
        sys.exit("no pixels found in those files")

    if a.height:                                     # one scale for all frames, from the tallest
        k = a.height / max(im.height for _, im in frames)
        frames = [(n, im.resize((max(1, round(im.width * k)), max(1, round(im.height * k))), Image.NEAREST))
                  for n, im in frames]

    # one palette for the whole character, from every opaque pixel of every frame
    opaque = [px[:3] for _, im in frames for px in pixels(im) if px[3]]
    strip = Image.new("RGB", (len(opaque), 1))
    strip.putdata(opaque)
    pal_img = strip.quantize(colors, method=Image.Quantize.MEDIANCUT)
    pal = pal_img.getpalette()[:colors * 3]

    a.out.mkdir(parents=True, exist_ok=True)
    total = 0
    print(f"{'frame':28} {'size':>9} {'bytes':>7}")
    for name, im in frames:
        rgb = Image.new("RGB", im.size)
        rgb.paste(im, mask=im.split()[3])
        q = rgb.quantize(palette=pal_img, dither=Image.Dither.NONE)
        alpha = pixels(im.split()[3])
        idx = [c + 1 if al else 0 for c, al in zip(pixels(q), alpha)]
        cost = rle_bytes(idx, im.width, im.height)
        total += cost
        out = Image.new("RGBA", im.size)
        out.putdata([(0, 0, 0, 0) if i == 0 else (pal[(i - 1) * 3], pal[(i - 1) * 3 + 1], pal[(i - 1) * 3 + 2], 255)
                     for i in idx])
        out.save(a.out / f"{name}.png")
        flag = "  heavy" if cost > 1000 else ""
        print(f"{name:28} {im.width:>4}x{im.height:<4} {cost:>7}{flag}")
    print(f"\n{len(frames)} frames, {colors} colours: {total} B in the firmware "
          f"({total / 1024:.1f} KB, {total // len(frames)} B a frame). Slim PNGs in {a.out}/")


if __name__ == "__main__":
    main()
