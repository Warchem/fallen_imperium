#!/usr/bin/env python3
"""The Artificial tileset's art (0.88.0). The owner (2026-11-25 15:08): "Let's change the name of this to 'Artificial'. Let's
have this tileset be something you would like to do" - after asking for an 80s vibe, high definition, not pixelated.

My idea: the galaxy as a machine mind maps it. Nothing painted - everything measured and drawn as light on a dark screen, the
way an 80s vector display drew: fine glowing lines, points and rings.
  * open space: a survey - stars as points joined into a graph by their nearest neighbours, the brightest bracketed as
    targets, faint contours of the gravity field, a dot grid;
  * nebulae: a flow field - thousands of streamlines tracing the gas's currents;
  * gravity rifts: the space-time sheet itself, its grid sagging into the well (the old embedding diagram);
  * supernovae: wavefronts - rings running out from the core, two sources interfering;
  * asteroid fields: a point cloud stitched into a mesh;
  * planets: survey globes - contour lines of their height, a graticule, lit nodes where people live;
  * Mecatol Rex: the hub - a geodesic sphere round it, links running out to its six neighbours;
  * the Wormhole Nexus: a spirograph rosette; the Creuss gate: a torus knot; The Dark: a hole in the data - unmapped;
  * Thunder's Edge: a mind - a neural network laid round the planet, signals running through it;
  * the Fracture: the map itself shattered - every shard a grid knocked out of line, the cracks glowing;
  * the entropic scar: corruption - a band where the data breaks.
The game adds the motion (moving layers, pulses running along the lines, a sensor sweep now and then).

Same pack format and engine as Voidfall (tools/gen_voidfall.py, src/ui/voidfall.cpp); index.txt holds the look's colours.

usage: gen_artificial.py DATA.json OUT_DIR [PREVIEW_DIR]        (DATA.json = `ti4 --dumpdata`; `make artificial`)
       gen_artificial.py DATA.json --sheet SHEET.png            (the review sheet: composed tiles, planets)
"""
import math
import os
import sys
import zlib

import numpy as np
from PIL import Image, ImageDraw, ImageFont
from scipy import ndimage as ndi
from scipy.spatial import Delaunay, cKDTree

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import gen_voidfall as vf  # noqa: E402
import gen_hatred_088 as gh  # noqa: E402  (its review-sheet helpers: hex_tile, render_planet, LAYOUTS)
from gen_voidfall import (TAU, BW, BH, PW, PH, VS, hexc, ramp, smooth, fbm, crop, grid, screen, polar, snoise, swarp,  # noqa: E402
                          Surf, write_pack, jpg, png_rgba, to_u8, nebula_field)
from gen_voidfall import K, FS  # noqa: E402  (0.91.9: VF_SCALE - the 4K pack paints everything K times as large)

# (0.91.9) shapes, Pen coordinates and line widths are in DESIGN units: a sky 512 x 444, a veil 256 across. The arrays (grid(),
# crop(), fbm(), the planets' maps) are K times as large; the Pen draws in design units and hands back masks at K x.
BW, BH = 512, 444
VS = 256

# ---------------------------------------------------------------- the palette: a vector screen's phosphors on deep blue-black
DEEP = ramp([(0.0, "020309"), (0.5, "050a18"), (1.0, "0c1630")])
CYAN, ICE, MAG, AMBER, VIOLET, GREEN, RED, GOLD = "38e8ff", "c8faff", "ff3ad0", "ffb03a", "8a6aff", "5aff9a", "ff3a4a", "ffd060"
TINTS = ["38e8ff", "8a6aff", "2affc8", "ffb03a"]


def blur(a, s):
    s = s * K  # (design units -> pixels)
    if a.ndim == 3:
        return np.stack([ndi.gaussian_filter(a[..., k], s, mode="nearest") for k in range(a.shape[2])], -1)
    return ndi.gaussian_filter(a, s, mode="nearest")


def glowing(mask, col, core=1.0, glow=0.7, spread=2.2):
    """a line mask (0..1) as light: the lines plus a soft glow round them, in a colour (RGB 0..1)"""
    g = blur(mask, spread) * 2.2
    return hexc(col) * np.clip(mask * core + g * glow, 0, 1.4)[..., None]


def add_light(img, light):
    return np.clip(screen(img, np.clip(light, 0, 1)), 0, 1)


class Pen:
    """anti-aliased line art: drawn 3x as large on a grey canvas, shrunk (wrap: tileable)"""

    def __init__(self, w=BW, h=BH, ss=3):
        self.w, self.h, self.ss = w, h, ss * K  # (design size; drawn ss x the pixel size)
        self.im = Image.new("L", (int(w * self.ss), int(h * self.ss)), 0)
        self.d = ImageDraw.Draw(self.im)

    def line(self, pts, width=1.0, v=255):
        if len(pts) < 2:
            return
        s = self.ss
        self.d.line([(x * s, y * s) for x, y in pts], fill=int(v), width=max(1, int(round(width * s))), joint="curve")

    def circle(self, x, y, r, v=255, width=None):
        s = self.ss
        if width is None:
            self.d.ellipse([(x - r) * s, (y - r) * s, (x + r) * s, (y + r) * s], fill=int(v))
        else:
            self.d.ellipse([(x - r) * s, (y - r) * s, (x + r) * s, (y + r) * s], outline=int(v), width=max(1, int(round(width * s))))

    def poly(self, pts, v=255):
        s = self.ss
        self.d.polygon([(x * s, y * s) for x, y in pts], fill=int(v))

    def mask(self):
        a = np.asarray(self.im.resize((int(self.w * K), int(self.h * K)), Image.BOX), float) / 255.0
        return a


def base(seed, tint, lift=0.0):
    """the screen: deep blue-black, a little lighter in the middle, a faint wash of the tint"""
    x, y = grid()
    r = np.hypot(x, y) / 256.0
    n = crop(fbm(seed, base=2, octaves=4))
    img = DEEP(np.clip(0.55 - r * 0.32 + n * 0.25 + lift, 0, 1))
    img = img + hexc(tint) * (0.035 * n)[..., None]
    return np.clip(img, 0, 1)


def dotgrid(img, col, amt=0.35, spacing=32, r=1.0, fade=None):
    """the survey's dot grid (on the hex lattice's directions)"""
    p = Pen()
    rows = int(BH / (spacing * 0.866)) + 2
    for j in range(-1, rows):
        y = j * spacing * 0.866
        off = (spacing / 2) if j % 2 else 0
        for i in range(-1, int(BW / spacing) + 2):
            x = i * spacing + off
            p.circle(x, y, r)
    m = p.mask()
    if fade is not None:
        m = m * fade
    return add_light(img, hexc(col) * (m * amt)[..., None])


def isolines(field, levels, width=1.0, gmin=0.03):
    """contour lines of a field (0..1) as a mask: anti-aliased by the field's slope (levels offset so that a field's flat
    floor or ceiling - noise clipped at 0 and 1 - never sits on a line)"""
    q = field * levels + 0.37
    gy, gx = np.gradient(q)
    g = np.maximum(np.hypot(gx, gy), gmin)
    d = np.abs(q - np.round(q)) / g
    return np.clip(1.0 - d / (width * K), 0, 1) * smooth(gmin * 0.5 / K, gmin * 2.0 / K, np.hypot(gx, gy))


def stars_points(img, seed, n, tint, big=6, graph=True, brackets=True):
    """stars as measured points: a cross-hair glint each, joined to their nearest neighbours; the brightest bracketed"""
    rng = np.random.default_rng(seed)
    pts = np.stack([rng.uniform(10, BW - 10, n), rng.uniform(10, BH - 10, n)], -1)
    br = rng.random(n) ** 2.2
    lines, dots, rings = Pen(), Pen(), Pen()
    if graph:
        tree = cKDTree(pts)
        done = set()
        for i in range(n):
            dd, jj = tree.query(pts[i], k=3)
            for d, j in zip(dd[1:], jj[1:]):
                if d > 95 or (min(i, j), max(i, j)) in done:
                    continue
                done.add((min(i, j), max(i, j)))
                lines.line([tuple(pts[i]), tuple(pts[j])], 0.6, 140 + 100 * max(br[i], br[j]))
    order = np.argsort(-br)
    for k, i in enumerate(order):
        x, y = pts[i]
        b = br[i]
        dots.circle(x, y, 0.7 + 1.3 * b)
        if b > 0.45:  # a cross-hair glint
            L = 3 + 7 * b
            dots.line([(x - L, y), (x + L, y)], 0.5, 180)
            dots.line([(x, y - L), (x, y + L)], 0.5, 180)
        if brackets and k < big:  # target brackets
            s = 7 + 4 * b
            for sx in (-1, 1):
                for sy in (-1, 1):
                    rings.line([(x + sx * s, y + sy * (s - 4)), (x + sx * s, y + sy * s), (x + sx * (s - 4), y + sy * s)], 0.8)
    out = add_light(img, glowing(lines.mask(), tint, 0.32, 0.25, 1.4))
    out = add_light(out, glowing(dots.mask(), ICE, 1.0, 0.8, 1.6))
    out = add_light(out, glowing(rings.mask(), AMBER, 0.9, 0.5, 1.2))
    return out


