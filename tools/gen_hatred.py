#!/usr/bin/env python3
"""The Cosmic Hatred tileset's art, 0.88.1 - drawn again from nothing (the owner, 2026-11-25 16:52: the 0.88.0 version kept
Voidfall's triangle sheen, and its planets and some layers looked as if copied over from Voidfall - "make the cosmic hatred
one with the creative passion you had ... as original and creative" as Artificial).

The idea: an ENGRAVING. The pulp horror of the 1920s and 30s was illustrated in ink - etchings, woodcuts, scratchboard - and
that is how this galaxy is shown: everything scratched in bone-white out of black, shaded with engraved lines, and blood red
the only colour. The owner's brief, point by point:
  * the galaxy hates you, reality bending and contorting: spirals that pull everything in (the gravity rift), eyes opening
    in the dark (the game draws them now and then instead of twinkling stars), a galaxy that is an eye, a moon that is a
    skull, briars reaching in, the sky cracked like old porcelain;
  * nebulae are clouds of TV static, glitches in reality - etched clouds full of static, and in one of them, if you look,
    a face;
  * planets grim and almost dead, each its own - engraved (the game hatches them by their light), drowned, withered,
    bruised, bone deserts with ribs in the sand, dried blood, dead ice, some with an eye, some stitched shut, some cracked;
  * jagged brutalist architecture: the ground battles' concrete (the game draws it), and here Mecatol Rex's star fort;
  * the Fracture: the inside of a dead god - ribs vaulting like a cathedral's, veins (light runs down them), wounds;
  * Thunder's Edge the only beacon of hope: the only green in the whole tileset, growing over its exposed machinery;
  * Mecatol Rex the last bastion: an engraved fortification plan - bastions, ravelins, a moat - searchlights sweeping;
  * the supernova a black sun with an engraved corona (the owner liked the black sun).
Nothing here comes from the Voidfall art: no painted clouds, no lattice, no sheen. Only plain number helpers are shared.

Same pack format and engine as the other painted tilesets (src/ui/voidfall.cpp; the engine's Cosmic Hatred look: no lattice,
an engraved plate edge, hatched planets, eyes, spiral wormholes, a thorn crown round planets, briars in battles).

usage: gen_hatred.py DATA.json OUT_DIR [PREVIEW_DIR]        (DATA.json = `ti4 --dumpdata`; `make hatred`)
       gen_hatred.py DATA.json --sheet SHEET.png            (the review sheet: the skies, and the planets engraved)
"""
import math
import os
import sys
import zlib

import numpy as np
from PIL import Image, ImageDraw, ImageFont
from scipy import ndimage as ndi
from scipy.spatial import cKDTree

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import gen_voidfall as vf  # noqa: E402  (only number helpers: noise, the pack writer)
from gen_voidfall import (TAU, BW, BH, PW, PH, VS, hexc, smooth, fbm, crop, grid, snoise, swarp,  # noqa: E402
                          write_pack, jpg, png_rgba, to_u8, nebula_field)
from gen_artificial import Pen  # noqa: E402  (anti-aliased line art helper)
from gen_voidfall import K, FS  # noqa: E402  (0.91.9: VF_SCALE - the 4K pack paints everything K times as large)

# (0.91.9) shapes, Pen coordinates and line widths are in DESIGN units: a sky 512 x 444, a veil 256 across. The arrays (grid(),
# crop(), fbm(), the planets' maps) are K times as large; the Pen draws in design units and hands back masks at K x.
BW, BH = 512, 444
VS = 256

# ---------------------------------------------------------------- ink, bone, blood
INK, BONE, BONE2, ASHC, BLOOD, EMBER, GREEN = "050202", "e6dac4", "b4a892", "6e665c", "a00e0a", "ff4014", "3fd86a"


def blur(a, s):
    s = s * K  # (design units -> pixels)
    if a.ndim == 3:
        return np.stack([ndi.gaussian_filter(a[..., k], s, mode="nearest") for k in range(a.shape[2])], -1)
    return ndi.gaussian_filter(a, s, mode="nearest")


def plate():
    """the black plate, with a whisper of warm unevenness"""
    n = crop(fbm(9101, base=3, octaves=5))
    return hexc(INK) + (hexc("0e0606") - hexc(INK)) * n[..., None]


def scratch(img, white, col=BONE, k=1.0):
    """scratch a mask (0..1) out of the plate in a colour"""
    w = np.clip(white * k, 0, 1)[..., None]
    return img * (1 - w) + hexc(col) * w


def glow(img, mask, col, k=1.0):
    return np.clip(img + hexc(col) * (np.clip(mask, 0, 1) * k)[..., None], 0, 1)


def etch(B, psi, g=None, gmin=1e-3):
    """engraved lines: the isolines of psi (one a unit apart), each as wide as B (0..1) of the gap between them -
    thin in the dark, swelling where it is light, as a burin cuts. g: |grad psi| per pixel (worked out if not given)"""
    if g is None:
        gy, gx = np.gradient(psi)
        g = np.hypot(gx, gy)
    else:
        g = g / K  # (a slope worked out in design units -> per pixel)
    g = np.maximum(g, gmin / K)
    f = np.abs(psi - np.round(psi)) * 2.0
    B = np.clip(B, 0, 1)
    return np.clip((B - f) / (2.0 * g) + 0.5, 0, 1) * (B > 0.01)


def etch_px(width, psi, g):
    """lines of a set width in pixels (not a share of the gap): for fields whose lines spread far apart (spirals, rays)"""
    return etch(np.clip(width * g, 0, 1), psi, g)


def polar_at(cx=0.0, cy=0.0):
    x, y = grid()
    return np.hypot(x - cx, y - cy), np.arctan2(y - cy, x - cx)


def stipple(dens, seed, rmin=0.5, rmax=1.2, n=1600):
    """ink dots scattered where dens (0..1) says"""
    rng = np.random.default_rng(seed)
    p = Pen()
    h, w = dens.shape
    for _ in range(n):
        x, y = rng.uniform(0, w), rng.uniform(0, h)
        if rng.random() < dens[int(y), int(x)]:
            p.circle(x / K, y / K, rng.uniform(rmin, rmax))  # (dens: pixels; the Pen: design units)
    return p.mask()


def stars(img, seed, n=40, red=1):
    """pinpricks; a few with a scratched cross; one or two in red"""
    rng = np.random.default_rng(seed)
    p, q = Pen(), Pen()
    for i in range(n):
        x, y = rng.uniform(6, BW - 6), rng.uniform(6, BH - 6)
        b = rng.random() ** 2.4
        (q if i < red else p).circle(x, y, 0.5 + 1.2 * b)
        if b > 0.55:
            L = 3 + 8 * b
            (q if i < red else p).line([(x - L, y), (x + L, y)], 0.45)
            (q if i < red else p).line([(x, y - L), (x, y + L)], 0.45)
    img = scratch(img, p.mask(), BONE)
    return glow(scratch(img, q.mask(), "d0281a"), blur(q.mask(), 2.0), BLOOD, 0.8)


def grain(img, seed, amt=0.035):
    rng = np.random.default_rng(seed)
    return np.clip(img + (rng.random(img.shape[:2]) - 0.5)[..., None] * amt, 0, 1)


def hexmask(R=256.0):
    x, y = grid()
    ax, ay = np.abs(x), np.abs(y)
    d = np.maximum(ay - 0.8660254 * R, 0.8660254 * ax + 0.5 * ay - 0.8660254 * R)
    return np.clip(0.5 - d, 0, 1)


# ---------------------------------------------------------------- open space: eight engravings of the hostile dark
def sky_void(seed):  # 0: the void, stippled - dust in drifts, a few cold pinpricks
    img = plate()
    d = crop(nebula_field(seed, warp_amt=80))
    img = scratch(img, stipple(smooth(0.45, 0.9, d) * 0.85, seed + 1, n=2600), BONE2, 0.85)
    x, y = grid()
    img = scratch(img, etch(0.12 * smooth(0.55, 0.85, d), (x * 0.7 + y * 0.7) / 4.0), ASHC, 0.6)
    return stars(img, seed + 2, 36)


def sky_eyegalaxy(seed):  # 1: a far galaxy engraved in rings - and its core is an eye
    rng = np.random.default_rng(seed)
    img = sky_void(seed)
    x, y = grid()
    ex, ey = rng.choice([-1, 1]) * rng.uniform(70, 130), rng.choice([-1, 1]) * rng.uniform(50, 100)
    rot, sq = rng.uniform(0, math.pi), 0.72
    u = (x - ex) * math.cos(rot) + (y - ey) * math.sin(rot)
    v = (-(x - ex) * math.sin(rot) + (y - ey) * math.cos(rot)) / sq
    r, a = np.hypot(u, v), np.arctan2(v, u)
    arms = 0.5 + 0.5 * np.cos(2 * a - 3.0 * np.log(r / 18.0 + 1e-3))
    prof = np.exp(-r / 55.0)
    img = img * (1 - smooth(130, 40, r) * 0.9)[..., None]
    img = scratch(img, etch(0.62 * prof * (0.2 + 0.8 * arms ** 3), r / 3.4), BONE, 0.9)
    img = glow(img, np.exp(-(r / 13.0) ** 2), "c81810", 1.0)  # the iris
    pupil = smooth(3.2, 2.0, np.abs(u)) * smooth(13.0, 9.0, np.abs(v) * sq)
    return img * (1 - pupil)[..., None]


def sky_currents(seed):  # 2: currents in the dark, engraved as old engravers drew wind and water - parallel lines, swelling and thinning
    img = plate()
    x, y = grid()
    n = blur(crop(fbm(seed, base=2, octaves=4)), 3) - 0.5
    n2 = blur(crop(fbm(seed + 9, base=3, octaves=3)), 2) - 0.5
    psi = (y * 0.93 + x * 0.36 + 70.0 * n + 22.0 * np.sin(x / 70.0 + 6 * n2)) / 3.4
    band = smooth(0.38, 0.8, crop(fbm(seed + 5, base=2, octaves=3))) * (0.55 + 0.45 * (0.5 + 0.5 * np.sin(psi / 9.0)))
    img = scratch(img, etch(0.42 * band, psi), BONE2, 0.75)
    return stars(img, seed + 1, 30)


