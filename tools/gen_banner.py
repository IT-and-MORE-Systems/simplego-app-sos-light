#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-only
# Copyright (c) 2026 IT and More Systems (SimpleGo)
"""The README banner: the lens and the title on the App's dark background.
Needs assets/lens.png (tools/gen_lens.py) and the Inter fonts.

    python tools/gen_banner.py FONT_DIR
"""
import os
import sys

from PIL import Image, ImageDraw, ImageFont


def main():
    if len(sys.argv) != 2:
        print(__doc__, file=sys.stderr)
        return 2
    fdir = sys.argv[1]
    root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    W, H = 1280, 320
    bg = Image.new('RGBA', (W, H), (10, 10, 11, 255))
    lens = Image.open(os.path.join(root, 'assets', 'lens.png')).convert('RGBA')
    lens = lens.resize((int(lens.width * 1.05), int(lens.height * 1.05)), Image.LANCZOS)
    bg.alpha_composite(lens, (W - lens.width - 60, (H - lens.height) // 2))
    d = ImageDraw.Draw(bg)
    fb = ImageFont.truetype(os.path.join(fdir, 'Inter-SemiBold.ttf'), 74)
    fm = ImageFont.truetype(os.path.join(fdir, 'Inter-Medium.ttf'), 30)
    fs = ImageFont.truetype(os.path.join(fdir, 'Inter-SemiBold.ttf'), 22)
    d.text((70, 62), 'SimpleGo', font=fb, fill=(242, 242, 242, 255))
    d.text((70, 140), 'SOS Light', font=fb, fill=(234, 203, 107, 255))
    d.text((72, 238), 'No bars. Still a signal.', font=fm, fill=(156, 156, 163, 255))
    d.text((72, 34), 'APP FOR THE SIMPLEGO PHONE', font=fs, fill=(212, 175, 55, 255))
    out = os.path.join(root, '.github', 'assets', 'simplego_sos-light_banner.png')
    os.makedirs(os.path.dirname(out), exist_ok=True)
    bg.convert('RGB').save(out, optimize=True)
    print('wrote', out)
    return 0


if __name__ == '__main__':
    sys.exit(main())
