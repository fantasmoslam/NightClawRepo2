#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""NightClaw's Surge XT skin (20 November 2026): Surge's own "Surge Dark" skin (dark-mode.surge-skin, in Surge's
resources/data/skins) recoloured in NightClaw's colours, every control where Surge puts it. Greys follow NightClaw's
dark ramp (the window black, the cards' plum, the lines, the muted text, the bone ink); Surge's blue highlights become
NightClaw's red, its orange ones NightClaw's violet; greens and reds (meters, warnings) stay as Surge has them.

  nightclaw_skin.py <dark-mode.surge-skin> <out dir>   writes <out dir>/NightClaw.surge-skin
"""
import colorsys
import os
import re
import shutil
import sys

# NightClaw's colours (desktop/Theme.cs Ui, NightClaw.cs): the dark ramp, lightness 0 .. 1
RAMP = [(0.00, (0, 0, 0)), (0.03, (5, 5, 8)), (0.13, (27, 18, 24)), (0.21, (47, 33, 43)), (0.33, (83, 69, 86)),
        (0.62, (166, 160, 166)), (0.88, (230, 220, 194)), (1.00, (247, 241, 226))]
RED_HUE = 349.0 / 360.0      # Ui.Active, #FF284E
VIOLET_HUE = 276.0 / 360.0   # Ui.Violet, #A63AFF


def ramp(l):
    for (l0, c0), (l1, c1) in zip(RAMP, RAMP[1:]):
        if l <= l1:
            t = 0.0 if l1 == l0 else (l - l0) / (l1 - l0)
            return tuple(round(a + (b - a) * t) for a, b in zip(c0, c1))
    return RAMP[-1][1]


def recolour(r, g, b):
    h, l, s = colorsys.rgb_to_hls(r / 255.0, g / 255.0, b / 255.0)
    if s < 0.16 or l < 0.04 or l > 0.97:
        return ramp(l)
    deg = h * 360.0
    if 170.0 <= deg < 265.0:                     # (Surge's blues: NightClaw's red, as light and as strong)
        h = RED_HUE
    elif 18.0 <= deg < 62.0:                     # (its orange and amber: violet)
        h = VIOLET_HUE
    else:
        return (r, g, b)
    r2, g2, b2 = colorsys.hls_to_rgb(h, l, min(1.0, s))
    return (round(r2 * 255), round(g2 * 255), round(b2 * 255))


HEX = re.compile(r'#([0-9A-Fa-f]{8}|[0-9A-Fa-f]{6}|[0-9A-Fa-f]{3})(?![0-9A-Fa-f])')
RGB = re.compile(r'rgb\(\s*(\d+)\s*,\s*(\d+)\s*,\s*(\d+)\s*\)')
NAMED = re.compile(r'(?<=[:"\s])(white|black)(?=[;"\s])')


def sub_hex(m):
    v = m.group(1)
    if len(v) == 3:
        v = ''.join(c * 2 for c in v)
    r, g, b = (int(v[i:i + 2], 16) for i in (0, 2, 4))
    alpha = v[6:] if len(v) == 8 else ''
    n = recolour(r, g, b)
    return '#%02X%02X%02X' % n + alpha.upper()


def sub_rgb(m):
    return 'rgb(%d,%d,%d)' % recolour(*(int(x) for x in m.groups()))


def sub_named(m):
    return '#%02X%02X%02X' % recolour(*((255, 255, 255) if m.group(1) == 'white' else (0, 0, 0)))


def convert(text, svg):
    text = HEX.sub(sub_hex, text)
    text = RGB.sub(sub_rgb, text)
    if svg:
        text = NAMED.sub(sub_named, text)
    return text


def main(src, out):
    dst = os.path.join(out, 'NightClaw.surge-skin')
    if os.path.exists(dst):
        shutil.rmtree(dst)
    shutil.copytree(src, dst)
    n = 0
    for root, _, files in os.walk(dst):
        for f in files:
            p = os.path.join(root, f)
            if not (f.endswith('.svg') or f == 'skin.xml'):
                continue
            with open(p, encoding='utf-8') as fh:
                t = fh.read()
            t2 = convert(t, f.endswith('.svg'))
            if f == 'skin.xml':
                t2 = re.sub(r'<surge-skin name="[^"]*" author="[^"]*"', '<surge-skin name="NightClaw" author="NightClaw (from Surge Dark)"', t2, count=1)
            if t2 != t:
                with open(p, 'w', encoding='utf-8') as fh:
                    fh.write(t2)
                n += 1
    print('NightClaw.surge-skin: %d files recoloured' % n)


if __name__ == '__main__':
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    main(sys.argv[1], sys.argv[2])
