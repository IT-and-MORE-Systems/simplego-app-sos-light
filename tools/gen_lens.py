#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-only
# Copyright (c) 2026 IT and More Systems (SimpleGo)
"""Generate the SOS Light lens: a gold and silver glass lens with Fresnel
rings, a bright rim, a point of light in the centre and a thin horizontal
flare that reaches beyond the glass.

Output: assets/lens.png (RGBA, straight alpha, 440 x 280).
It is drawn with numpy only, no photo and no third-party artwork; the same
seed always gives the same file.

    python tools/gen_lens.py            # writes assets/lens.png
"""
import os
import sys

import numpy as np
from PIL import Image

W, H = 440, 280          # image size in pixels (the App draws it 1:1)
DISC_R = 126.0           # radius of the glass in pixels
SS = 3                   # supersampling per axis
SEED = 20261219

GOLD = np.array([1.00, 0.72, 0.22])
GOLD_LIGHT = np.array([1.00, 0.88, 0.55])
SILVER = np.array([0.80, 0.82, 0.87])


def smoothstep(a, b, x):
    t = np.clip((x - a) / (b - a), 0.0, 1.0)
    return t * t * (3 - 2 * t)


def angdiff(a, b):
    d = a - b
    return (d + np.pi) % (2 * np.pi) - np.pi


