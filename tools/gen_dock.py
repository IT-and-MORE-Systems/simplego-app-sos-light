#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-only
# Copyright (c) 2026 IT and More Systems (SimpleGo)
"""Draw the picture of the Phone's Dock for the PC screenshots (a MOCK of the
host part, see ui/sos_dock_mock.h).

The values are the ones of the Dock reference (template release 1, sections
2 and 3, as built on the Phone); every number below carries its source:

  sky      ground #06070A, no nebula, no gold, about 32 stars per 480 x 104 u,
           sizes 75 % 0.7-1.3 u / 18 % 1.4-2.2 u / 7 % 2.4-3.2 u (the last with
           a glow of 2 x size, spread 0.4 x size, alpha .35), colours white 50 %,
           #D6E2FF 30 %, #BED2FF 10 %, #FFECC8 10 %, alpha .45-.98; one fixed
           seeded field; hairline 1 u #1E1E21 on top; height 92 u
  GO       66 u, rim 2.5 u #D4AF37, ground radial-gradient(120% 140% at 50% 0%,
           #2A2416, #0F0F11 70%), glow 0 0 8 rgba(212,175,55,.22), word "GO"
           Space Grotesk 700 20 u, letter spacing 3 u, #FFF3C4, glow
           0 0 6 rgba(212,175,55,.45); centre 46 u
  chevrons 10 x 18 u glyph, stroke 2.2, #F7E7A6, drop-shadow 0 0 4 gold .7;
           three each side, 12 u apart, 10 u from GO, centre 46 u
  handles  box 68 x 44 u, 42 u visible, top 24 u, radius 22 u, border 2 u gold,
           fill #2A2416 to #14120C (vertical), glow 14 u gold .28; icon glyph
           24 u box, centred by its drawn shape, 25 u from the box's inner edge,
           #FFF3C4 with a soft gold glow; bell left, moon right

CSS blur radius b is drawn as a Gaussian with sigma b / 2.

    python tools/gen_dock.py FONT_DIR        (FONT_DIR holds SpaceGrotesk-Bold.ttf)

Output: assets/dock/*.png and assets/dock/dock.json (the layout and the stars).
"""
import json
import math
import os
import random
import re
import sys

import numpy as np
from PIL import Image, ImageChops, ImageDraw, ImageFilter, ImageFont

SS = 8

GOLD = (0xD4, 0xAF, 0x37)
GOLD_LIGHT = (0xFF, 0xF3, 0xC4)
GOLD_SOFT = (0xEA, 0xCB, 0x6B)
CHEV = (0xF7, 0xE7, 0xA6)
DISC_TOP = (0x2A, 0x24, 0x16)
SHEET = (0x0F, 0x0F, 0x11)
PILL_TOP = (0x2A, 0x24, 0x16)
PILL_BOT = (0x14, 0x12, 0x0C)
GROUND = (0x06, 0x07, 0x0A)
HAIRLINE = (0x1E, 0x1E, 0x21)

W, H = 480, 92
CY = 46                      # the Dock's centre line
GO_D = 66
GO_TOP = 13
GO_HOME_X = (W - GO_D) // 2  # 207
GO_M = 24                    # glow margin of the GO image
CHEV_M = 6
H_W, H_H, H_VIS, H_TOP, H_R = 68, 44, 42, 24, 22
H_M = 20                     # glow margin of the handle images
IC_REST = 25
STAR_SEED = 20261220

ICONS = {
    "moon": ["M19.5 14.5A8 8 0 019.5 4.5a8 8 0 1010 10z"],
    "bell": ["M6 16.5V11a6 6 0 0112 0v5.5l1.5 2h-15z", "M10 20.5a2 2 0 004 0"],
}


# ---- helpers ---------------------------------------------------------------

def blur(m, sigma):
    return m.filter(ImageFilter.GaussianBlur(sigma)) if sigma > 0 else m


def down(m, w, h=None):
    return m.resize((w, h or w), Image.BOX)


def layer(rgb, alpha):
    im = Image.new("RGBA", alpha.size, rgb + (255,))
    im.putalpha(alpha)
    return im


def scale_alpha(m, f):
    return m.point(lambda v: int(round(v * f)))


def over(dst, src):
    return Image.alpha_composite(dst, src)


def ellipse_mask(w, h, cx, cy, r):
    m = Image.new("L", (w * SS, h * SS), 0)
    ImageDraw.Draw(m).ellipse([(cx - r) * SS, (cy - r) * SS, (cx + r) * SS, (cy + r) * SS], fill=255)
    return m


def rrect_mask(w, h, x, y, bw, bh, r):
    m = Image.new("L", (w * SS, h * SS), 0)
    ImageDraw.Draw(m).rounded_rectangle([x * SS, y * SS, (x + bw) * SS - 1, (y + bh) * SS - 1], radius=r * SS, fill=255)
    return m


