#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""NightClaw's icon (Dylan, 14 December 2026: concept "A5"): a bright full moon on a dark night-sky tile, a raptor's
sickle claw in dark silhouette inside it, its back running along the moon's left rim, base at the bottom, tip curling
in near the top. Original artwork made for this project (GPL-3.0-only, like the rest of the tree).

One geometry, two outputs: NightClaw.svg (the 256 px design, for reference and editing) and NightClaw.ico (the app's
icon: 256, 64, 48, 40, 32, 24, 20 and 16 px). The sizes from 48 up are the full design. 32 px and below are a simplified
drawing: no stars or glow, a bigger moon, a wider bright border and a thicker claw, so the moon keeps its edge and
the claw still reads at taskbar size.

Run from anywhere: python3 desktop/icon/make_icon.py [--preview DIR]   (needs Pillow and NumPy; not run by CI, its
outputs are committed). --preview also writes each size as a PNG and a sheet of them.
"""
import io, math, os, struct, sys
import numpy as np
from PIL import Image, ImageDraw, ImageFilter

HERE = os.path.dirname(os.path.abspath(__file__))
SIZES = [256, 64, 48, 40, 32, 24, 20, 16]
SS = 4                                    # supersampling for the raster sizes

BG, PLUM, LINE, BONE = (5, 5, 8), (27, 18, 24), (83, 69, 86), (230, 220, 194)   # Theme.cs: Bg, Card, Line, Ink
MOON_HI = (255, 248, 230)                 # the moon's lit side, fading to bone
CLAW = PLUM

# the two drawings, in 256-unit coordinates
FULL = dict(tile_r=44, inset=4, moon_r=88, rim_gap=4, claw_w=62, a0=95, a1=250, curl=10, taper=0.85, stars=True, glow=True, outline=True)
SMALL = dict(tile_r=40, inset=0, moon_r=112, rim_gap=14, claw_w=78, a0=95, a1=250, curl=12, taper=0.80, stars=False, glow=False, outline=False)
STARS = [(40, 52, 1.6), (214, 40, 1.3), (222, 214, 1.5), (46, 210, 1.2), (200, 96, 1.1)]


def claw_points(cx, cy, rout, a0, a1, w, curl, taper, n=140):
    """A dromaeosaur pedal ungual laid along an arc: the back (outer edge) concentric with the moon's rim, a deep base
    with a concave joint facet, the flexor tubercle as a bump on the underside, a steady taper to a tip that curls in."""
    s = 1 if a1 > a0 else -1
    outer, inner = [], []
    for i in range(n + 1):
        t = i / n
        a = math.radians(a0 + (a1 - a0) * t)
        o = rout - curl * (max(0.0, t - 0.55) / 0.45) ** 2
        ww = w * (1 - t) ** taper * (1 - 0.06 * math.sin(math.pi * t))
        bump = w * 0.20 * math.exp(-((t - 0.10) / 0.08) ** 2)
        q = o - ww - bump
        outer.append((cx + o * math.cos(a), cy + o * math.sin(a)))
        inner.append((cx + q * math.cos(a), cy + q * math.sin(a)))
    a = math.radians(a0)
    ta = (-s * math.sin(a), s * math.cos(a))
    p0, p1 = inner[0], outer[0]
    cap = []
    for j in range(1, 12):
        u = j / 12
        k = -w * 0.12 * math.sin(math.pi * u)
        cap.append((p0[0] + (p1[0] - p0[0]) * u - ta[0] * k, p0[1] + (p1[1] - p0[1]) * u - ta[1] * k))
    return outer + inner[::-1] + cap


def claw_of(d):
    return claw_points(128, 128, d["moon_r"] - d["rim_gap"], d["a0"], d["a1"], d["claw_w"], d["curl"], d["taper"])


def svg():
    d = FULL
    path = "M" + " L".join(f"{x:.2f},{y:.2f}" for x, y in claw_of(d)) + "Z"
    hx = lambda c: "#%02X%02X%02X" % c
    stars = "".join(f'<circle cx="{x}" cy="{y}" r="{r}"/>' for x, y, r in STARS)
    i, side, r = d["inset"], 256 - 2 * d["inset"], d["tile_r"]
    return f'''<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 256 256" width="256" height="256">
<!-- NightClaw's icon. Made by desktop/icon/make_icon.py: edit that, not this file. GPL-3.0-only. -->
<defs>
<radialGradient id="sky" cx="50%" cy="40%" r="75%"><stop offset="0" stop-color="{hx(PLUM)}"/><stop offset="1" stop-color="{hx(BG)}"/></radialGradient>
<radialGradient id="moonfill" cx="38%" cy="35%" r="75%"><stop offset="0" stop-color="{hx(MOON_HI)}"/><stop offset="1" stop-color="{hx(BONE)}"/></radialGradient>
<filter id="blur" x="-30%" y="-30%" width="160%" height="160%"><feGaussianBlur stdDeviation="9"/></filter>
</defs>
<rect x="{i}" y="{i}" width="{side}" height="{side}" rx="{r}" fill="url(#sky)"/>
<rect x="{i + .5}" y="{i + .5}" width="{side - 1}" height="{side - 1}" rx="{r - .5}" fill="none" stroke="{hx(LINE)}" stroke-width="1.5"/>
<g fill="{hx(BONE)}" opacity="0.7">{stars}</g>
<circle cx="128" cy="128" r="{d["moon_r"]}" fill="url(#moonfill)" filter="url(#blur)" opacity="0.55"/>
<circle cx="128" cy="128" r="{d["moon_r"]}" fill="url(#moonfill)"/>
<path d="{path}" fill="{hx(CLAW)}"/>
</svg>
'''


def radial(n, cx, cy, r, c0, c1):
    """n x n RGB array: c0 at (cx, cy) fading to c1 at distance r (fractions of n), as the SVG's radialGradient."""
    y, x = np.mgrid[0:n, 0:n] + 0.5
    t = np.clip(np.hypot(x - cx * n, y - cy * n) / (r * n), 0, 1)[..., None]
    return (np.array(c0) * (1 - t) + np.array(c1) * t).astype(np.uint8)


