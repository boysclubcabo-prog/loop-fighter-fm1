#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Monkey Jedi boot splash: an original 16-bit fighter-style idle animation and an arcade title.

The sprite is drawn from simple shapes at native size (no anti-aliasing), then gets part
shading (lit from the top right) and a dark outline, like 90s fighting-game sprites.

  tools/gen_monkey_logo.py OUT.h           firmware header (16-colour palette, RLE frames)
  tools/gen_monkey_logo.py --preview DIR   boot screen as PNG + animated GIF (2x)

RLE: one byte per run, (run - 1) << 4 | colour, runs of 1..16, as tools/gen_logo.py.
Colour 0 is the black background. splash.c draws the sprite 2x and the title 3x.
"""
import sys
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw

W, H = 80, 84          # sprite canvas (drawn 2x on the 240 x 240 screen)
FRAMES = 4

# ---- palette (max 16 incl. transparent) -------------------------------------------------
PAL = {
    "clear": None,
    "line": (24, 14, 18),
    "fur_d": (78, 42, 26), "fur": (122, 70, 38), "fur_l": (168, 104, 56),
    "skin_d": (176, 120, 80), "skin": (222, 170, 118),
    "robe_d": (120, 98, 70), "robe": (186, 160, 118), "robe_l": (228, 208, 166),
    "belt": (48, 30, 34), "cloak": (84, 54, 50),
    "metal": (150, 156, 168),
    "glow": (40, 200, 120), "glow_l": (140, 255, 190), "core": (240, 255, 244),
}
NAMES = list(PAL)


def disk(d, cx, cy, r, fill):
    d.ellipse((cx - r, cy - r, cx + r, cy + r), fill=fill)


def limb(d, pts, w, fill):
    d.line(pts, fill=fill, width=w, joint="curve")
    for x, y in pts:                       # round the joints and ends
        disk(d, x, y, w // 2, fill)


def mask(fn):
    m = Image.new("1", (W, H), 0)
    fn(ImageDraw.Draw(m), 1)
    return np.array(m, dtype=bool)


def shift(m, dx, dy):
    out = np.zeros_like(m)
    h, w = m.shape
    ys = slice(max(dy, 0), h + min(dy, 0)); yd = slice(max(-dy, 0), h + min(-dy, 0))
    xs = slice(max(dx, 0), w + min(dx, 0)); xd = slice(max(-dx, 0), w + min(-dx, 0))
    out[ys, xs] = m[yd, xd]
    return out


def shade(canvas, m, dark, base, light=None, k=2):
    """light from the top right: lit rim where the up-right neighbour is outside,
    shadow where the down-left neighbour is outside."""
    canvas[m] = NAMES.index(base)
    canvas[m & ~shift(m, k, -k)] = NAMES.index(dark)     # down-left neighbour outside: shadow
    if light:
        canvas[m & ~shift(m, -k, k)] = NAMES.index(light)  # up-right neighbour outside: lit rim


def frame(t):
    bob = [0, 1, 1, 0][t]                 # breathing: the body sinks a pixel
    sway = [0, 1, 0, -1][t]              # tail
    hum = [1, 2, 1, 2][t]                 # saber glow width
    c = np.zeros((H, W), dtype=np.uint8)

    hip_b, hip_f = (30, 55 + bob), (36, 55 + bob)
    sh_b, sh_f = (31, 35 + bob), (40, 35 + bob)
    hands = (52, 44 + bob)
    head = (40, 22 + bob)

    # ground shadow
    c[mask(lambda d, f: d.ellipse((10, 76, 62, 81), fill=f))] = NAMES.index("belt")

    # cloak: hangs from the shoulders behind the body, the hem sways
    hem = [0, 1, 2, 1][t]
    cloak = mask(lambda d, f: d.polygon([(28, 31 + bob), (40, 31 + bob), (34, 50 + bob), (31, 70),
                                          (6 - hem, 73), (10 - hem, 60), (20, 40 + bob)], fill=f))
    shade(c, cloak, "belt", "cloak", None)

    # tail (over the cloak)
    tail = mask(lambda d, f: limb(d, [(28, 54 + bob), (18, 60), (10 + sway, 56), (8 + sway, 46), (13 + sway, 42)], 4, f))
    shade(c, tail, "fur_d", "fur", "fur_l", 1)

    # back leg, back arm
    leg_b = mask(lambda d, f: limb(d, [hip_b, (22, 66), (19, 76)], 8, f))
    shade(c, leg_b, "robe_d", "robe", None)
    foot_b = mask(lambda d, f: d.rectangle((14, 75, 24, 79), fill=f))
    shade(c, foot_b, "fur_d", "fur", None, 1)
    arm_b = mask(lambda d, f: limb(d, [sh_b, (38, 46 + bob), hands], 6, f))
    shade(c, arm_b, "robe_d", "robe", None)

    # torso + robe skirt
    torso = mask(lambda d, f: d.polygon([(26, 33 + bob), (45, 33 + bob), (42, 52 + bob), (46, 62 + bob),
                                          (26, 62 + bob), (29, 52 + bob)], fill=f))
    shade(c, torso, "robe_d", "robe", "robe_l")
    # crossed tunic fold
    fold = mask(lambda d, f: d.line([(36, 34 + bob), (32, 50 + bob)], fill=f, width=2))
    c[fold & torso] = NAMES.index("robe_d")
    belt = mask(lambda d, f: d.rectangle((28, 49 + bob, 43, 52 + bob), fill=f))
    c[belt & torso] = NAMES.index("belt")

    # front leg
    leg_f = mask(lambda d, f: limb(d, [hip_f, (46, 65), (49, 76)], 8, f))
    shade(c, leg_f, "robe_d", "robe", "robe_l")
    foot_f = mask(lambda d, f: d.rectangle((45, 75, 57, 79), fill=f))
    shade(c, foot_f, "fur_d", "fur", "fur_l", 1)

    # head: skull, ear, muzzle
    ear = mask(lambda d, f: disk(d, head[0] - 9, head[1] - 1, 4, f))
    shade(c, ear, "fur_d", "fur", None, 1)
    c[mask(lambda d, f: disk(d, head[0] - 9, head[1] - 1, 2, f))] = NAMES.index("skin_d")
    skull = mask(lambda d, f: d.ellipse((head[0] - 10, head[1] - 11, head[0] + 8, head[1] + 10), fill=f))
    shade(c, skull, "fur_d", "fur", "fur_l")
    face = mask(lambda d, f: d.ellipse((head[0] - 2, head[1] - 6, head[0] + 8, head[1] + 4), fill=f))
    shade(c, face, "skin_d", "skin", None, 1)
    muzzle = mask(lambda d, f: d.ellipse((head[0] + 1, head[1] + 1, head[0] + 11, head[1] + 9), fill=f))
    shade(c, muzzle, "skin_d", "skin", None, 1)
    # heavy brow, open eye with a pupil, nostril, set mouth (a fighter's scowl)
    L, C, F = NAMES.index("line"), NAMES.index("core"), NAMES.index("fur_d")
    hx, hy = head
    c[hy - 5, hx - 1:hx + 9] = F
    c[hy - 4, hx + 1:hx + 9] = F
    c[hy - 3, hx + 3:hx + 8] = C          # eye white
    c[hy - 2, hx + 3:hx + 8] = C
    c[hy - 3:hy - 1, hx + 6:hx + 8] = L   # pupil, looking ahead
    c[hy - 1, hx + 3:hx + 8] = NAMES.index("skin_d")
    c[hy + 3, hx + 9:hx + 11] = L         # nostril
    c[hy + 6, hx + 5:hx + 10] = L         # mouth
    c[hy + 7, hx + 9] = L
    # hood tuft on top of the head
    tuft = mask(lambda d, f: d.polygon([(head[0] - 6, head[1] - 9), (head[0] - 2, head[1] - 14),
                                         (head[0] + 1, head[1] - 9)], fill=f))
    shade(c, tuft, "fur_d", "fur", "fur_l", 1)

    # front arm and hands on the hilt
    arm_f = mask(lambda d, f: limb(d, [sh_f, (44, 46 + bob), hands], 7, f))
    shade(c, arm_f, "robe_d", "robe", "robe_l")
    fist = mask(lambda d, f: disk(d, hands[0], hands[1], 3, f))
    shade(c, fist, "fur_d", "fur", "fur_l", 1)

    # outline everything drawn so far (4-neighbour)
    solid = c > 0
    edge = (shift(solid, 1, 0) | shift(solid, -1, 0) | shift(solid, 0, 1) | shift(solid, 0, -1)) & ~solid
    c[edge] = NAMES.index("line")

    # saber: hilt, then the blade with its glow (no outline: it is light)
    hilt = mask(lambda d, f: d.line([(hands[0] - 2, hands[1] + 3), (hands[0] + 4, hands[1] - 3)], fill=f, width=3))
    c[hilt] = NAMES.index("metal")
    tip = (77, 4 + bob)
    base = (hands[0] + 4, hands[1] - 4)
    glow = mask(lambda d, f: d.line([base, tip], fill=f, width=3 + 2 * hum))
    c[glow & ((c == 0) | (c == NAMES.index("line")))] = NAMES.index("glow")
    c[mask(lambda d, f: d.line([base, tip], fill=f, width=3))] = NAMES.index("glow_l")
    c[mask(lambda d, f: d.line([base, tip], fill=f, width=1))] = NAMES.index("core")
    return c




# ---- title: 5x7 glyphs, column-major, bit 0 at the top (FM1 Open font, GPL-3.0) ----------
FONT = {'M': [0x7f, 0x02, 0x0c, 0x02, 0x7f], 'O': [0x3e, 0x41, 0x41, 0x41, 0x3e],
        'N': [0x7f, 0x04, 0x08, 0x10, 0x7f], 'K': [0x7f, 0x08, 0x14, 0x22, 0x41],
        'E': [0x7f, 0x49, 0x49, 0x49, 0x41], 'Y': [0x07, 0x08, 0x70, 0x08, 0x07],
        'J': [0x20, 0x40, 0x41, 0x3f, 0x01], 'D': [0x7f, 0x41, 0x41, 0x22, 0x1c],
        'I': [0x00, 0x41, 0x7f, 0x41, 0x00], ' ': [0] * 5}
TITLE = "MONKEY JEDI"
SPRITE_K, TITLE_K = 2, 3                 # drawn scale on the screen (splash.c)
SPRITE_Y, TITLE_Y, CREDIT_Y = 4, 176, 220


def title(text):
    n = NAMES.index
    t = np.zeros((7 + 4, len(text) * 6 + 3), np.uint8)
    for i, ch in enumerate(text):
        for cx, bits in enumerate(FONT[ch]):
            for cy in range(7):
                if bits >> cy & 1:
                    t[2 + cy, 2 + i * 6 + cx] = n("robe_l") if cy < 4 else n("fur_l")   # two-tone
    solid = t > 0
    shadow = shift(solid, 1, 1) & ~solid
    edge = (shift(solid, 1, 0) | shift(solid, -1, 0) | shift(solid, 0, 1) | shift(solid, 0, -1)) & ~solid
    t[shadow] = n("belt")
    t[edge] = n("line")
    return t


def rle(a):
    px, out, i = a.ravel().tolist(), bytearray(), 0
    while i < len(px):
        j = i
        while j < len(px) and px[j] == px[i] and j - i < 16:
            j += 1
        out.append(((j - i - 1) << 4) | px[i])
        i = j
    return out


def rgb565(c):
    r, g, b = c
    return ((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3)


def rgb(a):
    out = np.zeros(a.shape + (3,), np.uint8)
    for i, name in enumerate(NAMES):
        if PAL[name]:
            out[a == i] = PAL[name]
    return out


def screen(c, t):
    s = np.zeros((240, 240), np.uint8)
    big = np.kron(c, np.ones((SPRITE_K, SPRITE_K), np.uint8))
    s[SPRITE_Y:SPRITE_Y + big.shape[0], (240 - big.shape[1]) // 2:][:, :big.shape[1]] = big
    tb = np.kron(t, np.ones((TITLE_K, TITLE_K), np.uint8))
    x = (240 - tb.shape[1]) // 2
    s[TITLE_Y:TITLE_Y + tb.shape[0], x:x + tb.shape[1]] = tb
    return s


def header(path):
    frames = [frame(t) for t in range(FRAMES)]
    t = title(TITLE)
    data, offs = bytearray(), []
    for c in frames:
        offs.append(len(data))
        data += rle(c)
    offs.append(len(data))
    trle = rle(t)
    cols = [PAL[n] or (0, 0, 0) for n in NAMES] + [(0, 0, 0)] * (16 - len(NAMES))
    arr = lambda b: ["    " + ", ".join(str(x) for x in b[k:k + 24]) + "," for k in range(0, len(b), 24)]
    L = ["/* generated by tools/gen_monkey_logo.py: the Monkey Jedi boot splash */", "#pragma once",
         "#include <stdint.h>",
         f"#define MJ_W {W}", f"#define MJ_H {H}", f"#define MJ_FRAMES {FRAMES}",
         f"#define MJ_K {SPRITE_K}", f"#define MJ_Y {SPRITE_Y}",
         f"#define MJ_T_W {t.shape[1]}", f"#define MJ_T_H {t.shape[0]}", f"#define MJ_T_K {TITLE_K}",
         f"#define MJ_T_Y {TITLE_Y}", f"#define MJ_CREDIT_Y {CREDIT_Y}",
         "static const uint16_t MJ_PAL[16] = {" + ", ".join(f"0x{rgb565(c):04X}" for c in cols) + "};",
         "static const uint16_t MJ_OFF[MJ_FRAMES + 1] = {" + ", ".join(map(str, offs)) + "};",
         f"static const uint8_t MJ_RLE[{len(data)}] = {{", *arr(data), "};",
         f"static const uint8_t MJ_T_RLE[{len(trle)}] = {{", *arr(trle), "};"]
    Path(path).write_text("\n".join(L) + "\n")
    print(f"logo: monkey jedi {W}x{H} x{FRAMES} frames {len(data)} B + title {len(trle)} B RLE -> {path}")


def preview(out):
    out = Path(out)
    out.mkdir(parents=True, exist_ok=True)
    t = title(TITLE)
    ims = [Image.fromarray(rgb(screen(frame(i), t))).resize((480, 480), Image.NEAREST) for i in range(FRAMES)]
    ims[0].save(out / "monkey-jedi-boot.png")
    ims[0].save(out / "monkey-jedi-boot.gif", save_all=True, append_images=ims[1:], duration=150, loop=0)
    print(f"logo: preview in {out}")


if __name__ == "__main__":
    if len(sys.argv) == 3 and sys.argv[1] == "--preview":
        preview(sys.argv[2])
    elif len(sys.argv) == 2:
        header(sys.argv[1])
    else:
        raise SystemExit(__doc__)
