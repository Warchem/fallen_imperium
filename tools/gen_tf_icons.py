#!/usr/bin/env python3
"""Twilight's Fall: the eight Mahact kings' faction icons, animated, for the Twilight's Fall faction draft (owner 2026-11-26
12:26: "let's do their icons with different animations for the icons"; 12:34: the icons are in <the owner's desktop>/
Claude TI4 Project\\New Assets\\Use for Faction Portrait\\Twilight's Fall\\icons, "We are cleared by Matt to use these
directly"; copies in docs/owner/art/twilights_fall_mahact/icons).

The icons are small (70 px), flat single-colour symbols. Each is traced into crisp shapes at SS x the frame size (upscaled,
smoothed, contours straightened with approxPolyDP), split into its separate parts, and every frame is drawn from those shapes
(supersampled, then area-averaged down) - sharp at any size. Each king moves in his own way (see the anim_* functions); a neon
glow round the symbol, a light sweep and a few particles give the Retrowave touch. N_FRAMES x FRAME_MS, a seamless loop.

Usage: python3 tools/gen_tf_icons.py SRC_DIR OUTDIR [key,key,...]
Out:   OUTDIR/<key>_strip.png (RGBA, N_FRAMES frames of SIZE x SIZE side by side), OUTDIR/<key>.gif (2x on a dark backdrop),
       OUTDIR/sheet.png (frames 0 / 16 / 32 / 48), OUTDIR/draft_mock_<n>.png (the eight in a row, one hovered)
"""
import math
import os
import sys

import cv2
import numpy as np
from PIL import Image, ImageDraw
from scipy import ndimage

SIZE = 160           # one frame, 1x
SS = 4               # supersampling
HI = SIZE * SS
N_FRAMES, FRAME_MS = 64, 100
TAU = 2.0 * math.pi
FILL = 0.6           # the symbol's longest side as a share of the frame (room for motion and glow)


def wv(t, c=1, ph=0.0):
    return math.sin(TAU * (t * c + ph))


def pl(t, c=1, ph=0.0):
    return 0.5 + 0.5 * wv(t, c, ph)


def ease(u):
    u = min(1.0, max(0.0, u))
    return u * u * (3 - 2 * u)


# ------------------------------------------------------------------ tracing
class Part:
    def __init__(self, mask):
        self.mask = mask.astype(np.float32)
        ys, xs = np.nonzero(mask)
        self.cx, self.cy = float(xs.mean()), float(ys.mean())
        self.box = (xs.min(), ys.min(), xs.max(), ys.max())


def trace(path):
    """the symbol as crisp hi-res part masks (+ its colour)"""
    a = np.array(Image.open(path).convert('RGBA')).astype(np.float32)
    al = a[..., 3] / 255.0
    col = np.median(a[..., :3][al > 0.5], axis=0)
    h, w = al.shape
    s = FILL * HI / max(h, w)
    bw, bh = int(round(w * s)), int(round(h * s))
    big = cv2.resize(al, (bw, bh), interpolation=cv2.INTER_CUBIC)
    cv = np.zeros((HI, HI), np.float32)
    x0, y0 = (HI - bw) // 2, (HI - bh) // 2
    cv[y0:y0 + bh, x0:x0 + bw] = big
    cv = ndimage.gaussian_filter(cv, s * 0.3)
    m = (cv > 0.5).astype(np.uint8)
    # straighten the edges: contours -> polygons (outer filled, holes cut)
    cs, hier = cv2.findContours(m, cv2.RETR_CCOMP, cv2.CHAIN_APPROX_NONE)
    out = np.zeros_like(m)
    eps = s * 0.1
    for i, c in enumerate(cs):
        if hier[0][i][3] == -1:
            cv2.fillPoly(out, [cv2.approxPolyDP(c, eps, True)], 1, lineType=cv2.LINE_8)
    for i, c in enumerate(cs):
        if hier[0][i][3] != -1:
            cv2.fillPoly(out, [cv2.approxPolyDP(c, eps, True)], 0, lineType=cv2.LINE_8)
    lab, n = ndimage.label(out)
    parts = [Part(lab == i) for i in range(1, n + 1)]
    return parts, col