def scan_rows(img, amt=0.05):
    """an 80s screen's faint scan rows"""
    y = np.arange(img.shape[0]) // K
    k = 1 - amt * (y % 3 == 0)
    return img * k[:, None, None]


# ---------------------------------------------------------------- open space: the survey
def sky(k):
    tint = TINTS[k % 4]
    img = base(5100 + 31 * k, tint, lift=0.04 * (k % 3))
    # the gravity field's contours, faint
    f = crop(fbm(5200 + 17 * k, base=2 + (k % 2), octaves=5))
    img = add_light(img, glowing(isolines(f, 9, 0.8), tint, 0.16, 0.08, 1.5))
    img = dotgrid(img, tint, 0.22, spacing=34)
    img = stars_points(img, 5300 + 7 * k, 46 + 6 * (k % 4), tint)
    return scan_rows(img)


def veil_a(seed, size=VS):
    """the drifting layer (grey, tileable): data motes - sparse points with short trails - and soft bands"""
    rng = np.random.default_rng(seed)
    p = Pen(size, size)
    for _ in range(70):
        x, y = rng.uniform(0, size), rng.uniform(0, size)
        L = rng.uniform(2, 9)
        for ox in (-size, 0, size):
            for oy in (-size, 0, size):
                p.line([(x + ox - L, y + oy), (x + ox, y + oy)], 0.6, 120)
                p.circle(x + ox, y + oy, 0.8, 255)
    m = p.mask()
    band = fbm(seed + 3, size * K, base=3, octaves=4)
    return np.clip(m * 0.9 + smooth(0.55, 0.9, band) * 0.18, 0, 1)


# ---------------------------------------------------------------- nebulae: a flow field
def curl_field(seed, base_=3):
    psi = blur(fbm(seed, FS, base=base_, octaves=5), 6)
    gy, gx = np.gradient(psi)
    vx, vy = gy, -gx
    m = np.hypot(vx, vy) + 1e-9
    return vx / m, vy / m, m / m.max(), psi


def streamlines(seed, n=1400, steps=40, h=2.4, width=0.7, base_=3, density=None):
    vx, vy, mag, psi = curl_field(seed, base_)
    rng = np.random.default_rng(seed + 1)
    p = Pen()
    S = vx.shape[0]
    for _ in range(n):
        x, y = rng.uniform(0, BW), rng.uniform(0, BH)
        if density is not None and rng.random() > density[int(y * K) % (BH * K), int(x * K) % (BW * K)]:
            continue
        pts = [(x, y)]
        for _ in range(steps):  # (the field is K times as large as the design)
            ix, iy = int(x * K) % S, int(y * K) % S
            x2, y2 = x + vx[iy, ix] * h * 0.5, y + vy[iy, ix] * h * 0.5
            ix, iy = int(x2 * K) % S, int(y2 * K) % S
            x, y = x + vx[iy, ix] * h, y + vy[iy, ix] * h
            if not (-4 < x < BW + 4 and -4 < y < BH + 4):
                break
            pts.append((x, y))
        p.line(pts, width, 90 + rng.integers(0, 140))
    return p.mask(), crop(psi)


def sky_flow(seed, cols=(CYAN, VIOLET, MAG)):
    img = base(seed, cols[0], 0.02)
    dens = crop(nebula_field(seed + 9, warp_amt=80))
    dens = 0.15 + 0.85 * smooth(0.25, 0.75, dens)
    m, psi = streamlines(seed, n=2600, density=dens)
    t = smooth(0.2, 0.8, crop(fbm(seed + 4, base=2, octaves=3)))
    c1, c2, c3 = hexc(cols[0]), hexc(cols[1]), hexc(cols[2])
    col = np.where(t[..., None] < 0.5, c1 * (1 - t[..., None] * 2) + c2 * (t[..., None] * 2), c2 * (2 - t[..., None] * 2) + c3 * (t[..., None] * 2 - 1))
    light = col * np.clip(m * 0.85 + blur(m, 2.0) * 1.2, 0, 1.3)[..., None]
    img = add_light(img, light * dens[..., None])
    img = dotgrid(img, cols[0], 0.12, spacing=34)
    img = stars_points(img, seed + 7, 14, cols[0], big=2, graph=False)
    return scan_rows(img), np.clip(m * dens * 1.6, 0, 1)


# ---------------------------------------------------------------- gravity rifts: the space-time sheet sagging into the well
def warp_pt(x, y, depth=1.0):
    """the sheet's grid points pulled towards the well (from the centre, in sky pixels)"""
    r = math.hypot(x, y) + 1e-6
    pull = depth * 9000.0 / (r + 60.0)
    k = max(0.0, (r - pull) / r)
    return x * k, y * k


def sky_well(seed, depth=1.0, tint=VIOLET, hot=AMBER):
    img = base(seed, tint, 0.0)
    x, y = grid()
    r = np.hypot(x, y)
    p, pm = Pen(), Pen()
    step = 24
    for k in range(-14, 15):
        for vertical in (0, 1):
            pts = []
            for s in np.linspace(-330, 330, 240):
                gx, gy = (k * step, s) if vertical else (s, k * step)
                wx, wy = warp_pt(gx, gy, depth)
                pts.append((wx + BW / 2, wy + BH / 2))
            p.line(pts, 0.8, 200)
            pm.line(pts, 1.2, 255)
    m = p.mask()
    fall = smooth(30, 200, r)  # the throat: dark, the grid vanishing into it
    lines = glowing(m * (0.25 + 0.75 * fall), tint, 0.9, 0.5, 1.5)
    img = add_light(img * (0.35 + 0.65 * fall)[..., None], lines)
    ring = np.exp(-((r - 34) / 3.0) ** 2) + 0.4 * np.exp(-((r - 34) / 9.0) ** 2)  # the photon ring
    img = add_light(img, hexc(hot) * ring[..., None] * 0.9)
    img = img * (1 - smooth(30, 22, r))[..., None]
    img = stars_points(img, seed + 3, 16, tint, big=1, graph=False)
    return scan_rows(img), np.clip(pm.mask() * fall, 0, 1)


def flow_accretion(seed=4111, size=512):
    """the turning layer: arcs of matter spiralling in (grey)"""
    rng = np.random.default_rng(seed)
    p = Pen(size, size)
    c = size / 2
    for _ in range(90):
        r0 = rng.uniform(40, 230)
        a0 = rng.uniform(0, TAU)
        span = rng.uniform(0.4, 1.4)
        pts = []
        for u in np.linspace(0, 1, 40):
            a = a0 + span * u
            r = r0 * (1 - 0.35 * u)
            pts.append((c + math.cos(a) * r, c + math.sin(a) * r))
        p.line(pts, 0.6 + rng.random() * 0.6, 80 + rng.integers(0, 170))
    m = p.mask()
    rr = np.hypot(*((np.mgrid[0:size * K, 0:size * K] + 0.5) / K - c))
    return np.clip(m * smooth(24, 60, rr) * smooth(250, 200, rr), 0, 1)


# ---------------------------------------------------------------- supernovae: wavefronts
def sky_wave(seed, hot=1.0):
    img = base(seed, AMBER, 0.02)
    x, y = grid()
    r = np.hypot(x, y)
    rng = np.random.default_rng(seed)
    ox, oy = rng.uniform(-40, 40), rng.uniform(-40, 40)
    r2 = np.hypot(x - ox, y - oy)
    w1 = np.cos(r / 9.0)
    w2 = np.cos(r2 / 9.0)
    inter = smooth(1.55, 1.95, w1 + w2)  # where the two wavefronts agree
    rings = smooth(0.82, 0.98, w1) * 0.5 + inter
    fade = np.exp(-r / (210 * hot)) * smooth(0, 30, r)
    col = ramp([(0.0, "ff2a6a"), (0.4, "ff6a3a"), (0.75, "ffb03a"), (1.0, "fff0c0")])(np.clip(1 - r / 260, 0, 1))
    img = add_light(img, col * (rings * fade * 0.9)[..., None])
    img = add_light(img, col * blur(rings * fade, 3)[..., None] * 0.6)
    core = np.exp(-(r / (26 * hot)) ** 2)
    img = add_light(img, hexc("fff4dc") * core[..., None])
    img = add_light(img, hexc(AMBER) * (np.exp(-(r / 70.0) ** 2) * 0.5)[..., None])
    return scan_rows(img), np.clip(smooth(0.86, 0.99, w1) * fade * 1.6, 0, 1)