# ---- SVG paths (the commands the two icons use) ------------------------------

def arc_points(x1, y1, rx, ry, fa, fs, x2, y2):
    dx, dy = (x1 - x2) / 2, (y1 - y2) / 2
    lam = (dx * dx) / (rx * rx) + (dy * dy) / (ry * ry)
    if lam > 1:
        rx, ry = rx * math.sqrt(lam), ry * math.sqrt(lam)
    num = rx * rx * ry * ry - rx * rx * dy * dy - ry * ry * dx * dx
    den = rx * rx * dy * dy + ry * ry * dx * dx
    co = math.sqrt(max(0.0, num / den)) if den else 0.0
    if fa == fs:
        co = -co
    cxp, cyp = co * rx * dy / ry, -co * ry * dx / rx
    cx, cy = cxp + (x1 + x2) / 2, cyp + (y1 + y2) / 2

    def ang(ux, uy, vx, vy):
        return math.atan2(ux * vy - uy * vx, ux * vx + uy * vy)
    t1 = ang(1, 0, (dx - cxp) / rx, (dy - cyp) / ry)
    dt = ang((dx - cxp) / rx, (dy - cyp) / ry, (-dx - cxp) / rx, (-dy - cyp) / ry)
    if not fs and dt > 0:
        dt -= 2 * math.pi
    elif fs and dt < 0:
        dt += 2 * math.pi
    n = max(8, int(abs(dt) / (math.pi / 64)))
    return [(cx + rx * math.cos(t1 + dt * i / n), cy + ry * math.sin(t1 + dt * i / n)) for i in range(1, n + 1)]


def path_points(d):
    """One path to a list of (points, closed). Handles M m L l H h V v A a Z z,
    including arc flags written without separators ("a8 8 0 019.5 4.5")."""
    pos = 0
    out, cur = [], None
    x = y = sx = sy = 0.0
    cmd = None

    def number():
        nonlocal pos
        m = re.compile(r"\s*,?\s*(-?(?:\d+\.?\d*|\.\d+))").match(d, pos)
        pos = m.end()
        return float(m.group(1))

    def flag():
        nonlocal pos
        m = re.compile(r"\s*,?\s*([01])").match(d, pos)
        pos = m.end()
        return int(m.group(1))

    while True:
        m = re.compile(r"\s*([A-Za-z])").match(d, pos)
        if m:
            cmd = m.group(1)
            pos = m.end()
            if cmd in "Zz":
                if cur:
                    out.append((cur, True))
                cur, x, y = None, sx, sy
                continue
        elif not re.compile(r"\s*,?\s*-?[\d.]").match(d, pos):
            break
        rel = cmd.islower()
        c = cmd.upper()
        if c == "M":
            nx, ny = number(), number()
            nx, ny = (x + nx, y + ny) if rel else (nx, ny)
            if cur:
                out.append((cur, False))
            cur = [(nx, ny)]
            x, y, sx, sy = nx, ny, nx, ny
            cmd = "l" if rel else "L"
        elif c == "L":
            nx, ny = number(), number()
            x, y = (x + nx, y + ny) if rel else (nx, ny)
            cur.append((x, y))
        elif c == "H":
            nx = number()
            x = x + nx if rel else nx
            cur.append((x, y))
        elif c == "V":
            ny = number()
            y = y + ny if rel else ny
            cur.append((x, y))
        elif c == "A":
            rx, ry, _phi = number(), number(), number()
            fa, fs = flag(), flag()
            nx, ny = number(), number()
            if rel:
                nx, ny = x + nx, y + ny
            cur.extend(arc_points(x, y, rx, ry, fa, fs, nx, ny))
            x, y = nx, ny
        else:
            raise ValueError("path command " + cmd)
    if cur:
        out.append((cur, False))
    return out


def stroke_mask(size_w, size_h, polys, ox, oy, width):
    """Alpha mask (SS x) of stroked polylines with round joints and caps."""
    m = Image.new("L", (size_w * SS, size_h * SS), 0)
    dr = ImageDraw.Draw(m)
    hw = width * SS / 2
    for pts, closed in polys:
        q = [((ox + px) * SS, (oy + py) * SS) for px, py in pts]
        if closed and q[0] != q[-1]:
            q = q + [q[0]]
        for (x1, y1), (x2, y2) in zip(q, q[1:]):
            dx, dy = x2 - x1, y2 - y1
            ln = math.hypot(dx, dy)
            if ln < 1e-9:
                continue
            nx, ny = -dy / ln * hw, dx / ln * hw
            dr.polygon([(x1 + nx, y1 + ny), (x2 + nx, y2 + ny), (x2 - nx, y2 - ny), (x1 - nx, y1 - ny)], fill=255)
        for x1, y1 in q:
            dr.ellipse([x1 - hw, y1 - hw, x1 + hw, y1 + hw], fill=255)
    return m