# ------------------------------------------------------------------ drawing
def warp(mask, dx=0.0, dy=0.0, rot=0.0, scale=1.0, sx=None, sy=None, pivot=(HI / 2, HI / 2)):
    """move a hi-res mask: rotate (degrees) / scale about pivot, then shift (dx, dy in 1x pixels)"""
    sx = scale if sx is None else sx
    sy = scale if sy is None else sy
    if dx == 0 and dy == 0 and rot == 0 and sx == 1 and sy == 1:
        return mask
    a = math.radians(rot)
    c, s_ = math.cos(a), math.sin(a)
    px, py = pivot
    M = np.array([[c * sx, -s_ * sy, 0], [s_ * sx, c * sy, 0]], np.float32)
    M[0, 2] = px - M[0, 0] * px - M[0, 1] * py + dx * SS
    M[1, 2] = py - M[1, 0] * px - M[1, 1] * py + dy * SS
    return cv2.warpAffine(mask, M, (HI, HI), flags=cv2.INTER_LINEAR)


class Frame:
    """one frame being drawn: hi-res colour + alpha for the symbol, 1x layers for glow / effects"""
    def __init__(self, col):
        self.col = np.array(col, np.float32)
        self.rgb = np.zeros((HI, HI, 3), np.float32)
        self.a = np.zeros((HI, HI), np.float32)
        self.under = np.zeros((SIZE, SIZE, 4), np.float32)   # premultiplied rgb + a, behind the symbol
        self.over = np.zeros((SIZE, SIZE, 4), np.float32)    # premultiplied, in front

    def shape(self, m, col=None, light=0.0):
        """paint a mask in the symbol's colour (light > 0 mixes toward white), shaded lighter at the top"""
        c = self.col if col is None else np.array(col, np.float32)
        c = c + (255 - c) * light
        yy = np.linspace(0, 1, HI, dtype=np.float32)[:, None, None]
        shade = 1.12 - 0.24 * yy
        cc = np.clip(c[None, None, :] * shade, 0, 255)
        mm = m[..., None]
        self.rgb = self.rgb * (1 - mm) + cc * mm
        self.a = self.a + m * (1 - self.a)

    def finish(self, glow, glow_amt=0.75, glow_r=5.0, sweep=None):
        """down to 1x, the glow under, the effects over; returns straight RGBA uint8"""
        a = cv2.resize(self.a, (SIZE, SIZE), interpolation=cv2.INTER_AREA)
        rgb = cv2.resize(self.rgb * self.a[..., None], (SIZE, SIZE), interpolation=cv2.INTER_AREA)  # premultiplied
        if sweep is not None:   # a band of light across the symbol
            k = sweep
            rgb = rgb + (255 * a[..., None] - rgb) * k[..., None]
        g = ndimage.gaussian_filter(a, glow_r) * glow_amt
        g2 = ndimage.gaussian_filter(a, glow_r * 0.4) * glow_amt * 0.6
        ga = np.clip(g + g2, 0, 1)
        gc = np.array(glow, np.float32)
        base = self.under.copy()
        # glow over the under layer
        base[..., :3] = base[..., :3] * (1 - ga[..., None]) + gc * ga[..., None]
        base[..., 3] = base[..., 3] + ga * (1 - base[..., 3])
        # the symbol over that
        out = np.zeros_like(base)
        out[..., :3] = base[..., :3] * (1 - a[..., None]) + rgb
        out[..., 3] = base[..., 3] * (1 - a) + a
        # effects in front
        oa = self.over[..., 3]
        out[..., :3] = out[..., :3] * (1 - oa[..., None]) + self.over[..., :3]
        out[..., 3] = out[..., 3] * (1 - oa) + oa
        A = np.clip(out[..., 3], 0, 1)
        rgb_s = np.where(A[..., None] > 1e-4, out[..., :3] / np.maximum(A[..., None], 1e-4), 0)
        return np.dstack([np.clip(rgb_s, 0, 255), A * 255]).astype(np.uint8)


