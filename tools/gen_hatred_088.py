#!/usr/bin/env python3
"""(0.88.0 - SUPERSEDED in 0.88.1 by tools/gen_hatred.py; kept for gen_artificial.py's sheet helpers) The Cosmic Hatred tileset's art (owner 2026-11-25: "Blood nebula" - "the essence should be that the galaxy hates you
with an eldritch fury. Everything around you feels wrong. Almost as if reality is bending and contorting").

The owner's brief, point by point:
  * nebulae are clouds of TV static - glitches in reality;
  * planets look grim and almost dead, but each unique;
  * architecture that isn't a game piece (the ground battles' backgrounds) is jagged and brutalist;
  * the Fracture is a demonic / eldritch hellscape - travelling inside a dead god;
  * Thunder's Edge is the only beacon of hope: green land in swathes, the rest its super A.I.'s machinery laid bare;
  * Mecatol Rex is the last bastion: the planet and its system heavily fortified.
His reference pictures (docs/owner/art/cosmic_hatred) are for the mood only - nothing here copies them: blood red and
black, burning sigils, black suns with a ring of fire, reaching claws, veins, static.

Same pack format and game engine as the Voidfall tileset (tools/gen_voidfall.py, src/ui/voidfall.cpp): skies (the hex's
box), moving layers, a surface map per planet; index.txt also holds the look's colours ("style" lines).

usage: gen_hatred.py DATA.json OUT_DIR [PREVIEW_DIR]        (DATA.json = `ti4 --dumpdata`; `make hatred`)
       gen_hatred.py DATA.json --sheet SHEET.png            (the review sheet: composed tiles, planets, backdrops)
"""
import io
import math
import os
import sys
import zlib

import numpy as np
from PIL import Image, ImageDraw, ImageFilter
from scipy import ndimage as ndi

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import gen_voidfall as vf  # noqa: E402
from gen_voidfall import (TAU, BW, BH, hexc, ramp, smooth, fbm, warp, nebula_field, crop, grid, screen, polar,  # noqa: E402
                          snoise, swarp, Surf, write_pack, jpg, png_rgba, to_u8)

# ---------------------------------------------------------------- palettes: blood and black
VOID = ramp([(0.0, "020001"), (0.45, "0a0103"), (0.75, "1c0306"), (1.0, "36060b")])
BLOOD = ramp([(0.0, "080102"), (0.3, "300307"), (0.55, "6e060c"), (0.78, "c2100e"), (0.92, "ff3a1c"), (1.0, "ffb48c")])
EMBER = ramp([(0.0, "140302"), (0.35, "5a0e04"), (0.62, "c8320a"), (0.84, "ff7a1e"), (1.0, "ffe0a0")])
ASH = ramp([(0.0, "070606"), (0.45, "2a2523"), (0.8, "6a5f5a"), (1.0, "b4a8a0")])
BONE = ramp([(0.0, "120c0a"), (0.4, "4a3c32"), (0.75, "a8947c"), (1.0, "ece0c8")])
FLESH = ramp([(0.0, "0c0302"), (0.3, "3a0e0a"), (0.55, "7a2a1e"), (0.78, "b25a40"), (1.0, "e8a888")])
SICK = ramp([(0.0, "0a0a04"), (0.4, "34320e"), (0.72, "7c7424"), (1.0, "cfc06a")])
BRUISE = ramp([(0.0, "07040a"), (0.4, "2a1430"), (0.7, "5a2a4a"), (1.0, "a87a8c")])
STEEL = ramp([(0.0, "060607"), (0.5, "26262c"), (0.8, "5a5a64"), (1.0, "a6a6b2")])
STATIC = ramp([(0.0, "0a0a0c"), (0.5, "6c6a6e"), (1.0, "f4f2f0")])
HOLY = ramp([(0.0, "1a1206"), (0.5, "8a6a2a"), (0.8, "e8c070"), (1.0, "fff6dc")])
GREEN = ramp([(0.0, "0c2410"), (0.4, "23662a"), (0.7, "5aa83a"), (0.9, "b8d870"), (1.0, "f0f0b0")])
CYAN = ramp([(0.0, "021014"), (0.5, "0a6a80"), (0.8, "3ad8f0"), (1.0, "d8ffff")])


def multiply(a, b):
    return a * b


def blur(a, s):
    return ndi.gaussian_filter(a, s) if a.ndim == 2 else np.stack([ndi.gaussian_filter(a[..., k], s) for k in range(a.shape[2])], -1)


# ---------------------------------------------------------------- the pieces of the look
def void_space(seed, w=BW, h=BH):
    v = fbm(seed, max(512, w), base=2, octaves=5)[:h, :w]
    return VOID(v * 0.9)


def veins(seed, size=512, base=4, width=0.022, warp_amt=70.0):
    """branching capillaries: two scales of ridged noise (thin lines where the field crosses its middle), 0..1"""
    a = nebula_field(seed, size, warp_amt=warp_amt, base=base)
    b = nebula_field(seed + 7, size, warp_amt=warp_amt * 0.6, base=base * 2)
    v = np.exp(-((a - 0.5) / width) ** 2) + 0.55 * np.exp(-((b - 0.5) / (width * 0.8)) ** 2) * smooth(0.35, 0.65, a)
    return np.clip(v, 0, 1)