def sky_crackle(seed):  # 3: the sky cracked like old porcelain, blood seeping through a few of the cracks
    rng = np.random.default_rng(seed)
    img = sky_void(seed + 3)
    x, y = grid()
    pts = np.stack([rng.uniform(-300, 300, 70), rng.uniform(-260, 260, 70)], -1)
    d, lab = cKDTree(pts).query(np.stack([x.ravel(), y.ravel()], -1), k=2)
    gap = (d[:, 1] - d[:, 0]).reshape(x.shape)
    crack = np.clip(1 - gap / 1.4, 0, 1)
    region = smooth(0.35, 0.65, crop(fbm(seed + 7, base=2, octaves=3)))
    img = scratch(img, crack * region, BONE2, 0.75)
    bleed = crack * smooth(150, 30, np.hypot(x - pts[0, 0] * 0.4, y - pts[0, 1] * 0.4))
    return glow(scratch(img, bleed, "b0180e", 0.9), blur(bleed, 3.0), BLOOD, 1.2)


def briars_mask(seed, roots, scale=1.0):
    """black thorned briars (silhouette) and the bone scratch along their lit side"""
    rng = np.random.default_rng(seed)
    body, lit = Pen(), Pen()
    for (x, y, ang) in roots:
        for stem in range(3):
            a = ang + rng.uniform(-0.5, 0.5)
            w = rng.uniform(4.0, 7.0) * scale
            px, py = x, y
            for k in range(26):
                a += rng.normal(0, 0.12) + 0.03
                L = 9 * scale
                qx, qy = px + math.cos(a) * L, py + math.sin(a) * L
                ww = max(1.0, w * (1 - k / 28))
                body.line([(px, py), (qx, qy)], ww)
                lit.line([(px - math.sin(a) * ww * 0.45, py + math.cos(a) * ww * 0.45), (qx - math.sin(a) * ww * 0.45, qy + math.cos(a) * ww * 0.45)],
                         max(0.5, ww * 0.18))
                if k % 2 == 0:
                    sd = 1 if (k // 2) % 2 else -1
                    tl = ww * 2.2 + 2
                    nx, ny = -math.sin(a) * sd, math.cos(a) * sd
                    body.poly([(qx - math.cos(a) * ww * 0.6, qy - math.sin(a) * ww * 0.6), (qx + math.cos(a) * ww * 0.4, qy + math.sin(a) * ww * 0.4),
                               (qx + nx * tl - math.cos(a) * tl * 0.5, qy + ny * tl - math.sin(a) * tl * 0.5)])
                px, py = qx, qy
                if px < -40 or px > BW + 40 or py < -40 or py > BH + 40:
                    break
    return body.mask(), lit.mask()


def sky_briars(seed):  # 4: a pale mist, and briars growing in across it
    rng = np.random.default_rng(seed)
    img = plate()
    x, y = grid()
    mist = smooth(330, 40, np.hypot(x - 120, y + 90)) * smooth(0.3, 0.8, crop(fbm(seed, base=3)))
    img = scratch(img, etch(0.5 * mist, (x * 0.6 - y * 0.8) / 3.6), BONE2, 0.9)
    body, lit = briars_mask(seed, [(BW + 10, BH * 0.62, math.pi + 0.35), (BW * 0.7, BH + 10, -math.pi / 2 - 0.4), (BW + 10, BH * 0.2, math.pi - 0.1)], 1.5)
    img = img * (1 - body)[..., None] + hexc(INK) * body[..., None]
    img = scratch(img, lit, BONE, 0.7)
    return stars(img, seed + 3, 22)


def sky_skullmoon(seed):  # 5: a dead moon hanging over the corner - its craters make a skull
    img = sky_void(seed)
    x, y = grid()
    cx, cy, R = 185.0, -160.0, 104.0
    dx, dy = (x - cx) / R, (y - cy) / R
    d2 = dx * dx + dy * dy
    inside = d2 < 1
    nz = np.sqrt(np.clip(1 - d2, 0, 1))
    lam = np.clip(-0.62 * dx + 0.32 * dy + 0.72 * nz, 0, 1)
    tone = lam ** 0.85
    for (ox, oy, rr, k) in [(-0.38, -0.05, 0.24, 0.85), (0.12, -0.12, 0.22, 0.85), (-0.12, 0.28, 0.1, 0.7), (0.4, 0.45, 0.16, 0.5),
                            (-0.55, 0.5, 0.12, 0.5), (0.5, -0.5, 0.1, 0.4)]:  # two eye sockets, a nose, and some plain craters
        cd = np.hypot(dx - ox, dy - oy) / rr
        tone = tone * (1 - k * smooth(1.0, 0.6, cd)) + 0.35 * np.exp(-((cd - 1.05) / 0.12) ** 2) * lam
    lat = np.arcsin(np.clip(dy * 0.94 - nz * 0.34, -1, 1))
    lines = etch(np.clip(tone, 0, 1) * 0.42, lat / math.pi * 84.0) * inside
    img = img * (1 - inside * 0.97)[..., None]
    img = scratch(img, lines, BONE, 1.0)
    rim = np.exp(-((np.sqrt(d2) - 1.0) / 0.012) ** 2) * smooth(-0.2, 0.4, -dx + 0.2)
    return scratch(img, rim, BONE, 0.6)


def sky_blackrays(seed):  # 6: rays of darkness falling across the tile from something above it
    img = plate()
    x, y = grid()
    px, py = -420.0, -330.0
    a = np.arctan2(y - py, x - px)
    r = np.hypot(x - px, y - py)
    n = crop(fbm(seed, base=2, octaves=3))
    band = 0.5 + 0.5 * np.cos(a * 18.0 + n * 5.0)
    B = 0.22 * smooth(0.45, 0.95, band) * smooth(900, 420, r)
    img = scratch(img, etch(B, a * 260.0, g=260.0 / np.maximum(r, 1.0)), BONE2, 0.85)
    return stars(img, seed + 1, 26)


def sky_chart(seed):  # 7: a forgotten star chart engraved on the dark - rings, ticks, a marked star
    rng = np.random.default_rng(seed)
    img = sky_void(seed)
    cx, cy = rng.uniform(-90, 90), rng.uniform(-70, 70)
    p, q = Pen(), Pen()
    for rr in (60, 112, 170, 236):
        p.circle(BW / 2 + cx, BH / 2 + cy, rr, 255, width=0.7)
        for k in range(int(rr / 6)):
            a = k / int(rr / 6) * TAU
            L = 5 if k % 5 == 0 else 2.5
            p.line([(BW / 2 + cx + math.cos(a) * rr, BH / 2 + cy + math.sin(a) * rr),
                    (BW / 2 + cx + math.cos(a) * (rr + L), BH / 2 + cy + math.sin(a) * (rr + L))], 0.6)
    pts = [(BW / 2 + cx + rng.uniform(-200, 200), BH / 2 + cy + rng.uniform(-180, 180)) for _ in range(7)]
    for a, b in zip(pts[:-1], pts[1:]):
        p.line([a, b], 0.5, 160)
    for (x, y) in pts:
        p.circle(x, y, 1.8)
    mx, my = pts[3]
    q.circle(mx, my, 6, 255, width=1.2)
    q.line([(mx - 9, my - 9), (mx + 9, my + 9)], 1.0)
    q.line([(mx - 9, my + 9), (mx + 9, my - 9)], 1.0)
    img = scratch(img, p.mask(), BONE2, 0.55)
    return glow(scratch(img, q.mask(), "c0180e", 0.95), blur(q.mask(), 2.5), BLOOD, 1.0)


SKIES = [(sky_void, 5401), (sky_eyegalaxy, 5402), (sky_currents, 5403), (sky_crackle, 5404), (sky_briars, 5405),
         (sky_skullmoon, 5406), (sky_blackrays, 5407), (sky_chart, 5408)]


def veil_ash(seed, size=VS):
    """the drifting layer (grey, tileable): ash, falling - specks with a short trail"""
    rng = np.random.default_rng(seed)
    p = Pen(size, size)
    for _ in range(120):
        x, y = rng.uniform(0, size), rng.uniform(0, size)
        r = rng.uniform(0.4, 1.0)
        L = rng.uniform(0, 4)
        for ox in (-size, 0, size):
            for oy in (-size, 0, size):
                p.circle(x + ox, y + oy, r)
                if L > 1.5:
                    p.line([(x + ox, y + oy - L), (x + ox, y + oy)], 0.4, 120)
    return np.clip(p.mask() * 1.2, 0, 1)


# ---------------------------------------------------------------- nebulae: etched clouds full of static (a face in one)
def sky_static(seed, face=False):
    img = plate()
    D = crop(nebula_field(seed, warp_amt=110, base=3))
    x, y = grid()
    cloud = smooth(0.4, 0.62, D)
    lit = np.clip((blur(D, 6) - np.roll(np.roll(blur(D, 6), 9 * K, 0), 9 * K, 1)) * 6 + 0.5, 0, 1)  # lit from the upper left
    img = scratch(img, etch(0.32 * cloud * (1 - lit), (x * 0.74 + y * 0.67) / 3.2), BONE2, 0.75)
    from gen_artificial import isolines
    rims = isolines(D, 5, 0.9) * smooth(0.3, 0.45, D)
    img = scratch(img, rims, BONE, 0.7)
    mask = smooth(0.42, 0.75, D)
    if face:  # in the static, if you look: two eyes and a mouth where the noise thins out
        fx, fy = 40.0, -10.0
        holes = (np.exp(-(((x - fx + 40) / 18) ** 2 + ((y - fy + 20) / 11) ** 2)) + np.exp(-(((x - fx - 40) / 18) ** 2 + ((y - fy + 20) / 11) ** 2)) +
                 np.exp(-(((x - fx) / 30) ** 2 + ((y - fy - 55) / 9) ** 2)) * 0.9)
        mask = np.clip(mask * (1 - 0.8 * np.clip(holes, 0, 1)) + 0.25 * smooth(120, 60, np.hypot(x - fx, y - fy)) * (1 - np.clip(holes, 0, 1)), 0, 1)
    img = stars(img * (1 - mask * 0.5)[..., None], seed + 3, 18)
    return img, mask


# ---------------------------------------------------------------- gravity rifts: the spiral (everything is drawn in)
def spiral_psi(r, a, arms=4, tight=2.6, twist=0.0):
    psi = a * arms / TAU + tight * np.log(np.maximum(r, 1.0) / 10.0) + twist
    g = np.sqrt((arms / (TAU * np.maximum(r, 1.0))) ** 2 + (tight / np.maximum(r, 1.0)) ** 2)
    return psi, g


def sky_spiral(seed, arms=30, tight=2.6):
    img = plate()
    r, a = polar_at()
    psi, g = spiral_psi(r, a, arms, tight)
    width = (0.7 + 1.1 * smooth(260, 60, r)) * smooth(34, 70, r)
    lines = etch_px(width, psi, g)
    img = scratch(img, lines, BONE, 0.95)
    img = img * (1 - smooth(40, 30, r))[..., None]  # the throat
    ring = np.exp(-((r - 36) / 2.2) ** 2)
    img = glow(scratch(img, ring, "c8200e", 1.0), np.exp(-((r - 36) / 9.0) ** 2), BLOOD, 0.9)
    img = stars(img, seed, 14, red=0)
    return img, np.clip(lines * smooth(40, 60, r), 0, 1)


def flow_spiral(arms=22, tight=1.6, size=512):
    """the turning layer: a finer spiral the other way (against the one below it, the eye reads a pull inwards)"""
    x, y = vf.centred(size * K)
    r, a = np.hypot(x, y), np.arctan2(y, x)
    psi, g = spiral_psi(r, -a, arms, tight)
    m = etch_px(0.8 * smooth(40, 80, r) * smooth(255, 150, r), psi, g) * 0.55
    return np.dstack([m * 0.62, m * 0.55, m * 0.5])


# ---------------------------------------------------------------- supernovae: the black sun (an engraved corona round a disc of nothing)
def sky_blacksun(seed, hot=1.0):
    img = plate()
    r, a = polar_at()
    rng = np.random.default_rng(seed)
    n = np.zeros_like(r)
    for k in range(5):
        n += np.cos(a * rng.integers(5, 23) + rng.uniform(0, TAU)) / (k + 1)
    flick = 0.65 + 0.35 * np.tanh(n)
    B = 0.62 * flick * np.exp(-(r - 66) / (70.0 * hot)) * (r > 64)
    img = scratch(img, etch(B, a * 150.0 / TAU, g=150.0 / (TAU * np.maximum(r, 1))), BONE, 1.0)
    img = scratch(img, np.exp(-((r - 68) / 2.0) ** 2), "fff2dc", 0.95)  # white-hot ring
    img = glow(img, np.exp(-((r - 64) / 3.0) ** 2), EMBER, 1.0)  # the red rim
    img = glow(img, np.exp(-((r - 72) / 14.0) ** 2) * 0.6, BLOOD, 0.8)
    img = img * (1 - smooth(65, 61, r))[..., None]  # the disc: nothing
    return stars(img, seed + 1, 16, red=0)


def flow_corona(seed=4311, size=512):
    """the turning layer: long streamers of the corona (grey)"""
    rng = np.random.default_rng(seed)
    p = Pen(size, size)
    c = size / 2
    for _ in range(46):
        a = rng.uniform(0, TAU)
        r0, r1 = rng.uniform(70, 90), rng.uniform(150, 250)
        bend = rng.uniform(-0.25, 0.25)
        pts = [(c + math.cos(a + bend * u * u) * (r0 + (r1 - r0) * u), c + math.sin(a + bend * u * u) * (r0 + (r1 - r0) * u)) for u in np.linspace(0, 1, 16)]
        p.line(pts, rng.uniform(0.4, 0.9), int(rng.uniform(60, 200)))
    m = p.mask()
    return np.dstack([m * 0.9, m * 0.82, m * 0.72])


# ---------------------------------------------------------------- asteroid fields: an ossuary - bone shards, teeth, vertebrae
def bone_layer(seed, n=18, size=512):
    rng = np.random.default_rng(seed)
    yy, xx = np.mgrid[0:size * K, 0:size * K].astype(float)
    yy, xx = (yy + 0.5) / K - 0.5, (xx + 0.5) / K - 0.5  # (design units)
    col = np.zeros((size * K, size * K, 3))
    alpha = np.zeros((size * K, size * K))
    for i in range(n):
        cx, cy = rng.uniform(0, size), rng.uniform(0, size)
        s = rng.uniform(14, 34)
        kind = rng.integers(0, 3)
        rot = rng.uniform(0, TAU)
        p = Pen(size, size, 2)
        pts = []
        if kind == 0:  # a shard
            m = rng.integers(5, 9)
            for k in range(m):
                a = rot + k / m * TAU + rng.uniform(-0.3, 0.3)
                rr = s * rng.uniform(0.45, 1.1) * (1.5 if k == 0 else 1.0)
                pts.append((cx + math.cos(a) * rr, cy + math.sin(a) * rr * 0.7))
        elif kind == 1:  # a tooth: a crown and two roots
            for (u, v) in [(-0.5, -0.6), (0.5, -0.6), (0.55, 0.0), (0.3, 0.9), (0.08, 0.25), (-0.12, 0.25), (-0.3, 0.9), (-0.55, 0.0)]:
                pts.append((cx + (u * math.cos(rot) - v * math.sin(rot)) * s, cy + (u * math.sin(rot) + v * math.cos(rot)) * s))
        else:  # a vertebra: a body and its wings
            for (u, v) in [(-0.3, -0.35), (0.3, -0.35), (0.35, -0.1), (1.0, -0.25), (0.9, 0.05), (0.32, 0.12), (0.18, 0.7), (-0.18, 0.7),
                           (-0.32, 0.12), (-0.9, 0.05), (-1.0, -0.25), (-0.35, -0.1)]:
                pts.append((cx + (u * math.cos(rot) - v * math.sin(rot)) * s, cy + (u * math.sin(rot) + v * math.cos(rot)) * s))
        for ox in (-size, 0, size):
            for oy in (-size, 0, size):
                p.poly([(x + ox, y + oy) for x, y in pts])
        m = p.mask()
        if m.max() <= 0:
            continue
        # shading: engraved lines across the piece, denser on the side away from the upper-left light
        dist = ndi.distance_transform_edt(m > 0.5)
        sh = np.clip(((xx - cx) * 0.6 + (yy - cy) * 0.6) / (s * 1.2) * 0.5 + 0.5, 0, 1)
        tone = np.clip(1.0 - sh * 0.75 + smooth(0, 2.5, dist) * 0.0, 0, 1)
        lines = etch(np.clip(1 - tone * 0.9, 0, 1), ((xx - cx) * math.cos(rot + 1) + (yy - cy) * math.sin(rot + 1)) / 2.6)
        boneTone = hexc(BONE) * (0.9 + 0.1 * tone)[..., None]
        piece = boneTone * (1 - lines * 0.85)[..., None] + hexc(INK) * (lines * 0.85)[..., None]
        edge = np.clip(m - ndi.binary_erosion(m > 0.5, iterations=K).astype(float), 0, 1)
        piece = piece * (1 - edge * 0.95)[..., None]
        col = col * (1 - m)[..., None] + piece * m[..., None]
        alpha = np.maximum(alpha, m)
    return np.dstack([np.clip(col * alpha[..., None], 0, 1), alpha])


def sky_ossuary(seed):
    img = sky_void(seed)
    far = bone_layer(seed + 50, n=26)
    f = crop(far[..., :3]) * 0.3
    return np.clip(img * (1 - crop(far[..., 3]) * 0.3)[..., None] + f, 0, 1)


# ---------------------------------------------------------------- The Dark (the Empyrean's home): the descent - terraces spiralling down into black
def sky_descent(seed=5601):
    """The Dark: terraces winding down into black - each one an octagon turned a little further, its steps engraved"""
    img = plate()
    p = Pen()
    rings = []
    for k in range(10):
        R0 = 236 * 0.8 ** k
        rot = k * 0.19
        rings.append([(BW / 2 + math.cos(rot + j * TAU / 8) * R0, BH / 2 + math.sin(rot + j * TAU / 8) * R0) for j in range(8)])
    for k, ring in enumerate(rings):
        v = int(255 * (1 - k / 10) ** 1.2)
        p.line(ring + [ring[0]], 1.1, v)
        for step in (0.965, 0.93, 0.895):  # the treads
            R0 = 236 * 0.8 ** k * step
            rot = k * 0.19
            pts = [(BW / 2 + math.cos(rot + j * TAU / 8) * R0, BH / 2 + math.sin(rot + j * TAU / 8) * R0) for j in range(8)]
            p.line(pts + [pts[0]], 0.5, int(v * 0.5))
        if k + 1 < len(rings):  # the risers: corner to corner, down
            for j in range(8):
                p.line([ring[j], rings[k + 1][j]], 0.6, int(v * 0.7))
    img = scratch(img, np.clip(p.mask() * 1.5, 0, 1), BONE, 0.95)
    x, y = grid()
    r = np.hypot(x, y)
    img = img * (1 - smooth(70, 25, r))[..., None]
    return stars(img, seed, 8, red=0)


# ---------------------------------------------------------------- the Creuss gate: a rip - torn edges curling back, static inside
def sky_rip(seed=1701):
    img = sky_void(seed)
    x, y = grid()
    n = crop(fbm(seed, base=6, octaves=5)) - 0.5
    half_w = 60 * np.clip(1 - (y / 170.0) ** 2, 0, 1) ** 0.7 + n * 18
    inside = np.abs(x + n * 20) < half_w
    edge = np.clip(1 - np.abs(np.abs(x + n * 20) - half_w) / 1.4, 0, 1) * (np.abs(y) < 175)
    curl = np.clip(1 - (np.abs(x + n * 20) - half_w) / 22.0, 0, 1) * (np.abs(x + n * 20) > half_w) * (np.abs(y) < 170)
    img = scratch(img, etch(0.5 * curl, y / 3.0 + n * 6), BONE2, 0.9)
    img = scratch(img, edge, BONE, 1.0)
    img = np.where(inside[..., None], hexc("0a0404"), img)
    return img, np.clip(inside.astype(float) * 0.95, 0, 1)


# ---------------------------------------------------------------- Acheron (the Vuil'raith): the maw - rings of teeth round a red gullet
def sky_maw(seed=5401):
    img = plate()
    r, a = polar_at()
    img = glow(img, np.exp(-(r / 70.0) ** 2) * 0.9, BLOOD, 1.0)
    p, sh = Pen(), Pen()
    for k in range(5):
        rr = 76 + k * 34
        n = 16 + 6 * k
        for i in range(n):
            t0 = (i + 0.5 * (k % 2)) / n * TAU
            w = TAU / n * 0.42
            L = 16 + 5 * k
            tip = (BW / 2 + math.cos(t0) * (rr - L), BH / 2 + math.sin(t0) * (rr - L))
            b1 = (BW / 2 + math.cos(t0 - w) * (rr + 4), BH / 2 + math.sin(t0 - w) * (rr + 4))
            b2 = (BW / 2 + math.cos(t0 + w) * (rr + 4), BH / 2 + math.sin(t0 + w) * (rr + 4))
            p.poly([b1, b2, tip])
            sh.line([b2, tip], 1.2)
    teeth = p.mask()
    gum = smooth(62, 76, r) * (1 - teeth)
    img = img * (1 - gum * 0.6)[..., None] + hexc("2a0406") * (gum * 0.6)[..., None]
    tone = etch(0.35 * (0.5 + 0.5 * np.cos(a * 3)), r / 2.8)
    img = img * (1 - teeth * 0.82)[..., None] + (hexc(BONE2) * (1 - tone * 0.7)[..., None] + hexc(INK) * (tone * 0.7)[..., None]) * (teeth * 0.82)[..., None]
    img = scratch(img, sh.mask() * teeth, INK, 0.8)
    img = img * (1 - smooth(52, 40, r) * 0.0)[..., None]
    return stars(img, seed, 10, red=0)


# ---------------------------------------------------------------- the Wormhole Nexus (Mallice): a ritual circle - bone when quiet, burning when open
def circle_layer(active, size=512, seed=8211):
    rng = np.random.default_rng(seed)
    p = Pen(size, size)
    c = size / 2
    for rr in (232, 218, 150, 140):
        p.circle(c, c, rr, 255, width=1.0)
    for k in range(72):  # glyph-like marks between the outer rings
        a = k / 72 * TAU
        x0, y0 = c + math.cos(a) * 221, c + math.sin(a) * 221
        for _ in range(rng.integers(1, 4)):
            u = rng.uniform(-4, 4)
            v = rng.uniform(1, 8)
            p.line([(x0 + math.cos(a + 1.57) * u, y0 + math.sin(a + 1.57) * u), (x0 + math.cos(a) * v * 0.6 + math.cos(a + 1.57) * u, y0 + math.sin(a) * v * 0.6 + math.sin(a + 1.57) * u)], 0.7)
    for k in range(3):  # a triangle, and lines to the outer ring (no star)
        a0, a1 = k / 3 * TAU - math.pi / 2, (k + 1) / 3 * TAU - math.pi / 2
        p.line([(c + math.cos(a0) * 150, c + math.sin(a0) * 150), (c + math.cos(a1) * 150, c + math.sin(a1) * 150)], 1.0)
        p.line([(c + math.cos(a0) * 150, c + math.sin(a0) * 150), (c + math.cos(a0) * 218, c + math.sin(a0) * 218)], 0.8)
    m = p.mask()
    col = hexc("ff5a1e") if active else hexc(BONE2)
    return np.clip(col * m[..., None] * (1.0 if active else 0.55) + (hexc(BLOOD) * blur(m, 3.0)[..., None] * 1.3 if active else 0), 0, 1)


def sky_circle(active, seed=8201):
    img = sky_void(seed)
    r, a = polar_at()
    if active:
        img = glow(img, np.exp(-(r / 60.0) ** 2), BLOOD, 0.9)
    p = Pen()
    for rr in (100, 92):
        p.circle(BW / 2, BH / 2, rr, 255, width=0.8)
    return scratch(img, p.mask(), "e04020" if active else BONE2, 0.7)


# ---------------------------------------------------------------- Mecatol Rex: the last bastion - an engraved star fort
def fort_outline(R1, n=6, rot=0.0):
    """a bastioned trace: n arrow-head bastions joined by straight curtains (points from the centre, sky pixels)"""
    pts = []
    for k in range(n):
        t = rot + k * TAU / n
        for (da, rr) in [(-0.21, 0.98), (-0.16, 1.1), (0.0, 1.36), (0.16, 1.1), (0.21, 0.98)]:
            pts.append((math.cos(t + da) * R1 * rr, math.sin(t + da) * R1 * rr))
    return pts


def poly_mask(pts, sc=1.0):
    p = Pen()
    p.poly([(BW / 2 + x * sc, BH / 2 + y * sc) for x, y in pts])
    return p.mask()


def sky_fort(seed=1801):
    """Mecatol Rex, the last bastion: a star fort engraved as a plan - bastions, curtain walls, a moat, ravelins, the glacis"""
    img = sky_void(seed)
    x, y = grid()
    r = np.hypot(x, y)
    R1, n, rot = 108.0, 6, -math.pi / 2
    trace = fort_outline(R1, n, rot)
    outer, inner = poly_mask(trace), poly_mask(trace, 0.9)
    moat = poly_mask(trace, 1.17)
    rav = []
    for k in range(n):  # ravelins in front of the curtains
        t = rot + (k + 0.5) * TAU / n
        rav.append([(math.cos(t) * R1 * 1.62, math.sin(t) * R1 * 1.62), (math.cos(t - 0.2) * R1 * 1.24, math.sin(t - 0.2) * R1 * 1.24),
                    (math.cos(t + 0.2) * R1 * 1.24, math.sin(t + 0.2) * R1 * 1.24)])
    ravm = np.clip(sum(poly_mask(t) for t in rav), 0, 1)
    glacis_pts = []
    for k in range(n):
        t0 = rot + k * TAU / n
        t1 = rot + (k + 0.5) * TAU / n
        glacis_pts += [(math.cos(t0) * R1 * 1.62, math.sin(t0) * R1 * 1.62), (math.cos(t1) * R1 * 1.86, math.sin(t1) * R1 * 1.86)]
    glacis = poly_mask(glacis_pts)
    wall = np.clip(outer - inner, 0, 1)
    ditch = np.clip(moat - outer, 0, 1) * (1 - ravm)
    slope = np.clip(glacis - moat - ravm, 0, 1)
    img = img * (1 - glacis * 0.85)[..., None]
    img = scratch(img, etch(0.5 * slope * smooth(R1 * 1.9, R1 * 1.2, r), r / 3.2), BONE2, 0.7)       # the glacis: lines round it
    img = scratch(img, etch(0.16 * ditch, (x * 0.7 - y * 0.7) / 2.0), BONE2, 0.6)                     # the water in the moat
    img = scratch(img, etch(0.62 * wall, (x * 0.4 + y * 0.92) / 1.9), BONE, 0.9)                      # the ramparts, hatched
    img = scratch(img, etch(0.55 * ravm, (x * 0.92 - y * 0.4) / 2.0), BONE, 0.85)
    img = scratch(img, etch(0.18 * inner * smooth(40, 75, r), (x * 0.5 + y * 0.86) / 2.6), BONE2, 0.55)  # the courts
    lines = Pen()
    for sc in (1.0, 0.9, 1.17):
        pts = [(BW / 2 + px * sc, BH / 2 + py * sc) for px, py in trace]
        lines.line(pts + [pts[0]], 1.0 if sc != 1.17 else 0.7)
    for t in rav:
        pts = [(BW / 2 + px, BH / 2 + py) for px, py in t]
        lines.line(pts + [pts[0]], 0.9)
    pts = [(BW / 2 + px, BH / 2 + py) for px, py in glacis_pts]
    lines.line(pts + [pts[0]], 0.6, 160)
    img = scratch(img, lines.mask(), BONE, 1.0)
    fires = np.zeros_like(r)
    for k in range(n):  # a fire on every bastion's point, and on the ravelins
        t = rot + k * TAU / n
        for rr, w in ((R1 * 1.3, 7.0), (R1 * 1.5, 4.0)):
            tt = t if rr < R1 * 1.4 else t + math.pi / n
            fires += np.exp(-((x - math.cos(tt) * rr) ** 2 + (y - math.sin(tt) * rr) ** 2) / w)
    img = glow(img, fires, "ff7a2a", 1.3)
    return glow(img, blur(fires, 5.0), BLOOD, 2.2)


def flow_searchlights(size=512):
    """the turning layer: two pale searchlight beams (light, not ink)"""
    x, y = vf.centred(size * K)
    r, a = np.hypot(x, y), np.arctan2(y, x)
    beam = np.zeros_like(r)
    for a0 in (0.4, 0.4 + math.pi * 0.95):
        d = np.abs(np.angle(np.exp(1j * (a - a0))))
        beam += smooth(0.09, 0.0, d) * smooth(90, 130, r) * smooth(256, 180, r)
    b = np.clip(beam, 0, 1) * 0.42
    return np.dstack([b * 0.95, b * 0.9, b * 0.8])


# ---------------------------------------------------------------- hyperlanes: sinew (the game draws the lanes on it)
def sky_sinew(seed=9901):
    img = plate()
    w = crop(nebula_field(seed, warp_amt=60, base=2))
    x, y = grid()
    img = scratch(img, etch(0.16 * smooth(0.2, 0.8, crop(fbm(seed + 2, base=2))), (w * 30.0 + x / 60.0)), "6a1410", 0.9)
    return stars(img, seed + 1, 14, red=0)


# ---------------------------------------------------------------- the entropic scar: a stitched wound
def sky_wound(seed=11401):
    img = sky_void(seed)
    x, y = grid()
    rng = np.random.default_rng(seed)
    t = x * 0.83 - y * 0.55
    n = crop(fbm(seed + 3, base=8, octaves=4)) - 0.5
    off = x * 0.55 + y * 0.83 + 12 * np.sin(t / 50.0) + n * 10
    halfw = 22 * np.clip(1 - (t / 290.0) ** 2, 0, 1)
    gash = smooth(1.5, -1.5, np.abs(off) - halfw)
    img = img * (1 - gash)[..., None] + (hexc("3a0406") + hexc(BLOOD) * smooth(np.maximum(halfw, 1e-3), 0, np.abs(off))[..., None] * 0.8) * gash[..., None]
    lip = np.clip(1 - np.abs(np.abs(off) - halfw) / 1.2, 0, 1) * (halfw > 2)
    img = scratch(img, etch(0.45 * smooth(halfw + 18, halfw + 1e-3, np.abs(off)) * (np.abs(off) > halfw), off / 2.4), BONE2, 0.8)
    img = scratch(img, lip, BONE, 0.9)
    p = Pen()
    for s in np.linspace(-250, 250, 13):  # the stitches: crossed, across the gash
        hx = s * 0.83 + 0.0
        cx_, cy_ = BW / 2 + s * 0.83 + 12 * 0.55 * math.sin(s / 50.0), BH / 2 - s * 0.55 + 12 * 0.83 * math.sin(s / 50.0)
        w = 22 * max(0.0, 1 - (s / 290.0) ** 2) + 9
        nx, ny = 0.55, 0.83
        tx, ty = 0.83, -0.55
        p.line([(cx_ - nx * w - tx * 5, cy_ - ny * w - ty * 5), (cx_ + nx * w + tx * 5, cy_ + ny * w + ty * 5)], 1.4)
        p.line([(cx_ - nx * w + tx * 5, cy_ - ny * w + ty * 5), (cx_ + nx * w - tx * 5, cy_ + ny * w - ty * 5)], 1.4)
        del hx
    img = scratch(img, p.mask(), "d8c8b0", 1.0)
    return img, np.clip(gash, 0, 1)


# ---------------------------------------------------------------- Thunder's Edge: hope - the only green, growing over the machine
def sky_hope(seed=11701):
    img = plate()
    x, y = grid()
    rng = np.random.default_rng(seed)
    p = Pen()
    for _ in range(16):  # the machine laid bare: wheels and their teeth, shafts, conduits
        cx, cy, rr = rng.uniform(30, BW - 30), rng.uniform(30, BH - 30), rng.uniform(14, 46)
        p.circle(cx, cy, rr, 255, width=1.0)
        p.circle(cx, cy, rr * 0.35, 255, width=0.8)
        for k in range(int(rr * 0.6)):
            a = k / int(rr * 0.6) * TAU
            p.line([(cx + math.cos(a) * rr, cy + math.sin(a) * rr), (cx + math.cos(a) * (rr + 3), cy + math.sin(a) * (rr + 3))], 1.4)
    for _ in range(18):
        x0, y0 = rng.uniform(0, BW), rng.uniform(0, BH)
        pts = [(x0, y0)]
        for _ in range(3):
            x0 += rng.choice([-1, 1]) * rng.uniform(20, 80) if rng.random() < 0.5 else 0
            y0 += rng.choice([-1, 1]) * rng.uniform(20, 70) if pts[-1][0] == x0 else 0
            pts.append((x0, y0))
        p.line(pts, 1.6)
    img = scratch(img, p.mask(), BONE2, 0.7)
    grow = smooth(0.5, 0.72, crop(nebula_field(seed + 4, warp_amt=90)))  # the living green, painted - the one soft thing
    greens = np.stack([0.08 + 0.1 * grow, 0.24 + 0.22 * grow, 0.1 + 0.08 * grow], -1)
    leaf = stipple(grow * 0.9, seed + 6, 0.6, 1.4, n=3000)
    img = img * (1 - grow * 0.7)[..., None] + greens * (grow * 0.7)[..., None]
    img = scratch(img, leaf * grow, "8ad890", 0.45)
    r = np.hypot(x, y)
    a = np.arctan2(y, x)
    rays = (0.5 + 0.5 * np.cos(a * 14)) ** 6 * smooth(230, 60, r)
    img = glow(img, rays * 0.35, "f0e0a0", 0.7)  # warm light from the planet: hope
    img = glow(img, np.exp(-(r / 90.0) ** 2) * 0.4, "f0d890", 0.6)
    return img, np.clip(grow * 0.9, 0, 1)


# ---------------------------------------------------------------- the Fracture: inside a dead god
FRACTURE = [(1, "planet", (150.0, -120.0)), (2, "egress", (0.0, 0.0)), (3, "void", (0.0, 0.0)), (4, "planet", (-160.0, 110.0)),
            (5, "void", (0.0, 0.0)), (6, "egress", (0.0, 0.0)), (7, "planet", (-150.0, -130.0))]


def sky_godflesh(seed, kind, impact=(0.0, 0.0)):
    rng = np.random.default_rng(seed)
    img = plate()
    x, y = grid()
    ix, iy = impact
    r = np.hypot(x - ix, y - iy)
    # the flesh: engraved along its grain
    n = blur(crop(fbm(seed, base=2, octaves=4)), 3) - 0.5
    fib = (y * 0.35 + x * 0.94 + 90.0 * n) / 2.6
    tone = 0.2 + 0.3 * smooth(0.3, 0.8, crop(fbm(seed + 1, base=3)))
    img = scratch(img, etch(tone, fib), "6a1a14", 1.0)
    # ribs vaulting overhead like a cathedral's
    ribs = np.zeros_like(x)
    lit = np.zeros_like(x)
    for k in range(7 if kind != "planet" else 5):
        a0 = rng.uniform(0, TAU)
        bend = rng.uniform(140, 320)
        cx, cy = ix + math.cos(a0) * bend, iy + math.sin(a0) * bend
        rr = bend * rng.uniform(0.85, 1.05)
        d = np.hypot(x - cx, y - cy) - rr
        wdt = rng.uniform(7, 13)
        rib = smooth(wdt, wdt - 2, np.abs(d))
        ribs = np.maximum(ribs, rib)
        lit = np.maximum(lit, rib * np.clip(0.5 - d / (2 * wdt), 0, 1))
    hatch = etch(0.75 * lit, (x * 0.6 + y * 0.8) / 2.2)
    img = img * (1 - ribs * 0.92)[..., None] + (hexc(BONE) * hatch[..., None] + hexc(INK) * (1 - hatch)[..., None]) * (ribs * 0.92)[..., None]
    # veins: branching, red (the game runs a slow pulse down them)
    p = Pen()
    for _ in range(6):
        a = rng.uniform(0, TAU)
        px, py = BW / 2 + ix + math.cos(a) * 260, BH / 2 + iy + math.sin(a) * 260
        stack = [(px, py, a + math.pi, 3.2, 0)]
        while stack:
            px, py, aa, wd, dep = stack.pop()
            for _ in range(10):
                aa += rng.normal(0, 0.25)
                qx, qy = px + math.cos(aa) * 12, py + math.sin(aa) * 12
                p.line([(px, py), (qx, qy)], wd)
                px, py = qx, qy
                if dep < 3 and rng.random() < 0.18:
                    stack.append((px, py, aa + rng.choice([-0.7, 0.7]), wd * 0.6, dep + 1))
            wd *= 0.8
    veins = p.mask()
    img = glow(img * (1 - veins * 0.6)[..., None] + hexc("5a0806") * (veins * 0.6)[..., None], blur(veins, 2.5), BLOOD, 0.8)
    if kind == "egress":  # a wound opening onto a light
        n = crop(fbm(seed + 9, base=6, octaves=4)) - 0.5
        slit = smooth(1.5, -1.5, np.abs(x + n * 16) - 26 * np.clip(1 - (y / 150.0) ** 2, 0, 1) ** 0.8)
        img = img * (1 - slit)[..., None] + hexc("fff0d0") * slit[..., None]
        img = glow(img, np.exp(-(np.hypot(x * 1.8, y) / 120.0) ** 2), "ff8a3a", 0.9)
        mask = np.clip(veins + slit * 0.6, 0, 1)
    elif kind == "void":
        img = img * (1 - smooth(150, 60, np.hypot(x, y)) * 0.85)[..., None]
        mask = veins
    else:
        img = img * (1 - smooth(120, 40, r) * 0.55)[..., None]
        mask = veins
    return img, np.clip(mask, 0, 1)


# ---------------------------------------------------------------- planets: tone maps the game engraves (lighter = fewer lines), and what
# burns or bleeds through (the emission map, red). Each kind grim, each planet its own; some have an eye, some are stitched, some cracked.
class Plate:
    def __init__(self):
        self.alb = np.zeros((PH, PW, 3))
        self.emis = None
        self.emis_col = "c0140c"
        self.rim = "5a0806"
        self.atmo = None
        self.ambient = 0.22


def lat():
    return vf.P3[..., 1]


def speckle(seed, p):
    """(0.91.9) points scattered over a planet's map: drawn per DESIGN texel, so the 4K map has as many (each K x K)"""
    r = (np.random.default_rng(seed).random((PH // K, PW // K)) > p).astype(float)
    return np.kron(r, np.ones((K, K))) if K > 1 else r


def paper(tone, tint=BONE):
    return np.clip(hexc(tint) * np.clip(tone, 0, 1)[..., None], 0, 1)


def spots(seed, n, rmin, rmax):
    """soft round spots on the sphere (0..1) and their rims"""
    rng = np.random.default_rng(seed)
    P = vf.P3
    s = np.zeros((PH, PW))
    rim = np.zeros((PH, PW))
    for _ in range(n):
        c = rng.normal(size=3)
        c /= np.linalg.norm(c)
        rr = rng.uniform(rmin, rmax)
        d = np.arccos(np.clip(P @ c, -1, 1)) / rr
        s = np.maximum(s, smooth(1.0, 0.7, d))
        rim = np.maximum(rim, np.exp(-((d - 1.05) / 0.1) ** 2))
    return s, rim


def k_drowned(S, s):  # ocean: black water over it all; pale continents; a few drowned lights
    h = swarp(s, freq=1.6)
    land = smooth(0.55, 0.6, h)
    S.alb = paper(0.22 + 0.62 * land + 0.08 * snoise(s + 1, freq=5))
    S.emis = speckle(s, 0.996) * (1 - land) * 0.6


def k_withered(S, s):  # lush / jungle: dead forests - mottled, rotting patches
    h = swarp(s, freq=2.0, amt=0.45)
    rot, _ = spots(s + 2, 9, 0.12, 0.3)
    S.alb = paper(0.5 + 0.3 * h - 0.3 * rot, "d2c8b2")


def k_bruised(S, s):  # lavender: a bruise-coloured world, blotched
    blot, rim = spots(s, 10, 0.15, 0.4)
    S.alb = paper(0.7 - 0.45 * blot + 0.1 * snoise(s + 1, 4), "cdb8c8")
    S.emis = rim * 0.18


def k_bonedesert(S, s):  # desert: bone dunes, and the ribs of something huge half buried
    la, lo = lat(), np.arctan2(vf.P3[..., 0], vf.P3[..., 2])
    dunes = 0.5 + 0.5 * np.sin(la * 40 + 3 * swarp(s, freq=1.4))
    ribs = np.zeros((PH, PW))
    for k in range(6):
        ribs = np.maximum(ribs, smooth(0.06, 0.02, np.abs(lo - 0.3 - k * 0.22)) * smooth(0.0, 0.1, la) * smooth(0.7, 0.5, la))
    S.alb = paper(0.82 + 0.1 * dunes - 0.55 * ribs)


def k_bloodoasis(S, s):  # oasis (Uikos): bone desert; its pools dark as old blood
    k_bonedesert(S, s)
    pools, rim = spots(s + 4, 7, 0.06, 0.16)
    S.alb = S.alb * (1 - pools[..., None]) + hexc("4a0806") * pools[..., None]
    S.emis = pools * 0.35


def k_driedblood(S, s):  # rust: dried blood, cracked
    h = swarp(s, freq=1.8)
    cr = smooth(0.48, 0.5, np.abs(swarp(s + 7, freq=3.0, amt=0.6) - 0.5) * -1 + 0.5)
    S.alb = paper(0.45 + 0.3 * h - 0.25 * cr, "c08070")


def k_embers(S, s):  # lava: a black crust; what burns beneath shows through the cracks
    h = swarp(s, freq=2.2, amt=0.5)
    cracks = smooth(0.03, 0.0, np.abs(h - 0.5)) + 0.6 * smooth(0.02, 0.0, np.abs(swarp(s + 3, freq=3.5) - 0.5))
    S.alb = paper(0.18 + 0.12 * h, "b0a094")
    S.emis = np.clip(cracks, 0, 1)
    S.emis_col = "ff3a10"


def k_deadice(S, s):  # ice: dead pale ice, dark veins frozen under it
    v = smooth(0.025, 0.0, np.abs(swarp(s, freq=2.4, amt=0.5) - 0.5))
    S.alb = paper(0.88 - 0.5 * v + 0.05 * snoise(s + 1, 5), "d4dae0")


def k_sick(S, s):  # toxic: jaundiced, pustules spreading
    pus, rim = spots(s, 26, 0.03, 0.09)
    S.alb = paper(0.68 - 0.4 * pus + 0.2 * rim + 0.08 * snoise(s + 2, 4), "d6cc9c")


def k_eyestorm(S, s):  # gas: bands, and a storm that is an eye - it opens red
    la = lat()
    bands = 0.5 + 0.5 * np.sin(la * 11 + 1.2 * (swarp(s, freq=2.0, amt=0.6) - 0.5))
    P = vf.P3
    c = np.array([0.6, -0.25, 0.76])
    c /= np.linalg.norm(c)
    d = np.arccos(np.clip(P @ c, -1, 1))
    eye = smooth(0.32, 0.22, d)
    iris = np.exp(-((d - 0.12) / 0.04) ** 2)
    S.alb = paper(0.35 + 0.45 * bands, "cbbcac") * (1 - eye[..., None] * 0.7)
    S.emis = np.clip(iris + smooth(0.09, 0.05, d) * 0.3, 0, 1)


def k_ash(S, s):  # barren: ash and craters
    pits, rims = spots(s, 22, 0.04, 0.16)
    S.alb = paper(0.62 - 0.35 * pits + 0.25 * rims + 0.08 * snoise(s + 1, 6), "bab4aa")


def k_husk(S, s):  # steel: a dead machine world - plates, seams, a few red lights still on
    la, lo = np.degrees(np.arcsin(np.clip(lat(), -1, 1))), np.degrees(np.arctan2(vf.P3[..., 0], vf.P3[..., 2]))
    seams = np.maximum(smooth(0.6, 0.0, np.abs(la / 9 - np.round(la / 9)) * 9), smooth(0.9, 0.0, np.abs(lo / 12 - np.round(lo / 12)) * 12 * np.cos(np.radians(la))))
    S.alb = paper(0.38 + 0.15 * snoise(s, 6) - 0.25 * seams, "b8b8b8")
    S.emis = speckle(s, 0.994)


def k_bastion(S, s):  # Mecatol Rex: the last fortress world - walls in rings, its fires
    la, lo = np.degrees(np.arcsin(np.clip(lat(), -1, 1))), np.degrees(np.arctan2(vf.P3[..., 0], vf.P3[..., 2]))
    walls = smooth(0.8, 0.0, np.abs(la / 15 - np.round(la / 15)) * 15) + smooth(1.2, 0.0, np.abs(lo / 20 - np.round(lo / 20)) * 20 * np.cos(np.radians(la)))
    S.alb = paper(0.3 + 0.55 * np.clip(walls, 0, 1), "d8ccb0")
    fires = speckle(s, 0.985)
    S.emis = np.clip(ndi.gaussian_filter(fires, 0.6 * K) * 3, 0, 1)
    S.emis_col = "ff7a2a"


def k_sigilworld(S, s):  # Mallice: scorched, a burning sigil cut into it
    la, lo = lat(), np.arctan2(vf.P3[..., 0], vf.P3[..., 2])
    ring = smooth(0.04, 0.0, np.abs(np.hypot(lo, la * 1.6) - 0.6)) + smooth(0.03, 0.0, np.abs(lo * 0.5 + la)) * (np.abs(lo) < 0.7)
    S.alb = paper(0.35 + 0.2 * snoise(s, 5), "b8a898")
    S.emis = np.clip(ring, 0, 1)
    S.emis_col = "ff4a14"


def k_void(S, s):  # The Dark's world: black, cracks of something red inside
    v = smooth(0.02, 0.0, np.abs(swarp(s, freq=2.0, amt=0.5) - 0.5))
    S.alb = paper(0.08 + 0.05 * snoise(s + 1, 4))
    S.emis = v * 0.9


def k_hive(S, s):  # Acheron (the Vuil'raith): pitted with holes that glow
    P = vf.P3
    rng = np.random.default_rng(s)
    cs = rng.normal(size=(110, 3))
    cs /= np.linalg.norm(cs, axis=1)[:, None]
    d, _ = cKDTree(cs).query(P.reshape(-1, 3), k=1)
    d = d.reshape(PH, PW)
    holes = smooth(0.1, 0.05, d)
    S.alb = paper(0.55 - 0.5 * holes, "c4a8a0")
    S.emis = holes * 0.9
    S.emis_col = "e0200e"


def k_unreal(S, s):  # the Mirage: a world that isn't there - noise where its surface should be
    S.alb = paper(0.5 + 0.4 * (np.random.default_rng(s).random((PH, PW)) - 0.5))


def k_godeye(S, s):  # Styx: the dead god's eye
    P = vf.P3
    d = np.arccos(np.clip(P[..., 2], -1, 1))
    a = np.arctan2(P[..., 1], P[..., 0])
    iris = smooth(0.95, 0.85, d) * (0.6 + 0.4 * np.cos(a * 40 + snoise(s, 6) * 4))
    S.alb = paper(0.85 - 0.55 * smooth(0.95, 0.85, d) * 0.4 - 0.8 * smooth(0.32, 0.26, d), "e0d4c4")
    S.emis = np.clip(iris * 0.8 * smooth(0.28, 0.4, d), 0, 1)
    S.emis_col = "d81a0e"


def k_fog(S, s):  # Lethe: fog in bands, forgetting itself
    S.alb = paper(0.6 + 0.3 * np.sin(lat() * 9 + (swarp(s, freq=1.6) - 0.5) * 3), "c8ccd0")


def k_hope(S, s):  # Thunder's Edge: green in swathes over the exposed machine - the only green planet
    k_husk(S, s)
    grow = smooth(0.5, 0.58, swarp(s + 3, freq=1.4))
    S.alb = S.alb * (1 - grow[..., None]) + hexc("4fd070") * (0.55 + 0.35 * snoise(s + 4, 5))[..., None] * grow[..., None]
    S.emis = S.emis * (1 - grow)
    S.emis_col = "60ff90"
    S.rim = "1a5a2a"


def k_burning(S, s):  # Phlegethon: rivers of fire across black rock
    k_embers(S, s)
    S.emis = np.clip(S.emis + smooth(0.02, 0.0, np.abs(swarp(s + 9, freq=1.2, amt=0.3) - 0.5)) * 1.0, 0, 1)


KINDS = {"ocean": k_drowned, "lush": k_withered, "jungle": k_withered, "lavender": k_bruised, "desert": k_bonedesert, "oasis": k_bloodoasis,
         "rust": k_driedblood, "lava": k_embers, "ice": k_deadice, "toxic": k_sick, "gas": k_eyestorm, "barren": k_ash, "steel": k_husk,
         "city": k_bastion, "mallice": k_sigilworld, "dark": k_void, "cabal": k_hive, "mirage": k_unreal, "styx": k_godeye, "lethe": k_fog,
         "storm": k_hope, "burning": k_burning}
NAMED = dict(vf.NAMED)  # (which kind each named planet is: data, the same worlds)
NAMED.update({"phlegethon": "burning"})


def planet_kind(p):
    k = p["name"].lower().replace(" ", "")
    if k in NAMED:
        return NAMED[k]
    h = zlib.crc32(p["key"].encode())
    return vf.BY_TRAIT.get(p["trait"], vf.BY_TRAIT[0])[h % 6]


def wrongness(S, seed):
    """what makes a planet its own: one in six has an eye, one in six is stitched shut, one in six is cracked open"""
    k = seed % 6
    P = vf.P3
    rng = np.random.default_rng(seed + 99)
    c = rng.normal(size=3)
    c[2] = abs(c[2]) + 0.5
    c /= np.linalg.norm(c)
    d = np.arccos(np.clip(P @ c, -1, 1))
    if k == 0:  # an eye, half closed
        lid = smooth(0.2, 0.17, d)
        S.alb = S.alb * (1 - lid[..., None] * 0.9) + hexc("e8dccc") * (smooth(0.17, 0.14, d) * 0.9)[..., None]
        e = np.exp(-((d - 0.07) / 0.03) ** 2)
        S.emis = np.clip((S.emis if S.emis is not None else 0) + e, 0, 1)
    elif k == 1:  # stitched along a seam
        a = np.arctan2(P @ np.cross(c, [0, 1, 0]), P @ c)
        seam = smooth(0.03, 0.0, np.abs(a)) * (d < 1.2)
        st = smooth(0.06, 0.0, np.abs(((P[..., 1] * 18) % 1.0) - 0.5) * 0.2) * smooth(0.12, 0.0, np.abs(a))
        S.alb = S.alb * (1 - np.clip(seam + st, 0, 1)[..., None] * 0.85)
    elif k == 2:  # cracked open
        cr = smooth(0.02, 0.0, np.abs(np.sin(d * 3 + np.arctan2(P[..., 1], P[..., 0]) * 0.5)) * 0.1) * (d < 1.0)
        S.alb = S.alb * (1 - cr[..., None])
        S.emis = np.clip((S.emis if S.emis is not None else 0) + cr * 0.9, 0, 1)


def paint_planet(p):
    kind = planet_kind(p)
    seed = zlib.crc32(p["key"].encode()) % 100000
    S = Plate()
    KINDS[kind](S, seed)
    if kind not in ("city", "storm", "styx", "mallice", "cabal", "dark", "mirage"):
        wrongness(S, seed)
    if p["legendary"] and kind not in ("storm",):
        S.atmo, S.rim = "6a0a06", "8a0c08"
    period = 30 + (zlib.crc32(b"spin" + p["key"].encode()) % 24)  # slow: dead worlds barely turn
    return kind, S, period


# ---------------------------------------------------------------- the packs
STYLE = [  # the look's colours and switches for the game (src/ui/voidfall.cpp Style; look 1 = the engraved plate)
    "style look 1",
    "style latticek 0", "style lattice 000000", "style shimmer 000000", "style edge d8ccb4", "style rule 6a1410",
    "style base 060202", "style lane 3a0604 8a0a08 e8d0b8", "style lanedot e8d8c0", "style star e6dac4 c0281a e6dac4",
    "style ring b4a892", "style night 0a0000", "style tendril 060202 a00e0a e6dac4",
    "style sunbreath 0", "style nebtendrils 0", "style glitch 1", "style scan 0",
]


def main(data, out, prev=None):
    os.makedirs(out, exist_ok=True)
    if prev:
        os.makedirs(prev, exist_ok=True)
    index = ["# Cosmic Hatred tileset, 0.88.1 (tools/gen_hatred.py): an engraving - bone scratched out of black, blood red the only colour",
             "# sky NAME FLOW MOTION SPEED VEIL_RGB TWINKLES [FLOW2 MOTION2 SPEED2]   MOTION: drift | turn | slide | static (a grey mask)",
             "#   (TWINKLES: in this look, the eyes that open now and then)",
             "# planet KEY KIND PERIOD_S AMBIENT ATMO_RGB RIM_RGB EMIS_RGB HAS_EMIS HAS_CLOUDS",
             "# pulse SKY MASK RGB PERIOD_S DIR   (DIR 1 outwards, -1 inwards, 0 the whole mask throbs like a heart)"] + STYLE
    pc, mi = [], []

    def add(name, a, kind="jpg", q=90):
        h, w = a.shape[:2]
        if kind == "jpg":
            pc.append((name, jpg(a, q)))
            if K == 1:  # (0.91.9: the 4K pack is the PC's alone)
                mi.append((name, jpg(a, q - 4, w // 2, h // 2)))
        else:
            pc.append((name, png_rgba(a)))
            if K == 1:
                mi.append((name, png_rgba(a, w // 2, h // 2)))
        if prev:
            im = Image.fromarray(to_u8(a[..., :3] if a.ndim == 3 else a))
            im.thumbnail((256, 256))
            im.save(os.path.join(prev, name + ".png"))

    for k in range(4):
        add("veil%d" % k, veil_ash(9300 + k), q=88)
    skies, pulses = [], []
    for k, (fn, seed) in enumerate(SKIES):
        add("star%d" % k, grain(fn(seed), seed))
        skies.append("sky star%d veil%d drift 0.35 6a6258 %d" % (k, k % 4, 3 if k % 2 else 2))
        print("sky", k, fn.__name__, flush=True)
    neb, nm = sky_static(4201, face=True)
    neb2, nm2 = sky_static(6801)
    sp41, spm41 = sky_spiral(4101)
    sp67, spm67 = sky_spiral(6701, 24, 2.2)
    sp121, _ = sky_spiral(12101, 36, 3.0)
    rip, rm = sky_rip()
    wound, wm = sky_wound()
    hope, hm = sky_hope()
    add("smask42", nm)
    add("smask68", nm2)
    add("pmask17", rm)
    add("wmask41", spm41)
    add("wmask67", spm67)
    add("cmask", wm)
    add("hmask", hm)
    pulses += ["pulse 41 wmask41 c0200e 2.6 -1", "pulse 67 wmask67 c0200e 3.0 -1", "pulse d121 wmask41 c0200e 2.8 -1",
               "pulse scar cmask e0200e 1.4 0", "pulse te hmask 50ff80 3.2 1"]
    bones = bone_layer(4411)
    specials = [
        ("41", sp41, ("flow_spiral", flow_spiral(), "turn", "-0.9"), "6a6258", 1),
        ("67", sp67, ("flow_spiral", None, "turn", "-0.7"), "6a6258", 1),
        ("42", neb, ("smask42", nm, "static", "1"), "e6dac4", 1),
        ("68", neb2, ("smask68", nm2, "static", "1"), "e6dac4", 1),
        ("43", sky_blacksun(4301), ("flow_corona", flow_corona(), "turn", "0.16"), "6a6258", 1),
        ("80", sky_blacksun(8001, 0.8), ("flow_corona", None, "turn", "-0.2"), "6a6258", 1),
        ("81", sky_blacksun(8101, 0.65), ("flow_corona", None, "turn", "0.24"), "6a6258", 1),
        ("44", sky_ossuary(4401), ("bones", bones, "slide", "0.6"), "6a6258", 2),
        ("45", sky_ossuary(4501), ("bones", None, "slide", "-0.5"), "6a6258", 2),
        ("79", sky_ossuary(7901), ("bones", None, "slide", "0.45"), "6a6258", 2),
        ("56", sky_descent(), (None, None, "drift", "0.25"), "4a443c", 3),
        ("17", rip, ("pmask17", rm, "static", "1"), "e6dac4", 2),
        ("54", sky_maw(), (None, None, "drift", "0.5"), "6a2018", 2),
        ("82a", sky_circle(False), ("flow_circle", circle_layer(False), "turn", "0.12"), "6a6258", 2),
        ("82b", sky_circle(True), ("flow_circle_on", circle_layer(True), "turn", "0.5"), "8a2010", 3),
        ("18", sky_fort(), ("flow_search", flow_searchlights(), "turn", "0.14"), "6a6258", 2),
        ("hyper", sky_sinew(), (None, None, "drift", "0.4"), "6a2018", 1),
        ("d121", sp121, ("flow_spiral", None, "turn", "-0.8"), "6a6258", 1, ("bones", "slide", "0.35")),
        ("d120", neb, ("smask42", None, "static", "1"), "e6dac4", 1, ("bones", "slide", "-0.4")),
        ("d36", sky_ossuary(3601), ("bones", None, "slide", "0.4"), "6a6258", 2),
        ("scar", wound, (None, None, "drift", "0.4"), "6a2018", 1),
        ("te", hope, (None, None, "drift", "0.3"), "4a8a50", 0),
    ]
    for k, kind, imp in FRACTURE:
        img, vmask = sky_godflesh(13300 + k, kind, imp)
        specials.append(("frac%d" % k, img, (None, None, "drift", "0.25"), "5a1612", 0))
        add("fmask%d" % k, vmask)
        pulses.append("pulse frac%d fmask%d %s %s %d" % (k, k, "ff5a1e" if kind == "egress" else "b0140c", "2.2" if kind == "egress" else "2.9",
                                                       -1 if kind == "egress" else 0))
        print("fracture", k, kind, flush=True)
    made = set()
    for name, img, (fname, fimg, motion, speed), vtint, tw, *second in specials:
        add(name, grain(img, zlib.crc32(name.encode()) % 9999))
        if fname and fname not in made and fimg is not None:
            if fname == "bones":
                add(fname, fimg, kind="png")
            else:
                add(fname, fimg, q=90)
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
        add("p_" + key, S.alb, q=92)
        he = S.emis is not None and np.max(S.emis) > 0.02
        if he:
            add("e_" + key, np.clip(S.emis, 0, 1), q=90)
        index.append("planet %s %s %d %.2f %s %s %s %d 0" % (key, kind, period, S.ambient, S.atmo or "-", S.rim, S.emis_col, int(he)))
        kinds.setdefault(kind, []).append(p["name"])
    for k, v in sorted(kinds.items()):
        print("planets %-11s %2d: %s" % (k, len(v), ", ".join(v)))
    idx = ("\n".join(index) + "\n").encode()
    pc.append(("index.txt", idx))
    mi.append(("index.txt", idx))
    write_pack(os.path.join(out, "hatred-pc.dat"), pc)
    if K == 1:
        write_pack(os.path.join(out, "hatred-miyoo.dat"), mi)


# ---------------------------------------------------------------- the review sheet: the skies in their hexes, the planets engraved
def engrave_planet(S, R, rot=0.4):
    """the planet as the game engraves it (src/ui/voidfall.cpp drawPlanet, look 1), RGBA"""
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
    u = ((lon / TAU + 0.5) % 1.0)
    v = np.clip(la / math.pi + 0.5, 0, 0.9999)
    alb = np.stack([ndi.map_coordinates(S.alb[..., k], [v * PH, u * PW], order=1, mode="grid-wrap") for k in range(3)], -1)
    L = np.array([-0.62, -0.5, 0.6])
    L = L / np.linalg.norm(L)
    lam = np.clip(dx * L[0] + dy * L[1] + nz * L[2], 0, 1)
    lum = (alb[..., 0] * 3 + alb[..., 1] * 6 + alb[..., 2]) / 10
    lit = S.ambient + (1 - S.ambient) * lam
    c = np.clip((1 - lit) * 1.15 + (1 - lum) * 0.25 - 0.12, 0, 1)
    spacing = 3.0
    n1 = max(5.0, 2 * R / spacing)
    aa = spacing * 0.5
    f1 = np.abs(v * n1 - np.floor(v * n1) - 0.5) * 2
    ink = np.clip((np.minimum(1, c * 1.1) - f1) * aa + 0.5, 0, 1)
    f2 = np.abs(u * n1 * 2 - np.floor(u * n1 * 2) - 0.5) * 2
    ink = np.maximum(ink, np.clip(((c - 0.55) * 2.0 - f2) * aa + 0.5, 0, 1) * (c > 0.55))
    ink = np.maximum(ink, np.clip((c - 0.92) * 12, 0, 1))
    col = alb * (0.55 + 0.6 * lam)[..., None]
    col = col * (1 - ink[..., None] * 0.94) + hexc("0a0505") * (ink[..., None] * 0.94)
    if S.emis is not None:
        e = ndi.map_coordinates(S.emis, [v * PH, u * PW], order=1, mode="grid-wrap")
        col = np.clip(col + hexc(S.emis_col) * e[..., None], 0, 1)
    return np.dstack([np.clip(col, 0, 1), cov])


def sheet(data, path):
    planets = {p["key"]: p for p in data["planets"]}
    hm = hexmask()

    def tile(img, layer=None, lk=1.0, keys=(), big=None):
        if layer is not None:
            if layer.ndim == 2:
                img = np.clip(img + hexc(BONE) * crop(layer)[..., None] * lk * 0.3, 0, 1)
            elif layer.shape[2] == 4:
                a = crop(layer[..., 3])[..., None]
                img = img * (1 - a) + crop(layer[..., :3])
            else:
                img = np.clip(img + crop(layer) * lk, 0, 1)
        for i, key in enumerate(keys):
            if key not in planets:
                continue
            S = paint_planet(planets[key])[1]
            R = (big or (34 if len(keys) == 1 else 26))
            pl = engrave_planet(S, R * 2.6)
            nn = pl.shape[0]
            cx = int(BW / 2 + (0 if len(keys) == 1 else (-70 + 140 * i)) - nn / 2)
            cy = int(BH / 2 + (0 if len(keys) == 1 else (-50 + 100 * i)) - nn / 2)
            sub = img[cy:cy + nn, cx:cx + nn]
            a = pl[:sub.shape[0], :sub.shape[1], 3:4]
            img[cy:cy + nn, cx:cx + nn] = sub * (1 - a) + pl[:sub.shape[0], :sub.shape[1], :3] * a
        # the engraved plate's edge (as the game draws it): ink pooled at the edge, a scratched rule
        x, y = grid()
        ax, ay = np.abs(x), np.abs(y)
        e = -np.maximum(ay - 0.8660254 * 256, 0.8660254 * ax + 0.5 * ay - 0.8660254 * 256)
        img = img * (0.27 + 0.73 * smooth(0, 37, e))[..., None]
        img = scratch(img, np.clip(1 - np.abs(e - 2.0) / 1.5, 0, 1), "d8ccb4", 0.85)
        return np.dstack([img, hm])

    items = []
    for k, (fn, seed) in enumerate(SKIES):
        items.append(("Open space %d: %s" % (k, fn.__name__[4:]), tile(grain(fn(seed), seed), keys=(["arcprime"] if k == 0 else ["jord"] if k == 3 else []))))
        print("sky", k, flush=True)
    neb, nm = sky_static(4201, face=True)
    rng = np.random.default_rng(1)
    st = neb * (1 - nm[..., None] * 0.85) + (rng.random(nm.shape) * nm)[..., None] * hexc("e6dac4") * 0.85
    items.append(("Nebula: static (a face in it)", tile(st)))
    items.append(("Gravity rift: the spiral", tile(sky_spiral(4101)[0], flow_spiral(), 0.8)))
    items.append(("Supernova: the black sun", tile(sky_blacksun(4301), flow_corona(), 0.5)))
    items.append(("Asteroids: an ossuary", tile(sky_ossuary(4401), bone_layer(4411))))
    items.append(("Mecatol Rex: the star fort", tile(sky_fort(), flow_searchlights(), 1.0, ["mr"], big=40)))
    items.append(("The Dark: the descent", tile(sky_descent(), keys=["thedark"] if "thedark" in planets else [])))
    rip, rm = sky_rip()
    items.append(("Creuss gate: a rip", tile(rip * (1 - rm[..., None]) + (rng.random(rm.shape) * rm)[..., None] * hexc("e6dac4") * 0.8)))
    items.append(("Acheron: the maw", tile(sky_maw(), keys=["acheron"] if "acheron" in planets else [], big=30)))
    items.append(("Wormhole Nexus (open)", tile(sky_circle(True), circle_layer(True), 1.0, ["mallice"], big=24)))
    items.append(("Thunder's Edge: hope", tile(sky_hope()[0], keys=["thundersedge"] if "thundersedge" in planets else [], big=34)))
    items.append(("Entropic scar: stitched", tile(sky_wound()[0])))
    items.append(("Fracture: Styx (inside a dead god)", tile(sky_godflesh(13304, "planet", (-160.0, 110.0))[0], keys=["styx"] if "styx" in planets else [], big=32)))
    items.append(("Fracture: egress (a wound)", tile(sky_godflesh(13302, "egress")[0])))
    items.append(("Fracture: the ribs", tile(sky_godflesh(13303, "void")[0])))
    items.append(("Hyperlane: sinew", tile(sky_sinew())))
    print("planets", flush=True)
    gallery = ["jord", "arcprime", "quann", "lodor", "atlas", "cormund", "everra", "primor", "muaat", "nestphar", "hercant", "mordaiii",
               "acheron", "jol", "arretze", "rokha", "mirage", "lisisii", "mr", "uikos", "thundersedge", "styx", "lethe", "phlegethon", "cocytus"]
    gallery = [k for k in gallery if k in planets]
    pimgs = [(planets[k]["name"] + " (" + planet_kind(planets[k]) + ")", engrave_planet(paint_planet(planets[k])[1], 70)) for k in gallery]
    TW, TH = BW, BH
    cols = 4
    rows = (len(items) + cols - 1) // cols
    pw = 150
    prow = (len(pimgs) + 4) // 5
    Wd = cols * (TW + 20) + 40
    Hd = 90 + rows * (TH + 44) + 40 + prow * (pw + 40) + 40
    canvas = Image.new("RGB", (Wd, Hd), (10, 6, 6))
    dr = ImageDraw.Draw(canvas)
    font = ImageFont.truetype("/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf", 16)
    big = ImageFont.truetype("/usr/share/fonts/truetype/dejavu/DejaVuSerif-Bold.ttf", 30)
    dr.text((30, 26), "COSMIC HATRED (0.88.1) - an engraving: bone scratched out of black, blood the only colour", fill=(230, 218, 196), font=big)
    y = 90
    for i, (name, t) in enumerate(items):
        cx = 30 + (i % cols) * (TW + 20)
        cy = y + (i // cols) * (TH + 44)
        rgba = Image.fromarray(to_u8(t[..., :3])).convert("RGBA")
        rgba.putalpha(Image.fromarray(to_u8(t[..., 3])))
        canvas.paste(rgba, (cx, cy), rgba)
        dr.text((cx + 6, cy + TH + 6), name, fill=(220, 206, 186), font=font)
    y += rows * (TH + 44) + 20
    dr.text((30, y), "Planets, engraved as the game shades them (lighter = fewer lines; red burns through)", fill=(230, 218, 196), font=font)
    y += 34
    for i, (name, pl) in enumerate(pimgs):
        cx = 40 + (i % 5) * (Wd - 80) // 5
        cy = y + (i // 5) * (pw + 40)
        im = Image.fromarray(to_u8(pl[..., :3])).convert("RGBA")
        im.putalpha(Image.fromarray(to_u8(pl[..., 3])))
        im = im.resize((pw, pw), Image.LANCZOS)
        canvas.paste(im, (cx, cy), im)
        dr.text((cx, cy + pw + 4), name, fill=(210, 196, 176), font=font)
    canvas.save(path)
    print("wrote", path)


if __name__ == "__main__":
    import json
    data = json.load(open(sys.argv[1]))
    if len(sys.argv) > 3 and sys.argv[2] == "--sheet":
        sheet(data, sys.argv[3])
    else:
        main(data, sys.argv[2], sys.argv[3] if len(sys.argv) > 3 else None)