def dot(layer, x, y, col, a=1.0, r=0.0):
    """a soft dot (r = 0: one pixel) into a premultiplied 1x layer"""
    c = np.array(col, np.float32)
    rr = int(math.ceil(r + 1))
    for yy in range(int(y) - rr, int(y) + rr + 1):
        for xx in range(int(x) - rr, int(x) + rr + 1):
            if 0 <= xx < SIZE and 0 <= yy < SIZE:
                d = math.hypot(xx + 0.5 - x, yy + 0.5 - y)
                k = a * max(0.0, 1.0 - d / (r + 0.85))
                if k > 0:
                    layer[yy, xx, :3] = layer[yy, xx, :3] * (1 - k) + c * k
                    layer[yy, xx, 3] = layer[yy, xx, 3] * (1 - k) + k


def sparkle(layer, x, y, col, k, size=3):
    """a four-pointed glint"""
    if k <= 0.05:
        return
    dot(layer, x, y, (255, 255, 255), min(1, k * 1.2))
    for i in range(1, size + 1):
        f = k * (1 - i / (size + 1.0))
        for dx, dy in ((i, 0), (-i, 0), (0, i), (0, -i)):
            dot(layer, x + dx, y + dy, col, f)


def band(t, start, span, angle=0.75, width=6.0):
    """the sweep band (1x) for Frame.finish, or None outside its time"""
    s = (t - start) % 1.0
    if s > span:
        return None
    s /= span
    yy, xx = np.mgrid[0:SIZE, 0:SIZE].astype(np.float32)
    proj = xx * math.cos(angle) + yy * math.sin(angle)
    lo, hi = proj.min() - 3 * width, proj.max() + 3 * width
    c = lo + (hi - lo) * s
    return np.exp(-((proj - c) ** 2) / (2 * width * width)) * 0.65


def ring_glow(layer, cx, cy, r, col, amt, width=2.0):
    yy, xx = np.mgrid[0:SIZE, 0:SIZE].astype(np.float32)
    d = np.abs(np.hypot(xx + 0.5 - cx, yy + 0.5 - cy) - r)
    k = np.exp(-(d / width) ** 2) * amt
    c = np.array(col, np.float32)
    layer[..., :3] = layer[..., :3] * (1 - k[..., None]) + c * k[..., None]
    layer[..., 3] = layer[..., 3] + k * (1 - layer[..., 3])


def rays(layer, cx, cy, n, rot, col, amt, r0=20, r1=78, width=0.08):
    yy, xx = np.mgrid[0:SIZE, 0:SIZE].astype(np.float32)
    ang = np.arctan2(yy + 0.5 - cy, xx + 0.5 - cx)
    d = np.hypot(xx + 0.5 - cx, yy + 0.5 - cy)
    k = (np.cos((ang - math.radians(rot)) * n) * 0.5 + 0.5) ** (1.0 / max(width, 1e-3) * 0.08)
    k = np.clip((k - 0.7) / 0.3, 0, 1) * np.clip((d - r0) / 10.0, 0, 1) * np.clip(1 - (d - r0) / (r1 - r0), 0, 1) * amt
    c = np.array(col, np.float32)
    layer[..., :3] = layer[..., :3] * (1 - k[..., None]) + c * k[..., None]
    layer[..., 3] = layer[..., 3] + k * (1 - layer[..., 3])


# ------------------------------------------------------------------ the eight kings
def sort_parts(parts, key):
    return sorted(parts, key=key)


def anim_avarice(t, parts, f):
    """Avarice Rex (yellow): the four gold bands ripple sideways like molten gold, a gleam runs over them twice a loop,
    glints of gold sparkle round the symbol"""
    for i, p in enumerate(sort_parts(parts, lambda q: q.cy)):
        f.shape(warp(p.mask, dx=2.6 * wv(t, 2, -0.12 * i)))
    rng = np.random.RandomState(3)
    for _ in range(7):
        x, y, ph = rng.uniform(30, 130), rng.uniform(26, 134), rng.uniform(0, 1)
        k = max(0.0, wv(t, 2, ph)) ** 3
        sparkle(f.over, x, y, (255, 220, 110), k, 3)
    return band(t, 0.1, 0.35) if band(t, 0.1, 0.35) is not None else band(t, 0.6, 0.35)