def glitch(img, seed, bands=7, maxshift=34, chroma=3):
    """reality tearing: rows shifted sideways, the colour channels pulled apart, a few blocks of digital noise"""
    out = img.copy()
    h, w, _ = img.shape
    rng = np.random.default_rng(seed)
    for _ in range(bands):
        y0 = int(rng.uniform(0, h - 4))
        hh = int(rng.uniform(2, 14))
        sh = int(rng.uniform(-maxshift, maxshift))
        y1 = min(h, y0 + hh)
        for c in range(3):
            out[y0:y1, :, c] = np.roll(img[y0:y1, :, c], sh + (c - 1) * chroma * 2, axis=1)
        # a bright scan line at the tear's top edge
        out[y0, :, :] = np.clip(out[y0, :, :] * 1.15 + 0.02, 0, 1)
    for _ in range(bands // 2):
        bx, by = int(rng.uniform(0, w - 24)), int(rng.uniform(0, h - 12))
        bw, bh = int(rng.uniform(8, 30)), int(rng.uniform(3, 10))
        blk = rng.random((bh, bw))
        out[by:by + bh, bx:bx + bw] = out[by:by + bh, bx:bx + bw] * 0.3 + STATIC(blk) * 0.7 * np.array([1.0, 0.75, 0.75])
    # the channels slightly apart everywhere (a cheap lens that hurts to look through)
    out[..., 0] = np.roll(out[..., 0], chroma, axis=1)
    out[..., 2] = np.roll(out[..., 2], -chroma, axis=1)
    return out


def black_sun(img, cx, cy, r, seed, ring=1.0, flares=1.0):
    """a black disc ringed with fire, flares of blood streaming off it"""
    X, Y = grid(img.shape[1], img.shape[0])
    d = np.hypot(X - cx, Y - cy)
    a = np.arctan2(Y - cy, X - cx)
    n = crop(fbm(seed, base=6), img.shape[1], img.shape[0])
    rays = (0.5 + 0.5 * np.cos(a * 11 + n * 6)) ** 3 + 0.5 * (0.5 + 0.5 * np.cos(a * 23 - n * 5)) ** 5
    corona = np.exp(-np.clip(d - r, 0, None) / (r * 0.55)) * (0.35 + 0.65 * rays) * smooth(r * 0.95, r * 1.05, d)
    img = screen(img, EMBER(np.clip(0.45 + 0.5 * corona, 0, 1)) * (corona * 0.9 * flares)[..., None])
    img = screen(img, BLOOD(0.8) * (np.exp(-np.clip(d - r, 0, None) / (r * 1.6)) * 0.35 * flares * smooth(r, r * 1.1, d))[..., None])
    ringv = np.exp(-((d - r) / (r * 0.05)) ** 2) * (0.75 + 0.25 * n)
    img = screen(img, hexc("ffe8c0") * (ringv * ring)[..., None])
    img = img * (1 - smooth(r * 1.0, r * 0.92, d))[..., None]
    return img


def sigil_layer(w, h, cx, cy, R, seed, runes=14):
    """a burning circle of power: rings, a star of lines and strokes of runes - drawn, warped by noise, glowing (0..1)"""
    S = 2
    im = Image.new("L", (w * S, h * S), 0)
    dr = ImageDraw.Draw(im)
    rng = np.random.default_rng(seed)
    X0, Y0 = (w / 2 + cx) * S, (h / 2 + cy) * S
    lw = max(2, int(R * S * 0.018))
    for k, rr in enumerate((R, R * 0.86, R * 0.42)):
        dr.ellipse([X0 - rr * S, Y0 - rr * S, X0 + rr * S, Y0 + rr * S], outline=255 if k != 1 else 170, width=lw)
    for k in range(3):  # a triangle pointing down, its corners on the middle ring
        a0, a1 = math.pi / 2 + k * TAU / 3, math.pi / 2 + (k + 1) * TAU / 3
        dr.line([(X0 + math.cos(a0) * R * 0.86 * S, Y0 + math.sin(a0) * R * 0.86 * S),
                 (X0 + math.cos(a1) * R * 0.86 * S, Y0 + math.sin(a1) * R * 0.86 * S)], fill=210, width=lw)
    for k in range(12):  # spokes from the inner ring to the middle one, every other one broken
        a0 = k * TAU / 12 + 0.13
        r0, r1 = R * 0.42, R * (0.86 if k % 2 == 0 else 0.62)
        dr.line([(X0 + math.cos(a0) * r0 * S, Y0 + math.sin(a0) * r0 * S), (X0 + math.cos(a0) * r1 * S, Y0 + math.sin(a0) * r1 * S)],
                fill=150, width=max(1, lw // 2))
    for k in range(runes):  # glyph strokes between the outer rings
        ang = rng.uniform(0, TAU)
        rr = R * rng.uniform(0.88, 0.98) * S
        x, y = X0 + math.cos(ang) * rr, Y0 + math.sin(ang) * rr
        n = rng.integers(2, 5)
        for _ in range(n):
            a2 = rng.uniform(0, TAU)
            l = R * S * rng.uniform(0.025, 0.06)
            dr.line([x, y, x + math.cos(a2) * l, y + math.sin(a2) * l], fill=230, width=max(1, lw // 2))
            x, y = x + math.cos(a2) * l, y + math.sin(a2) * l
    a = np.asarray(im.resize((w, h), Image.LANCZOS), float) / 255.0
    n1 = fbm(seed + 1, max(w, h), base=8, octaves=4)[:h, :w]
    n2 = fbm(seed + 2, max(w, h), base=8, octaves=4)[:h, :w]
    yy, xx = np.mgrid[0:h, 0:w].astype(float)
    a = ndi.map_coordinates(a, [yy + (n1 - 0.5) * 7, xx + (n2 - 0.5) * 7], order=1)  # it wavers like flame
    flick = fbm(seed + 3, max(w, h), base=16, octaves=3)[:h, :w]
    return np.clip(a * (0.55 + 0.6 * flick) + blur(a, 3.0) * 0.8 + blur(a, 9.0) * 0.5, 0, 1.4)


def claw_layer(w, h, seed, roots, scale=1.0):
    """silhouettes of clawed hands reaching in: roots = [(x, y, angle)] in pixels (0..w, 0..h), angle = reaching direction"""
    S = 2
    im = Image.new("L", (w * S, h * S), 0)
    dr = ImageDraw.Draw(im)
    rng = np.random.default_rng(seed)
    for (rx, ry, ang) in roots:
        L = (55 + 40 * rng.random()) * scale * S
        wd = (9 + 5 * rng.random()) * scale * S
        ca, sa = math.cos(ang), math.sin(ang)
        px, py = -sa, ca
        bx, by = rx * S - ca * 30 * S, ry * S - sa * 30 * S
        tx, ty = bx + ca * L, by + sa * L
        dr.polygon([(bx + px * wd, by + py * wd), (bx - px * wd, by - py * wd), (tx - px * wd * 0.7, ty - py * wd * 0.7),
                    (tx + px * wd * 0.7, ty + py * wd * 0.7)], fill=255)
        # the palm: a broad wedge widening from the wrist
        pw2 = wd * 1.55
        hx, hy = tx + ca * wd * 2.0, ty + sa * wd * 2.0
        dr.polygon([(tx + px * wd * 0.75, ty + py * wd * 0.75), (tx - px * wd * 0.75, ty - py * wd * 0.75),
                    (hx - px * pw2, hy - py * pw2), (hx + px * pw2, hy + py * pw2)], fill=255)
        for f in range(5):  # fingers from the knuckles: thick, jointed, curling in; a hooked claw on each
            off = (f - 2) / 2.0
            kx, ky = hx + px * pw2 * off * 0.9, hy + py * pw2 * off * 0.9
            if f == 0:  # the thumb, lower down and out to the side
                kx, ky = tx + px * wd * 1.2 + ca * wd * 0.4, ty + py * wd * 1.2 + sa * wd * 0.4
            fa = ang + off * 0.22 + rng.uniform(-0.06, 0.06) + (-0.7 if f == 0 else 0)
            seg = (24 + 8 * rng.random()) * scale * S * (0.75 if f in (0, 4) else 1.0)
            fw = wd * 0.5
            bend = rng.uniform(0.18, 0.34) * (1 if off < 0 else -1 if off > 0 else rng.choice([-1, 1]))
            x, y = kx, ky
            for j in range(3):
                nx, ny = x + math.cos(fa) * seg, y + math.sin(fa) * seg
                dr.line([x, y, nx, ny], fill=255, width=max(2, int(fw * (1 - 0.2 * j))))
                k2 = fw * (0.62 - 0.1 * j)  # a knuckle
                dr.ellipse([nx - k2, ny - k2, nx + k2, ny + k2], fill=255)
                x, y = nx, ny
                fa += bend
                seg *= 0.8
            fa += bend * 1.4
            cx2, cy2 = x + math.cos(fa) * seg * 1.3, y + math.sin(fa) * seg * 1.3
            dr.polygon([(x + math.cos(fa + 1.57) * fw * 0.42, y + math.sin(fa + 1.57) * fw * 0.42),
                        (x - math.cos(fa + 1.57) * fw * 0.42, y - math.sin(fa + 1.57) * fw * 0.42), (cx2, cy2)], fill=255)
    a = np.asarray(im.resize((w, h), Image.LANCZOS), float) / 255.0
    return a


def stars_red(img, seed, density=0.0009):
    """few stars, and wrong ones: reddened, some smeared sideways"""
    h, w, _ = img.shape
    rng = np.random.default_rng(seed)
    n = int(w * h * density)
    for _ in range(n):
        x, y = rng.uniform(0, w), rng.uniform(0, h)
        b = rng.random() ** 3
        c = hexc("ffd0c0") if rng.random() < 0.6 else hexc("ff6a4a")
        r = 0.6 + 1.4 * b
        sx = r * (4.0 if rng.random() < 0.15 else 1.0)
        x0, x1 = int(max(0, x - 4 * sx)), int(min(w, x + 4 * sx + 1))
        y0, y1 = int(max(0, y - 4 * r)), int(min(h, y + 4 * r + 1))
        if x0 >= x1 or y0 >= y1:
            continue
        yy, xx = np.mgrid[y0:y1, x0:x1].astype(float)
        g = np.exp(-((xx + 0.5 - x) / (0.55 * sx)) ** 2 - ((yy + 0.5 - y) / (0.55 * r)) ** 2) * (0.3 + 0.7 * b)
        img[y0:y1, x0:x1] = screen(img[y0:y1, x0:x1], np.clip(g, 0, 1)[..., None] * c)
    return img


def scanlines(img, amt=0.07, period=3.0):
    h = img.shape[0]
    s = 0.5 + 0.5 * np.cos(np.arange(h) * TAU / period)
    return img * (1 - amt * s)[:, None, None]


def blood_cloud(img, seed, rmp=BLOOD, cut=0.4, soft=0.4, amt=1.0, warp_amt=120.0, base=3, mask=None):
    d = crop(nebula_field(seed, warp_amt=warp_amt, base=base))
    a = smooth(cut, cut + soft, d) * amt
    if mask is not None:
        a = a * mask
    col = rmp(np.clip((d - cut) / (1 - cut), 0, 1))
    return img * (1 - a[..., None]) + col * a[..., None], d


# ---------------------------------------------------------------- skies
SKY_STYLES = [  # (what's in it, veil tint)
    ("cloud veins", "ff2a1a"),
    ("cloud sun", "ff5a20"),
    ("veins sigil", "c01010"),
    ("cloud claws", "ff3020"),
    ("dark veins sun", "a01014"),
    ("cloud glitch", "ff4030"),
    ("veins cloud sigil", "e02010"),
    ("dark sun glitch", "ff6a30"),
]


def sky(k):
    what, _ = SKY_STYLES[k]
    s = 12000 + 41 * k
    img = void_space(s)
    X, Y = grid()
    if "cloud" in what:
        img, d = blood_cloud(img, s + 1, cut=0.42, soft=0.42, amt=0.92)
        # dark dust lanes, clotted
        lane = crop(nebula_field(s + 4, warp_amt=70, base=4))
        img = img * (1 - 0.6 * smooth(0.6, 0.84, lane))[..., None]
    if "dark" in what:
        img, _ = blood_cloud(img, s + 2, cut=0.55, soft=0.35, amt=0.5, rmp=EMBER)
        img = img * 0.7
    if "veins" in what:
        v = crop(veins(s + 3, base=3))
        glow = crop(fbm(s + 5, base=3, octaves=3))
        img = img * (1 - 0.65 * v[..., None]) + BLOOD(0.72 + 0.2 * glow)[...] * (v * 0.55 * smooth(0.3, 0.7, glow))[..., None]
    if "sun" in what:
        rng = np.random.default_rng(s)
        ang = rng.uniform(0, TAU)
        cx, cy = math.cos(ang) * 175, math.sin(ang) * 150
        img = black_sun(img, cx, cy, rng.uniform(26, 38), s + 6)
    if "sigil" in what:
        rng = np.random.default_rng(s + 1)
        sg = sigil_layer(BW, BH, rng.uniform(-60, 60), rng.uniform(-50, 50), rng.uniform(150, 210), s + 7)
        img = screen(img, EMBER(np.clip(0.5 + 0.4 * sg, 0, 1)) * (np.clip(sg, 0, 1) * 0.42)[..., None])
    if "claws" in what:
        rng = np.random.default_rng(s + 2)
        roots = []
        for e in range(5):
            ang = rng.uniform(0, TAU)
            rx, ry = BW / 2 + math.cos(ang) * 300, BH / 2 + math.sin(ang) * 260
            roots.append((rx, ry, ang + math.pi + rng.uniform(-0.3, 0.3)))
        cl = claw_layer(BW, BH, s + 8, roots, scale=1.2)
        img = img * (1 - 0.9 * cl[..., None])
    img = stars_red(img, s + 9)
    if "glitch" in what:
        img = glitch(img, s + 10, bands=6)
    return np.clip(scanlines(img, 0.05), 0, 1)


def sky_static(seed=4201, rift=False):
    """the nebula: a cloud of TV static where space should be - reality failing (the game re-rolls the grain)"""
    img = void_space(seed) * 0.8
    d = crop(nebula_field(seed + 1, warp_amt=110, base=3))
    a = smooth(0.3, 0.62, d)
    rng = np.random.default_rng(seed + 2)
    grain = rng.random((BH, BW))
    coarse = np.kron(rng.random((BH // 3 + 1, BW // 3 + 1)), np.ones((3, 3)))[:BH, :BW]
    g = 0.55 * grain + 0.45 * coarse
    col = STATIC(np.clip(0.15 + 0.85 * g * (0.55 + 0.45 * d), 0, 1)) * np.array([1.0, 0.9, 0.9])
    # the cloud's thin parts tinted blood, its edge torn into colour fringes
    edge = smooth(0.3, 0.45, d) * (1 - smooth(0.45, 0.62, d))
    col = col * (1 - 0.5 * edge[..., None]) + BLOOD(0.85) * (0.5 * edge)[..., None]
    img = img * (1 - a[..., None]) + col * a[..., None]
    img = scanlines(img, 0.18, 2.0)
    img = glitch(img, seed + 3, bands=9, maxshift=26, chroma=2)
    img = stars_red(img, seed + 4, 0.0005)
    return np.clip(img, 0, 1), a


def static_mask(a):
    return np.clip(a, 0, 1)


def sky_maw(seed=4101):
    """the gravity rift: a maw - a black sun swallowing light, claws reaching in from all sides"""
    img = void_space(seed)
    img, _ = blood_cloud(img, seed + 1, cut=0.45, soft=0.4, amt=0.7)
    r, a = polar()
    n = crop(fbm(seed + 2, base=4))
    spiral = 0.5 + 0.5 * np.cos(a * 3 + np.log(r + 8) * 6 + n * 2)
    ring = np.exp(-((r - 110 - 25 * (n - 0.5)) / 50) ** 2) * (0.5 + 0.5 * spiral)
    img = screen(img, BLOOD(np.clip(0.55 + 0.4 * ring, 0, 1)) * (ring * 0.9)[..., None])
    img = black_sun(img, 0, 0, 58, seed + 3, ring=0.9, flares=0.6)
    rng = np.random.default_rng(seed)
    roots = [(BW / 2 + math.cos(t) * 290, BH / 2 + math.sin(t) * 250, t + math.pi + rng.uniform(-0.15, 0.15))
             for t in np.linspace(0, TAU, 8, endpoint=False) + rng.uniform(0, 0.5)]
    cl = claw_layer(BW, BH, seed + 4, roots, scale=1.25)
    img = img * (1 - 0.92 * cl[..., None])
    img = stars_red(img, seed + 5, 0.0006)
    return np.clip(scanlines(img, 0.05), 0, 1)


def sky_drain(seed=4101):
    """the gravity rift (owner: "differentiate the gravity rift a little more"; the black sun stays the supernova's): a whirlpool -
    space itself twisted down a drain. The blood cloud and the stars are dragged round into spirals, a ragged hole is torn in the
    middle (no ring of fire), and clawed hands are pulled in from every side, smaller as they near it"""
    X, Y = grid()
    r, a = polar()
    rr = np.maximum(r, 1.0)
    twist = 520.0 / np.sqrt(rr + 30.0)                  # tighter towards the middle
    S = 512
    cl = nebula_field(seed + 1, S, warp_amt=60, base=3)
    st = fbm(seed + 2, S, base=5, octaves=5)
    ang = a + twist
    rad = rr * (1.0 + 0.0 * rr)
    u = (np.cos(ang) * rad + S / 2) % S
    v = (np.sin(ang) * rad * 0.94 + S / 2) % S
    d = ndi.map_coordinates(cl, [v, u], order=1, mode="grid-wrap")
    n = ndi.map_coordinates(st, [v, u], order=1, mode="grid-wrap")
    img = void_space(seed) * 0.8
    arms = 0.5 + 0.5 * np.cos(a * 3 + np.log(rr + 6) * 7.5 + n * 2.0)
    pull = smooth(320, 40, r)
    a1 = smooth(0.35, 0.7, d) * (0.55 + 0.45 * arms) * pull
    img = img * (1 - a1[..., None]) + BLOOD(np.clip(0.35 + 0.55 * d * (0.6 + 0.4 * arms), 0, 1)) * a1[..., None]
    ash = smooth(0.6, 0.85, n) * arms * pull * 0.5
    img = img * (1 - ash[..., None]) + ASH(0.45) * ash[..., None]
    # stars smeared into arcs round the drain
    rng = np.random.default_rng(seed + 3)
    for _ in range(34):
        r0, a0 = rng.uniform(70, 300), rng.uniform(0, TAU)
        span = (0.25 + 0.6 * rng.random()) * 60.0 / (r0 + 20.0)
        da = np.angle(np.exp(1j * (a - a0)))
        g = np.exp(-((r - r0) / 1.1) ** 2) * np.exp(-(np.clip(np.abs(da) - span, 0, None) / 0.01) ** 2) * (np.abs(da) < span + 0.05)
        img = screen(img, hexc("ff9a8a") * (g * rng.uniform(0.15, 0.5))[..., None])
    # the hole: ragged, torn, swallowing - a dull red lip, no bright ring
    edge = 52 + 9 * np.cos(a * 7 + n * 6) + 6 * np.cos(a * 13 - n * 4) + 5 * (n - 0.5)
    hole = smooth(edge + 3, edge - 3, r)
    lip = np.exp(-((r - edge) / 6) ** 2)
    img = img * (1 - 0.6 * smooth(edge + 40, edge, r))[..., None]   # darkening into it
    img = img * (1 - hole[..., None])
    img = screen(img, BLOOD(0.6) * (lip * 0.55)[..., None])
    # hands dragged in: big at the edge, small and twisted near the hole
    roots = []
    for k in range(8):
        t = k * TAU / 8 + rng.uniform(-0.2, 0.2)
        dist = 235.0 if k % 2 == 0 else 190.0
        roots.append((BW / 2 + math.cos(t) * dist, BH / 2 + math.sin(t) * dist * 0.9, t + math.pi + 0.35, dist))
    for (rx, ry, ang2, dist) in roots:
        cl2 = claw_layer(BW, BH, int(seed + dist + rx), [(rx, ry, ang2)], scale=0.7 if dist > 200 else 0.5)
        img = img * (1 - 0.9 * cl2[..., None])
    return np.clip(scanlines(img, 0.05), 0, 1)


def flow_drain():
    """the spiral arms of the drain, turned by the game (fast): blood and ash streaming in"""
    S = 512
    yy, xx = np.mgrid[0:S, 0:S].astype(float)
    x, y = xx - S / 2 + 0.5, yy - S / 2 + 0.5
    r, a = np.hypot(x, y), np.arctan2(y, x)
    n = fbm(4121, S, base=6)
    arms = np.clip(np.cos(a * 4 + np.log(r + 8) * 8.5 + n * 2.0) * 0.5 + 0.5, 0, 1) ** 4
    v = arms * smooth(50, 80, r) * smooth(256, 140, r) * (0.45 + 0.55 * n)
    return np.clip(BLOOD(0.55 + 0.4 * v) * v[..., None] * 1.1 + ASH(0.6) * (v * 0.25)[..., None], 0, 1)


def flow_maw():
    """blood spiralling into the maw (additive, turned by the game)"""
    S = 512
    yy, xx = np.mgrid[0:S, 0:S].astype(float)
    x, y = xx - S / 2 + 0.5, yy - S / 2 + 0.5
    r, a = np.hypot(x, y), np.arctan2(y, x)
    n = fbm(4111, S, base=6)
    arms = np.clip(np.cos(a * 3 - np.log(r + 10) * 7 + n * 2.5) * 0.5 + 0.5, 0, 1) ** 3
    v = arms * smooth(62, 95, r) * smooth(255, 150, r) * (0.5 + 0.5 * n)
    return np.clip(BLOOD(0.6 + 0.35 * v) * v[..., None] * 1.2, 0, 1)


def sky_eclipse(seed=4301, hot=1.0):
    """the supernova: a black sun - a dead star's disc ringed with blinding fire"""
    img = void_space(seed)
    img, _ = blood_cloud(img, seed + 1, cut=0.5, soft=0.35, amt=0.55, rmp=EMBER)
    img = black_sun(img, 0, 0, 70, seed + 2, ring=1.0 * hot, flares=1.2)
    img = stars_red(img, seed + 3, 0.0005)
    return np.clip(img, 0, 1)


def flow_flare():
    """streamers of fire round the black sun (additive, centred)"""
    S = 512
    yy, xx = np.mgrid[0:S, 0:S].astype(float)
    x, y = xx - S / 2 + 0.5, yy - S / 2 + 0.5
    r, a = np.hypot(x, y), np.arctan2(y, x)
    n = fbm(4311, S, base=8)
    rays = (0.5 + 0.5 * np.cos(a * 7 + n * 5)) ** 5 + 0.5 * (0.5 + 0.5 * np.cos(a * 13 - n * 4)) ** 7
    v = np.clip(rays * smooth(66, 84, r) * np.exp(-((r - 90) / 80) ** 2), 0, 1)
    return np.clip(EMBER(0.5 + 0.5 * v) * v[..., None], 0, 1)


def shards_layer(seed, n=40, smin=6, smax=26, size=512):
    """tileable obsidian shards: jagged black splinters, red light on their edges (RGBA)"""
    rng = np.random.default_rng(seed)
    S = 2
    al = Image.new("L", (size * S, size * S), 0)
    lit = Image.new("L", (size * S, size * S), 0)
    da, dl = ImageDraw.Draw(al), ImageDraw.Draw(lit)
    for _ in range(n):
        cx, cy = rng.uniform(0, size, 2)
        s = smin + (smax - smin) * rng.random() ** 2.0
        k = int(rng.integers(3, 6))
        rot = rng.uniform(0, TAU)
        stretch = rng.uniform(1.4, 2.6)
        pts = []
        for j in range(k):
            t = rot + j * TAU / k + rng.uniform(-0.3, 0.3)
            rr = s * (stretch if j == 0 else rng.uniform(0.5, 1.0))
            pts.append((math.cos(t) * rr, math.sin(t) * rr))
        for ox in (-size, 0, size):
            for oy in (-size, 0, size):
                P = [((cx + ox + px) * S, (cy + oy + py) * S) for px, py in pts]
                da.polygon(P, fill=255)
                dl.line(P[:2] + P[-1:], fill=255, width=2)  # the lit edge (light from one side)
    a = np.asarray(al.resize((size, size), Image.LANCZOS), float) / 255.0
    l = np.asarray(lit.resize((size, size), Image.LANCZOS), float) / 255.0
    face = blur(a, 3.0)
    col = ASH(0.12 + 0.18 * face)[...] + EMBER(0.8) * np.clip(l * 1.4, 0, 1)[..., None]
    col = col + BLOOD(0.6) * blur(l, 1.5)[..., None] * 0.4
    return np.dstack([np.clip(col, 0, 1) * a[..., None], a])


def sky_shards(seed):
    img = void_space(seed)
    img, _ = blood_cloud(img, seed + 1, cut=0.5, soft=0.4, amt=0.6)
    sh = shards_layer(seed + 2, n=22, smin=10, smax=34)
    a = crop(sh[..., 3])
    img = img * (1 - a[..., None]) + crop(sh[..., :3])
    img = stars_red(img, seed + 3, 0.0005)
    return np.clip(img, 0, 1)


def sky_wound(seed=11401):
    """the entropic scar: a wound torn in space, bleeding light"""
    img = void_space(seed)
    X, Y = grid()
    u = (X * 0.8 + Y * 0.6)
    v = (-X * 0.6 + Y * 0.8)
    n = crop(fbm(seed + 1, base=6))
    w = 18 + 26 * np.exp(-(u / 190) ** 2) + 10 * (n - 0.5)
    gash = np.exp(-(v / w) ** 2) * smooth(330, 160, np.abs(u))
    img = screen(img, BLOOD(np.clip(0.4 + 0.6 * gash, 0, 1)) * gash[..., None])
    img = screen(img, hexc("ffd8b0") * (np.exp(-(v / (w * 0.25)) ** 2) * smooth(260, 80, np.abs(u)) * 0.8)[..., None])
    vv = crop(veins(seed + 2, base=4))
    img = img * (1 - 0.5 * vv[..., None])
    return np.clip(glitch(img, seed + 3, bands=4), 0, 1)


def sky_portal(seed=1701):
    """the Creuss gate: a rip in reality, static and white light behind it"""
    img = void_space(seed)
    X, Y = grid()
    r, a = polar()
    n = crop(fbm(seed + 1, base=7))
    edge = 85 + 30 * np.cos(a * 5 + n * 4) + 18 * np.cos(a * 11)
    inside = smooth(edge + 4, edge - 4, r)
    rng = np.random.default_rng(seed)
    st = STATIC(rng.random((BH, BW)))
    img = img * (1 - inside[..., None]) + (st * 0.6 + hexc("e8f0ff") * 0.4 * np.exp(-(r / 60) ** 2)[..., None]) * inside[..., None]
    rim = np.exp(-((r - edge) / 5) ** 2)
    img = screen(img, BLOOD(0.9) * rim[..., None])
    img = screen(img, BLOOD(0.7) * (np.exp(-np.clip(r - edge, 0, None) / 40) * 0.5 * (1 - inside))[..., None])
    return np.clip(glitch(img, seed + 2, bands=5), 0, 1)


def sky_dark(seed=5601):
    """The Dark: nothing - and in it an eye as wide as the system, open, watching; its world sits where the pupil is"""
    img = void_space(seed) * 0.4
    X, Y = grid()
    W2 = 235.0
    lid = np.clip(1 - (X / W2) ** 2, 0, 1)
    open_ = lid ** 0.6 * 118
    inside = smooth(open_ + 2, open_ - 2, np.abs(Y))
    r = np.hypot(X, Y)
    ang = np.arctan2(Y, X)
    n = crop(fbm(seed + 1, base=8))
    iris = smooth(112, 104, r)
    fib = 0.5 + 0.5 * np.cos(ang * 46 + n * 5)
    col = BLOOD(np.clip(0.35 + 0.45 * fib * smooth(30, 104, r) + 0.15 * n, 0, 1))
    col = screen(col, EMBER(0.75) * (np.exp(-((r - 60) / 22) ** 2) * 0.35)[..., None])
    pupil = smooth(62, 56, r)
    col = col * (1 - pupil[..., None])
    vv = crop(veins(seed + 2, base=5, width=0.03))
    sclera = BONE(0.28 + 0.12 * n)[...] * (1 - 0.6 * vv[..., None]) + BLOOD(0.5) * (0.6 * vv)[..., None]
    eye = col * iris[..., None] + sclera * (1 - iris)[..., None]
    shade = smooth(0, 1, 1 - np.abs(Y) / (open_ + 1e-6))  # the lids' shadow
    eye = eye * (0.35 + 0.65 * shade)[..., None]
    img = img * (1 - inside[..., None]) + eye * inside[..., None]
    lidline = np.exp(-((np.abs(Y) - open_) / 2.5) ** 2) * smooth(W2, W2 - 40, np.abs(X))
    img = screen(img, BLOOD(0.75) * (lidline * 0.8)[..., None])
    return np.clip(img, 0, 1)


def sky_sigil(active):
    """Mallice: a burning circle of power - the nexus is a summoning"""
    seed = 8201 + int(active)
    img = void_space(seed)
    img, _ = blood_cloud(img, seed + 1, cut=0.5, soft=0.4, amt=0.5)
    sg = sigil_layer(BW, BH, 0, 0, 215, seed + 2, runes=26)
    img = screen(img, EMBER(np.clip(0.5 + 0.4 * sg, 0, 1)) * (np.clip(sg, 0, 1) * (0.9 if active else 0.45))[..., None])
    return np.clip(img, 0, 1)


def flow_sigil(seed):
    S = 512
    sg = sigil_layer(S, S, 0, 0, 150, seed, runes=18)
    return np.clip(EMBER(np.clip(0.55 + 0.4 * sg, 0, 1)) * (np.clip(sg, 0, 1) * 0.55)[..., None], 0, 1)


def sky_bastion():
    """Mecatol Rex, the last bastion: a shield dome over the city world, a ring of fortresses and defence platforms,
    searchlights pushing back the red that presses in from the edges"""
    seed = 1801
    X, Y = grid()
    r, a = polar()
    img = void_space(seed)
    # the red presses in from outside: blood cloud and claws, held off at the shield
    img, _ = blood_cloud(img, seed + 1, cut=0.38, soft=0.4, amt=0.95 * 1.0)
    held = smooth(170, 260, r)
    img = img * (0.25 + 0.75 * held)[..., None]
    rng = np.random.default_rng(seed)
    roots = [(BW / 2 + math.cos(t) * 300, BH / 2 + math.sin(t) * 265, t + math.pi) for t in np.linspace(0.3, TAU + 0.3, 7, endpoint=False)]
    cl = claw_layer(BW, BH, seed + 2, roots, scale=0.95)
    img = img * (1 - 0.85 * cl[..., None])
    # inside the shield: steel-dark calm
    calm = 1 - held
    img = img * held[..., None] + STEEL(0.25 + 0.15 * crop(fbm(seed + 3, base=8)))[...] * calm[..., None] * 0.55 + img * calm[..., None] * 0.3
    # the dome: a gold-white rim, a faint hexagon lattice over it
    dome_r = 168
    rim = np.exp(-((r - dome_r) / 6) ** 2)
    hexl = np.minimum.reduce([np.abs(((X * math.cos(t) + Y * math.sin(t)) / 26.0) % 1.0 - 0.5) for t in (0, math.pi / 3, 2 * math.pi / 3)])
    lat_ = smooth(0.46, 0.5, hexl) * smooth(dome_r, dome_r - 70, r) * smooth(0, dome_r * 0.6, r)
    img = screen(img, HOLY(0.85) * (rim * 0.9 + lat_ * 0.14)[..., None])
    img = screen(img, HOLY(0.7) * (np.exp(-np.clip(dome_r - r, 0, None) / 18) * smooth(dome_r + 4, dome_r - 2, r) * 0.25)[..., None])
    # the fortress ring: dark armoured plates on an orbit, lit windows, turrets
    ring_r = 210
    band = smooth(14, 8, np.abs(r - ring_r))
    seg = (0.5 + 0.5 * np.cos(a * 36)) > 0.15
    plates = band * seg
    img = img * (1 - plates[..., None]) + STEEL(0.35 + 0.25 * (np.cos(a * 72) > 0.6))[...] * plates[..., None]
    lights = band * (np.abs(np.cos(a * 72)) > 0.97) * smooth(3, 1, np.abs(r - ring_r))
    img = screen(img, HOLY(0.95) * lights[..., None])
    for k in range(6):  # the bastions on the ring
        t = k * TAU / 6 + 0.26
        bx, by = math.cos(t) * ring_r, math.sin(t) * ring_r
        d = np.maximum(np.abs(X - bx), np.abs(Y - by))
        blk = smooth(15, 12, d)
        img = img * (1 - blk[..., None]) + STEEL(0.5)[None, None, :] * blk[..., None]
        img = screen(img, HOLY(1.0) * (np.exp(-(np.hypot(X - bx, Y - by) / 3.5) ** 2))[..., None])
    img = np.clip(img, 0, 1)
    return img


def flow_searchlights():
    """four searchlight beams sweeping out from the bastion (additive, turned by the game)"""
    S = 512
    yy, xx = np.mgrid[0:S, 0:S].astype(float)
    x, y = xx - S / 2 + 0.5, yy - S / 2 + 0.5
    r, a = np.hypot(x, y), np.arctan2(y, x)
    v = np.zeros_like(r)
    for k in range(4):
        da = np.angle(np.exp(1j * (a - k * TAU / 4)))
        v += np.exp(-(da / (0.05 + 0.0004 * r)) ** 2)
    v = v * smooth(170, 200, r) * smooth(256, 215, r)
    return np.clip(HOLY(0.85) * (v * 0.55)[..., None], 0, 1)


def sky_maw_cabal(seed=5401):
    """the Vuil'raith home: the galaxy's mouth - rings of teeth round a throat of blood"""
    img = void_space(seed)
    r, a = polar()
    n = crop(fbm(seed + 1, base=5))
    throat = smooth(140, 40, r)
    img = img * (1 - throat[..., None]) + FLESH(np.clip(0.2 + 0.6 * n * throat, 0, 1)) * throat[..., None]
    for k, rr in enumerate((150, 118, 90)):
        teeth = (0.5 + 0.5 * np.cos(a * (22 - 4 * k) + k)) ** 6
        t = smooth(rr + 16, rr, r) * smooth(rr - 22, rr - 10, r) * teeth
        img = img * (1 - t[..., None]) + BONE(0.75 + 0.2 * n)[...] * t[..., None]
    img = screen(img, BLOOD(0.75) * (np.exp(-((r - 160) / 30) ** 2) * 0.6)[..., None])
    return np.clip(img, 0, 1)


def sky_artery():
    """hyperlanes: black space with arteries in it (the game paints the lanes themselves)"""
    img = void_space(5301) * 0.8
    v = crop(veins(5302, base=3, width=0.018))
    img = img * (1 - 0.5 * v[..., None]) + BLOOD(0.6) * (v * 0.35)[..., None]
    return np.clip(img, 0, 1)


def flesh_cavern(seed, kind="planet", impact=(0.0, 0.0)):
    """the Fracture: inside a dead god. Folds of flesh, veins, sinew strung across, pools of blood; an egress is an
    opening in the flesh glowing from the other side; the voids are ribcages."""
    X, Y = grid()
    r, a = polar()
    n = crop(nebula_field(seed, warp_amt=150, base=3))
    m = crop(nebula_field(seed + 1, warp_amt=80, base=6))
    folds = 0.5 + 0.5 * np.sin(n * 26 + m * 6)
    shade = np.clip(0.25 + 0.55 * folds * (0.6 + 0.4 * m), 0, 1)
    img = FLESH(shade)
    v = crop(veins(seed + 2, base=4, width=0.03))
    img = img * (1 - 0.6 * v[..., None]) + BLOOD(0.55) * (v * 0.4)[..., None]
    # pustules and blood drops
    rng = np.random.default_rng(seed + 3)
    for _ in range(36):
        px, py = rng.uniform(-250, 250), rng.uniform(-215, 215)
        rr = rng.uniform(2, 8)
        d = np.hypot(X - px, Y - py)
        dot = smooth(rr, rr - 1.2, d)
        img = img * (1 - dot[..., None]) + BLOOD(0.5 + 0.3 * rng.random())[...] * dot[..., None]
        img = screen(img, hexc("ffb090") * (np.exp(-((X - px + rr * 0.35) ** 2 + (Y - py + rr * 0.35) ** 2) / (rr * 0.3) ** 2) * 0.5)[..., None])
    # sinew strung across: pale stretched strands
    S = Image.new("L", (BW * 2, BH * 2), 0)
    dr = ImageDraw.Draw(S)
    for _ in range(7):
        x0, y0 = rng.uniform(0, BW * 2), rng.uniform(0, BH * 2)
        ang = rng.uniform(0, TAU)
        L = rng.uniform(300, 700)
        x1, y1 = x0 + math.cos(ang) * L, y0 + math.sin(ang) * L
        sag = rng.uniform(-60, 60)
        pts = [(x0 + (x1 - x0) * t + sag * math.sin(t * math.pi) * -math.sin(ang), y0 + (y1 - y0) * t + sag * math.sin(t * math.pi) * math.cos(ang))
               for t in np.linspace(0, 1, 16)]
        dr.line(pts, fill=255, width=int(rng.uniform(3, 7)))
    sin_ = np.asarray(S.resize((BW, BH), Image.LANCZOS), float) / 255.0
    img = img * (1 - sin_[..., None]) + BONE(0.55)[None, None, :] * sin_[..., None] * 0.9
    if kind == "egress":
        # an opening: the flesh drawn in radially round a glowing hole
        rad = 0.5 + 0.5 * np.sin(a * 14 + n * 4)
        pull = smooth(230, 60, r)
        img = img * (1 - 0.5 * pull[..., None] * rad[..., None])
        hole = smooth(70, 40, r + 12 * (m - 0.5))
        img = img * (1 - hole[..., None]) + EMBER(np.clip(0.5 + 0.5 * smooth(70, 0, r), 0, 1)) * hole[..., None]
        img = screen(img, EMBER(0.8) * (np.exp(-np.clip(r - 55, 0, None) / 35) * 0.6)[..., None])
    elif kind == "void":
        # a ribcage: bone arches curving across, darkness between
        img = img * 0.55
        for k in range(6):
            yk = -190 + k * 76
            curve = yk + 0.0016 * X ** 2 * (1 if yk < 0 else -1)
            rib = smooth(13, 8, np.abs(Y - curve)) * smooth(250, 150, np.abs(X))
            img = img * (1 - rib[..., None]) + BONE(0.5 + 0.35 * m)[...] * rib[..., None]
        spine = smooth(16, 10, np.abs(X + 6 * np.sin(Y / 40)))
        img = img * (1 - spine[..., None]) + BONE(0.6)[None, None, :] * spine[..., None]
    else:
        ix, iy = impact
        img = img * (1 - 0.3 * smooth(260, 120, np.hypot(X - ix, Y - iy)))[..., None] + 0 * img
    # the dark at the edges of sight, and a red bleed of light from below
    vig = smooth(300, 150, r)
    img = img * (0.35 + 0.65 * vig)[..., None]
    return np.clip(img, 0, 1), np.clip(v, 0, 1)


FRACTURE = [(1, "planet", (150.0, -120.0)), (2, "egress", (0.0, 0.0)), (3, "void", (0.0, 0.0)), (4, "planet", (-160.0, 110.0)),
            (5, "void", (0.0, 0.0)), (6, "egress", (0.0, 0.0)), (7, "planet", (-150.0, -130.0))]


def sky_te_hope():
    """Thunder's Edge's storm (the expedition side): the storm is red-black, but light breaks through - green"""
    X, Y = grid()
    img = void_space(9601)
    dens, r, th, p = vf.cyclone(9602, X, Y)
    eye = smooth(62.0, 104.0, r)
    a = smooth(0.22, 0.62, dens) * eye * (0.25 + 0.75 * smooth(350.0, 200.0, r))
    col = ASH(np.clip(0.15 + 0.7 * dens, 0, 1)) * 0.8 + BLOOD(0.4 + 0.4 * dens) * 0.2
    img = img * (1 - a[..., None]) + col * a[..., None]
    wall = np.exp(-((r - 84.0) / 15.0) ** 2) * (0.55 + 0.45 * p)
    img = screen(img, GREEN(0.85) * (0.75 * wall)[..., None])
    img = screen(img, GREEN(0.6) * (np.exp(-(r / 80) ** 2) * 0.5)[..., None])
    return np.clip(img, 0, 1)


def veil_h(seed, size=256):
    return vf.veil(seed, size)


# ---------------------------------------------------------------- planets: grim, almost dead, each its own
def lat():
    return vf.P3[..., 1]


def k_blackwater(S, s):  # ocean -> oil-black seas, ash continents, dead white poles
    land_n = swarp(s, freq=1.6)
    land = smooth(0.54, 0.58, land_n)
    det = snoise(s + 1, freq=6)
    sea = ramp([(0, "020203"), (0.6, "0c0a0e"), (1, "2a1418")])(np.clip(land_n / 0.56, 0, 1) ** 2)
    sheen = smooth(0.6, 0.8, snoise(s + 4, freq=4)) * (1 - land)
    sea = sea + BLOOD(0.6) * (sheen * 0.25)[..., None]
    ground = ASH(0.3 + 0.45 * det)
    S.alb = sea * (1 - land[..., None]) + ground * land[..., None]
    ice = smooth(0.84, 0.9, np.abs(lat()))
    S.alb = S.alb * (1 - ice[..., None]) + BONE(0.85) * ice[..., None]
    S.clouds = smooth(0.6, 0.86, swarp(s + 2, freq=2.5, amt=0.5)) * 0.55
    S.atmo, S.rim, S.ambient = "5a2a24", "ff2a1a", 0.1


def k_deadforest(S, s):  # lush -> withered grey-brown land, rot, stagnant black-green seas
    land_n = swarp(s, freq=1.7)
    land = smooth(0.46, 0.5, land_n)
    det = snoise(s + 1, freq=5)
    rot = smooth(0.62, 0.7, snoise(s + 5, freq=4))
    sea = ramp([(0, "030605"), (1, "14201a")])(np.clip(land_n / 0.47, 0, 1))
    g = ramp([(0, "14100c"), (0.5, "3e3428"), (0.85, "6a5a44"), (1, "8a7a5e")])(0.2 + 0.7 * det)
    g = g * (1 - 0.6 * rot[..., None]) + SICK(0.3) * (0.6 * rot)[..., None]
    S.alb = sea * (1 - land[..., None]) + g * land[..., None]
    S.clouds = smooth(0.62, 0.88, swarp(s + 2, freq=2.8, amt=0.5)) * 0.45
    S.atmo, S.rim, S.ambient = "4a4a2a", "ff2a1a", 0.1


def k_fleshworld(S, s):  # jungle -> overgrown with something that is alive and shouldn't be
    n = swarp(s, freq=2.2)
    folds = 0.5 + 0.5 * np.sin(n * 24)
    S.alb = FLESH(0.2 + 0.55 * folds * (0.5 + 0.5 * n))
    v = np.exp(-((swarp(s + 3, freq=3.0, amt=0.45) - 0.5) / 0.02) ** 2)
    S.alb = S.alb * (1 - 0.7 * v[..., None]) + BLOOD(0.6) * (0.7 * v)[..., None]
    S.emis = v * 0.55
    S.emis_col = "ff2a10"
    S.atmo, S.rim, S.ambient = "7a1a10", "ff3a1a", 0.12


def k_bruise(S, s):  # lavender -> bruise-coloured bands, sick and swollen
    band = swarp(s, freq=1.2, amt=0.25)
    b = 0.5 + 0.5 * np.sin(lat() * 9 + band * 6)
    S.alb = BRUISE(0.3 + 0.5 * b) * (0.8 + 0.2 * band[..., None])
    S.clouds = smooth(0.62, 0.9, swarp(s + 2, freq=2.4)) * 0.4
    S.atmo, S.rim, S.ambient = "5a2a4a", "ff2a3a", 0.1


def k_bone(S, s):  # desert -> bone and ash dunes, the ribs of something huge half buried
    n = swarp(s, freq=1.8)
    dune = 0.5 + 0.5 * np.sin(lat() * 20 + n * 9)
    S.alb = BONE(0.2 + 0.45 * n + 0.2 * dune)
    can = np.exp(-((snoise(s + 4, freq=3) - 0.5) / 0.02) ** 2)
    S.alb = S.alb * (1 - 0.75 * can[..., None])
    ribs = (np.abs(np.sin(vf.P3[..., 0] * 40)) < 0.12) & (np.abs(lat() - 0.2) < 0.12)
    S.alb = np.where(ribs[..., None], BONE(0.95)[None, None, :] * np.ones_like(S.alb), S.alb)
    S.atmo, S.rim, S.ambient = None, "ff3a1a", 0.12


def k_bloodoasis(S, s):  # Uikos (the Uydai): bone desert, its oases dark as old blood
    k_bone(S, s)
    o = snoise(s + 7, freq=6)
    water = smooth(0.8, 0.84, o)
    S.alb = S.alb * (1 - water[..., None]) + BLOOD(0.35 + 0.2 * o) * water[..., None]
    S.atmo = "6a2a1a"


def k_rust(S, s):  # rust -> dried blood, cracked
    n = swarp(s, freq=2.0)
    cr = snoise(s + 5, freq=7)
    v = 0.2 + 0.5 * n
    S.alb = ramp([(0, "1a0604"), (0.4, "5a1a10"), (0.75, "9a3a22"), (1, "c87a5a")])(np.where(cr > 0.74, v * 0.5, 0.15 + v))
    S.atmo, S.rim, S.ambient = "5a1008", "ff2a1a", 0.1


def k_embers(S, s):  # lava -> charred crust, dull embers in the cracks
    n = swarp(s, freq=2.2)
    c = swarp(s + 7, freq=3.0, amt=0.4)
    crack = np.exp(-((c - 0.5) / 0.035) ** 2)
    S.alb = ramp([(0, "050303"), (0.5, "16100e"), (1, "2e2420")])(0.2 + 0.8 * n)
    S.alb = S.alb * (1 - crack[..., None]) + EMBER(0.55 + 0.35 * crack) * crack[..., None]
    S.emis = np.clip(crack * 1.1, 0, 1)
    S.emis_col = "ff4a10"
    S.atmo, S.rim, S.ambient = "6a1a08", "ff3a1a", 0.12


def k_burning(S, s):  # Phlegethon: the river of fire - rivers of burning blood across black rock
    k_embers(S, s)
    riv = np.exp(-((swarp(s + 9, freq=1.6, amt=0.5) - 0.5) / 0.05) ** 2)
    S.alb = S.alb * (1 - riv[..., None]) + EMBER(0.8) * riv[..., None]
    S.emis = np.clip(S.emis + riv, 0, 1)
    S.atmo = "ff4a10"


def k_deadice(S, s):  # ice -> dead pale ice, red veins frozen under it
    n = swarp(s, freq=1.8)
    S.alb = ramp([(0, "2a2a2e"), (0.6, "8a8890"), (1, "d8d4d4")])(0.35 + 0.5 * n)
    v = np.exp(-((swarp(s + 3, freq=2.5) - 0.5) / 0.02) ** 2)
    S.alb = S.alb * (1 - v[..., None]) + BLOOD(0.45) * v[..., None]
    S.emis = v * 0.45
    S.emis_col = "c01010"
    S.atmo, S.rim, S.ambient = "8a7a7a", "ff2a2a", 0.12


def k_sickly(S, s):  # toxic -> jaundiced bands, dark blotches spreading
    band = swarp(s, freq=1.4, amt=0.4)
    b = 0.5 + 0.5 * np.sin(lat() * 7 + band * 7)
    S.alb = SICK(0.2 + 0.55 * b)
    blot = smooth(0.66, 0.74, snoise(s + 6, freq=4))
    S.alb = S.alb * (1 - 0.75 * blot[..., None])
    S.clouds = smooth(0.62, 0.9, swarp(s + 2, freq=2.6)) * 0.35
    S.atmo, S.rim, S.ambient = "7a7a2a", "ff2a1a", 0.1


def k_bloodgiant(S, s):  # gas -> a giant banded in blood and black, a black storm like an eye
    sw = swarp(s, freq=1.5, amt=0.5)
    b = lat() * 11 + sw * 4
    S.alb = ramp([(0, "080203"), (0.35, "3a0508"), (0.6, "7a0c10"), (0.85, "c03018"), (1, "e88a5a")])(0.5 + 0.45 * np.sin(b))
    spot = np.exp(-(((vf.P3[..., 0] - 0.5) / 0.11) ** 2 + ((vf.P3[..., 1] - 0.22) / 0.07) ** 2))
    S.alb = S.alb * (1 - spot[..., None] * 0.92)
    S.atmo, S.rim, S.ambient = "a01a10", "ff3a1a", 0.12


def k_ash(S, s):  # barren -> grey ash, craters
    n = swarp(s, freq=2.4)
    cr = snoise(s + 5, freq=10)
    v = 0.25 + 0.5 * n
    v = np.where(cr > 0.78, v * 0.5, np.where(cr > 0.72, np.minimum(1, v * 1.25), v))
    S.alb = ASH(v)
    S.atmo, S.rim, S.ambient = None, "ff2a1a", 0.1


def k_husk(S, s):  # steel -> a dead machine world, a few red lights still blinking
    n = snoise(s, freq=2.2)
    det = snoise(s + 1, freq=12)
    u = np.linspace(0, 1, vf.P3.shape[1])[None, :] * np.ones(vf.P3.shape[:2])
    trench = (np.abs(np.sin(u * TAU * 24)) < 0.06) | (np.abs(np.sin(lat() * 30)) < 0.06)
    S.alb = STEEL(0.2 + 0.4 * n + 0.12 * (det - 0.5))
    S.alb = np.where(trench[..., None], S.alb * 0.3, S.alb)
    holes = smooth(0.7, 0.76, snoise(s + 4, freq=5))
    S.alb = S.alb * (1 - 0.8 * holes[..., None])
    lights = trench & (det > 0.68)
    S.emis = lights.astype(float) * 0.8
    S.emis_col = "ff2a10"
    S.atmo, S.rim, S.ambient = None, "ff2a1a", 0.1


def k_bastion(S, s):  # Mecatol Rex: an armoured world - plates, walls, the city lights of the last of everyone
    n = snoise(s, freq=2.0)
    det = snoise(s + 1, freq=14)
    u = np.linspace(0, 1, vf.P3.shape[1])[None, :] * np.ones(vf.P3.shape[:2])
    plate_u = np.abs(np.sin(u * TAU * 16)) < 0.05
    plate_v = np.abs(np.sin(lat() * 18)) < 0.05
    walls = plate_u | plate_v
    S.alb = STEEL(0.35 + 0.3 * n + 0.1 * (det - 0.5))
    S.alb = np.where(walls[..., None], STEEL(0.8)[None, None, :] * np.ones_like(S.alb), S.alb)
    city = (np.abs(np.sin(u * TAU * 60 + n * 3)) < 0.08) | (np.abs(np.sin(lat() * 66 + n * 2)) < 0.08)
    S.emis = np.clip((city & (det > 0.45)).astype(float) * 0.9 + walls * 0.35, 0, 1)
    S.emis_col = "ffd890"
    S.atmo, S.rim, S.ambient = "ffd890", "ffc060", 0.2


def k_sigilworld(S, s):  # Mallice: scorched, a burning sigil carved into it
    k_ash(S, s)
    g = np.exp(-((swarp(s + 3, freq=3) - 0.5) / 0.02) ** 2)
    S.alb = S.alb * (1 - g[..., None]) + EMBER(0.75) * g[..., None]
    S.emis = g
    S.emis_col = "ff5a10"
    S.atmo = "7a2a10"


def k_void(S, s):  # The Dark's world: black, red cracks of something inside
    n = snoise(s, freq=2.0)
    S.alb = VOID(0.1 + 0.3 * n)
    g = np.exp(-((swarp(s + 3, freq=2.4) - 0.5) / 0.025) ** 2)
    S.emis = g * 0.8
    S.emis_col = "c01010"
    S.atmo, S.rim, S.ambient = "3a0606", "ff1a1a", 0.06


def k_cabal(S, s):  # Acheron: as Voidfall's, darker - the holes glow like wounds
    vf.k_cabal(S, s)
    S.alb = S.alb * 0.7
    S.atmo, S.rim = "a01010", "ff2a1a"


def k_glitchworld(S, s):  # the Mirage: a world that isn't there - static where its surface should be
    rng = np.random.default_rng(s)
    g = rng.random(vf.P3.shape[:2])
    n = swarp(s, freq=1.6)
    band = (np.abs(np.sin(lat() * 30 + n * 4)) < 0.3)
    S.alb = np.where(band[..., None], STATIC(g), ASH(0.3 + 0.4 * n))
    S.atmo, S.rim, S.ambient = "8a8a8a", "ff2a2a", 0.12


def k_godeye(S, s):  # Styx: the dead god's eye - it turns to look at you
    x, y, z = vf.P3[..., 0], vf.P3[..., 1], vf.P3[..., 2]
    d = np.arccos(np.clip(z, -1, 1))  # angle from the eye's centre (facing lon 0)
    n = snoise(s, freq=6)
    iris = smooth(0.62, 0.55, d)
    fib = 0.5 + 0.5 * np.cos(np.arctan2(y, x) * 40 + n * 3)
    S.alb = ramp([(0, "1a0c08"), (0.5, "6a2a1e"), (1, "c88a6a")])(0.3 + 0.4 * n)   # the white of it: yellowed, veined
    v = np.exp(-((swarp(s + 3, freq=3.5, amt=0.4) - 0.5) / 0.018) ** 2) * smooth(0.5, 0.9, d)
    S.alb = S.alb * (1 - v[..., None]) + BLOOD(0.6) * v[..., None]
    irc = CYAN(np.clip(0.35 + 0.5 * fib * smooth(0.0, 0.5, d), 0, 1))
    S.alb = S.alb * (1 - iris[..., None]) + irc * iris[..., None]
    pupil = smooth(0.1, 0.06, np.abs(x)) * smooth(0.5, 0.42, d)
    S.alb = S.alb * (1 - pupil[..., None])
    S.emis = iris * (1 - pupil) * 0.7
    S.emis_col = "3ad8ff"
    S.atmo, S.rim, S.ambient = "c05040", "ff2a1a", 0.16


def k_bloodfog(S, s):  # Lethe: a world drowned in red fog, forgetting itself
    band = swarp(s, freq=1.1, amt=0.3)
    b = 0.5 + 0.5 * np.sin(lat() * 6 + band * 5)
    S.alb = ramp([(0, "1a0606"), (0.5, "4a1414"), (1, "8a4a42")])(0.3 + 0.45 * b)
    S.clouds = smooth(0.38, 0.78, swarp(s + 2, freq=1.8, amt=0.6)) * 0.85
    S.atmo, S.rim, S.ambient = "a02a20", "ff4a3a", 0.12


def k_hope(S, s):  # Thunder's Edge: the beacon of hope - green land in swathes, the A.I.'s machinery bare between
    land = swarp(s, freq=1.5, amt=0.45)
    green = smooth(0.46, 0.52, land)
    det = snoise(s + 1, freq=6)
    g = GREEN(0.25 + 0.6 * det)
    u = np.linspace(0, 1, vf.P3.shape[1])[None, :] * np.ones(vf.P3.shape[:2])
    circ = snoise(s + 4, freq=9)
    traces = ((np.abs(np.sin(u * TAU * 48 + circ * 2)) < 0.05) | (np.abs(np.sin(lat() * 52 + circ * 2)) < 0.05)) & (circ > 0.45)
    mach = STEEL(0.35 + 0.35 * snoise(s + 5, freq=14))
    mach = np.where(traces[..., None], CYAN(0.85)[None, None, :] * np.ones_like(mach), mach)
    S.alb = mach * (1 - green[..., None]) + g * green[..., None]
    lakes = smooth(0.72, 0.76, snoise(s + 6, freq=5)) * green
    S.alb = S.alb * (1 - lakes[..., None]) + CYAN(0.5) * lakes[..., None]
    S.emis = np.clip(traces * (1 - green) * 1.0, 0, 1)
    S.emis_col = "3ae8ff"
    S.clouds = smooth(0.6, 0.86, swarp(s + 2, freq=2.6, amt=0.5)) * 0.5
    S.atmo, S.rim, S.ambient = "8af0a0", "6af0c0", 0.22


KINDS = {"ocean": k_blackwater, "lush": k_deadforest, "jungle": k_fleshworld, "lavender": k_bruise, "desert": k_bone,
         "rust": k_rust, "lava": k_embers, "ice": k_deadice, "toxic": k_sickly, "gas": k_bloodgiant, "barren": k_ash,
         "steel": k_husk, "city": k_bastion, "mallice": k_sigilworld, "dark": k_void, "mirage": k_glitchworld, "cabal": k_cabal,
         "styx": k_godeye, "lethe": k_bloodfog, "storm": k_hope, "oasis": k_bloodoasis, "burning": k_burning}
NAMED = dict(vf.NAMED)
NAMED.update({"phlegethon": "burning"})


def planet_kind(p):
    k = p["name"].lower().replace(" ", "")
    if k in NAMED:
        return NAMED[k]
    h = zlib.crc32(p["key"].encode())
    return vf.BY_TRAIT.get(p["trait"], vf.BY_TRAIT[0])[h % 6]


def paint_planet(p):
    kind = planet_kind(p)
    seed = zlib.crc32(p["key"].encode()) % 100000
    S = Surf()
    KINDS[kind](S, seed)
    if p["legendary"] and kind not in ("storm", "styx"):
        S.atmo = "ff6a2a"
    period = 18 + (zlib.crc32(b"spin" + p["key"].encode()) % 18)
    if kind == "city":
        period = 60
    if kind == "styx":
        period = 40
    return kind, S, period


# ---------------------------------------------------------------- the review sheet: tiles as the game composes them
def render_planet(S, R, rot=0.0):
    """the planet as a lit sphere of radius R pixels (RGBA), light from the upper left, the rim on the dark side"""
    n = int(2 * R + 4)
    yy, xx = np.mgrid[0:n, 0:n].astype(float)
    dx, dy = (xx + 0.5 - n / 2) / R, (yy + 0.5 - n / 2) / R
    d2 = dx * dx + dy * dy
    cov = np.clip((1 - np.sqrt(d2)) * R + 0.5, 0, 1)
    nz = np.sqrt(np.clip(1 - d2, 0, 1))
    tilt = 0.32
    py = dy * math.cos(tilt) - nz * math.sin(tilt)
    pz = dy * math.sin(tilt) + nz * math.cos(tilt)
    lon = np.arctan2(dx, pz) + rot
    la = np.arcsin(np.clip(py, -1, 1))
    H, W = S.alb.shape[:2]
    u = ((lon / TAU + 0.5) % 1.0) * W
    v = np.clip((la / math.pi + 0.5) * H, 0, H - 1)

    def samp(m):
        if m.ndim == 2:
            return ndi.map_coordinates(m, [v, u], order=1, mode="grid-wrap")
        return np.stack([ndi.map_coordinates(m[..., k], [v, u], order=1, mode="grid-wrap") for k in range(3)], -1)
    alb = samp(S.alb)
    L = np.array([-0.62, -0.5, 0.6])
    L = L / np.linalg.norm(L)
    lam = np.clip(dx * L[0] + dy * L[1] + nz * L[2], 0, 1)
    col = alb * (S.ambient + (1 - S.ambient) * lam)[..., None]
    if S.clouds is not None:
        c = samp(S.clouds)
        col = col * (1 - c[..., None] * 0.8) + (np.array([0.75, 0.68, 0.66]) * (0.15 + 0.85 * lam)[..., None]) * (c * 0.8)[..., None]
    if S.emis is not None:
        e = samp(S.emis)
        night = np.clip(1 - lam * 1.6, 0, 1)
        col = screen(col, hexc(S.emis_col) * (e * (0.35 + 0.65 * night))[..., None])
    away = np.clip(-(dx * L[0] + dy * L[1]) / math.hypot(L[0], L[1]), 0, 1)
    edge = 1 - nz
    rim = np.clip(away * edge * edge * 1.15, 0, 1)
    col = screen(col, hexc(S.rim) * (rim * 0.8)[..., None])
    if S.atmo:
        f = edge ** 3 * np.clip(lam * 1.6 + 0.15, 0, 1)
        col = screen(col, hexc(S.atmo) * (f * 0.7)[..., None])
    out = np.dstack([np.clip(col, 0, 1), cov])
    if S.atmo:  # its glow into space
        dd = np.sqrt(d2)
        g = (1 / (1 + ((dd - 1) / 0.1) ** 2) * 0.55 + smooth(1.7, 1.0, dd) * 0.35) * (dd > 0.92) * (dd < 1.7)
        out[..., :3] = out[..., :3] * out[..., 3:4] + hexc(S.atmo) * (g * 0.55)[..., None] * (1 - out[..., 3:4])
        out[..., 3] = np.clip(out[..., 3] + g * 0.55, 0, 1)
    return out


def hex_tile(skyimg, pieces, R=180, edge_col="c0100e", lattice_col="5a0a0c"):
    """a tile as the game builds it: the sky in the hex, a faint lattice, the printed edge, planets on top (RGBA)"""
    W, H = int(2 * R) + 2, int(2 * 0.8660254 * R) + 2
    yy, xx = np.mgrid[0:H, 0:W].astype(float)
    dx, dy = xx + 0.5 - W / 2, yy + 0.5 - H / 2
    ax, ay = np.abs(dx), np.abs(dy)
    d = np.maximum(ay - 0.8660254 * R, 0.8660254 * ax + 0.5 * ay - 0.8660254 * R)
    mask = np.clip(0.5 - d, 0, 1)
    im = Image.fromarray(to_u8(skyimg)).resize((W, H), Image.LANCZOS)
    img = np.asarray(im, float) / 255.0 * 0.83
    lh = 0.8660254 * R / 3
    la = np.zeros_like(dx)
    for pj in (dy, 0.8660254 * dx + 0.5 * dy, 0.8660254 * dx - 0.5 * dy):
        q = pj / lh
        dist = np.abs(q - np.floor(q + 0.5)) * lh
        la = np.maximum(la, 1 - dist / max(0.55, R / 220))
    img = img * (1 - 0.12 * la[..., None]) + hexc(lattice_col) * (0.12 * la)[..., None]
    e = -d
    img = img * (0.55 + 0.45 * smooth(0, max(2, R * 0.06), e))[..., None]
    rl = np.clip(1 - np.abs(e - R * 0.045) / max(0.6, R / 200), 0, 1)
    img = img * (1 - 0.35 * rl[..., None]) + hexc(edge_col) * (0.35 * rl)[..., None]
    hi = np.clip(1 - e / 1.8, 0, 1) * (e > -1)
    img = img * (1 - 0.6 * hi[..., None]) + hexc("ff6a5a") * (0.6 * hi)[..., None]
    for S, px, py, pr, rot in pieces:
        pl = render_planet(S, pr * R / 48.0, rot)
        n = pl.shape[0]
        x0, y0 = int(W / 2 + px * R / 48.0 - n / 2), int(H / 2 + py * R / 48.0 - n / 2)
        xa, ya, xb, yb = max(0, x0), max(0, y0), min(W, x0 + n), min(H, y0 + n)
        if xa >= xb or ya >= yb:
            continue
        sub = pl[ya - y0:yb - y0, xa - x0:xb - x0]
        img[ya:yb, xa:xb] = img[ya:yb, xa:xb] * (1 - sub[..., 3:4]) + sub[..., :3] * sub[..., 3:4]
    return np.dstack([np.clip(img, 0, 1), mask])


LAYOUTS = {1: [(0.0, 0.0, 15.0)], 2: [(-14.0, -10.0, 12.0), (14.0, 11.0, 12.0)], 3: [(-15.0, -12.0, 10.5), (15.0, -10.0, 10.5), (0.0, 16.0, 10.5)]}


def sheet(data, path):
    planets = {p["key"]: p for p in data["planets"]}

    def surf(key):
        k, S, _ = paint_planet(planets[key])
        return S

    def tile(skyimg, keys, big=None):
        lay = LAYOUTS.get(len(keys), [])
        pcs = []
        for (key, (x, y, r)) in zip(keys, lay):
            if big:
                r = big
            pcs.append((surf(key), x, y, r, 0.15 if key == "styx" else 0.6))
        return hex_tile(skyimg, pcs)

    items = []
    print("skies", flush=True)
    s0, s1, s2, s3 = sky(0), sky(1), sky(3), sky(6)
    items.append(("A system", tile(s0, ["jord"] if False else ["arcprime"])))
    items.append(("Two planets", tile(s1, ["arnor", "lor"])))
    items.append(("Three planets", tile(s2, ["rigeli", "rigelii", "rigeliii"])))
    items.append(("Burning sigils", tile(s3, ["mehar xull"] if "mehar xull" in planets else ["saudor"])))
    print("nebula", flush=True)
    neb, _ = sky_static()
    items.append(("Nebula: TV static", tile(neb, [])))
    items.append(("Gravity rift: the drain", tile(np.clip(sky_drain() + crop(flow_drain()) * 0.8, 0, 1), [])))
    items.append(("Supernova: black sun", tile(np.clip(sky_eclipse() + crop(flow_flare()) * 0.7, 0, 1), [])))
    sh = sky_shards(4401)
    items.append(("Asteroids: obsidian", tile(sh, [])))
    print("specials", flush=True)
    bast = np.clip(screen(sky_bastion(), crop(flow_searchlights())), 0, 1)
    items.append(("Mecatol Rex: the last bastion", tile(bast, ["mr"], big=17.0)))
    items.append(("Thunder's Edge: hope", tile(sky_te_hope(), ["thundersedge"], big=16.0)))
    f4, _ = flesh_cavern(13304, "planet", (-160.0, 110.0))
    items.append(("Fracture: Styx, the dead god's eye", tile(f4, ["styx"], big=16.0)))
    f7, _ = flesh_cavern(13307, "planet", (-150.0, -130.0))
    items.append(("Fracture: Lethe / Phlegethon", tile(f7, ["lethe", "phlegethon"])))
    f2, _ = flesh_cavern(13302, "egress")
    items.append(("Fracture: egress (a wound)", tile(f2, [])))
    f3, _ = flesh_cavern(13303, "void")
    items.append(("Fracture: the ribcage", tile(f3, [])))
    items.append(("Mallice: the summoning", tile(np.clip(sky_sigil(True) + crop(flow_sigil(8212)) * 0.6, 0, 1), ["mallice"], big=12.0)))
    items.append(("Creuss gate: a rip", tile(sky_portal(), [])))
    items.append(("The Dark", tile(sky_dark(), ["thedark"] if "thedark" in planets else [])))
    items.append(("Entropic scar: a wound", tile(sky_wound(), [])))
    print("planets", flush=True)
    gallery = ["jord", "arcprime", "quann", "lodor", "atlas", "cormund", "everra", "primor", "muaat", "nestphar", "hercant", "mordaiii",
               "acheron", "jol", "arretze", "rokha", "mirage", "lisisii", "cocytus", "uikos"]
    gallery = [k for k in gallery if k in planets]
    pimgs = []
    for k in gallery:
        S = surf(k)
        pimgs.append((planets[k]["name"] + " (" + planet_kind(planets[k]) + ")", render_planet(S, 70, 0.5)))
    print("backdrops", flush=True)
    ng = newgame_backdrop(960, 720)
    gc = ground_concept(560, 330)
    # lay out: tiles 4 across, then planets 5 across, then the backdrop
    TW, TH = items[0][1].shape[1], items[0][1].shape[0]
    cols = 4
    rows = (len(items) + cols - 1) // cols
    pw = 150
    prow = (len(pimgs) + 4) // 5
    Wd = cols * (TW + 20) + 40
    Hd = 90 + rows * (TH + 44) + 40 + prow * (pw + 40) + 60 + ng.shape[0] + 80 + gc.shape[0]
    canvas = Image.new("RGB", (Wd, Hd), (8, 4, 5))
    dr = ImageDraw.Draw(canvas)
    try:
        from PIL import ImageFont
        font = ImageFont.truetype("/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf", 16)
        big = ImageFont.truetype("/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf", 30)
    except Exception:
        font = big = None
    dr.text((30, 26), "COSMIC HATRED - draft tiles (painted art; the game adds the motion)", fill=(255, 90, 70), font=big)
    y = 90
    for i, (name, t) in enumerate(items):
        cx = 30 + (i % cols) * (TW + 20)
        cy = y + (i // cols) * (TH + 44)
        rgba = Image.fromarray(to_u8(t[..., :3])).convert("RGBA")
        rgba.putalpha(Image.fromarray(to_u8(t[..., 3])))
        canvas.paste(rgba, (cx, cy), rgba)
        dr.text((cx + 6, cy + TH + 6), name, fill=(230, 200, 190), font=font)
    y += rows * (TH + 44) + 20
    dr.text((30, y), "Planets - grim, almost dead, each its own (Thunder's Edge is the only living one)", fill=(255, 90, 70), font=font)
    y += 34
    for i, (name, pl) in enumerate(pimgs):
        cx = 40 + (i % 5) * (Wd - 80) // 5
        cy = y + (i // 5) * (pw + 40)
        im = Image.fromarray(to_u8(pl[..., :3])).convert("RGBA")
        im.putalpha(Image.fromarray(to_u8(pl[..., 3])))
        im = im.resize((pw, pw), Image.LANCZOS)
        canvas.paste(im, (cx, cy), im)
        dr.text((cx, cy + pw + 4), name, fill=(220, 190, 180), font=font)
    y += prow * (pw + 40) + 20
    dr.text((30, y), "New Game backdrop", fill=(255, 90, 70), font=font)
    y += 30
    canvas.paste(Image.fromarray(to_u8(ng)), (30, y))
    y += ng.shape[0] + 20
    dr.text((30, y), "Ground battle buildings (concept): jagged, brutalist", fill=(255, 90, 70), font=font)
    canvas.paste(Image.fromarray(to_u8(gc)), (30, y + 28))
    canvas.save(path)
    print("wrote", path)


# ---------------------------------------------------------------- ground battles: jagged brutalist architecture (concept for the game's
# drawn buildings - ground_battle.cpp builds them from blocks; this shows the look they take in Cosmic Hatred)
def ground_concept(w=720, h=420, seed=15001):
    rng = np.random.default_rng(seed)
    yy, xx = np.mgrid[0:h, 0:w].astype(float)
    n = fbm(seed, max(w, h), base=6, octaves=5)[:h, :w]
    img = ASH(np.clip(0.12 + 0.35 * n, 0, 1)) * np.array([1.0, 0.85, 0.82])
    cr = np.exp(-((nebula_field(seed + 1, max(w, h), warp_amt=60, base=5)[:h, :w] - 0.5) / 0.012) ** 2)
    img = img * (1 - 0.5 * cr[..., None]) + EMBER(0.6) * (cr * 0.35)[..., None]  # cracks glowing faintly
    S = 2
    layers = []
    def iso_block(dr_top, dr_l, dr_r, x, y, bw, bd, bh):
        # an isometric slab: top, left and right faces (x, y = its front corner on the ground)
        ix, iy = bw * 0.87, bw * 0.5
        jx, jy = bd * 0.87, bd * 0.5
        top = [(x, y - bh), (x - ix, y - iy - bh), (x - ix + jx, y - iy - jy - bh), (x + jx, y - jy - bh)]
        left = [(x, y), (x - ix, y - iy), (x - ix, y - iy - bh), (x, y - bh)]
        right = [(x, y), (x + jx, y - jy), (x + jx, y - jy - bh), (x, y - bh)]
        dr_top.polygon([(a * S, b * S) for a, b in top], fill=255)
        dr_l.polygon([(a * S, b * S) for a, b in left], fill=255)
        dr_r.polygon([(a * S, b * S) for a, b in right], fill=255)
    T, L, R = (Image.new("L", (w * S, h * S), 0) for _ in range(3))
    sp = Image.new("L", (w * S, h * S), 0)
    win = Image.new("L", (w * S, h * S), 0)
    dt, dl, drr, dsp, dw = ImageDraw.Draw(T), ImageDraw.Draw(L), ImageDraw.Draw(R), ImageDraw.Draw(sp), ImageDraw.Draw(win)
    spots = sorted([(rng.uniform(0.08, 0.92) * w, rng.uniform(0.25, 0.62) * h) for _ in range(9)], key=lambda q: q[1])
    for (x, y) in spots:
        bw, bd, bh = rng.uniform(40, 90), rng.uniform(30, 70), rng.uniform(50, 150)
        iso_block(dt, dl, drr, x, y, bw, bd, bh)
        if rng.random() < 0.6:  # a narrower block stacked on it, off centre
            iso_block(dt, dl, drr, x + rng.uniform(-8, 8), y - bh - 2 + bh, bw * 0.55, bd * 0.6, bh + rng.uniform(30, 70))
        for _ in range(int(rng.integers(1, 4))):  # spikes jutting out at angles
            sx, sy = x + rng.uniform(-bw * 0.6, bd * 0.6), y - bh - rng.uniform(0, 30)
            ang = -math.pi / 2 + rng.uniform(-0.7, 0.7)
            L2 = rng.uniform(30, 90)
            dsp.polygon([((sx - 5) * S, sy * S), ((sx + 5) * S, sy * S), ((sx + math.cos(ang) * L2) * S, (sy + math.sin(ang) * L2) * S)], fill=255)
        for _ in range(int(rng.integers(2, 6))):  # slit windows on the left face
            wx = x - rng.uniform(0.15, 0.85) * bw * 0.87
            wy = y - rng.uniform(0.25, 0.8) * bh
            if rng.random() < 0.5:
                dw.rectangle([wx * S, wy * S, (wx + 3) * S, (wy + rng.uniform(10, 24)) * S], fill=255)
    get = lambda im: np.asarray(im.resize((w, h), Image.LANCZOS), float) / 255.0
    t, l, r, s2, wi = get(T), get(L), get(R), get(sp), get(win)
    conc = lambda k: ASH(np.clip(k + 0.1 * (n - 0.5), 0, 1))
    img = img * (1 - l[..., None]) + conc(0.35) * l[..., None]
    img = img * (1 - r[..., None]) + conc(0.18) * r[..., None]
    img = img * (1 - t[..., None]) + conc(0.5) * t[..., None]
    img = img * (1 - s2[..., None]) + hexc("120808") * s2[..., None]
    img = screen(img, BLOOD(0.9) * (wi * l)[..., None])
    img = screen(img, BLOOD(0.7) * (blur(wi * l, 3) * 0.7)[..., None])
    img = img * (0.75 + 0.25 * (1 - yy / h))[..., None] + BLOOD(0.5) * (0.12 * (yy / h))[..., None]
    return np.clip(scanlines(img, 0.04), 0, 1)


# ---------------------------------------------------------------- the New Game backdrop
def newgame_backdrop(w=1280, h=960):
    """a black sun over a red sky boiling with cloud, a brutalist ruin of slabs and spikes, and from the dark below
    claws reaching for the light"""
    size = max(w, h)
    yy, xx = np.mgrid[0:h, 0:w].astype(float)
    fx, fy = xx / w, yy / h
    v = fbm(14001, size, base=2, octaves=6)[:h, :w]
    cl = nebula_field(14002, size, warp_amt=160, base=3)[:h, :w]
    img = BLOOD(np.clip(0.35 + 0.55 * cl * (1.1 - fy * 0.6), 0, 1))
    img = img * (0.7 + 0.3 * v[..., None])
    lane = nebula_field(14003, size, warp_amt=90, base=4)[:h, :w]
    img = img * (1 - 0.55 * smooth(0.62, 0.86, lane))[..., None]
    # the black sun
    cx, cy, r = 0.5 * w, 0.2 * h, 0.085 * w
    d = np.hypot(xx - cx, yy - cy)
    a = np.arctan2(yy - cy, xx - cx)
    n = fbm(14004, size, base=6)[:h, :w]
    rays = (0.5 + 0.5 * np.cos(a * 13 + n * 6)) ** 3
    corona = np.exp(-np.clip(d - r, 0, None) / (r * 0.7)) * (0.4 + 0.6 * rays) * (d > r * 0.95)
    img = screen(img, EMBER(np.clip(0.5 + 0.5 * corona, 0, 1)) * (corona * 0.95)[..., None])
    img = screen(img, hexc("fff0d0") * (np.exp(-((d - r) / (r * 0.04)) ** 2))[..., None])
    img = img * (1 - smooth(r, r * 0.95, d))[..., None]
    # the ruin: brutalist slabs - stepped blocks, slits for windows, broken spikes - black against the sky
    rng = np.random.default_rng(14005)
    S = 2
    ru = Image.new("L", (w * S, h * S), 0)
    lit = Image.new("L", (w * S, h * S), 0)
    dr, dl = ImageDraw.Draw(ru), ImageDraw.Draw(lit)
    x = -30.0
    while x < w + 30:
        bw = rng.uniform(0.05, 0.12) * w
        mid = abs((x + bw / 2) / w - 0.5)
        top = h * (0.52 + 0.25 * mid * 2 * rng.uniform(0.6, 1.0) + 0.06 * rng.random())
        steps = int(rng.integers(1, 4))
        xx0, tt = x, top
        for k in range(steps):  # stepped like a ziggurat, each step a little narrower
            inset = bw * 0.12 * k
            dr.rectangle([(xx0 + inset) * S, (tt - k * 0.05 * h) * S, (xx0 + bw - inset) * S, h * S], fill=255)
        crown = tt - (steps - 1) * 0.05 * h
        if rng.random() < 0.7:  # spikes off the crown, leaning
            for _ in range(int(rng.integers(1, 4))):
                sx = xx0 + rng.uniform(0.15, 0.85) * bw
                sw2 = rng.uniform(4, 10)
                dr.polygon([((sx - sw2) * S, crown * S + 4), ((sx + sw2) * S, crown * S + 4),
                            ((sx + rng.uniform(-30, 30)) * S, (crown - rng.uniform(50, 160)) * S)], fill=255)
        for _ in range(int(rng.integers(2, 7))):  # slit windows, a few lit red
            wx = xx0 + rng.uniform(0.15, 0.8) * bw
            wy = crown + rng.uniform(0.03, 0.3) * h
            if rng.random() < 0.35:
                dl.rectangle([wx * S, wy * S, (wx + rng.uniform(3, 7)) * S, (wy + rng.uniform(14, 40)) * S], fill=255)
        x += bw * rng.uniform(0.85, 1.05)
    ruin = np.asarray(ru.resize((w, h), Image.LANCZOS), float) / 255.0
    lights = np.asarray(lit.resize((w, h), Image.LANCZOS), float) / 255.0
    rim = np.clip(ruin - ndi.shift(ruin, (4, 2), order=1), 0, 1)
    img = img * (1 - ruin[..., None]) + hexc("0a0405") * ruin[..., None]
    img = screen(img, EMBER(0.7) * (rim * 0.7)[..., None])
    img = screen(img, BLOOD(0.85) * (lights * ruin)[..., None])
    img = screen(img, BLOOD(0.7) * (blur(lights * ruin, 4) * 0.8)[..., None])
    # claws rising from the dark in front, reaching for the sun
    roots = [(w * f, h + 30, -math.pi / 2 + t) for f, t in ((0.12, 0.35), (0.3, 0.12), (0.52, -0.05), (0.7, -0.18), (0.9, -0.4))]
    cl2 = claw_layer(w, h, 14006, roots, scale=3.2)
    img = img * (1 - cl2[..., None]) + hexc("050203") * cl2[..., None]
    # (no tears baked in: the game runs its glitches over it)
    vig = 1 - 0.45 * np.clip(np.hypot(fx - 0.5, fy - 0.45) * 1.5 - 0.3, 0, 1)
    return np.clip(scanlines(img * vig[..., None], 0.05), 0, 1)


# ---------------------------------------------------------------- the packs
STYLE = [  # the look's colours for the game (src/ui/voidfall.cpp Style)
    "style look 1",
    "style lattice 5a0a0c", "style latticek 40", "style shimmer ff2010", "style edge ff6a5a", "style rule c0100e",
    "style base 0a0204", "style lane 8a0606 c0100e ffb0a0", "style lanedot ff3020", "style star ffd0c0 ff6a4a ffe8e0",
    "style ring ff6a5a", "style night 140000", "style tendril 3a0204 c0100e ff2010",
    "style sunbreath 0", "style nebtendrils 0", "style glitch 1",
]


def main(data, out, prev=None):
    os.makedirs(out, exist_ok=True)
    if prev:
        os.makedirs(prev, exist_ok=True)
    index = ["# Cosmic Hatred tileset (tools/gen_hatred.py) - the same format as Voidfall's (tools/gen_voidfall.py)",
             "# sky NAME FLOW MOTION SPEED VEIL_RGB TWINKLES [FLOW2 MOTION2 SPEED2]   MOTION: drift | turn | slide | static (a grey mask)",
             "# planet KEY KIND PERIOD_S AMBIENT ATMO_RGB RIM_RGB EMIS_RGB HAS_EMIS HAS_CLOUDS",
             "# pulse SKY MASK RGB PERIOD_S DIR   (DIR 0: a heartbeat - the whole mask throbs)"] + STYLE
    pc, mi = [], []

    def add(name, a, kind="jpg", q=88):
        h, w = a.shape[:2]
        if kind == "jpg":
            pc.append((name, jpg(a, q)))
            mi.append((name, jpg(a, q - 4, w // 2, h // 2)))
        else:
            pc.append((name, png_rgba(a)))
            mi.append((name, png_rgba(a, w // 2, h // 2)))
        if prev:
            im = Image.fromarray(to_u8(a[..., :3] if a.ndim == 3 else a))
            im.thumbnail((256, 256))
            im.save(os.path.join(prev, name + ".png"))

    add("newgame", newgame_backdrop(), q=86)
    print("newgame backdrop", flush=True)
    for k in range(4):
        add("veil%d" % k, veil_h(9100 + k), q=86)
    skies, pulses = [], []
    for k in range(8):
        add("star%d" % k, sky(k))
        skies.append("sky star%d veil%d drift 0.8 %s 6" % (k, k % 4, SKY_STYLES[k][1]))
        if "veins" in SKY_STYLES[k][0]:  # the veins throb like a heartbeat
            add("vmask%d" % k, crop(veins(12000 + 41 * k + 3, base=3)), q=90)
            pulses.append("pulse star%d vmask%d 8a0606 %.2f 0" % (k, k, 1.2 + 0.07 * k))
        print("sky", k, flush=True)
    neb, nm = sky_static(4201)
    neb2, nm2 = sky_static(6801)
    portal = sky_portal()
    _, pa = polar()
    r, a = polar()
    n = crop(fbm(1702, base=7))
    pmask = smooth(85 + 30 * np.cos(a * 5 + n * 4) + 18 * np.cos(a * 11) + 4, 85 + 30 * np.cos(a * 5 + n * 4) + 18 * np.cos(a * 11) - 4, r)
    shards = shards_layer(4411, n=22, smin=10, smax=34)
    wound = sky_wound()
    specials = [
        ("41", sky_drain(4101), ("flow_drain", flow_drain(), "turn", "1.1"), "ff2010", 2),
        ("67", sky_drain(6701), ("flow_drain", None, "turn", "0.9"), "ff2010", 2),
        ("42", neb, ("smask42", nm, "static", "1"), "ff6050", 0),
        ("68", neb2, ("smask68", nm2, "static", "1"), "ff6050", 0),
        ("43", sky_eclipse(4301), ("flow_flare", flow_flare(), "turn", "0.22"), "ff5020", 2),
        ("80", sky_eclipse(8001, 0.8), ("flow_flare", None, "turn", "-0.28"), "ff5020", 2),
        ("81", sky_eclipse(8101, 0.6), ("flow_flare", None, "turn", "0.3"), "ff5020", 2),
        ("44", sky_shards(4401), ("shards", shards, "slide", "0.8"), "ff3020", 4),
        ("45", sky_shards(4501), ("shards", None, "slide", "-0.7"), "ff3020", 4),
        ("79", sky_shards(7901), ("shards", None, "slide", "0.6"), "ff3020", 4),
        ("56", sky_dark(), (None, None, "drift", "0.4"), "600808", 0),
        ("17", portal, ("pmask17", pmask, "static", "1"), "ffd0c0", 3),
        ("54", sky_maw_cabal(), (None, None, "drift", "0.9"), "ff2010", 3),
        ("82a", sky_sigil(False), ("flow_sigil", flow_sigil(8211), "turn", "0.2"), "ff4010", 3),
        ("82b", sky_sigil(True), ("flow_sigil_on", flow_sigil(8212), "turn", "0.8"), "ff6020", 3),
        ("18", sky_bastion(), ("flow_search", flow_searchlights(), "turn", "0.12"), "ffd890", 4),
        ("hyper", sky_artery(), (None, None, "drift", "0.5"), "c01010", 3),
        ("d121", sky_drain(12101), ("flow_drain", None, "turn", "0.9"), "ff2010", 2, ("shards", "slide", "0.4")),
        ("d120", neb, ("smask42", None, "static", "1"), "ff6050", 0, ("shards", "slide", "-0.5")),
        ("d36", sky_shards(3601), ("shards", None, "slide", "0.5"), "ff5020", 4),
        ("scar", wound, (None, None, "drift", "0.6"), "ff2010", 3),
        ("te", sky_te_hope(), ("flow_te", vf.flow_te(), "turn", "0.35"), "8af0a0", 4),
    ]
    add("wmask", crop(veins(11403, base=4)), q=90)
    pulses.append("pulse scar wmask ff2010 1.5 0")
    for k, kind, imp in FRACTURE:
        img, vmask = flesh_cavern(13300 + k, kind, imp)
        specials.append(("frac%d" % k, img, (None, None, "drift", "0.35"), "c01010", 0))
        add("fmask%d" % k, vmask, q=90)
        # the dead god's heart: a slow, failing beat in its veins; the wounds pulse inward
        pulses.append("pulse frac%d fmask%d %s %s %d" % (k, k, "ff3010" if kind == "egress" else "a01008",
                                                       "2.4" if kind == "egress" else "2.9", -1 if kind == "egress" else 0))
        print("fracture", k, kind, flush=True)
    made = set()
    for name, img, (fname, fimg, motion, speed), vtint, tw, *second in specials:
        add(name, img)
        if fname and fname not in made and fimg is not None:
            if fname == "shards":
                add(fname, fimg, kind="png")
            elif motion == "static":
                add(fname, fimg, q=90)
            else:
                add(fname, fimg, q=86)
            made.add(fname)
        line = "sky %s %s %s %s %s %d" % (name, fname or "veil%d" % (zlib.crc32(name.encode()) % 4), motion, speed, vtint, tw)
        if second:
            line += " %s %s %s" % second[0]
        skies.append(line)
        print("sky", name, flush=True)
    index += skies + pulses
    kinds = {}
    for p in data["planets"]:
        kind, S, period = paint_planet(p)
        key = p["key"]
        add("p_" + key, S.alb, q=90)
        he, hc = S.emis is not None, S.clouds is not None
        if he:
            add("e_" + key, S.emis, q=86)
        if hc:
            add("c_" + key, S.clouds, q=86)
        index.append("planet %s %s %d %.2f %s %s %s %d %d" % (key, kind, period, S.ambient, S.atmo or "-", S.rim, S.emis_col, int(he), int(hc)))
        kinds.setdefault(kind, []).append(p["name"])
    for k, v in sorted(kinds.items()):
        print("planets %-11s %2d: %s" % (k, len(v), ", ".join(v)))
    idx = ("\n".join(index) + "\n").encode()
    pc.append(("index.txt", idx))
    mi.append(("index.txt", idx))
    write_pack(os.path.join(out, "hatred-pc.dat"), pc)
    write_pack(os.path.join(out, "hatred-miyoo.dat"), mi)


if __name__ == "__main__":
    import json
    data = json.load(open(sys.argv[1]))
    if len(sys.argv) > 3 and sys.argv[2] == "--sheet":
        sheet(data, sys.argv[3])
    else:
        main(data, sys.argv[2], sys.argv[3] if len(sys.argv) > 3 else None)