def render():
    rng = np.random.default_rng(SEED)
    w, h = W * SS, H * SS
    ys, xs = np.mgrid[0:h, 0:w].astype(np.float64)
    cx, cy = w / 2.0, h / 2.0
    dx = (xs + 0.5 - cx) / SS          # in output pixels
    dy = (ys + 0.5 - cy) / SS
    r = np.hypot(dx, dy)
    th = np.arctan2(dy, dx)
    rn = r / DISC_R
    inside = rn <= 1.0

    img = np.zeros((h, w, 3))

    # --- glass body: very dark, a little lighter towards the rim
    body = (0.016 + 0.030 * rn ** 2)[..., None] * np.array([1.0, 1.0, 1.04])
    img += np.where(inside[..., None], body, 0.0)

    # --- Fresnel rings: rings get denser towards the rim
    K = 19.0
    phase = 2 * np.pi * K * np.power(np.clip(rn, 0, 1.2), 1.5)
    ring_id = np.floor(phase / (2 * np.pi))
    ridge = (0.5 + 0.5 * np.cos(phase)) ** 3.0          # thin bright ridges
    groove = 0.5 + 0.5 * np.cos(phase + 0.9)            # soft second tone

    # per ring: its own angular wobble, so the highlights break up like on
    # real glass instead of being a clean gradient
    n_rings = int(K * 1.2) + 3
    off = rng.uniform(0, 2 * np.pi, (n_rings, 3))
    amp = rng.uniform(0.5, 1.0, (n_rings, 3))
    rid = np.clip(ring_id.astype(int), 0, n_rings - 1)
    wob = np.zeros_like(r)
    for k, f in enumerate((3, 7, 13)):
        wob += amp[rid, k] * np.sin(f * th + off[rid, k])
    wob = 0.5 + 0.5 * np.tanh(wob * 0.9)               # 0..1

    # light lobes: gold upper left and lower right, silver the other two
    def lobe(centre, width):
        return np.exp(-(angdiff(th, np.radians(centre)) / width) ** 2)

    gold_l = lobe(-132, 0.50) + lobe(46, 0.50)
    silver_l = 0.8 * lobe(-48, 0.55) + 0.7 * lobe(134, 0.55) + 0.35 * lobe(-95, 0.35)
    radial = smoothstep(0.22, 0.62, rn) * (1.0 - smoothstep(0.90, 0.985, rn))
    radial_in = smoothstep(0.05, 0.30, rn) * (1.0 - smoothstep(0.55, 0.9, rn))

    light = (gold_l[..., None] * GOLD * 1.15 + silver_l[..., None] * SILVER * 0.62)
    ring_light = ridge * (0.02 + 1.35 * wob ** 2.3)
    img += np.where(inside[..., None],
                    ring_light[..., None] * light * radial[..., None], 0.0)
    # a quiet silver sheen on every ridge, strongest in the middle rings
    img += np.where(inside[..., None],
                    (ridge * 0.07 * radial_in)[..., None] * SILVER * (0.2 + 0.8 * wob[..., None]), 0.0)
    img += np.where(inside[..., None],
                    (groove * 0.012)[..., None] * np.array([1.0, 0.95, 0.85]), 0.0)

    # a broad soft gold stain in the two gold lobes (glass catching light)
    stain = (gold_l * smoothstep(0.3, 0.7, rn) * (1 - smoothstep(0.88, 1.0, rn)) * 0.10)
    img += np.where(inside[..., None], stain[..., None] * GOLD, 0.0)

    # --- rim: a bright thin edge, silver with gold where the lobes are
    rim = np.exp(-((rn - 0.985) / 0.014) ** 2)
    rim_col = (SILVER * 0.55 + (gold_l[..., None] * GOLD * 0.55) + (silver_l[..., None] * SILVER * 0.25))
    rim_amp = 0.12 + 0.88 * np.clip(0.5 + 0.9 * np.sin(2.0 * th + 0.6) * np.sin(5.0 * th + 1.3) + 0.3 * np.sin(11 * th), 0, 1) ** 1.5
    img += (rim * rim_amp)[..., None] * rim_col * (rn < 1.06)[..., None]
    # inner second edge, fainter
    rim2 = np.exp(-((rn - 0.925) / 0.010) ** 2) * 0.35
    img += (rim2 * (0.3 + 0.7 * wob))[..., None] * SILVER * 0.45 * inside[..., None]
    # outer glow just outside the glass
    glow = np.exp(-np.maximum(rn - 1.0, 0.0) / 0.035) * (rn > 1.0) * 0.075
    img += glow[..., None] * (GOLD * 0.7 + SILVER * 0.3)

    # --- the light in the centre
    core = np.exp(-(r / 3.2) ** 2) * 1.6
    halo = np.exp(-(r / 13.0)) * 0.55
    halo2 = np.exp(-(r / 40.0)) * 0.06
    img += core[..., None] * np.array([1.0, 0.97, 0.85])
    img += halo[..., None] * GOLD_LIGHT
    img += halo2[..., None] * GOLD
    # short vertical spike
    spike = np.exp(-(dx / 1.0) ** 2) * np.exp(-np.abs(dy) / 11.0) * 0.55
    img += spike[..., None] * GOLD_LIGHT

    # --- the flare: a thin horizontal line, brightest in the middle, going
    # on beyond the glass and fading out before the image edge
    fade = np.exp(-(np.abs(dx) / (W * 0.29)) ** 1.8)
    thin = np.exp(-(dy / 0.85) ** 2)
    band = np.exp(-(dy / 5.0) ** 2) * 0.10
    flare = (thin * 0.95 + band) * fade
    # slightly brighter where the line crosses the glass
    flare *= 1.0 + 0.5 * inside
    fcol = GOLD_LIGHT * (np.exp(-np.abs(dx) / 40.0))[..., None] + GOLD * (1 - np.exp(-np.abs(dx) / 40.0))[..., None]
    img += flare[..., None] * fcol * 0.70

    img = np.clip(img, 0.0, 1.0)
    # gentle shoulder so highlights do not clip flat
    img = 1.0 - (1.0 - img) ** 1.15

    # --- downsample
    img = img.reshape(H, SS, W, SS, 3).mean(axis=(1, 3))
    mask = inside.reshape(H, SS, W, SS).mean(axis=(1, 3))
    img = np.clip(img, 0, 1)

    # --- straight alpha: the glass is nearly opaque, light adds on top of
    # whatever is behind (black)
    a = np.maximum(img.max(axis=2), mask * 0.92)
    a = np.clip(a, 0, 1)
    rgb = np.where(a[..., None] > 1e-4, img / np.maximum(a[..., None], 1e-4), 0.0)
    rgb = np.clip(rgb, 0, 1)
    out = np.dstack([rgb, a])
    return (out * 255.0 + 0.5).astype(np.uint8)


def main():
    root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    dst = os.path.join(root, "assets", "lens.png")
    os.makedirs(os.path.dirname(dst), exist_ok=True)
    arr = render()
    Image.fromarray(arr, "RGBA").save(dst, optimize=True)
    print("wrote", dst, arr.shape)


if __name__ == "__main__":
    sys.exit(main())
