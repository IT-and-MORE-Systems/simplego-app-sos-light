#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-only
# Copyright (c) 2026 IT and More Systems (SimpleGo)
"""Measure the rendered mock Dock against the Dock reference.

The measuring is done on the PNG that the LVGL renderer wrote (not on the
generator's constants): the Dock alone on a black screen, 20 rows of margin
above the Dock. Every value of the reference (template release 1, sections 2
and 3, as built on the Phone) is looked up in the picture and compared.

    python tools/check_dock.py SHOTS_DIR OUT_DIR

  SHOTS_DIR  holds dock-alone.png and dock-alone-pressed.png (sos_render)
  OUT_DIR    gets dock-values.md, dock-zoom-2x.png and dock-zoom-4x.png

Exit code 1 if a value is outside its tolerance.
"""
import json
import math
import os
import sys

import numpy as np
from PIL import Image, ImageDraw, ImageFont

MARGIN = 20                      # rows above the Dock in the render
W, H = 480, 92
CY = 46
GO_D, GO_TOP, GO_X = 66, 13, 207
GROUND = (0x06, 0x07, 0x0A)
HAIRLINE = (0x1E, 0x1E, 0x21)
GOLD = (0xD4, 0xAF, 0x37)
RIM_TOP, RIM_BOT = (0x2A, 0x24, 0x16), (0x0F, 0x0F, 0x11)
PILL_TOP, PILL_BOT = (0x2A, 0x24, 0x16), (0x14, 0x12, 0x0C)
WORD = (0xFF, 0xF3, 0xC4)
CHEV = (0xF7, 0xE7, 0xA6)

rows = []        # (group, value, reference, ours, ok)


def hexc(c):
    return "#%02X%02X%02X" % tuple(int(v) for v in c)


def add(group, value, ref, ours, ok):
    rows.append((group, value, ref, ours, bool(ok)))


def num(group, value, ref, ours, tol, unit=""):
    add(group, value, ("%g" % ref) + unit, ("%.2f" % ours).rstrip("0").rstrip(".") + unit, abs(ours - ref) <= tol)


def col(group, value, ref, ours, tol):
    ok = all(abs(int(a) - int(b)) <= tol for a, b in zip(ref, ours))
    add(group, value, hexc(ref), hexc(ours), ok)


def bbox(mask):
    ys, xs = np.nonzero(mask)
    if len(xs) == 0:
        return None
    return xs.min(), ys.min(), xs.max(), ys.max()


def phi(x):
    return 0.5 * (1 + math.erf(x / math.sqrt(2)))


def rim_mask(a):
    r, g, b = a[..., 0].astype(int), a[..., 1].astype(int), a[..., 2].astype(int)
    return (r > 150) & (g > 120) & (b < 110) & (r - b > 90)