# ---- the sky -----------------------------------------------------------------

def sky(stars_out):
    rnd = random.Random(STAR_SEED)
    img = Image.new("RGBA", (W, H), GROUND + (255,))
    n = int(round(W * H * 32 / (480 * 104)))
    palette = [(0xFF, 0xFF, 0xFF), (0xD6, 0xE2, 0xFF), (0xBE, 0xD2, 0xFF), (0xFF, 0xEC, 0xC8)]
    for _ in range(n):
        c = rnd.random()
        glow = False
        if c < 0.75:
            d = rnd.uniform(0.7, 1.3)
        elif c < 0.93:
            d = rnd.uniform(1.4, 2.2)
        else:
            d = rnd.uniform(2.4, 3.2)
            glow = True
        x = rnd.uniform(-6, W + 6)
        y = rnd.uniform(-4, H + 4)
        a = rnd.uniform(0.45, 0.98)
        t = rnd.random()
        col = palette[0 if t < 0.5 else 1 if t < 0.8 else 2 if t < 0.9 else 3]
        stars_out.append({"x": round(x, 2), "y": round(y, 2), "d": round(d, 2), "alpha": round(a, 2),
                          "colour": "#%02X%02X%02X" % col, "glow": glow})
        if glow:
            g = ellipse_mask(W, H, x, y, d / 2 + 0.4 * d)
            g = blur(down(g, W, H), d)                     # blur 2 x size: sigma = size
            img = over(img, layer(col, scale_alpha(g, 0.35)))
        disc = down(ellipse_mask(W, H, x, y, d / 2), W, H)
        img = over(img, layer(col, scale_alpha(disc, a)))
    img.paste(HAIRLINE + (255,), (0, 0, W, 1))             # hairline 1 u on top
    return img


# ---- GO ---------------------------------------------------------------------

def go_image(font_dir):
    size = GO_D + 2 * GO_M
    c = size / 2
    img = Image.new("RGBA", (size, size), (0, 0, 0, 0))
    # glow 0 0 8 .22
    sh = down(blur(ellipse_mask(size, size, c, c, GO_D / 2), 8 / 2 * SS), size)
    img = over(img, layer(GOLD, scale_alpha(sh, 0.22)))
    # ground: radial-gradient(120% 140% at 50% 0%, #2A2416, #0F0F11 70%)
    ys, xs = np.mgrid[0:size, 0:size].astype(np.float64)
    x0, y0 = c - GO_D / 2, c - GO_D / 2
    u = ((xs + 0.5 - (x0 + GO_D / 2)) / (1.2 * GO_D)) ** 2 + ((ys + 0.5 - y0) / (1.4 * GO_D)) ** 2
    t = np.minimum(1.0, np.sqrt(u) / 0.7)[..., None]
    rgb = np.array(DISC_TOP) + (np.array(SHEET) - np.array(DISC_TOP)) * t
    grad = Image.fromarray(np.round(rgb).astype(np.uint8), "RGB").convert("RGBA")
    disc = down(ellipse_mask(size, size, c, c, GO_D / 2), size)
    grad.putalpha(disc)
    img = over(img, grad)
    # rim 2.5 u
    ring = ImageChops.subtract(ellipse_mask(size, size, c, c, GO_D / 2), ellipse_mask(size, size, c, c, GO_D / 2 - 2.5))
    img = over(img, layer(GOLD, down(ring, size)))
    # the word: Space Grotesk 700 20 u, letter spacing 3 u, padding-left 3 u
    w, h = 80, 64
    font = ImageFont.truetype(os.path.join(font_dir, "SpaceGrotesk-Bold.ttf"), 20 * SS)
    tm = Image.new("L", (w * SS, h * SS), 0)
    dr = ImageDraw.Draw(tm)
    wg, wo = dr.textlength("G", font=font), dr.textlength("O", font=font)
    total = 3 * SS + wg + 3 * SS + wo + 3 * SS
    asc, desc = font.getmetrics()
    xt = w * SS / 2 - total / 2 + 3 * SS
    yt = h * SS / 2 - (asc + desc) / 2
    dr.text((xt, yt), "G", font=font, fill=255)
    dr.text((xt + wg + 3 * SS, yt), "O", font=font, fill=255)
    tmask = tm.resize((w, h), Image.BOX)
    lab = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    lab = over(lab, layer(GOLD, scale_alpha(blur(tmask, 3), 0.45)))    # 0 0 6 .45
    lab = over(lab, layer(GOLD_LIGHT, tmask))
    full = Image.new("RGBA", (size, size), (0, 0, 0, 0))
    full.paste(lab, (int(c - w / 2), int(c - h / 2)))
    return over(img, full)