def raster(size):
    d = FULL if size >= 48 else SMALL
    n = size * SS
    k = n / 256.0
    sc = lambda pts: [(x * k, y * k) for x, y in pts]
    img = Image.new("RGBA", (n, n), (0, 0, 0, 0))
    # the tile
    i, r = d["inset"] * k, d["tile_r"] * k
    mask = Image.new("L", (n, n), 0)
    ImageDraw.Draw(mask).rounded_rectangle([i, i, n - i - 1, n - i - 1], radius=r, fill=255)
    sky = Image.fromarray(radial(n, 0.5, 0.4, 0.75 * (256 - 2 * d["inset"]) / 256, PLUM, BG), "RGB")
    img.paste(sky, (0, 0), mask)
    draw = ImageDraw.Draw(img)
    if d["outline"]:
        draw.rounded_rectangle([i + 0.5 * k, i + 0.5 * k, n - i - 1 - 0.5 * k, n - i - 1 - 0.5 * k], radius=r, outline=LINE, width=max(1, round(1.5 * k)))
    if d["stars"]:
        for x, y, rr in STARS:
            c = tuple(round(b * 0.7 + s * 0.3) for b, s in zip(BONE, BG))
            draw.ellipse([(x - rr) * k, (y - rr) * k, (x + rr) * k, (y + rr) * k], fill=c)
    mr = d["moon_r"] * k
    disc = Image.new("L", (n, n), 0)
    ImageDraw.Draw(disc).ellipse([n / 2 - mr, n / 2 - mr, n / 2 + mr, n / 2 + mr], fill=255)
    m0 = 0.5 - d["moon_r"] / 256
    moon = Image.fromarray(radial(n, m0 + 0.38 * 2 * d["moon_r"] / 256, m0 + 0.35 * 2 * d["moon_r"] / 256, 0.75 * 2 * d["moon_r"] / 256, MOON_HI, BONE), "RGB")
    if d["glow"]:
        g = disc.filter(ImageFilter.GaussianBlur(9 * k)).point(lambda v: int(v * 0.55))
        glow = Image.new("RGBA", (n, n), BONE + (0,))
        glow.putalpha(g)
        img = Image.alpha_composite(img, glow)
    img.paste(moon, (0, 0), disc)
    ImageDraw.Draw(img).polygon(sc(claw_of(d)), fill=CLAW)
    # the glow may spill past the tile's corners: keep it inside the tile
    a = np.array(img)
    a[..., 3] = np.minimum(a[..., 3], np.array(mask))
    img = Image.fromarray(a, "RGBA")
    return img.resize((size, size), Image.LANCZOS)


def dib(img):
    """An ICO entry as a 32-bit DIB (BGRA, bottom-up, with its AND mask): what every Windows icon reader accepts."""
    w, h = img.size
    px = np.array(img)[::-1]                       # bottom-up
    bgra = px[..., [2, 1, 0, 3]].tobytes()
    row = ((w + 31) // 32) * 4
    andmask = bytearray()
    for y in range(h):
        bits = np.packbits((px[y, :, 3] == 0).astype(np.uint8))
        andmask += bits.tobytes() + b"\0" * (row - len(bits))
    header = struct.pack("<IiiHHIIiiII", 40, w, h * 2, 1, 32, 0, len(bgra) + len(andmask), 0, 0, 0, 0)
    return header + bgra + bytes(andmask)


def ico(images):
    """The .ico: 256 px as PNG (Windows' own convention), the rest as DIBs."""
    blobs = []
    for im in images:
        if im.size[0] >= 256:
            b = io.BytesIO(); im.save(b, "PNG"); blobs.append(b.getvalue())
        else:
            blobs.append(dib(im))
    out = struct.pack("<HHH", 0, 1, len(images))
    off = 6 + 16 * len(images)
    for im, b in zip(images, blobs):
        w = im.size[0]
        out += struct.pack("<BBBBHHII", w % 256, w % 256, 0, 0, 1, 32, len(b), off)
        off += len(b)
    return out + b"".join(blobs)


def main():
    preview = sys.argv[sys.argv.index("--preview") + 1] if "--preview" in sys.argv else None
    with open(os.path.join(HERE, "NightClaw.svg"), "w", newline="\n") as f:
        f.write(svg())
    images = [raster(s) for s in SIZES]
    with open(os.path.join(HERE, "NightClaw.ico"), "wb") as f:
        f.write(ico(images))
    if preview:
        os.makedirs(preview, exist_ok=True)
        for s, im in zip(SIZES, images):
            im.save(os.path.join(preview, f"NightClaw-{s}.png"))
        sheet = Image.new("RGB", (256 + 24 + sum(s + 12 for s in SIZES[1:]) + 12, 300), (40, 40, 44))
        sheet.paste(images[0], (12, 22), images[0])
        x = 292
        for im in images[1:]:
            sheet.paste(im, (x, 278 - im.size[1]), im)
            x += im.size[0] + 12
        sheet.save(os.path.join(preview, "sheet.png"))
    print("wrote NightClaw.svg and NightClaw.ico (" + ", ".join(map(str, SIZES)) + " px)")


if __name__ == "__main__":
    main()