def anim_janovet(t, parts, f):
    """El'Nen Janovet (pink): the four petals float apart from the heart and drift back, each bobbing on its own beat - like
    his floating helms; a light flares at the heart while they are open"""
    cx, cy = HI / 2, HI / 2
    open_ = pl(t, 1, -0.25)
    for i, p in enumerate(parts):
        vx, vy = p.cx - cx, p.cy - cy
        L = math.hypot(vx, vy) or 1.0
        o = 4.5 * open_
        bob = 1.2 * wv(t, 2, i * 0.25)
        f.shape(warp(p.mask, dx=vx / L * o + bob * -vy / L, dy=vy / L * o + bob * vx / L))
    k = open_ ** 2
    dot(f.under, SIZE / 2, SIZE / 2, (255, 200, 240), 0.9 * k, r=6 * k + 1)
    sparkle(f.over, SIZE / 2, SIZE / 2, (255, 160, 230), k, 5)
    return None


def anim_viroset(t, parts, f, extra):
    """Il Na Viroset (purple): the orb rises on its stem and glows, wings of light open and close behind the crown"""
    orb, rest = extra
    lift = -3.0 * pl(t, 1, -0.25)
    k = pl(t, 1, -0.25)
    # wings of light fanning from the crown
    for side in (-1, 1):
        for j in range(3):
            ang = side * (35 + 22 * j + 6 * k)
            a = math.radians(ang)
            L = 52 - 8 * j
            x0, y0 = SIZE / 2 + side * 10, SIZE / 2 + 14
            for s in range(0, int(L)):
                u = s / L
                dot(f.under, x0 + math.sin(a) * s, y0 - math.cos(a) * s, (200, 120, 255), 0.35 * (0.4 + 0.6 * k) * (1 - u))
    f.shape(rest)
    f.shape(warp(orb, dy=lift), light=0.25 * k)
    oy = extra_orb_y[0] / SS + lift
    dot(f.under, SIZE / 2, oy, (240, 190, 255), 0.6 + 0.3 * k, r=9 + 3 * k)
    sparkle(f.over, SIZE / 2 - 3, oy - 3, (255, 230, 255), k, 3)
    return band(t, 0.3, 0.4)


extra_orb_y = [0.0]


def anim_lakoe(t, parts, f, extra):
    """Il Sai Lakoe (green): the spiral breathes, a pulse of light grows along it from the heart outward, spores drift up"""
    rcx, rcy = extra
    s = 1.0 + 0.035 * wv(t, 1)
    for p in parts:
        f.shape(warp(p.mask, scale=s, pivot=(rcx, rcy)))
    # the growing light: a band of angle round the ring's centre travelling once round per loop
    yy, xx = np.mgrid[0:SIZE, 0:SIZE].astype(np.float32)
    ang = (np.arctan2(yy + 0.5 - rcy / SS, xx + 0.5 - rcx / SS) / TAU) % 1.0
    d = np.hypot(xx + 0.5 - rcx / SS, yy + 0.5 - rcy / SS)
    u = (t * 1.0) % 1.0
    da = np.abs(((ang - u + 0.5) % 1.0) - 0.5)
    k = np.exp(-(da / 0.06) ** 2) * np.clip(d / 20.0, 0, 1) * 0.7
    rng = np.random.RandomState(7)
    for _ in range(10):
        x0, ph, c = rng.uniform(30, 130), rng.uniform(0, 1), rng.randint(1, 3)
        v = (t * c + ph) % 1.0
        dot(f.over, x0 + 3 * math.sin(TAU * (v * 2 + ph)), 150 - v * 140, (160, 255, 170), 0.8 * math.sin(math.pi * v), r=0.6)
    return k


def anim_aur(t, parts, f):
    """Radiant Aur (orange): the three blades turn round the triangle like a sun wheel (a third of a turn per loop), the
    triangle's heart pulses, rays turn behind"""
    parts = sorted(parts, key=lambda q: -q.mask.sum())
    tri, blades = parts[0], parts[1:]
    rot = 120.0 * t
    rays(f.under, SIZE / 2, SIZE / 2, 12, -rot * 1.5, (255, 190, 90), 0.4, r0=24, r1=80)
    for b in blades:
        f.shape(warp(b.mask, rot=rot, pivot=(tri.cx, tri.cy)))
    k = pl(t, 3)
    f.shape(tri.mask, light=0.2 * k)
    dot(f.under, tri.cx / SS, tri.cy / SS, (255, 230, 150), 0.5 + 0.4 * k, r=5 + 2 * k)
    return None