# ---- chevrons ---------------------------------------------------------------

def chevron(right):
    w, h = 10 + 2 * CHEV_M, 18 + 2 * CHEV_M
    pts = [(2, 2), (8, 9), (2, 16)] if right else [(8, 2), (2, 9), (8, 16)]
    s = max(w, h)
    m = stroke_mask(s, s, [(pts, False)], CHEV_M, CHEV_M, 2.2)
    m = down(m, s).crop((0, 0, w, h))
    img = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    img = over(img, layer(GOLD, scale_alpha(blur(m, 2), 0.7)))          # 0 0 4 .7
    return over(img, layer(CHEV, m))


# ---- handles ----------------------------------------------------------------

def icon_layer(name, size, cx, cy):
    """The glyph of a 24 u box, centred by its drawn shape on (cx, cy), with
    its soft gold glow, as an RGBA layer of the image size."""
    polys = []
    for d in ICONS[name]:
        polys.extend(path_points(d))
    m = stroke_mask(40, 40, polys, 8, 8, 2.0)
    bb = m.getbbox()
    W2 = 40 * SS
    m = ImageChops.offset(m, round(W2 / 2 - (bb[0] + bb[2]) / 2), round(W2 / 2 - (bb[1] + bb[3]) / 2))
    m = down(m, 40)
    out = Image.new("RGBA", (40, 40), (0, 0, 0, 0))
    out = over(out, layer(GOLD_SOFT, scale_alpha(blur(m, 2.5), 0.85)))
    out = over(out, layer(GOLD_LIGHT, m))
    full = Image.new("RGBA", size, (0, 0, 0, 0))
    full.paste(out, (int(round(cx - 20)), int(round(cy - 20))))
    return full


def handle(left):
    w, h = H_W + 2 * H_M, H_H + 2 * H_M
    img = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    outer = rrect_mask(w, h, H_M, H_M, H_W, H_H, H_R)
    img = over(img, layer(GOLD, scale_alpha(down(blur(outer, 14 / 2 * SS), w, h), 0.28)))   # 0 0 14 .28
    # fill: vertical gradient #2A2416 -> #14120C over the box
    ys = np.clip((np.arange(h) + 0.5 - H_M) / H_H, 0, 1)[:, None, None]
    rgb = np.array(PILL_TOP) + (np.array(PILL_BOT) - np.array(PILL_TOP)) * ys
    rgb = np.broadcast_to(rgb, (h, w, 3))
    fill = Image.fromarray(np.round(rgb).astype(np.uint8), "RGB").convert("RGBA")
    fill.putalpha(down(outer, w, h))
    img = over(img, fill)
    inner = rrect_mask(w, h, H_M + 2, H_M + 2, H_W - 4, H_H - 4, H_R - 2)
    img = over(img, layer(GOLD, down(ImageChops.subtract(outer, inner), w, h)))             # border 2 u
    icx = H_M + (H_W - IC_REST if left else IC_REST)
    return over(img, icon_layer("bell" if left else "moon", (w, h), icx, H_M + H_H / 2))


def main():
    if len(sys.argv) < 2:
        print(__doc__)
        return 2
    font_dir = sys.argv[1]
    root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    out = os.path.join(root, "assets", "dock")
    os.makedirs(out, exist_ok=True)
    stars = []
    sky_img = sky(stars)
    sky_img.convert("RGB").save(os.path.join(out, "sky.png"))
    go_image(font_dir).save(os.path.join(out, "go.png"))
    chevron(False).save(os.path.join(out, "chev_l.png"))
    chevron(True).save(os.path.join(out, "chev_r.png"))
    handle(True).save(os.path.join(out, "handle_l.png"))
    handle(False).save(os.path.join(out, "handle_r.png"))
    meta = {
        "size": [W, H], "centre_line": CY, "seed": STAR_SEED,
        "go": {"d": GO_D, "top": GO_TOP, "home_x": GO_HOME_X, "margin": GO_M},
        "chevron": {"margin": CHEV_M, "top": CY - 9, "opa": [51, 115, 204, 204, 115, 51]},
        "handle": {"w": H_W, "h": H_H, "visible": H_VIS, "top": H_TOP, "radius": H_R, "margin": H_M, "icon_rest": IC_REST},
        "stars": stars,
    }
    with open(os.path.join(out, "dock.json"), "w", newline="\n") as f:
        json.dump(meta, f, indent=1)
        f.write("\n")
    print("wrote", len(stars), "stars and 6 images")
    return 0


if __name__ == "__main__":
    sys.exit(main())