def flow_rays(seed=4311, size=512):
    """the turning layer: shock filaments, radial (grey)"""
    rng = np.random.default_rng(seed)
    p = Pen(size, size)
    c = size / 2
    for _ in range(70):
        a = rng.uniform(0, TAU)
        r0, r1 = rng.uniform(30, 80), rng.uniform(120, 250)
        wob = rng.uniform(-0.15, 0.15)
        pts = [(c + math.cos(a + wob * u) * (r0 + (r1 - r0) * u), c + math.sin(a + wob * u) * (r0 + (r1 - r0) * u)) for u in np.linspace(0, 1, 20)]
        p.line(pts, 0.5 + rng.random() * 0.5, 60 + rng.integers(0, 180))
    return p.mask()


# ---------------------------------------------------------------- asteroid fields: a point cloud stitched into a mesh
def mesh_layer(seed, n=60, size=512, maxlen=90, col=GREEN, node=ICE, alpha=True):
    rng = np.random.default_rng(seed)
    pts = rng.uniform(0, size, (n, 2))
    allp = np.concatenate([pts + np.array([ox, oy]) for ox in (-size, 0, size) for oy in (-size, 0, size)])
    tri = Delaunay(allp)
    lines, nodes = Pen(size, size), Pen(size, size)
    seen = set()
    for s in tri.simplices:
        for a, b in ((s[0], s[1]), (s[1], s[2]), (s[2], s[0])):
            key = (min(a, b), max(a, b))
            if key in seen:
                continue
            seen.add(key)
            pa, pb = allp[a], allp[b]
            if np.hypot(*(pa - pb)) > maxlen:
                continue
            if not (-60 < pa[0] < size + 60 and -60 < pa[1] < size + 60):
                continue
            lines.line([tuple(pa), tuple(pb)], 0.7, 170)
    sizes = rng.random(n) ** 2
    for (x, y), s in zip(pts, sizes):
        for ox in (-size, 0, size):
            for oy in (-size, 0, size):
                r = 1.2 + 3.5 * s
                nodes.poly([(x + ox, y + oy - r), (x + ox + r, y + oy), (x + ox, y + oy + r), (x + ox - r, y + oy)])
    lm, nm = lines.mask(), nodes.mask()
    light = add_light(hexc(col) * np.clip(lm * 0.7 + blur(lm, 1.5) * 0.9, 0, 1)[..., None], hexc(node) * np.clip(nm + blur(nm, 2) * 1.2, 0, 1)[..., None])
    if not alpha:
        return light
    a = np.clip(np.max(light, axis=-1) * 1.3, 0, 1)
    return np.dstack([np.clip(light / np.maximum(a, 1e-3)[..., None], 0, 1), a])


def sky_cloud(seed, tint=GREEN):
    img = base(seed, tint, 0.01)
    far = mesh_layer(seed + 50, n=110, maxlen=60, col="1a7a5a", node="5aa08a", alpha=False)
    img = add_light(img, crop(far) * 0.45)
    img = dotgrid(img, tint, 0.15, spacing=34)
    img = stars_points(img, seed + 3, 18, tint, big=0, graph=False)
    return scan_rows(img)


# ---------------------------------------------------------------- The Dark: unmapped
def sky_unmapped(seed=5601):
    img = base(seed, AMBER, -0.1)
    x, y = grid()
    r = np.hypot(x * 1.0, y * 1.15)
    edge = smooth(150, 185, r)
    img = dotgrid(img, CYAN, 0.32, spacing=30, fade=edge)
    img = img * (0.25 + 0.75 * edge)[..., None]
    # the dashed boundary, amber, with corner brackets
    p = Pen()
    for k in range(48):
        a0, a1 = k / 48 * TAU, (k + 0.55) / 48 * TAU
        pts = [(BW / 2 + math.cos(a) * 168, BH / 2 + math.sin(a) * 168 / 1.15) for a in np.linspace(a0, a1, 6)]
        p.line(pts, 1.0)
    for sx in (-1, 1):
        for sy in (-1, 1):
            cx, cy = BW / 2 + sx * 120, BH / 2 + sy * 104
            p.line([(cx, cy - sy * 18), (cx, cy), (cx - sx * 18, cy)], 1.4)
    img = add_light(img, glowing(p.mask(), AMBER, 0.9, 0.5, 1.6))
    img = stars_points(img, seed + 1, 10, CYAN, big=0, graph=False) * (0.35 + 0.65 * edge)[..., None] + img * (0.65 - 0.65 * edge)[..., None] * 0
    return scan_rows(img)