def anim_ruby(t, parts, f):
    """Ruby Monarch (red): the broken hexagon pulls apart and locks back like a machine, the core beats red, a scan line
    crosses it, sparks fly at the joints"""
    parts = sorted(parts, key=lambda q: q.mask.sum())
    core, segs = parts[0], parts[1:]
    cx, cy = core.cx, core.cy
    u = t % 1.0
    # hold, open (0.2-0.35), hold, snap shut (0.7-0.75)
    o = ease((u - 0.2) / 0.15) if u < 0.7 else 1 - ease((u - 0.7) / 0.05)
    for p in segs:
        vx, vy = p.cx - cx, p.cy - cy
        L = math.hypot(vx, vy) or 1.0
        f.shape(warp(p.mask, dx=vx / L * 4.0 * o, dy=vy / L * 4.0 * o))
    beat = max(0.0, wv(t, 4)) ** 4
    f.shape(warp(core.mask, scale=1.0 + 0.08 * beat, pivot=(cx, cy)), light=0.35 * beat)
    dot(f.under, cx / SS, cy / SS, (255, 60, 70), 0.6 + 0.35 * beat, r=8 + 3 * beat)
    if 0.7 <= u < 0.8:   # sparks where the segments slam shut
        k = 1 - (u - 0.7) / 0.1
        for p in segs:
            sparkle(f.over, (p.cx + cx) / 2 / SS, (p.cy + cy) / 2 / SS, (255, 200, 160), k, 3)
    # the scan line over the core
    y0, y1 = core.box[1] / SS, core.box[3] / SS
    sy = y0 + (y1 - y0) * ((t * 2) % 1.0)
    for x in range(int(core.box[0] / SS), int(core.box[2] / SS) + 1):
        dot(f.over, x, sy, (255, 220, 220), 0.5)
    return None


def anim_saint(t, parts, f):
    """Saint of Swords (blue): the small squares step out from the great one and back, one after another, while a blade of
    light sweeps across behind and glints"""
    parts = sorted(parts, key=lambda q: -q.mask.sum())
    big, small = parts[0], parts[1:]
    f.shape(big.mask)
    for i, p in enumerate(small):
        vx, vy = p.cx - big.cx, p.cy - big.cy
        L = math.hypot(vx, vy) or 1.0
        u = (t * 2 - i * 0.12) % 1.0
        o = 3.5 * math.sin(math.pi * ease(u / 0.5)) if u < 0.5 else 0.0
        f.shape(warp(p.mask, dx=vx / L * o, dy=vy / L * o), light=0.25 * (o / 3.5))
    # the light-blade behind: a thin bright line with a glint running along it
    s = (t % 1.0)
    for i in range(-80, 81):
        x, y = SIZE / 2 + i * 0.8, SIZE / 2 - i * 0.55
        g = math.exp(-((i / 80.0 - (s * 2.4 - 1.2)) / 0.15) ** 2)
        dot(f.under, x, y, (150, 210, 255), 0.35 + 0.6 * g, r=0.6 + 1.2 * g)
    return band(t, 0.45, 0.35, angle=-0.6)


def anim_lurch(t, parts, f):
    """Sickening Lurch (black): the bars throb out of step like something breathing wrong, a black hole's ring turns behind"""
    parts = sorted(parts, key=lambda q: q.cx)
    # the ring: bright clumps going round
    cx, cy = SIZE / 2, SIZE / 2
    for j in range(90):
        a = TAU * j / 90
        b = 0.35 + 0.65 * max(0.0, math.cos(3 * (a - TAU * t))) ** 2
        dot(f.under, cx + 56 * math.cos(a), cy + 56 * math.sin(a) * 0.98, (255, 170, 220), 0.55 * b, r=0.8)
    for i, p in enumerate(parts):
        k = wv(t, 2, i * 0.23) + 0.5 * wv(t, 3, i * 0.41)
        f.shape(warp(p.mask, sy=1.0 + 0.07 * k, sx=1.0 + 0.04 * k, pivot=(p.cx, p.cy)))
    return None