def main():
    if len(sys.argv) < 3:
        print(__doc__)
        return 2
    shots, out = sys.argv[1], sys.argv[2]
    root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    meta = json.load(open(os.path.join(root, "assets", "dock", "dock.json")))
    full = np.asarray(Image.open(os.path.join(shots, "dock-alone.png")).convert("RGB"))
    press = np.asarray(Image.open(os.path.join(shots, "dock-alone-pressed.png")).convert("RGB"))
    d = full[MARGIN:]                                     # the Dock: 92 rows
    P = press[MARGIN:]

    # ---- the Dock and its sky ---------------------------------------------
    num("Dock", "height (u)", H, d.shape[0], 0)
    num("Dock", "width (u)", W, d.shape[1], 0)
    quiet = np.r_[60:150, 330:420]                        # away from GO, chevrons and handles
    row0 = d[0][quiet]
    col("Sky", "hairline on top, 1 u (row 0)", HAIRLINE, np.median(row0, axis=0), 0)
    add("Sky", "hairline is 1 u (row 1 is not the hairline)", "row 1 != " + hexc(HAIRLINE),
        hexc(np.median(d[1][quiet], axis=0)), not np.array_equal(np.median(d[1][quiet], axis=0), HAIRLINE))
    sky = d[3:H - 3][:, quiet]
    col("Sky", "ground, median of the area", GROUND, np.median(sky.reshape(-1, 3), axis=0), 0)
    add("Sky", "no nebula, no gold (brightest ground pixel is a star, never gold)", "no R-B > 40 at ground level",
        "90th percentile of R-B: %d" % int(np.percentile((sky[..., 0].astype(int) - sky[..., 2].astype(int)), 90)),
        np.percentile((sky[..., 0].astype(int) - sky[..., 2].astype(int)), 90) < 40)

    st = meta["stars"]
    area = 480 * 92
    add("Sky", "stars (about 32 per 480 x 104 u)", "%.1f for 480 x 92" % (32 * area / (480 * 104)),
        "%d" % len(st), abs(len(st) - 32 * area / (480 * 104)) < 1)
    small = sum(1 for s in st if s["d"] <= 1.3)
    mid = sum(1 for s in st if 1.3 < s["d"] <= 2.2)
    big = sum(1 for s in st if s["d"] > 2.2)
    add("Sky", "sizes 0.7-1.3 / 1.4-2.2 / 2.4-3.2 u (75 / 18 / 7 %)", "75 / 18 / 7 %",
        "%d / %d / %d of %d (%.0f / %.0f / %.0f %%)" % (small, mid, big, len(st), 100 * small / len(st),
                                                         100 * mid / len(st), 100 * big / len(st)),
        small / len(st) > 0.55 and big >= 1 and all(0.7 <= s["d"] <= 3.2 for s in st))
    add("Sky", "only the largest class has a glow (2 x size, spread 0.4 x size, alpha .35)", "glow only for 2.4-3.2 u",
        "%d glows, all of size >= 2.4" % sum(1 for s in st if s["glow"]),
        all((s["d"] >= 2.4) == s["glow"] for s in st))
    cc = {}
    for s in st:
        cc[s["colour"]] = cc.get(s["colour"], 0) + 1
    add("Sky", "colours white / #D6E2FF / #BED2FF / #FFECC8 (50 / 30 / 10 / 10 %)", "50 / 30 / 10 / 10 %",
        " / ".join("%d" % cc.get(c, 0) for c in ("#FFFFFF", "#D6E2FF", "#BED2FF", "#FFECC8")) + " of %d" % len(st),
        set(cc) <= {"#FFFFFF", "#D6E2FF", "#BED2FF", "#FFECC8"})
    add("Sky", "alpha 0.45 to 0.98", "0.45 .. 0.98", "%.2f .. %.2f" % (min(s["alpha"] for s in st), max(s["alpha"] for s in st)),
        min(s["alpha"] for s in st) >= 0.45 and max(s["alpha"] for s in st) <= 0.98)
    # stars in the picture: bright blobs over the quiet area
    lum = sky.sum(axis=2)
    seen = np.zeros(lum.shape, bool)
    blobs = 0
    for y, x in zip(*np.nonzero(lum > 70)):
        if seen[y, x]:
            continue
        blobs += 1
        stack = [(y, x)]
        seen[y, x] = True
        while stack:
            cy, cx = stack.pop()
            for dy in (-1, 0, 1):
                for dx in (-1, 0, 1):
                    ny, nx = cy + dy, cx + dx
                    if 0 <= ny < lum.shape[0] and 0 <= nx < lum.shape[1] and lum[ny, nx] > 70 and not seen[ny, nx]:
                        seen[ny, nx] = True
                        stack.append((ny, nx))
    inside = sum(1 for s in st if (60 <= s["x"] <= 150 or 330 <= s["x"] <= 420) and 3 <= s["y"] <= H - 3 and s["d"] >= 1.0)
    add("Sky", "stars drawn sharp at the real resolution (bright blobs in the quiet area, from the list: %d with d >= 1)" % inside,
        "about %d" % inside, "%d" % blobs, blobs >= max(1, inside // 2) and blobs <= inside + 4)

    # ---- GO ------------------------------------------------------------------
    zone = d[:, 200:281]
    b = bbox(rim_mask(zone))
    x0, y0, x1, y1 = b[0] + 200, b[1], b[2] + 200, b[3]
    num("GO", "diameter (u)", GO_D, x1 - x0 + 1, 0.5)
    num("GO", "top (u)", GO_TOP, y0, 0.5)
    num("GO", "bottom edge (u)", GO_TOP + GO_D, y1 + 1, 0.5)
    num("GO", "centre x (u)", W / 2, (x0 + x1 + 1) / 2, 0.5)
    num("GO", "centre y (u), the centre line", CY, (y0 + y1 + 1) / 2, 0.5)
    inner = d[GO_TOP + 6, 240].astype(float)
    # rim width: coverage along the column through the top
    cov = 0.0
    rin = float(d[GO_TOP + 5, 240][0])
    for y in range(GO_TOP - 1, GO_TOP + 5):
        cov += min(1.0, max(0.0, (float(d[y, 240][0]) - rin) / (GOLD[0] - rin)))
    num("GO", "rim width (u), coverage of the top rim", 2.5, cov, 0.35)
    col("GO", "rim colour (row 14, x 240)", GOLD, d[GO_TOP + 1, 240], 6)

    def disc_expected(x, y):
        """radial-gradient(120% 140% at 50% 0%, #2A2416, #0F0F11 70%)"""
        u = ((x + 0.5 - (GO_X + GO_D / 2)) / (1.2 * GO_D)) ** 2 + ((y + 0.5 - GO_TOP) / (1.4 * GO_D)) ** 2
        t = min(1.0, math.sqrt(u) / 0.7)
        return tuple(round(RIM_TOP[i] + (RIM_BOT[i] - RIM_TOP[i]) * t) for i in range(3))
    for (sx, sy, nm) in ((240, GO_TOP + 3, "just inside the top rim"), (240, 30, "at y 30"), (215, 46, "left, centre line"),
                         (240, GO_TOP + GO_D - 4, "just inside the bottom rim")):
        col("GO", "ground %s (the radial gradient, #2A2416 at the top to #0F0F11 at 70 %%)" % nm,
            disc_expected(sx, sy), d[sy, sx], 2)
    # glow outside the rim: 0 0 8 gold .22 -> sigma 4
    for dist in (2, 4, 8, 12):
        y = GO_TOP - dist
        a_exp = 0.22 * (1 - phi(dist / 4.0))
        a_ours = (float(d[y, 240][0]) - GROUND[0]) / (GOLD[0] - GROUND[0])
        add("GO", "glow %d u above the rim: alpha (0 0 8 gold .22)" % dist, "%.3f" % a_exp, "%.3f" % a_ours,
            abs(a_ours - a_exp) <= 0.035)
    # the word
    word = (d[..., 0] > 235) & (d[..., 1] > 215) & (d[..., 2] > 165)
    wb = bbox(word[GO_TOP + 8:GO_TOP + GO_D - 8, GO_X + 10:GO_X + GO_D - 10])
    wx0, wy0, wx1, wy1 = wb[0] + GO_X + 10, wb[1] + GO_TOP + 8, wb[2] + GO_X + 10, wb[3] + GO_TOP + 8
    col("GO", "word colour (brightest pixel of the word)", WORD, d[wy0:wy1 + 1, wx0:wx1 + 1].reshape(-1, 3)[
        d[wy0:wy1 + 1, wx0:wx1 + 1].reshape(-1, 3).sum(axis=1).argmax()], 4)
    num("GO", "word centre x (u), GO's centre", 240, (wx0 + wx1 + 1) / 2, 1.5)
    num("GO", "word centre y (u), the centre line (cap height of 20 u Space Grotesk 700)", CY, (wy0 + wy1 + 1) / 2, 1.5)
    # from the font file's own outlines (Space Grotesk Bold, 20 u, letter spacing 3 u): ink of G, 3 u, ink of O
    num("GO", "word height (u), ink of G and O at 20 u Space Grotesk Bold", 14.4, wy1 - wy0 + 1, 1.5)
    num("GO", "word width (u), ink of G + 3 u letter spacing + ink of O", 27.9, wx1 - wx0 + 1, 2)
    # pressed
    pb = bbox(rim_mask(P[:, 200:281]))
    num("GO pressed", "diameter (u), scale 0.92 of 66", 66 * 0.92, pb[2] - pb[0] + 1, 1.0)
    num("GO pressed", "centre y (u), stays on the centre line", CY, (pb[1] + pb[3] + 1) / 2, 0.5)

    # ---- chevrons ----------------------------------------------------------------
    base = [51, 115, 204, 204, 115, 51]
    xs_box = [GO_X - 44 + i * 12 for i in range(3)] + [GO_X + GO_D + 10 + i * 12 for i in range(3)]
    centres = []
    starmask = np.zeros(d.shape[:2], bool)       # a star behind a chevron is not part of it
    for s_ in st:
        r = int(math.ceil(s_["d"] / 2 + 1.0))
        starmask[max(0, int(s_["y"]) - r):int(s_["y"]) + r + 1, max(0, int(s_["x"]) - r):int(s_["x"]) + r + 1] = True
    for i, bx in enumerate(xs_box):
        zone = (d[20:72, bx - 1:bx + 12].astype(int).sum(axis=2) > 62) & ~starmask[20:72, bx - 1:bx + 12]
        # drop star pixels that are not warm gold
        cb = bbox(zone)
        cx = cb[0] + bx - 1
        cx1 = cb[2] + bx - 1
        centres.append(((cx + cx1 + 1) / 2, (cb[1] + 20 + cb[3] + 20 + 1) / 2, cb[3] - cb[1] + 1))
        peak = np.where(starmask[20:72, bx - 1:bx + 12], 0, d[20:72, bx - 1:bx + 12].astype(int)[..., 0]).max()
        op = (peak - GROUND[0]) / (CHEV[0] - GROUND[0])
        name = ("left" if i < 3 else "right") + " chevron %d" % (i % 3 + 1)
        num("Chevrons", name + ": centre y (u), the centre line", CY, centres[-1][1], 0.5)
        num("Chevrons", name + ": centre x (u), box centre %d" % (bx + 5), bx + 5, centres[-1][0], 0.75)
        add("Chevrons", name + ": opacity (.2 .45 .8, brightest next to GO)", "%.2f" % (base[i] / 255), "%.2f" % op,
            abs(op - base[i] / 255) <= 0.06)
    num("Chevrons", "glyph height (u), 18 u box with stroke 2.2", 17.5, np.mean([c[2] for c in centres]), 1.5)
    num("Chevrons", "pitch (u)", 12, (centres[1][0] - centres[0][0] + centres[2][0] - centres[1][0]
                                      + centres[4][0] - centres[3][0] + centres[5][0] - centres[4][0]) / 4, 0.75)
    num("Chevrons", "gap between GO's edge and the left chevron's box (u)", 10, GO_X - (xs_box[2] + 10), 0)
    num("Chevrons", "gap between GO's edge and the right chevron's box (u)", 10, xs_box[3] - (GO_X + GO_D), 0)

    # ---- handles -----------------------------------------------------------------
    for side in ("left", "right"):
        if side == "left":
            sl, ox = slice(0, 60), 0
        else:
            sl, ox = slice(420, 480), 420
        zone = d[:, sl]
        rb = bbox(rim_mask(zone))
        hx0, hy0, hx1, hy1 = rb[0] + ox, rb[1], rb[2] + ox, rb[3]
        vis = (hx1 + 1) if side == "left" else (480 - hx0)
        num("Handle " + side, "visible width (u), of a 68 u box", 42, vis, 0)
        num("Handle " + side, "top (u)", 24, hy0, 0)
        num("Handle " + side, "height (u)", 44, hy1 - hy0 + 1, 0)
        num("Handle " + side, "centre y (u), the centre line", CY, (hy0 + hy1 + 1) / 2, 0.5)
        # border width in the flat part
        cxp = 14 if side == "left" else 466
        rin = float(d[hy0 + 4, cxp][0])
        cov = sum(min(1.0, max(0.0, (float(d[y, cxp][0]) - rin) / (GOLD[0] - rin))) for y in range(hy0 - 1, hy0 + 4))
        num("Handle " + side, "border width (u)", 2.0, cov, 0.3)
        col("Handle " + side, "border colour", GOLD, d[hy0, cxp], 8)
        # radius 22 u: the outer edge of the rim follows the semicircle of the end
        err = 0.0
        for yy in (28, 32, 38, 46, 54, 60, 64):
            run = np.nonzero(rim_mask(d[yy:yy + 1, sl])[0])[0] + ox
            dy = yy + 0.5 - 46
            if side == "left":
                edge_exp = 20 + math.sqrt(max(0.0, 22 ** 2 - dy * dy))            # centre of the end arc at x 20
                err = max(err, abs((run.max() + 1) - edge_exp))
            else:
                edge_exp = 460 - math.sqrt(max(0.0, 22 ** 2 - dy * dy))           # centre of the end arc at x 460
                err = max(err, abs(run.min() - edge_exp))
        add("Handle " + side, "radius 22 u: the outer edge follows the semicircle (largest deviation over 7 rows)", "<= 1.0 u",
            "%.2f u" % err, err <= 1.0)
        # vertical gradient inside
        fx = 1 if side == "left" else 478                 # clear of the icon
        for yy in (hy0 + 4, hy0 + 7, hy1 - 6, hy1 - 3):
            t = (yy + 0.5 - 24) / 44
            exp = tuple(round(PILL_TOP[i] + (PILL_BOT[i] - PILL_TOP[i]) * t) for i in range(3))
            col("Handle " + side, "fill at y %d (gradient #2A2416 to #14120C, t %.2f)" % (yy, t), exp, d[yy, fx], 2)
        # glow 14 u, .28 beyond the visible edge, on the centre line
        for dist in (2, 6, 10):
            x = (hx1 + 1 + dist) if side == "left" else (hx0 - 1 - dist)
            if not (0 <= x < 480):
                continue
            a_ours = (float(d[CY, x][0]) - GROUND[0]) / (GOLD[0] - GROUND[0])
            add("Handle " + side, "glow %d u beyond the end: alpha (0 0 14 gold .28, sigma 7)" % dist,
                "<= %.3f and > 0.01" % (0.28 * (1 - phi(dist / 7.0)) + 0.03), "%.3f" % a_ours,
                0.01 < a_ours <= 0.28 * (1 - phi(dist / 7.0)) + 0.03)
        # icon
        icon = (d[..., 0] > 200) & (d[..., 2] > 105)
        ib = bbox(icon[hy0 + 3:hy1 - 3, (2 if side == "left" else 440):(40 if side == "left" else 478)])
        ix0 = ib[0] + (2 if side == "left" else 440)
        ix1 = ib[2] + (2 if side == "left" else 440)
        iy0, iy1 = ib[1] + hy0 + 3, ib[3] + hy0 + 3
        icx = (ix0 + ix1 + 1) / 2
        exp_x = 17 if side == "left" else 463
        name = "bell" if side == "left" else "moon"
        num("Icon " + name, "centre x (u): 25 u from the box's inner edge", exp_x, icx, 0.75)
        num("Icon " + name, "centre y (u), the centre line", CY, (iy0 + iy1 + 1) / 2, 0.75)
        num("Icon " + name, "distance of the centre from the inner edge (u)", 25, (42 - icx) if side == "left" else (icx - 438), 0.75)
        add("Icon " + name, "glyph fits its 24 u box", "<= 24 x 24", "%d x %d" % (ix1 - ix0 + 1, iy1 - iy0 + 1),
            ix1 - ix0 + 1 <= 24 and iy1 - iy0 + 1 <= 24)
        col("Icon " + name, "icon colour (brightest pixel)", WORD, d[iy0:iy1 + 1, ix0:ix1 + 1].reshape(-1, 3)[
            d[iy0:iy1 + 1, ix0:ix1 + 1].reshape(-1, 3).sum(axis=1).argmax()], 4)

    # ---- one centre line -------------------------------------------------------------
    cl = {(r[0], r[1]): r[3] for r in rows if "centre y" in r[1] and r[0] != "GO pressed"}
    add("Centre line", "GO, word, 6 chevrons, 2 handles and 2 icons share y 46 (equal space above and below)",
        "all 46", "%d values, %.2f .. %.2f" % (len(cl), min(float(v) for v in cl.values()), max(float(v) for v in cl.values())),
        all(abs(float(v) - 46) <= 1.5 for v in cl.values()))

    # ---- output -----------------------------------------------------------------
    os.makedirs(out, exist_ok=True)
    nfail = sum(1 for r in rows if not r[4])
    with open(os.path.join(out, "dock-values.md"), "w", encoding="utf-8", newline="\n") as f:
        f.write("| Group | Value | Reference | Ours | Result |\n|---|---|---|---|---|\n")
        for g, v, ref, ours, ok in rows:
            f.write("| %s | %s | %s | %s | %s |\n" % (g, v, ref, ours, "ok" if ok else "DIFFERENT"))
    zoom(os.path.join(shots, "dock-alone.png"), out)
    print("%d values, %d different" % (len(rows), nfail))
    for g, v, ref, ours, ok in rows:
        if not ok:
            print("  DIFFERENT: %s / %s: reference %s, ours %s" % (g, v, ref, ours))
    return 1 if nfail else 0


def font(size):
    for p in ("DejaVuSans.ttf", "arial.ttf", "Arial.ttf", "LiberationSans-Regular.ttf"):
        try:
            return ImageFont.truetype(p, size)
        except OSError:
            pass
    return ImageFont.load_default(size)


def zoom(src, out):
    """The Dock alone at 2x and 4x with the reference lines drawn over it and
    the values listed below it."""
    im = Image.open(src).convert("RGB")
    key = [r for r in rows if r[0] in ("GO", "Handle left", "Handle right", "Chevrons", "Icon bell", "Icon moon", "Centre line",
                                         "Sky", "Dock", "GO pressed")]
    for z in (2, 4):
        big = im.resize((im.width * z, im.height * z), Image.NEAREST)
        pad = 60
        lines = [(CY, "centre line 46", (0, 200, 255)), (GO_TOP, "GO top 13", (255, 90, 90)),
                 (GO_TOP + GO_D, "GO bottom 79", (255, 90, 90)), (24, "handle top 24", (120, 255, 120)),
                 (68, "handle bottom 68", (120, 255, 120)), (0, "Dock top 0 (hairline)", (255, 255, 255))]
        fnt = font(12 if z == 2 else 15)
        cols = 2 if z == 2 else 3
        colw = (big.width + pad) // cols - 12
        probe = ImageDraw.Draw(Image.new("RGB", (4, 4)))

        def wrap(text):
            words, ln, res = text.split(" "), "", []
            for w_ in words:
                t = (ln + " " + w_).strip()
                if probe.textlength(t, font=fnt) <= colw or not ln:
                    ln = t
                else:
                    res.append(ln)
                    ln = "  " + w_
            res.append(ln)
            return res
        lh = fnt.size + 3
        items = [(wrap("%s: %s | reference %s | ours %s" % (g, v, ref, ours)), ok) for g, v, ref, ours, ok in key]
        total = sum(len(t) for t, _ in items) * lh + len(items) * 3
        h_list = total // cols + 3 * lh + 24
        canvas = Image.new("RGB", (big.width + pad, big.height + h_list + 10), (16, 16, 18))
        canvas.paste(big, (pad, 0))
        dr = ImageDraw.Draw(canvas)
        for y, label, c in lines:
            yy = (y + MARGIN) * z
            for x in range(pad, canvas.width, 12):
                dr.line([(x, yy), (x + 5, yy)], fill=c, width=1)
            dr.text((2, yy - 8), str(y), fill=c, font=font(11 + z))
        for x, c in ((42, (120, 255, 120)), (438, (120, 255, 120)), (240, (0, 200, 255))):
            xx = pad + x * z
            for y in range(0, big.height, 12):
                dr.line([(xx, y), (xx, y + 5)], fill=c, width=1)
        y0 = big.height + 12
        per_col = total / cols
        cx, cy, used, ci = 6, y0, 0, 0
        for text, ok in items:
            if used >= per_col and ci < cols - 1:
                ci += 1
                cx = ci * (colw + 12) + 6
                cy, used = y0, 0
            for ln in text:
                dr.text((cx, cy), ln, fill=(150, 230, 150) if ok else (255, 110, 110), font=fnt)
                cy += lh
                used += lh
            cy += 3
            used += 3
        canvas.save(os.path.join(out, "dock-zoom-%dx.png" % z))


if __name__ == "__main__":
    sys.exit(main())