# ---------------------------------------------------------------- the Creuss gate: a torus knot
def knot_layer(p_=2, q_=5, size=512, R=150, r=58, tubes=5, seed=1701):
    pen = Pen(size, size)
    c = size / 2
    for t in range(tubes):
        off = (t - (tubes - 1) / 2) * 5.0
        pts = []
        for u in np.linspace(0, TAU, 900):
            rr = R + (r + off) * math.cos(q_ * u)
            x = rr * math.cos(p_ * u)
            y = rr * math.sin(p_ * u)
            z = (r + off) * math.sin(q_ * u)
            pts.append((c + x * 0.92, c + y * 0.92 - z * 0.25))
        pen.line(pts, 0.9 if t == tubes // 2 else 0.6, 255 if t == tubes // 2 else 150)
    return pen.mask()


def sky_gate(seed=1701):
    img = base(seed, MAG, 0.0)
    x, y = grid()
    r = np.hypot(x, y)
    img = dotgrid(img, VIOLET, 0.15, spacing=34)
    img = add_light(img, hexc("ffe8ff") * np.exp(-(r / 16.0) ** 2)[..., None])
    img = add_light(img, hexc(MAG) * (np.exp(-(r / 60.0) ** 2) * 0.5)[..., None])
    img = stars_points(img, seed + 2, 16, VIOLET, big=1, graph=True)
    return scan_rows(img)


# ---------------------------------------------------------------- the Wormhole Nexus (Mallice): a spirograph rosette
def rosette_layer(active, size=512):
    pen = Pen(size, size)
    c = size / 2
    sets = [(7.0, 3.0, 5.5, 34.0), (5.0, 2.0, 3.1, 30.0), (9.0, 4.0, 6.2, 24.0)]
    for k, (R, r, d, sc) in enumerate(sets):
        if not active and k == 2:
            break
        pts = []
        n = 2400
        for u in np.linspace(0, TAU * r, n):
            x = (R - r) * math.cos(u) + d * math.cos((R - r) / r * u)
            y = (R - r) * math.sin(u) - d * math.sin((R - r) / r * u)
            pts.append((c + x * sc * (0.95 + 0.06 * k), c + y * sc * (0.95 + 0.06 * k)))
        pen.line(pts, 0.7, 255 if k == 0 else 170)
    return pen.mask()


def sky_nexus(active, seed=8201):
    img = base(seed, VIOLET if not active else CYAN, 0.03 if active else -0.05)
    x, y = grid()
    r = np.hypot(x, y)
    img = dotgrid(img, VIOLET, 0.14, spacing=34)
    if active:
        img = add_light(img, hexc(ICE) * np.exp(-(r / 22.0) ** 2)[..., None])
        img = add_light(img, hexc(MAG) * (np.exp(-(r / 120.0) ** 2) * 0.35)[..., None])
    img = stars_points(img, seed + 4, 18, VIOLET, big=1, graph=True)
    return scan_rows(img)


# ---------------------------------------------------------------- Mecatol Rex: the hub
def icosphere(sub=2):
    t = (1 + 5 ** 0.5) / 2
    v = [(-1, t, 0), (1, t, 0), (-1, -t, 0), (1, -t, 0), (0, -1, t), (0, 1, t), (0, -1, -t), (0, 1, -t), (t, 0, -1), (t, 0, 1), (-t, 0, -1), (-t, 0, 1)]
    v = [np.array(p, float) / np.linalg.norm(p) for p in v]
    f = [(0, 11, 5), (0, 5, 1), (0, 1, 7), (0, 7, 10), (0, 10, 11), (1, 5, 9), (5, 11, 4), (11, 10, 2), (10, 7, 6), (7, 1, 8), (3, 9, 4), (3, 4, 2),
         (3, 2, 6), (3, 6, 8), (3, 8, 9), (4, 9, 5), (2, 4, 11), (6, 2, 10), (8, 6, 7), (9, 8, 1)]
    for _ in range(sub):
        cache, nf = {}, []

        def mid(a, b):
            key = (min(a, b), max(a, b))
            if key not in cache:
                m = v[a] + v[b]
                v.append(m / np.linalg.norm(m))
                cache[key] = len(v) - 1
            return cache[key]
        for a, b, c in f:
            ab, bc, ca = mid(a, b), mid(b, c), mid(c, a)
            nf += [(a, ab, ca), (b, bc, ab), (c, ca, bc), (ab, bc, ca)]
        f = nf
    return v, f


def geodesic_layer(size=512, R=190, tilt=0.5):
    v, f = icosphere(2)
    pen, back = Pen(size, size), Pen(size, size)
    c = size / 2
    ct, st = math.cos(tilt), math.sin(tilt)
    P = []
    for p in v:
        x, y, z = p
        y, z = y * ct - z * st, y * st + z * ct
        P.append((c + x * R, c + y * R, z))
    edges = set()
    for a, b, cc in f:
        for e in ((a, b), (b, cc), (cc, a)):
            edges.add((min(e), max(e)))
    for a, b in edges:
        za = (P[a][2] + P[b][2]) / 2
        (pen if za > 0 else back).line([P[a][:2], P[b][:2]], 0.7, 230 if za > 0 else 110)
    m = np.clip(pen.mask() + back.mask() * 0.45, 0, 1)
    rr = np.hypot(*((np.mgrid[0:size * K, 0:size * K] + 0.5) / K - c))
    return m * smooth(70, 110, rr) * 0.5  # (behind the planet: quieter than the links)


def sky_hub(seed=1801):
    img = base(seed, GOLD, 0.05)
    x, y = grid()
    r = np.hypot(x, y)
    a = np.arctan2(y, x)
    # concentric hex rings and the six links to the neighbours
    links, rings = Pen(), Pen()
    for k in range(6):
        ang = k * TAU / 6 + TAU / 12
        ex, ey = math.cos(ang) * 222, math.sin(ang) * 222
        links.line([(BW / 2 + math.cos(ang) * 70, BH / 2 + math.sin(ang) * 70), (BW / 2 + ex, BH / 2 + ey)], 1.6)
        for s in (0.45, 0.7):
            links.circle(BW / 2 + ex * s, BH / 2 + ey * s, 3.2)
    for rad in (100, 150, 205):
        pts = [(BW / 2 + math.cos(k * TAU / 6) * rad, BH / 2 + math.sin(k * TAU / 6) * rad) for k in range(7)]
        rings.line(pts, 0.6, 160)
    lm, rm = links.mask(), rings.mask()
    img = add_light(img, glowing(rm, GOLD, 0.5, 0.3, 1.4))
    img = add_light(img, glowing(lm, CYAN, 0.9, 0.6, 1.8))
    img = add_light(img, hexc(GOLD) * (np.exp(-(r / 90.0) ** 2) * 0.35)[..., None])
    img = dotgrid(img, GOLD, 0.14, spacing=30)
    return scan_rows(img), np.clip(lm, 0, 1)


# ---------------------------------------------------------------- Acheron (the Vuil'raith): a sink corrupting the mesh round it
def sky_sink(seed=5401):
    img = base(seed, RED, -0.03)
    x, y = grid()
    r = np.hypot(x, y)
    m = crop(mesh_layer(seed, n=90, maxlen=70, col=MAG, node="ff9ab0", alpha=False))
    rng = np.random.default_rng(seed)
    for _ in range(26):  # blocks of the mesh knocked sideways (corrupted)
        bx, by = int(rng.uniform(0, BW - 60) * K), int(rng.uniform(0, BH - 20) * K)
        bw, bh, sh = int(rng.uniform(20, 90) * K), int(rng.uniform(3, 14) * K), int(rng.uniform(-24, 24) * K)
        m[by:by + bh, bx:bx + bw] = np.roll(m[by:by + bh, bx:bx + bw], sh, axis=1)
    img = add_light(img, m * (smooth(40, 150, r) * 0.75)[..., None])
    img = img * (1 - 0.92 * smooth(110, 40, r))[..., None]
    img = add_light(img, hexc(RED) * (np.exp(-((r - 60) / 6.0) ** 2) * 0.6)[..., None])
    return scan_rows(img)


# ---------------------------------------------------------------- hyperlanes: a bus of traces
def sky_bus(seed=9901):
    img = base(seed, CYAN, -0.04)
    rng = np.random.default_rng(seed)
    p = Pen()
    for _ in range(60):
        x, y = rng.uniform(0, BW), rng.uniform(0, BH)
        pts = [(x, y)]
        for _ in range(rng.integers(2, 6)):
            if rng.random() < 0.5:
                x += rng.choice([-1, 1]) * rng.uniform(10, 60)
            else:
                d = rng.uniform(8, 40) * rng.choice([-1, 1])
                x += d
                y += d * (1 if rng.random() < 0.5 else -1)
            pts.append((x, y))
        p.line(pts, 0.7, 150)
        p.circle(x, y, 1.6)
    img = add_light(img, glowing(p.mask(), CYAN, 0.3, 0.15, 1.2))
    return scan_rows(img)


# ---------------------------------------------------------------- the entropic scar: corruption
def sky_corrupt(seed=11401):
    img = sky(1)
    x, y = grid()
    band = np.abs(x * 0.55 + y * 0.83 + 20 * np.sin(x / 40.0)) < 46
    rng = np.random.default_rng(seed)
    out = img.copy()
    rows = np.where(band.any(axis=1))[0]
    for yy in rows:  # rows inside the band slip sideways and lose a colour channel
        sh = int(rng.normal(0, 14) * K)
        cols = band[yy]
        out[yy, cols] = np.roll(img[yy], sh, axis=0)[cols]
        out[yy, cols, rng.integers(0, 3)] *= 0.3
    noise = rng.random((BH * K, BW * K)) ** 6
    blocks = np.zeros((BH * K, BW * K))
    for _ in range(40):
        bx, by = int(rng.uniform(0, BW - 30) * K), int(rng.uniform(0, BH - 8) * K)
        blocks[by:by + int(rng.uniform(2, 8) * K), bx:bx + int(rng.uniform(8, 40) * K)] = rng.uniform(0.4, 1)
    corrupt = (blocks + noise * 0.7) * band
    out = add_light(out, hexc(MAG) * (corrupt * 0.8)[..., None])
    edge = np.clip(1 - np.abs(np.abs(x * 0.55 + y * 0.83 + 20 * np.sin(x / 40.0)) - 46) / 2.0, 0, 1)
    out = add_light(out, glowing(edge, RED, 0.9, 0.6, 2.0))
    return scan_rows(out), np.clip(corrupt + edge, 0, 1)


# ---------------------------------------------------------------- Thunder's Edge: a mind
def sky_mind(seed=11701):
    img = base(seed, GREEN, 0.03)
    rng = np.random.default_rng(seed)
    layers = [6, 9, 12, 9, 6]
    xs = np.linspace(60, BW - 60, len(layers))
    nodes = []
    for lx, n in zip(xs, layers):
        ys = np.linspace(BH / 2 - (n - 1) * 17, BH / 2 + (n - 1) * 17, n)
        nodes.append([(lx + rng.normal(0, 4), y) for y in ys])
    edges, dots = Pen(), Pen()
    for a, b in zip(nodes[:-1], nodes[1:]):
        for p in a:
            for q in b:
                w = rng.random()
                if w < 0.35:
                    continue
                edges.line([p, q], 0.5, 60 + 190 * (w - 0.35) / 0.65)
    for col in nodes:
        for (x, y) in col:
            dots.circle(x, y, 3.0)
            dots.circle(x, y, 5.5, 200, width=0.8)
    em, dm = edges.mask(), dots.mask()
    img = add_light(img, glowing(em, GREEN, 0.55, 0.35, 1.3))
    img = add_light(img, glowing(dm, ICE, 0.9, 0.7, 1.8))
    x, y = grid()
    img = img * (1 - 0.65 * smooth(95, 60, np.hypot(x, y)))[..., None]  # room for the planet in the middle
    return scan_rows(img), np.clip(em, 0, 1)


# ---------------------------------------------------------------- the Fracture: the map shattered
FRACTURE = [(1, "planet", (150.0, -120.0)), (2, "egress", (0.0, 0.0)), (3, "void", (0.0, 0.0)), (4, "planet", (-160.0, 110.0)),
            (5, "void", (0.0, 0.0)), (6, "egress", (0.0, 0.0)), (7, "planet", (-150.0, -130.0))]


def sky_shatter(seed, kind, impact=(0.0, 0.0)):
    rng = np.random.default_rng(seed)
    x, y = grid()
    ix, iy = impact
    n = 26
    sx = np.concatenate([rng.normal(ix, 90, n // 2), rng.uniform(-260, 260, n - n // 2)])
    sy = np.concatenate([rng.normal(iy, 80, n // 2), rng.uniform(-230, 230, n - n // 2)])
    tree = cKDTree(np.stack([sx, sy], -1))
    d, lab = tree.query(np.stack([x.ravel(), y.ravel()], -1), k=2)
    lab = lab[:, 0].reshape(x.shape)
    gap = (d[:, 1] - d[:, 0]).reshape(x.shape)
    img = base(seed, MAG, -0.02)
    out = np.zeros_like(img)
    for c in range(n):  # each shard: the survey's grid, knocked out of line (turned, shifted, a colour of its own)
        m = lab == c
        if not m.any():
            continue
        a = rng.uniform(-0.5, 0.5)
        ox, oy = rng.uniform(-20, 20), rng.uniform(-20, 20)
        u = (x - ox) * math.cos(a) - (y - oy) * math.sin(a)
        v = (x - ox) * math.sin(a) + (y - oy) * math.cos(a)
        gl = np.maximum(np.clip(1 - np.abs(u / 30.0 - np.round(u / 30.0)) * 30 / 0.8, 0, 1), np.clip(1 - np.abs(v / 30.0 - np.round(v / 30.0)) * 30 / 0.8, 0, 1))
        col = hexc([CYAN, VIOLET, "2a8aff", MAG][c % 4])
        shade = 0.55 + 0.45 * rng.random()
        out[m] = img[m] * shade + col * (gl[m] * 0.45 * shade)[..., None]
    crack = np.clip(1 - gap / 2.2, 0, 1)
    hot = AMBER if kind == "egress" else MAG
    near = np.exp(-np.hypot(x - ix, y - iy) / 140.0)
    out = add_light(out, glowing(crack, hot, 1.0, 0.8, 2.0) * (0.45 + 0.75 * near)[..., None])
    if kind == "egress":  # a breach: white-hot in the middle
        r = np.hypot(x, y)
        out = add_light(out, hexc("fff0d8") * np.exp(-(r / 30.0) ** 2)[..., None])
        out = add_light(out, hexc(AMBER) * (np.exp(-(r / 90.0) ** 2) * 0.6)[..., None])
    elif kind == "void":
        r = np.hypot(x, y)
        out = out * (1 - 0.8 * smooth(140, 50, r))[..., None]
    out = stars_points(out, seed + 5, 12, MAG, big=0, graph=False)
    return scan_rows(out), np.clip(crack * (0.4 + 0.6 * near), 0, 1)


# ---------------------------------------------------------------- planets: survey globes
def lat():
    return vf.P3[..., 1]


def lon():
    return np.arctan2(vf.P3[..., 0], vf.P3[..., 2])


def graticule(step=30.0, width=0.7):
    la, lo = np.degrees(np.arcsin(np.clip(lat(), -1, 1))), np.degrees(lon())
    dl = np.abs(la / step - np.round(la / step)) * step / (180.0 / PH)
    dm = np.abs(lo / step - np.round(lo / step)) * step / (360.0 / PW) * np.cos(np.radians(la))
    return np.maximum(np.clip(1 - dl / (width * K), 0, 1), np.clip(1 - dm / (width * K), 0, 1) * (np.abs(la) < 78))


def iso_sphere(h, levels, width=0.9, gmin=0.02):
    """contour lines on the planet's map (levels offset: noise clipped flat at 0 / 1 never sits on a line)"""
    q = h * levels + 0.37
    gy, gx = np.gradient(q)
    gx = np.where(np.abs(gx) > levels * 0.5, 0, gx)  # (the seam)
    gm = np.hypot(gx, gy)
    d = np.abs(q - np.round(q)) / np.maximum(gm, gmin / K)
    return np.clip(1 - d / (width * K), 0, 1) * smooth(gmin * 0.5 / K, gmin * 2.0 / K, gm)


def level_line(h, level, width=1.2):
    """one contour (a coastline) of the map"""
    gy, gx = np.gradient(h)
    gx = np.where(np.abs(gx) > 0.5, 0, gx)
    g = np.maximum(np.hypot(gx, gy), 1e-4)
    return np.clip(1 - np.abs(h - level) / g / (width * K), 0, 1)


def nodes_on(h, lo_, hi_, seed, n=60, size=1.0):
    """lit nodes (cities): points where the height is in a band, as small dots on the map"""
    rng = np.random.default_rng(seed)
    out = np.zeros((PH, PW))
    yy, xx = np.mgrid[0:PH, 0:PW]
    for _ in range(n * 4):
        u, v = rng.uniform(0, PW), rng.uniform(PH * 0.12, PH * 0.88)
        if not (lo_ <= h[int(v), int(u)] <= hi_):
            continue
        d = np.hypot((xx - u + PW / 2) % PW - PW / 2, yy - v)
        out = np.maximum(out, np.exp(-(d / (0.9 * size * K)) ** 2))
        n -= 1
        if n <= 0:
            break
    return out


def holo(S, h, fill, line, levels, glow_lines=0.95, nodes=None, node_col=ICE, grat=0.22, dark=0.6):
    """a survey globe: the height tinted (dark), its contour lines bright, a faint graticule; the lines also glow at night"""
    iso = iso_sphere(h, levels)
    alb = fill(h) * dark
    alb = screen(alb, hexc(line) * (iso * glow_lines)[..., None])
    gr = graticule()
    alb = screen(alb, hexc(ICE) * (gr * grat)[..., None])
    em = iso * 0.55 + gr * 0.12
    if nodes is not None:
        alb = screen(alb, hexc(node_col) * nodes[..., None])
        em = np.maximum(em, nodes)
    S.alb = np.clip(alb, 0, 1)
    S.emis = np.clip(em, 0, 1)
    S.emis_col = line if nodes is None else node_col
    S.rim = line
    S.atmo = line
    S.ambient = 0.3


SEA = ramp([(0.0, "02081c"), (0.5, "06204a"), (1.0, "0e4a7a")])
LAND = ramp([(0.0, "0a2a20"), (0.5, "145040"), (1.0, "2a8a6a")])
SAND = ramp([(0.0, "2a1606"), (0.5, "6a4012"), (1.0, "c08a3a")])
RUSTR = ramp([(0.0, "2a0806"), (0.5, "6a2010"), (1.0, "b04a22")])
LAVA = ramp([(0.0, "0a0404"), (0.6, "2a0a08"), (1.0, "5a1a0a")])
ICEF = ramp([(0.0, "1a2a40"), (0.6, "5a7aa0"), (1.0, "cfe6ff")])
TOX = ramp([(0.0, "121a04"), (0.5, "3a5a0a"), (1.0, "8aa82a")])
VIO = ramp([(0.0, "120820"), (0.5, "3a1a5a"), (1.0, "7a4ab0")])
GREY = ramp([(0.0, "0a0c10"), (0.5, "2a2e38"), (1.0, "5a6070")])
JUNG = ramp([(0.0, "04140a"), (0.5, "0a3a1a"), (1.0, "1a6a30")])


def k_ocean(S, s):
    h = swarp(s, freq=1.6)
    land = h > 0.56
    fill = lambda v: np.where((v > 0.56)[..., None], LAND((v - 0.56) / 0.44), SEA(v / 0.56))  # noqa: E731
    holo(S, h, fill, CYAN, 9, nodes=nodes_on(h, 0.58, 0.7, s, 26), node_col=AMBER)
    coast = level_line(h, 0.56)
    S.alb = np.clip(screen(S.alb, hexc(ICE) * (coast * 0.8)[..., None]), 0, 1)
    S.emis = np.maximum(S.emis, coast * 0.6)
    del land


def k_lush(S, s):
    h = swarp(s, freq=1.4)
    holo(S, h, LAND, GREEN, 8, nodes=nodes_on(h, 0.3, 0.6, s, 30), node_col=AMBER)


def k_jungle(S, s):
    h = swarp(s, freq=2.4, amt=0.5)
    holo(S, h, JUNG, GREEN, 14, glow_lines=0.75, nodes=nodes_on(h, 0.4, 0.55, s, 14), node_col=CYAN)


def k_lavender(S, s):
    h = swarp(s, freq=1.6)
    holo(S, h, VIO, "c08aff", 9, nodes=nodes_on(h, 0.45, 0.65, s, 20), node_col=MAG)


def k_desert(S, s):
    h = 0.65 * swarp(s, freq=1.2) + 0.35 * snoise(s + 5, freq=6)
    holo(S, h, SAND, AMBER, 10)


def k_oasis(S, s):
    h = swarp(s, freq=1.4)
    fill = lambda v: np.where((v < 0.3)[..., None], SEA(v / 0.3 * 0.8 + 0.2), SAND(v))  # noqa: E731
    holo(S, h, fill, AMBER, 9, nodes=nodes_on(h, 0.25, 0.35, s, 20), node_col=CYAN)


def k_rust(S, s):
    h = swarp(s, freq=1.8)
    holo(S, h, RUSTR, "ff7a3a", 10)


def k_lava(S, s):
    h = swarp(s, freq=2.0, amt=0.45)
    holo(S, h, LAVA, "ff5a1a", 7, glow_lines=1.0, grat=0.12)
    S.emis = np.clip(S.emis * 1.5, 0, 1)
    S.emis_col = "ff6a2a"


def k_ice(S, s):
    h = swarp(s, freq=1.5)
    holo(S, h, ICEF, ICE, 8, grat=0.3)


def k_toxic(S, s):
    h = swarp(s, freq=2.2, amt=0.5)
    holo(S, h, TOX, "c8ff3a", 9)


def k_gas(S, s):
    la = lat()
    h = np.clip(0.5 + 0.5 * np.sin(la * 7.0 + 1.2 * (swarp(s, freq=2.0, amt=0.6) - 0.5)), 0, 1)
    holo(S, h, ramp([(0.0, "1a0a2a"), (0.5, "5a1a4a"), (1.0, "a04a3a")]), MAG, 6, grat=0.1)


def k_barren(S, s):
    h = snoise(s, freq=3.0) * 0.5
    rng = np.random.default_rng(s)
    P = vf.P3
    for _ in range(14):  # craters: rings of height
        c = rng.normal(size=3)
        c /= np.linalg.norm(c)
        rad = rng.uniform(0.08, 0.3)
        d = np.arccos(np.clip(P @ c, -1, 1)) / rad
        h = h + 0.35 * np.exp(-d ** 2) * (d < 1.4) - 0.2 * np.exp(-((d - 1) / 0.2) ** 2)
    h = (h - h.min()) / (h.max() - h.min())
    holo(S, h, GREY, "a8c0d8", 9)


def k_steel(S, s):
    """a machine world: a circuit of traces over its surface"""
    h = swarp(s, freq=1.4)
    holo(S, h, GREY, CYAN, 5, glow_lines=0.5)
    rng = np.random.default_rng(s)
    tr = np.zeros((PH, PW))
    for _ in range(70):
        x, y = rng.integers(0, PW), rng.integers(int(PH * 0.15), int(PH * 0.85))
        for _ in range(rng.integers(2, 5)):
            if rng.random() < 0.5:
                L = rng.integers(6, 30) * K
                xs = (np.arange(L) + x) % PW
                tr[y:y + K, xs] = 1
                x = (x + L) % PW
            else:
                L = rng.integers(4, 14) * K
                ys = np.clip(np.arange(L) + y, 0, PH - 1)
                tr[ys, x:x + K] = 1
                y = min(PH - 1, y + L)
    tr = np.clip(tr + ndi.gaussian_filter(tr, 0.8 * K) * 0.6, 0, 1)
    S.alb = np.clip(screen(S.alb, hexc(CYAN) * (tr * 0.8)[..., None]), 0, 1)
    S.emis = np.maximum(S.emis, tr * 0.8)
    S.emis_col = CYAN


def k_city(S, s):
    """Mecatol Rex: the capital - its whole surface a lit grid"""
    h = swarp(s, freq=1.2)
    holo(S, h, ramp([(0.0, "100a04"), (0.5, "3a2a0a"), (1.0, "7a5a1a")]), GOLD, 6, glow_lines=0.6, grat=0.35)
    la, lo = np.degrees(np.arcsin(np.clip(lat(), -1, 1))), np.degrees(lon())
    gl = np.maximum(np.clip(1 - np.abs(la / 6 - np.round(la / 6)) * 6 / 1.2, 0, 1), np.clip(1 - np.abs(lo / 6 - np.round(lo / 6)) * 6 / 2.4 * np.cos(np.radians(la)), 0, 1))
    S.alb = np.clip(screen(S.alb, hexc(GOLD) * (gl * 0.35)[..., None]), 0, 1)
    nd = nodes_on(h, 0.0, 1.0, s, 90, 0.8)
    S.alb = np.clip(screen(S.alb, hexc("fff0c0") * nd[..., None]), 0, 1)
    S.emis = np.clip(np.maximum(S.emis, np.maximum(gl * 0.5, nd)), 0, 1)
    S.emis_col = GOLD


def k_mallice(S, s):
    h = swarp(s, freq=1.6)
    holo(S, h, VIO, MAG, 8, nodes=nodes_on(h, 0.6, 0.8, s, 12), node_col=CYAN)


def k_dark(S, s):
    h = swarp(s, freq=1.6)
    holo(S, h, ramp([(0.0, "020204"), (1.0, "0a0a14")]), "5a5a8a", 6, glow_lines=0.35, grat=0.08)


def k_cabal(S, s):
    """Acheron: honeycomb cells - the Cabal's world, red"""
    P = vf.P3
    rng = np.random.default_rng(s)
    cs = rng.normal(size=(90, 3))
    cs /= np.linalg.norm(cs, axis=1)[:, None]
    tree = cKDTree(cs)
    d, _ = tree.query(P.reshape(-1, 3), k=2)
    gap = (d[:, 1] - d[:, 0]).reshape(PH, PW)
    cell = np.clip(1 - gap / 0.025, 0, 1)
    S.alb = np.clip(ramp([(0.0, "0a0204"), (1.0, "2a0610")])(snoise(s, 3)) + hexc(RED) * cell[..., None] * 0.9, 0, 1)
    S.emis = cell
    S.emis_col, S.rim, S.atmo, S.ambient = RED, RED, RED, 0.25


def k_mirage(S, s):
    """the Mirage: a world that isn't there - only its wire frame"""
    h = swarp(s, freq=1.5)
    holo(S, h, ramp([(0.0, "000000"), (1.0, "06060c")]), ICE, 7, glow_lines=1.0, grat=0.5, dark=0.3)


def k_styx(S, s):
    """Styx: an eye - concentric contours round a pupil"""
    P = vf.P3
    d = np.arccos(np.clip(P[..., 2], -1, 1))
    h = np.clip(d / math.pi + 0.05 * snoise(s, 4), 0, 1)
    holo(S, h, ramp([(0.0, "000000"), (0.2, "2a0614"), (1.0, "0a0a1a")]), MAG, 22, grat=0.1)


def k_lethe(S, s):
    h = 0.5 + 0.5 * np.sin(lat() * 12 + (swarp(s, freq=1.8) - 0.5) * 3)
    holo(S, h, ramp([(0.0, "0a1018"), (1.0, "3a4a5a")]), "8ab0d0", 5, grat=0.15)


def k_storm(S, s):
    """Thunder's Edge: the A.I.'s world - circuitry, and green land in swathes"""
    k_steel(S, s)
    h = swarp(s + 3, freq=1.2)
    land = smooth(0.52, 0.6, h)
    green = holo_tmp = Surf()
    holo(holo_tmp, h, LAND, GREEN, 8)
    S.alb = S.alb * (1 - land[..., None]) + green.alb * land[..., None]
    S.emis = np.maximum(S.emis * (1 - land), green.emis * land)
    S.atmo, S.rim = GREEN, GREEN


KINDS = {"ocean": k_ocean, "lush": k_lush, "jungle": k_jungle, "lavender": k_lavender, "desert": k_desert, "oasis": k_oasis,
         "rust": k_rust, "lava": k_lava, "ice": k_ice, "toxic": k_toxic, "gas": k_gas, "barren": k_barren, "steel": k_steel,
         "city": k_city, "mallice": k_mallice, "dark": k_dark, "cabal": k_cabal, "mirage": k_mirage, "styx": k_styx,
         "lethe": k_lethe, "storm": k_storm}


def paint_planet(p):
    kind = vf.planet_kind(p)
    seed = zlib.crc32(p["key"].encode()) % 100000
    S = Surf()
    KINDS[kind](S, seed)
    if p["legendary"] and kind not in ("storm", "styx", "city"):
        S.atmo, S.rim = GOLD, GOLD
    period = 22 + (zlib.crc32(b"spin" + p["key"].encode()) % 18)
    if kind == "city":
        period = 60
    return kind, S, period


# ---------------------------------------------------------------- the New Game backdrop (the owner's sunset; the game draws it live -
# this still is only a stand-in for a game without the live scene)
def newgame_backdrop(w=1280 * K, h=960 * K):
    yy, xx = np.mgrid[0:h, 0:w].astype(float)
    H = h * 0.56
    sky_t = np.clip((H - yy) / H, 0, 1)
    img = ramp([(0.0, "ff8476"), (0.07, "e83c8c"), (0.25, "781a7c"), (0.55, "2c0c52"), (1.0, "060414")])(sky_t)
    cx, cy, R = w / 2, H - h * 0.11, h * 0.17
    d = np.hypot(xx - cx, yy - cy) / R
    ny = (yy - cy) / R
    sun = ramp([(0.0, "fff296"), (0.33, "ffc860"), (0.58, "ff806c"), (0.8, "ff4296"), (1.0, "ce28b2")])((ny + 1) / 2)
    gap = (ny > -0.08) & (((ny * 8.2) % 1.0) < (0.1 + 0.46 * smooth(-0.08, 0.95, ny)))
    m = (d < 1) & ~gap & (yy < H)
    img[m] = sun[m]
    img = add_light(img, hexc("ff6e96") * (np.clip(1.5 - d, 0, 0.5) ** 2 * 1.2 * (yy < H))[..., None])
    gnd = yy >= H
    z = 70 * 520 / np.maximum(yy - H, 0.5) / (h / 480)
    wx = (xx - cx) * z / 520 * (480 / h)
    gl = np.maximum(np.clip(1.2 - np.abs(z / 40 - np.round(z / 40)) * 40 / (z * z / (70 * 520) / (h / 480)), 0, 1) * np.clip(1 - z / 1600, 0, 1),
                    np.clip(1.2 - np.abs(wx / 40 - np.round(wx / 40)) * 40 / (z / 520 * (480 / h)), 0, 1) * np.clip(1 - z / 2400, 0, 1))
    g = ramp([(0.0, "14052a"), (1.0, "2c0a42")])(np.clip(z / 1400, 0, 1)) + hexc("ff78e6") * gl[..., None]
    g = g * (1 - smooth(0, 40, yy - H))[..., None] * 0 + g
    g = g * 1.0 + hexc("ff7696") * ((1 - smooth(0, 34 * h / 480, yy - H)) * 0.7)[..., None]
    img[gnd] = np.clip(g[gnd], 0, 1)
    return np.clip(img, 0, 1)


# ---------------------------------------------------------------- the packs
STYLE = [  # the look's colours for the game (src/ui/voidfall.cpp Style)
    "style look 2",
    "style lattice 2a6aa0", "style latticek 38", "style shimmer 6af0ff", "style edge 9ae8ff", "style rule 38c8ff",
    "style base 040810", "style lane 1a5aff 38c8ff e0fbff", "style lanedot 6af0ff", "style star c8f6ff ff6ad8 ffd890",
    "style ring 6af0ff", "style night 000610", "style tendril 0a3a5a 38c8ff 9af6ff",
    "style sunbreath 1", "style nebtendrils 0", "style glitch 0", "style scan 3",
]


def main(data, out, prev=None):
    os.makedirs(out, exist_ok=True)
    if prev:
        os.makedirs(prev, exist_ok=True)
    index = ["# Artificial tileset (tools/gen_artificial.py) - the same format as Voidfall's (tools/gen_voidfall.py)",
             "# sky NAME FLOW MOTION SPEED VEIL_RGB TWINKLES [FLOW2 MOTION2 SPEED2]   MOTION: drift | turn | slide | static (a grey mask)",
             "# planet KEY KIND PERIOD_S AMBIENT ATMO_RGB RIM_RGB EMIS_RGB HAS_EMIS HAS_CLOUDS",
             "# pulse SKY MASK RGB PERIOD_S DIR   (DIR 1 outwards, -1 inwards, 0 the whole mask throbs)"] + STYLE
    pc, mi = [], []

    def add(name, a, kind="jpg", q=88):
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

    add("newgame", newgame_backdrop(), q=86)
    print("newgame backdrop", flush=True)
    for k in range(4):
        add("veil%d" % k, veil_a(9300 + k), q=86)
    skies, pulses = [], []
    for k in range(8):
        add("star%d" % k, sky(k))
        skies.append("sky star%d veil%d drift 0.7 %s 5" % (k, k % 4, TINTS[k % 4]))
        print("sky", k, flush=True)
    neb, nm = sky_flow(4201)
    neb2, nm2 = sky_flow(6801, (MAG, VIOLET, CYAN))
    w41, wm41 = sky_well(4101)
    w67, wm67 = sky_well(6701, 0.8, "2a8aff")
    w121, _ = sky_well(12101, 0.9)
    s43, sm43 = sky_wave(4301)
    s80, sm80 = sky_wave(8001, 0.85)
    s81, sm81 = sky_wave(8101, 0.7)
    hub, hm = sky_hub()
    scar, scm = sky_corrupt()
    mind, mm = sky_mind()
    add("nmask42", nm, q=90)
    add("nmask68", nm2, q=90)
    add("wmask41", wm41, q=90)
    add("wmask67", wm67, q=90)
    add("smask43", sm43, q=90)
    add("smask80", sm80, q=90)
    add("smask81", sm81, q=90)
    add("hmask18", hm, q=90)
    add("cmask", scm, q=90)
    add("mmask", mm, q=90)
    pulses += ["pulse 42 nmask42 38e8ff 3.2 1", "pulse 68 nmask68 ff3ad0 3.6 1", "pulse d120 nmask42 38e8ff 3.2 1",
               "pulse 41 wmask41 8a6aff 2.6 -1", "pulse 67 wmask67 2a8aff 2.9 -1",
               "pulse 43 smask43 ffb03a 2.2 1", "pulse 80 smask80 ffb03a 2.5 1", "pulse 81 smask81 ffb03a 2.8 1",
               "pulse 18 hmask18 6af0ff 2.4 1", "pulse scar cmask ff3ad0 1.4 0", "pulse te mmask 5aff9a 1.8 1"]
    mesh = mesh_layer(4411)
    specials = [
        ("41", w41, ("flow_acc", flow_accretion(), "turn", "1.0"), "8a6aff", 2),
        ("67", w67, ("flow_acc", None, "turn", "0.8"), "2a8aff", 2),
        ("42", neb, (None, None, "drift", "0.5"), "38e8ff", 2),
        ("68", neb2, (None, None, "drift", "0.5"), "ff3ad0", 2),
        ("43", s43, ("flow_rays", flow_rays(), "turn", "0.18"), "ffb03a", 2),
        ("80", s80, ("flow_rays", None, "turn", "-0.22"), "ffb03a", 2),
        ("81", s81, ("flow_rays", None, "turn", "0.26"), "ffb03a", 2),
        ("44", sky_cloud(4401), ("mesh", mesh, "slide", "0.7"), "5aff9a", 3),
        ("45", sky_cloud(4501), ("mesh", None, "slide", "-0.6"), "5aff9a", 3),
        ("79", sky_cloud(7901), ("mesh", None, "slide", "0.5"), "5aff9a", 3),
        ("56", sky_unmapped(), (None, None, "drift", "0.3"), "4a4a6a", 0),
        ("17", sky_gate(), ("flow_knot", knot_layer(), "turn", "0.35"), "ff3ad0", 3),
        ("54", sky_sink(), (None, None, "drift", "0.6"), "ff3a4a", 2),
        ("82a", sky_nexus(False), ("flow_rose", rosette_layer(False), "turn", "0.15"), "8a6aff", 3),
        ("82b", sky_nexus(True), ("flow_rose_on", rosette_layer(True), "turn", "0.7"), "38e8ff", 4),
        ("18", hub, ("flow_geo", geodesic_layer(), "turn", "0.1"), "ffd060", 3),
        ("hyper", sky_bus(), (None, None, "drift", "0.5"), "38e8ff", 2),
        ("d121", w121, ("flow_acc", None, "turn", "0.9"), "8a6aff", 2, ("mesh", "slide", "0.4")),
        ("d120", neb, (None, None, "drift", "0.5"), "38e8ff", 2, ("mesh", "slide", "-0.5")),
        ("d36", sky_cloud(3601), ("mesh", None, "slide", "0.5"), "ffb03a", 3),
        ("scar", scar, (None, None, "drift", "0.6"), "ff3ad0", 2),
        ("te", mind, (None, None, "drift", "0.4"), "5aff9a", 3),
    ]
    for k, kind, imp in FRACTURE:
        img, cmask = sky_shatter(13300 + k, kind, imp)
        specials.append(("frac%d" % k, img, (None, None, "drift", "0.35"), "ff3ad0", 0))
        add("fmask%d" % k, cmask, q=90)
        pulses.append("pulse frac%d fmask%d %s %s %d" % (k, k, "ffb03a" if kind == "egress" else "ff3ad0", "1.8" if kind == "egress" else "2.6",
                                                       -1 if kind == "egress" else 1))
        print("fracture", k, kind, flush=True)
    made = set()
    for name, img, (fname, fimg, motion, speed), vtint, tw, *second in specials:
        add(name, img)
        if fname and fname not in made and fimg is not None:
            if fname == "mesh":
                add(fname, fimg, kind="png")
            else:
                add(fname, fimg, q=88)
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
            add("e_" + key, S.emis, q=88)
        if hc:
            add("c_" + key, S.clouds, q=86)
        index.append("planet %s %s %d %.2f %s %s %s %d %d" % (key, kind, period, S.ambient, S.atmo or "-", S.rim, S.emis_col, int(he), int(hc)))
        kinds.setdefault(kind, []).append(p["name"])
    for k, v in sorted(kinds.items()):
        print("planets %-11s %2d: %s" % (k, len(v), ", ".join(v)))
    idx = ("\n".join(index) + "\n").encode()
    pc.append(("index.txt", idx))
    mi.append(("index.txt", idx))
    write_pack(os.path.join(out, "artificial-pc.dat"), pc)
    if K == 1:
        write_pack(os.path.join(out, "artificial-miyoo.dat"), mi)


# ---------------------------------------------------------------- the review sheet
def sheet(data, path):
    planets = {p["key"]: p for p in data["planets"]}

    def surf(key):
        return paint_planet(planets[key])[1]

    def tile(skyimg, keys, big=None, layer=None, lk=0.8):
        if layer is not None:
            light = crop(layer)[..., None] * hexc(ICE) * lk if layer.ndim == 2 else crop(layer[..., :3] * layer[..., 3:4]) * lk
            skyimg = add_light(skyimg, light)
        lay = gh.LAYOUTS.get(len(keys), [])
        pcs = []
        for (key, (x, y, r)) in zip(keys, lay):
            pcs.append((surf(key), x, y, big or r, 0.6))
        return gh.hex_tile(skyimg, pcs, edge_col="38c8ff", lattice_col="2a6aa0")

    items = []
    print("skies", flush=True)
    items.append(("Open space: the survey", tile(sky(0), ["arcprime"])))
    items.append(("Two planets", tile(sky(1), ["arnor", "lor"])))
    items.append(("Three planets", tile(sky(2), ["rigeli", "rigelii", "rigeliii"])))
    items.append(("Open space (amber)", tile(sky(3), ["saudor"] if "saudor" in planets else ["jord"])))
    items.append(("Nebula: a flow field", tile(sky_flow(4201)[0], [])))
    items.append(("Nebula (magenta)", tile(sky_flow(6801, (MAG, VIOLET, CYAN))[0], [])))
    items.append(("Gravity rift: the well", tile(sky_well(4101)[0], [], layer=flow_accretion(), lk=0.5)))
    items.append(("Supernova: wavefronts", tile(sky_wave(4301)[0], [], layer=flow_rays(), lk=0.35)))
    items.append(("Asteroids: a point cloud", tile(sky_cloud(4401), [], layer=mesh_layer(4411), lk=1.0)))
    items.append(("Mecatol Rex: the hub", tile(sky_hub()[0], ["mr"], big=17.0, layer=geodesic_layer(), lk=0.4)))
    items.append(("Wormhole Nexus (active)", tile(sky_nexus(True), ["mallice"], big=12.0, layer=rosette_layer(True), lk=0.75)))
    items.append(("Creuss gate: a torus knot", tile(sky_gate(), [], layer=knot_layer(), lk=0.8)))
    items.append(("The Dark: unmapped", tile(sky_unmapped(), ["thedark"] if "thedark" in planets else [])))
    items.append(("Acheron: the sink", tile(sky_sink(), ["acheron"] if "acheron" in planets else [])))
    items.append(("Thunder's Edge: a mind", tile(sky_mind()[0], ["thundersedge"] if "thundersedge" in planets else [], big=16.0)))
    items.append(("Entropic scar: corruption", tile(sky_corrupt()[0], [])))
    items.append(("Fracture: Styx", tile(sky_shatter(13304, "planet", (-160.0, 110.0))[0], ["styx"] if "styx" in planets else [], big=16.0)))
    items.append(("Fracture: egress", tile(sky_shatter(13302, "egress")[0], [])))
    items.append(("Hyperlane: a bus", tile(sky_bus(), [])))
    print("planets", flush=True)
    gallery = ["jord", "arcprime", "quann", "lodor", "atlas", "cormund", "everra", "primor", "muaat", "nestphar", "hercant", "mordaiii",
               "acheron", "jol", "arretze", "rokha", "mirage", "lisisii", "mr", "uikos"]
    gallery = [k for k in gallery if k in planets]
    pimgs = [(planets[k]["name"] + " (" + vf.planet_kind(planets[k]) + ")", gh.render_planet(surf(k), 70, 0.5)) for k in gallery]
    TW, TH = items[0][1].shape[1], items[0][1].shape[0]
    cols = 4
    rows = (len(items) + cols - 1) // cols
    pw = 150
    prow = (len(pimgs) + 4) // 5
    Wd = cols * (TW + 20) + 40
    Hd = 90 + rows * (TH + 44) + 40 + prow * (pw + 40) + 40
    canvas = Image.new("RGB", (Wd, Hd), (4, 6, 14))
    dr = ImageDraw.Draw(canvas)
    try:
        font = ImageFont.truetype("/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf", 16)
        big = ImageFont.truetype("/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf", 30)
    except Exception:
        font = big = None
    dr.text((30, 26), "ARTIFICIAL - draft tiles (the game adds the motion)", fill=(90, 230, 255), font=big)
    y = 90
    for i, (name, t) in enumerate(items):
        cx = 30 + (i % cols) * (TW + 20)
        cy = y + (i // cols) * (TH + 44)
        rgba = Image.fromarray(to_u8(t[..., :3])).convert("RGBA")
        rgba.putalpha(Image.fromarray(to_u8(t[..., 3])))
        canvas.paste(rgba, (cx, cy), rgba)
        dr.text((cx + 6, cy + TH + 6), name, fill=(190, 230, 245), font=font)
    y += rows * (TH + 44) + 20
    dr.text((30, y), "Planets - survey globes: contour lines, a graticule, lit nodes", fill=(90, 230, 255), font=font)
    y += 34
    for i, (name, pl) in enumerate(pimgs):
        cx = 40 + (i % 5) * (Wd - 80) // 5
        cy = y + (i // 5) * (pw + 40)
        im = Image.fromarray(to_u8(pl[..., :3])).convert("RGBA")
        im.putalpha(Image.fromarray(to_u8(pl[..., 3])))
        im = im.resize((pw, pw), Image.LANCZOS)
        canvas.paste(im, (cx, cy), im)
        dr.text((cx, cy + pw + 4), name, fill=(180, 220, 240), font=font)
    canvas.save(path)
    print("wrote", path)


if __name__ == "__main__":
    import json
    data = json.load(open(sys.argv[1]))
    if len(sys.argv) > 3 and sys.argv[2] == "--sheet":
        sheet(data, sys.argv[3])
    else:
        main(data, sys.argv[2], sys.argv[3] if len(sys.argv) > 3 else None)