def split_purple(parts):
    """the purple symbol is one piece: split off the orb (the wide rows above the narrow stem)"""
    m = parts[0].mask > 0.5
    rows = m.sum(axis=1)
    ys = np.nonzero(rows)[0]
    top, bot = ys.min(), ys.max()
    upper = rows[top:top + (bot - top) // 2]
    stem_w = upper[upper > 0].min()
    # the orb ends where the row width first drops to the stem's width going down from its widest row
    widest = top + int(np.argmax(upper))
    y = widest
    while rows[y] > stem_w * 1.15:
        y += 1
    cut = y
    orb = m.copy()
    orb[cut:, :] = False
    rest = m & ~orb
    extra_orb_y[0] = float(np.nonzero(orb.any(axis=1))[0].mean())
    return orb.astype(np.float32), rest.astype(np.float32)


def ring_centre(parts):
    """the green spiral: the centre of its small inner ring (the hole)"""
    m = parts[0].mask > 0.5
    filled = ndimage.binary_fill_holes(m)
    hole = filled & ~m
    if hole.any():
        ys, xs = np.nonzero(hole)
        return float(xs.mean()), float(ys.mean())
    return parts[0].cx, parts[0].cy


ICONS = [  # key, file, name, glow colour
    ('avarice', 'YellowSymbol.webp', 'Avarice Rex', (255, 200, 60)),
    ('janovet', 'PinkSymbol.webp', "El'Nen Janovet", (255, 90, 200)),
    ('viroset', 'PurpleSymbol.webp', 'Il Na Viroset', (190, 90, 255)),
    ('lakoe', 'GreenSymbol.webp', 'Il Sai Lakoe', (60, 255, 140)),
    ('aur', 'OrangeSymbol.webp', 'Radiant Aur', (255, 140, 50)),
    ('ruby', 'RedSymbol.webp', 'Ruby Monarch', (255, 40, 60)),
    ('saint', 'BlueSymbol.webp', 'Saint of Swords', (60, 170, 255)),
    ('lurch', 'BlackSymbol.webp', 'Sickening Lurch', (200, 120, 200)),
]


def frames_of(key, src, glow):
    parts, col = trace(src)
    out = []
    extra = None
    if key == 'viroset':
        extra = split_purple(parts)
    if key == 'lakoe':
        extra = ring_centre(parts)
    for i in range(N_FRAMES):
        t = i / N_FRAMES
        f = Frame(col)
        fn = globals()['anim_' + key]
        sw = fn(t, parts, f, extra) if extra is not None else fn(t, parts, f)
        out.append(f.finish(glow, sweep=sw))
    return out


def on_backdrop(rgba, bg=(14, 10, 26)):
    im = Image.new('RGBA', (rgba.shape[1], rgba.shape[0]), bg + (255,))
    im.alpha_composite(Image.fromarray(rgba, 'RGBA'))
    return im.convert('RGB')


def main():
    if len(sys.argv) < 3:
        sys.exit(__doc__)
    src, out = sys.argv[1], sys.argv[2]
    want = sys.argv[3].split(',') if len(sys.argv) > 3 else None
    os.makedirs(out, exist_ok=True)
    allf = {}
    for key, fname, name, glow in ICONS:
        if want and key not in want:
            continue
        fr = frames_of(key, os.path.join(src, fname), glow)
        allf[key] = (name, fr)
        strip = np.concatenate(fr, axis=1)
        Image.fromarray(strip, 'RGBA').save(os.path.join(out, key + '_strip.png'), optimize=True)
        gif = [on_backdrop(f).resize((SIZE * 2, SIZE * 2), Image.NEAREST) for f in fr]
        gif[0].save(os.path.join(out, key + '.gif'), save_all=True, append_images=gif[1:], duration=FRAME_MS, loop=0)
        print(key, 'ok')
    # the review sheet: four frames each
    keys = list(allf)
    sheet = Image.new('RGB', (4 * (SIZE + 8) + 8 + 150, len(keys) * (SIZE + 8) + 8), (14, 10, 26))
    d = ImageDraw.Draw(sheet)
    for r, k in enumerate(keys):
        name, fr = allf[k]
        for j, fi in enumerate((0, 16, 32, 48)):
            sheet.paste(on_backdrop(fr[fi]), (8 + j * (SIZE + 8), 8 + r * (SIZE + 8)))
        d.text((8 + 4 * (SIZE + 8), 8 + r * (SIZE + 8) + SIZE // 2), name, fill=(230, 220, 255))
    sheet.save(os.path.join(out, 'sheet.png'))


if __name__ == '__main__':
    main()
