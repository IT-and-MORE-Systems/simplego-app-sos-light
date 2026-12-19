#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-only
# Copyright (c) 2026 IT and More Systems (SimpleGo)
"""Draw the App's small icons as alpha masks (white with alpha), supersampled.
The App tints them at run time. Output: assets/icons/*.png

    python tools/gen_icons.py
"""
import os
import sys

import numpy as np
from PIL import Image

SS = 8


def canvas(n):
    ys, xs = np.mgrid[0:n * SS, 0:n * SS].astype(np.float64)
    return (xs + 0.5) / SS, (ys + 0.5) / SS


def seg_dist(x, y, a, b):
    ax, ay = a
    bx, by = b
    vx, vy = bx - ax, by - ay
    t = np.clip(((x - ax) * vx + (y - ay) * vy) / (vx * vx + vy * vy + 1e-12), 0, 1)
    return np.hypot(x - (ax + t * vx), y - (ay + t * vy))


def stroke(x, y, pts, width, closed=False):
    d = np.full(x.shape, 1e9)
    segs = list(zip(pts[:-1], pts[1:]))
    if closed:
        segs.append((pts[-1], pts[0]))
    for a, b in segs:
        d = np.minimum(d, seg_dist(x, y, a, b))
    return d <= width / 2.0


def bezier(p0, p1, p2, n=48):
    t = np.linspace(0, 1, n)[:, None]
    p0, p1, p2 = map(np.array, (p0, p1, p2))
    return [tuple(p) for p in ((1 - t) ** 2 * p0 + 2 * (1 - t) * t * p1 + t ** 2 * p2)]


def finish(mask, n):
    a = mask.reshape(n, SS, n, SS).mean(axis=(1, 3))
    out = np.zeros((n, n, 4), np.uint8)
    out[..., :3] = 255
    out[..., 3] = (np.clip(a, 0, 1) * 255 + 0.5).astype(np.uint8)
    return out


def chevron_down():
    n = 24
    x, y = canvas(n)
    return n, stroke(x, y, [(5, 8.5), (12, 15.5), (19, 8.5)], 2.4) | \
        (np.hypot(x - 5, y - 8.5) <= 1.2) | (np.hypot(x - 19, y - 8.5) <= 1.2)


def chevron_right():
    n = 24
    x, y = canvas(n)
    return n, stroke(x, y, [(8.5, 5), (15.5, 12), (8.5, 19)], 2.4) | \
        (np.hypot(x - 8.5, y - 5) <= 1.2) | (np.hypot(x - 8.5, y - 19) <= 1.2)


def check():
    n = 24
    x, y = canvas(n)
    return n, stroke(x, y, [(4.5, 12.5), (9.5, 17.5), (19.5, 6.5)], 2.6) | \
        (np.hypot(x - 4.5, y - 12.5) <= 1.3) | (np.hypot(x - 19.5, y - 6.5) <= 1.3)


def sun():
    n = 32
    x, y = canvas(n)
    c = 16.0
    m = np.abs(np.hypot(x - c, y - c) - 5.6) <= 0.95
    for k in range(8):
        a = k * np.pi / 4
        p0 = (c + 9.0 * np.cos(a), c + 9.0 * np.sin(a))
        p1 = (c + 12.6 * np.cos(a), c + 12.6 * np.sin(a))
        m |= stroke(x, y, [p0, p1], 1.9)
        m |= np.hypot(x - p0[0], y - p0[1]) <= 0.95
        m |= np.hypot(x - p1[0], y - p1[1]) <= 0.95
    return n, m


def leaf():
    n = 32
    x, y = canvas(n)
    base, tip = (6.0, 26.0), (26.0, 6.0)
    e1 = bezier(base, (5.0, 7.0), tip)
    e2 = bezier(base, (25.0, 27.0), tip)
    m = stroke(x, y, e1 + e2[::-1], 1.9, closed=True)
    m |= stroke(x, y, [(3.5, 28.5), (16.5, 15.5)], 1.9)          # stalk and midrib
    m |= np.hypot(x - 3.5, y - 28.5) <= 0.95
    return n, m


def bell():
    n = 32
    x, y = canvas(n)
    pts = []
    for yy in np.linspace(8.0, 22.0, 20):
        hw = 2.6 + 8.2 * ((yy - 8.0) / 14.0) ** 0.75
        pts.append((16 - hw, yy))
    left = pts
    right = [(32 - px, py) for px, py in pts][::-1]
    outline = left + [(5.5, 24.0), (26.5, 24.0)] + right
    m = stroke(x, y, outline, 1.9, closed=True)
    m |= np.hypot(x - 16, y - 6.2) <= 1.7                         # knob
    m |= (np.hypot(x - 16, y - 26.4) <= 2.2) & (y >= 25.6)        # clapper
    return n, m


def moon():
    n = 32
    x, y = canvas(n)
    big = np.hypot(x - 15.5, y - 16.5) <= 11.0
    cut = np.hypot(x - 21.5, y - 11.5) <= 9.2
    return n, big & ~cut


ICONS = {
    "chevron_down": chevron_down,
    "chevron_right": chevron_right,
    "check": check,
    "sun": sun,
    "leaf": leaf,
    "bell": bell,
    "moon": moon,
}


def main():
    root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    dst = os.path.join(root, "assets", "icons")
    os.makedirs(dst, exist_ok=True)
    for name, fn in ICONS.items():
        n, mask = fn()
        arr = finish(mask.astype(np.float64), n)
        Image.fromarray(arr, "RGBA").save(os.path.join(dst, name + ".png"), optimize=True)
        print("wrote", name, n)


if __name__ == "__main__":
    sys.exit(main())
