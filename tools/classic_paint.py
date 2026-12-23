#!/usr/bin/env python3
"""The Classic tileset, painted draft 2 (owner 2026-12-23 09:46 CST): "Don't change how the planets sit compared to the other
tilesets. The idea for the classic tileset is to have the background and planet models created from the pictures on the tiles.
Ensure the background and planets are animated as well." / "make a draft painting a finer detailed version of the planets and
backgrounds. it should be the same pictures for the models in appearance (so mecatol being gray, hope's end having the
red-orange cloud and being massive, etc.)"

From each printed tile (AsyncTI4's scans, gen_classic.py reads them):
  * the sky: everything printed for the planets taken out - the planets, their glow, their numbers and names, the half-rings
    round them, a wormhole's token - and the sky left painted again at 3x: the same clouds, in the same colours, with fine
    wisps where the clouds are, the stars sharp, and faint star dust;
  * the planets: a surface map in the printed planet's own colours and layout - its regions found by colour, their edges
    made fine and ragged, each filled with its own fine texture (clouds swirl, land is rough) - lit as a sphere and turned;
    Mecatol Rex's cities light up on its night side;
  * the layout: the game's own (planetSpot / wormholeSpot in map_view.cpp), the sizes too - Hope's End at Mecatol Rex's size;
  * moving (as the game moves the other painted tilesets): the clouds drift, the stars twinkle, the planets turn, a gravity
    rift and a supernova turn.

usage: classic_paint.py --sheet OUT_PREFIX [IDS]     OUT_PREFIX_tiles.png, OUT_PREFIX_planets.png
       classic_paint.py --clip OUT.mp4 [IDS]         a short moving clip of 4 tiles
"""
import math
import os
import subprocess
import sys

import cv2
import numpy as np
from PIL import Image, ImageDraw, ImageFont

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import gen_classic as gc  # noqa: E402

TAU = 2 * math.pi
SC = 3.0
PW2, PH2 = 1024, 512  # painted planet maps


# ---------------------------------------------------------------- noise
def fbm2(h, w, seed, cell=64.0, octaves=6, gain=0.5):
    """2D fractal noise 0..1 over an h x w picture (no wrap): random grids scaled up, finer and fainter"""
    rng = np.random.default_rng(seed)
    out = np.zeros((h, w), np.float32)
    amp, tot = 1.0, 0.0
    c = cell
    for _ in range(octaves):
        gh, gw = max(2, int(h / c) + 3), max(2, int(w / c) + 3)
        g = rng.random((gh, gw)).astype(np.float32)
        big = cv2.resize(g, (int((gw - 1) * c), int((gh - 1) * c)), interpolation=cv2.INTER_CUBIC)
        oy, ox = rng.integers(0, max(1, big.shape[0] - h)), rng.integers(0, max(1, big.shape[1] - w))
        out += amp * big[oy:oy + h, ox:ox + w]
        tot += amp
        amp *= gain
        c /= 2.0
        if c < 1.5:
            break
    return np.clip(out / tot, 0, 1)


def warp2(img, dx, dy):
    h, w = img.shape[:2]
    yy, xx = np.mgrid[0:h, 0:w].astype(np.float32)
    return cv2.remap(img, xx + dx, yy + dy, cv2.INTER_LINEAR, borderMode=cv2.BORDER_REFLECT)


# ---------------------------------------------------------------- the sky
def tophat_rings(raw, planets, radii):
    """the thin printed half-rings round the planets (light blue lines)"""
    h, w = raw.shape[:2]
    L = gc.lum(raw[..., :3]).astype(np.float32)
    th = L - cv2.morphologyEx(L, cv2.MORPH_OPEN, cv2.getStructuringElement(cv2.MORPH_ELLIPSE, (7, 7)))
    rgb8 = (np.clip(raw[..., :3], 0, 1) * 255).astype(np.uint8)
    hsv = cv2.cvtColor(rgb8, cv2.COLOR_RGB2HSV).astype(np.float32)
    hue = hsv[..., 0] * 2
    line = (th > 0.06) & (hue > 165) & (hue < 235)
    yy, xx = np.mgrid[0:h, 0:w].astype(np.float32)
    zone = np.zeros((h, w), bool)
    for (key, name, cx, cy, kind), r in zip(planets, radii):
        d = np.sqrt((xx - cx) ** 2 + (yy - cy) ** 2)
        zone |= (d > r * 0.9) & (d < r * 2.5)
    m = (line & zone).astype(np.uint8)
    n, lab, st, _ = cv2.connectedComponentsWithStats(m, 8)
    out = np.zeros_like(m)
    for k in range(1, n):
        x, y, bw, bh, area = st[k]
        if area >= 10 and max(bw, bh) >= 8:  # (a stretch of line, not a star)
            out[lab == k] = 1
    return cv2.dilate(out, np.ones((3, 3), np.uint8))


def wormhole_token(raw, planets, radii):
    """a wormhole's printed token (a bright coloured disc with its letter) away from the planets: (x, y, r) or None"""
    h, w = raw.shape[:2]
    rgb8 = (np.clip(raw[..., :3], 0, 1) * 255).astype(np.uint8)
    hsv = cv2.cvtColor(rgb8, cv2.COLOR_RGB2HSV).astype(np.float32)
    hue, sat, val = hsv[..., 0] * 2, hsv[..., 1] / 255, hsv[..., 2] / 255
    col = (sat > 0.5) & (val > 0.45) & ((hue < 60) | ((hue > 80) & (hue < 170)))  # alpha orange, beta green
    yy, xx = np.mgrid[0:h, 0:w].astype(np.float32)
    for (key, name, cx, cy, kind), r in zip(planets, radii):
        col &= (xx - cx) ** 2 + (yy - cy) ** 2 > (r * 2.0) ** 2
    m = cv2.morphologyEx(col.astype(np.uint8), cv2.MORPH_CLOSE, np.ones((5, 5), np.uint8))
    n, lab, st, cen = cv2.connectedComponentsWithStats(m, 8)
    best = None
    for k in range(1, n):
        if st[k][4] > 60 and (best is None or st[k][4] > st[best][4]):
            best = k
    if best is None:
        return None
    x, y, bw, bh, area = st[best]
    return (float(cen[best][0]), float(cen[best][1]), float(max(bw, bh)) * 0.5)


def badges(raw):
    """crisp printed marks anywhere (a home system's faction badge): bright or coloured hard-edged clusters of some size"""
    rgb8 = (np.clip(raw[..., :3], 0, 1) * 255).astype(np.uint8)
    med = cv2.medianBlur(rgb8, 11).astype(np.float32) / 255
    dev = np.abs(cv2.GaussianBlur(raw[..., :3], (0, 0), 1.0) - med).sum(-1)
    hsv = cv2.cvtColor(rgb8, cv2.COLOR_RGB2HSV).astype(np.float32)
    sat, val = hsv[..., 1] / 255, hsv[..., 2] / 255
    m = ((dev > 0.25) | ((sat > 0.45) & (val > 0.5) & (dev > 0.12))).astype(np.uint8)
    m = cv2.morphologyEx(m, cv2.MORPH_CLOSE, np.ones((7, 7), np.uint8))
    n, lab, st, _ = cv2.connectedComponentsWithStats(m, 8)
    out = np.zeros_like(m)
    for k in range(1, n):
        x, y, bw, bh, area = st[k]
        if area >= 80:
            cv2.rectangle(out, (x - 3, y - 3), (x + bw + 2, y + bh + 2), 1, -1)
    return out


def clean_sky(raw, planets, radii, wh, home=False):
    """the printed sky with the planets' things and the wormhole taken out, filled from the sky round them (uint8, scan size)"""
    img = gc.descreen(raw)
    m = gc.ui_mask(raw, planets, radii) | tophat_rings(raw, planets, radii)
    if home:
        m |= badges(raw)
    h, w = raw.shape[:2]
    for (key, name, cx, cy, kind), r in zip(planets, radii):
        cv2.circle(m, (int(round(cx)), int(round(cy))), int(r * 1.12 + 1), 1, -1)  # (the disc and its glow)
    if wh:
        cv2.circle(m, (int(wh[0]), int(wh[1])), int(wh[2] * 2.6), 1, -1)  # (the token and its swirl)
    m = cv2.dilate(m, cv2.getStructuringElement(cv2.MORPH_ELLIPSE, (5, 5)))  # (no edge of a label left)
    rgb8 = (np.clip(img[..., :3], 0, 1) * 255).astype(np.uint8)
    return gc.fill_space(rgb8, m), m


def paint_sky(lo, seed, keep_stars=True):
    """the clean sky at 3x, painted: the same clouds with fine wisps through them, the stars sharp, faint star dust.
    Returns (rgb float, veil 0..1 - the moving layer, stars list (x, y, b) in 3x pixels)"""
    h, w = lo.shape[:2]
    L = gc.lum(lo.astype(np.float32) / 255)
    stars = gc.find_stars(L, np.zeros((h, w), np.uint8)) if keep_stars else []
    sm = np.zeros((h, w), np.uint8)
    for x, y, b in stars:
        cv2.circle(sm, (int(x), int(y)), 2, 1, -1)
    lo2 = cv2.inpaint(lo, sm, 3, cv2.INPAINT_TELEA) if stars else lo
    lo2 = cv2.bilateralFilter(lo2, 7, 30, 4)
    W, H = int(round(w * SC)), int(round(h * SC))
    up = cv2.resize(lo2, (W, H), interpolation=cv2.INTER_CUBIC).astype(np.float32) / 255
    up = cv2.GaussianBlur(up, (0, 0), 2.0)
    Lu = gc.lum(up)
    base = np.percentile(Lu, 6)
    neb = np.clip((Lu - base) / max(1e-3, np.percentile(Lu, 99.5) - base), 0, 1)
    # the wisps: warped fractal noise, finer than the print ever was
    wx = (fbm2(H, W, seed + 1, 160, 5) - 0.5) * 70
    wy = (fbm2(H, W, seed + 2, 160, 5) - 0.5) * 70
    f = warp2(fbm2(H, W, seed + 3, 90, 7, 0.55), wx, wy)
    fil = np.clip((f - 0.5) * 2.2, -1, 1)
    streak = warp2(fbm2(H, W, seed + 4, 30, 5, 0.6), wx * 0.5, wy * 0.5) - 0.5
    k = (0.35 + 0.65 * neb) * neb
    out = up * (1 + (fil * 0.55 + streak * 0.35) * k)[..., None]
    out = out + up * (np.clip(fil, 0, 1) * 0.25 * neb ** 1.5)[..., None]
    # a faint grain in the dark (the print's)
    g = np.random.default_rng(seed + 5).random((H, W)).astype(np.float32) - 0.5
    out = out + (g * 0.012)[..., None]
    out = np.clip(out, 0, 1)
    # star dust: tiny dim stars, more where the clouds are
    rng = np.random.default_rng(seed + 6)
    n = int(W * H / 900)
    xs, ys = rng.uniform(0, W, n), rng.uniform(0, H, n)
    keep = rng.random(n) < (0.35 + 0.65 * neb[ys.astype(int), xs.astype(int)])
    dust = np.zeros((H, W), np.float32)
    for x, y in zip(xs[keep], ys[keep]):
        dust[int(y), int(x)] += rng.uniform(0.15, 0.55)
    dust = cv2.GaussianBlur(dust, (0, 0), 0.6) * 2.2
    out = np.clip(out + dust[..., None] * np.array([0.85, 0.9, 1.0], np.float32), 0, 1)
    big_stars = [(x * SC + rng.uniform(-1, 1), y * SC + rng.uniform(-1, 1), b) for x, y, b in stars]
    veil = np.clip(neb * (0.4 + 0.6 * np.clip(f, 0, 1)), 0, 1)  # (where the clouds are: the moving layer shows there)
    return out.astype(np.float32), veil.astype(np.float32), big_stars


def periodic_noise(h, w, seed, beta=2.6):
    """noise that wraps round both ways (random phases, 1/f^beta), 0..1 - the moving cloud layer slides on it seamlessly"""
    rng = np.random.default_rng(seed)
    fy = np.fft.fftfreq(h)[:, None]
    fx = np.fft.rfftfreq(w)[None, :]
    f = np.sqrt(fx * fx + fy * fy)
    f[0, 0] = 1.0
    spec = (rng.normal(size=f.shape) + 1j * rng.normal(size=f.shape)) / f ** (beta / 2)
    spec[0, 0] = 0
    spec[f < 1.5 / max(h, w)] *= 0.3
    n = np.fft.irfft2(spec, s=(h, w)).astype(np.float32)
    n = (n - n.mean()) / (n.std() + 1e-6)
    return np.clip(0.5 + n * 0.18, 0, 1)


def star_sprite(b, rng):
    s = 0.8 + min(2.8, b * 9.0)
    r = int(s * 3.5) + 2
    yy, xx = np.mgrid[-r:r + 1, -r:r + 1].astype(np.float32)
    d2 = xx * xx + yy * yy
    core = np.exp(-d2 / (2 * (s * 0.5) ** 2))
    halo = np.exp(-d2 / (2 * (s * 1.7) ** 2)) * 0.22
    spike = (np.exp(-(yy ** 2) / 0.6) + np.exp(-(xx ** 2) / 0.6)) * np.exp(-np.sqrt(d2) / (s * 1.6)) * 0.25 * (b > 0.25)
    a = np.clip(core + halo + spike, 0, 1) * min(1.0, b * 5.0 + 0.35)
    tint = np.array([0.86, 0.93, 1.0]) if rng.random() < 0.8 else np.array([1.0, 0.93, 0.8])
    return a.astype(np.float32), tint.astype(np.float32), r


def add_stars(img, stars, seed, phase_t=None):
    """sharp stars; with phase_t they twinkle (each its own beat)"""
    rng = np.random.default_rng(seed)
    H, W = img.shape[:2]
    for i, (x, y, b) in enumerate(stars):
        a, tint, r = star_sprite(b, rng)
        per = rng.uniform(2.0, 5.5)
        ph = rng.uniform(0, TAU)
        k = 1.0 if phase_t is None else 0.55 + 0.45 * math.sin(phase_t * TAU / per + ph)
        x0, y0 = int(x) - r, int(y) - r
        if x0 < 0 or y0 < 0 or x0 + 2 * r + 1 > W or y0 + 2 * r + 1 > H:
            continue
        img[y0:y0 + 2 * r + 1, x0:x0 + 2 * r + 1] += (a * k)[..., None] * tint
    np.clip(img, 0, 1, out=img)


# ---------------------------------------------------------------- the planets
def to_lab(rgb):
    return cv2.cvtColor(np.clip(rgb, 0, 1).astype(np.float32), cv2.COLOR_RGB2Lab)


def to_rgb(lab):
    return np.clip(cv2.cvtColor(lab.astype(np.float32), cv2.COLOR_Lab2RGB), 0, 1)


def sphere_points(pw, ph):
    u = (np.arange(pw) + 0.5) / pw
    v = (np.arange(ph) + 0.5) / ph
    lon, la = np.meshgrid((u - 0.5) * TAU, (v - 0.5) * math.pi)
    return np.stack([np.cos(la) * np.sin(lon), np.sin(la), np.cos(la) * np.cos(lon)], -1).reshape(-1, 3).astype(np.float32)


def paint_planet(guide, seed, city=False):
    """the printed planet's map painted finer: its colour regions (k-means) with ragged fine edges, each with its own
    texture; returns (albedo, night lights, height - the relief the light picks out)"""
    H, W = guide.shape[:2]
    P = sphere_points(W, H)
    # ragged edges: the guide looked up through fractal displacement (finer and finer)
    dx = (gc.fbm3(P, seed + 1, 6, 3.0).reshape(H, W) - 0.5) * 34 + (gc.fbm3(P, seed + 11, 4, 24.0).reshape(H, W) - 0.5) * 9
    dy = (gc.fbm3(P, seed + 2, 6, 3.0).reshape(H, W) - 0.5) * 22 + (gc.fbm3(P, seed + 12, 4, 24.0).reshape(H, W) - 0.5) * 6
    yy, xx = np.mgrid[0:H, 0:W].astype(np.float32)
    gw = np.stack([cv2.remap(guide[..., c], (xx + dx) % W, np.clip(yy + dy, 0, H - 1), cv2.INTER_LINEAR, borderMode=cv2.BORDER_WRAP)
                   for c in range(3)], -1)
    lab = to_lab(gw)
    X = lab.reshape(-1, 3)[::5].astype(np.float32)
    K = 5
    crit = (cv2.TERM_CRITERIA_EPS + cv2.TERM_CRITERIA_MAX_ITER, 40, 0.3)
    _, lbl, cen = cv2.kmeans(X, K, None, crit, 3, cv2.KMEANS_PP_CENTERS)
    D = ((lab.reshape(-1, 1, 3) - cen[None]) ** 2).sum(-1)
    tau = np.median(np.sort(D, 1)[:, 1] - np.sort(D, 1)[:, 0]) * 0.35 + 1.0
    Wt = np.exp(-(D - D.min(1, keepdims=True)) / tau)
    Wt /= Wt.sum(1, keepdims=True)
    # each region's own texture
    std = np.array([np.sqrt(((X[lbl.ravel() == k] - cen[k]) ** 2).mean(0)) if (lbl.ravel() == k).sum() > 10 else np.ones(3) * 4
                    for k in range(K)], np.float32)
    rough = gc.fbm3(P, seed + 3, 6, 9.0) - 0.5
    fine = gc.fbm3(P, seed + 4, 5, 40.0) - 0.5
    ridge = 1 - np.abs(gc.fbm3(P, seed + 7, 6, 14.0) * 2 - 1)  # (sharp ridges: mountains, cracks)
    ridge = ridge ** 3
    warpP = P + (np.stack([gc.fbm3(P, seed + 6, 4, 2.5), gc.fbm3(P, seed + 16, 4, 2.5), gc.fbm3(P, seed + 26, 4, 2.5)], 1) - 0.5) * 0.7
    swirl = gc.fbm3(warpP, seed + 5, 6, 5.0) - 0.5
    streak = gc.fbm3(warpP * np.array([1.0, 4.0, 1.0], np.float32), seed + 8, 5, 6.0) - 0.5  # (cloud streaks along the latitudes)
    painted = np.zeros((H * W, 3), np.float32)
    height = np.zeros(H * W, np.float32)
    for k in range(K):
        c = cen[k]
        chroma = math.hypot(float(c[1]), float(c[2]))
        cloud = c[0] > 66 and chroma < 20  # (white: clouds or ice)
        sd = np.maximum(std[k], [6.0, 3.0, 3.0])
        if cloud:
            tex = swirl * 1.0 + streak * 1.1 + fine * 0.35 + 0.35
            hgt = 0.25 + swirl * 0.4
        else:
            tex = rough * 0.5 + fine * 0.28 + (ridge - 0.12) * 0.8
            hgt = ridge * 0.5 + rough * 0.6 + fine * 0.2
        col = np.stack([c[0] + tex * sd[0] * 2.6, c[1] + tex * sd[1] * 1.3, c[2] + tex * sd[2] * 1.3], -1)
        painted += Wt[:, k:k + 1] * col
        height += Wt[:, k] * hgt
    painted = painted.reshape(H, W, 3)
    # keep the guide's own shading and gradients, and its colours: the painted map's colour spread matched to the printed one
    mix = painted * 0.6 + lab * 0.4
    g0 = to_lab(guide).reshape(-1, 3)
    m0, s0 = g0.mean(0), g0.std(0) + 1e-3
    m1, s1 = mix.reshape(-1, 3).mean(0), mix.reshape(-1, 3).std(0) + 1e-3
    mix = (mix - m1) / s1 * s0 + m0
    out = to_rgb(mix)
    blur = cv2.GaussianBlur(out, (0, 0), 1.4)
    out = np.clip(out + (out - blur) * 0.6, 0, 1)
    height = height.reshape(H, W)
    lights = np.zeros((H, W), np.float32)
    if city:  # Mecatol Rex: the cities - fine specks where the land is warm and dark
        Lg = lab[..., 0]
        warm = np.clip((lab[..., 1] * 0.4 + lab[..., 2]) / 25.0, 0, 1)
        speck = gc.fbm3(P, seed + 9, 3, 70.0).reshape(H, W)
        lights = np.clip((speck - 0.58) * 6, 0, 1) * np.clip(1 - Lg / 70, 0, 1) * (0.4 + 0.6 * warm)
        lights = cv2.GaussianBlur(lights, (0, 0), 0.7)
    return out.astype(np.float32), lights.astype(np.float32), height.astype(np.float32)


def sphere_lut(R):
    n = int(2 * R * 1.12 + 10)
    yy, xx = np.mgrid[0:n, 0:n].astype(np.float32)
    dx, dy = (xx + 0.5 - n / 2) / R, (yy + 0.5 - n / 2) / R
    d2 = dx * dx + dy * dy
    nz = np.sqrt(np.clip(1 - d2, 0, 1))
    lon = np.arctan2(dx, nz)
    la = np.arcsin(np.clip(dy, -1, 1))
    return dict(n=n, dx=dx, dy=dy, d=np.sqrt(d2), nz=nz, lon=lon, la=la, R=R)


def render2(alb, lights, R, rim, rot=0.0, L=(-0.55, -0.5, 0.67), ambient=0.15, lut=None, height=None, bump=1.0):
    """the painted planet as a lit sphere, turned by rot (radians), RGBA; height: its relief, lit from the same side"""
    S = lut or sphere_lut(R)
    PH_, PW_ = alb.shape[:2]
    mu = ((((S["lon"] + rot) / TAU + 0.5) % 1.0) * PW_).astype(np.float32)
    mv = (np.clip(S["la"] / math.pi + 0.5, 0, 0.9999) * PH_).astype(np.float32)
    col = cv2.remap(alb, mu, mv, cv2.INTER_LINEAR, borderMode=cv2.BORDER_WRAP)
    relief = None
    if height is not None:
        hs = cv2.remap(height, mu, mv, cv2.INTER_LINEAR, borderMode=cv2.BORDER_WRAP)
        gx = cv2.Sobel(hs, cv2.CV_32F, 1, 0, ksize=3) / 8.0
        gy = cv2.Sobel(hs, cv2.CV_32F, 0, 1, ksize=3) / 8.0
        relief = -(gx * L[0] + gy * L[1]) * (PW_ / (TAU * R)) * 2.6 * bump
    lt = cv2.remap(lights, mu, mv, cv2.INTER_LINEAR, borderMode=cv2.BORDER_WRAP) if lights is not None else None
    dx, dy, nz, d = S["dx"], S["dy"], S["nz"], S["d"]
    Lv = np.array(L, np.float32)
    Lv /= np.linalg.norm(Lv)
    ndl = dx * Lv[0] + dy * Lv[1] + nz * Lv[2]
    soft = np.clip((ndl + 0.16) / 0.36, 0, 1)
    lit = ambient + (1 - ambient) * np.clip(ndl, 0, 1) * soft
    if relief is not None:
        lit = lit * np.clip(1 + relief * np.clip(S["nz"] * 1.5, 0, 1), 0.4, 1.8)
    Hh = Lv + np.array([0, 0, 1.0], np.float32)
    Hh /= np.linalg.norm(Hh)
    spec = np.clip(dx * Hh[0] + dy * Hh[1] + nz * Hh[2], 0, 1) ** 50
    blue = np.clip((col[..., 2] - col[..., 0]) * 3, 0, 1)
    out = col * lit[..., None] + spec[..., None] * (0.05 + 0.4 * blue[..., None]) * soft[..., None]
    if lt is not None:
        night = np.clip(1 - soft * 1.4, 0, 1)
        out = out + (lt * night)[..., None] * np.array([1.0, 0.78, 0.38], np.float32) * 1.3
    fres = np.clip(1 - nz, 0, 1) ** 2.4
    out = out + rim[None, None, :] * (fres * (0.3 + 0.85 * np.clip(ndl + 0.3, 0, 1)))[..., None]
    cov = np.clip((1 - d) * R + 0.5, 0, 1)
    halo = np.clip(1 - (d - 1) * R / (R * 0.07 + 1.5), 0, 1) * (d > 1) * np.clip(ndl + 0.6, 0.15, 1)
    a = np.maximum(cov, halo * 0.6)
    out = out * cov[..., None] + rim[None, None, :] * (halo * 0.6 * (1 - cov))[..., None]
    return np.dstack([np.clip(out / np.maximum(a, 1e-4)[..., None], 0, 1), a]).astype(np.float32)


# ---------------------------------------------------------------- a tile
BIG_PRINTED = 85.0  # (owner 2026-12-23 09:54: "for planets that big, can you draw them the size of mecatol?" - printed 100-118 px
#                     against 56-64 for the rest: Mecatol Rex, Hope's End, Primor)


def layout(tid, planets, W, radii=None):
    """the game's spots (map_view.cpp planetSpot): (x, y, r) in pixels of a W-wide tile, in the printed order; a planet printed
    big (Hope's End, Primor) gets Mecatol Rex's size"""
    size = W / 2.0
    np_ = len(planets)
    out = []
    home = tid.isdigit() and 1 <= int(tid) <= 17 or tid in ("51", "52", "53", "54", "55", "56", "57", "58")
    for i, (key, name, cx, cy, kind) in enumerate(planets):
        mec = tid in ("18", "112")
        big = radii is not None and radii[i] >= BIG_PRINTED
        r = size * 0.34 if mec or big else (size * 0.16 if np_ >= 3 else size * 0.2)
        if home and np_ == 1 and not big:
            r = size * 0.28
        px = py = 0.0
        if np_ == 2:
            px, py = (-0.3 if i == 0 else 0.3) * size, (-0.25 if i == 0 else 0.25) * size
        elif np_ >= 3:
            a = -math.pi / 2 + i * TAU / 3
            px, py = math.cos(a) * size * 0.4, math.sin(a) * size * 0.4
        out.append((W / 2 + px, W * 299 / 345 / 2 + py, r))
    return out


class Tile:
    def __init__(self, tid):
        self.tid = tid
        f = gc.tile_file(tid)
        self.raw = np.asarray(Image.open(f).convert("RGBA")).astype(np.float32) / 255
        self.planets = gc.planets_of(tid)
        img = gc.descreen(self.raw)
        self.radii = [gc.planet_radius(img, cx, cy) for (_, _, cx, cy, _) in self.planets]
        sysj = os.path.join(gc.RES, "systems", "%s.json" % tid)
        info = __import__("json").load(open(sysj)) if os.path.exists(sysj) else {}
        self.wh = wormhole_token(self.raw, self.planets, self.radii) if info.get("wormholes") else None
        self.home = bool(info.get("isHomeSystem")) or (tid.isdigit() and (1 <= int(tid) <= 16 or 51 <= int(tid) <= 58))
        seed = 4000 + sum(map(ord, tid))
        lo, self.mask = clean_sky(self.raw, self.planets, self.radii, self.wh, self.home)
        self.sky, self.veil, self.stars = paint_sky(lo, seed)
        self.drift = periodic_noise(self.veil.shape[0], self.veil.shape[1], seed + 77)
        h, w = self.raw.shape[:2]
        self.W, self.H = int(round(w * SC)), int(round(h * SC))
        self.alpha = cv2.resize(self.raw[..., 3], (self.W, self.H), interpolation=cv2.INTER_LINEAR)
        self.spots = layout(tid, self.planets, self.W, self.radii)
        src = gc.descreen(self.raw, 1.3)
        self.maps = []
        for i, ((key, name, cx, cy, kind), r) in enumerate(zip(self.planets, self.radii)):
            guide = gc.surface_map(src, cx, cy, r, seed + i, PW2, PH2, detail=False)
            alb, lights, hgt = paint_planet(guide, seed + 17 * i, city=key in ("mr", "mecatol", "mecatolrex"))
            self.maps.append((key, name, alb, lights, gc.rim_colour(img, cx, cy, r), hgt))
        # a wormhole: its printed swirl and token, cut out and painted at 3x, for the game's wormhole spot
        self.whimg = None
        if self.wh:
            x, y, r = self.wh
            R = int(r * 2.4)
            x0, y0 = int(x) - R, int(y) - R
            cut = np.zeros((2 * R + 1, 2 * R + 1, 4), np.float32)
            ys0, xs0 = max(0, y0), max(0, x0)
            ys1, xs1 = min(h, y0 + 2 * R + 1), min(w, x0 + 2 * R + 1)
            cut[ys0 - y0:ys1 - y0, xs0 - x0:xs1 - x0] = self.raw[ys0:ys1, xs0:xs1]
            yy, xx = np.mgrid[0:2 * R + 1, 0:2 * R + 1].astype(np.float32)
            dd = np.sqrt((xx - R) ** 2 + (yy - R) ** 2) / R
            cut[..., 3] *= np.clip((1 - dd) * 3, 0, 1)
            big = cv2.resize(cut, None, fx=SC, fy=SC, interpolation=cv2.INTER_CUBIC)
            bl = cv2.GaussianBlur(big, (0, 0), 1.5)
            big[..., :3] = np.clip(big[..., :3] + (big[..., :3] - bl[..., :3]) * 0.8, 0, 1)
            self.whimg = np.clip(big, 0, 1)

    def frame(self, t=0.0, veil_shift=(0.0, 0.0), spin=True):
        """the tile at time t (seconds): the clouds drifted, the stars twinkling, the planets turned"""
        out = self.sky.copy()
        if t:
            dxv, dyv = veil_shift  # the cloud layer: wrap-round noise sliding over the clouds (no seams)
            M = np.float32([[1, 0, dxv * t], [0, 1, dyv * t]])
            M2 = np.float32([[1, 0, -dxv * 0.6 * t], [0, 1, dyv * 0.4 * t]])
            m1 = cv2.warpAffine(self.drift, M, (self.W, self.H), borderMode=cv2.BORDER_WRAP)
            m2 = cv2.warpAffine(self.drift, M2, (self.W, self.H), borderMode=cv2.BORDER_WRAP)
            mv = ((m1 * 0.6 + m2 * 0.4) - 0.5) * self.veil * 0.45
            out = np.clip(out * (1 + mv[..., None]), 0, 1)
            if self.tid in ("41", "43", "67"):  # (a rift or a supernova turns)
                ang = t * (6.0 if self.tid != "43" else 2.5)
                Mr = cv2.getRotationMatrix2D((self.W / 2, self.H / 2), ang, 1.0)
                rot = cv2.warpAffine(self.sky, Mr, (self.W, self.H), borderMode=cv2.BORDER_REFLECT)
                yy, xx = np.mgrid[0:self.H, 0:self.W].astype(np.float32)
                dd = np.sqrt((xx - self.W / 2) ** 2 + (yy - self.H / 2) ** 2) / (self.W * 0.42)
                k = np.clip(1.4 - dd, 0, 1)[..., None]
                out = out * (1 - k) + rot * k
        add_stars(out, self.stars, 11 + len(self.tid), phase_t=t if t else None)
        if self.whimg is not None:
            size = self.W / 2.0
            r = size * 0.18 if self.planets else size * 0.3
            wx, wy = (self.W / 2 + size * 0.45, self.H / 2 - size * 0.45) if self.planets else (self.W / 2, self.H / 2)
            img = cv2.resize(self.whimg, (int(2 * r * 1.25), int(2 * r * 1.25)), interpolation=cv2.INTER_AREA)
            if t:
                M = cv2.getRotationMatrix2D((img.shape[1] / 2, img.shape[0] / 2), -t * 12.0, 1.0)
                img = cv2.warpAffine(img, M, (img.shape[1], img.shape[0]))
            gc.paste(out, img, wx, wy)
        for (x, y, r), (key, name, alb, lights, rim, hgt) in zip(self.spots, self.maps):
            rot = (t * TAU / 40.0) if spin else 0.0
            pl = render2(alb, lights, r, rim, rot=rot, height=hgt)
            gc.paste(out, pl, x, y)
        return out


def to8(a):
    return (np.clip(a, 0, 1) * 255 + 0.5).astype(np.uint8)


def rgba(rgb, a):
    im = Image.fromarray(to8(rgb)).convert("RGBA")
    im.putalpha(Image.fromarray(to8(a)))
    return im


DEFAULT = ["18", "01", "38", "69", "76", "66", "65", "25", "30", "27", "28", "19", "04", "67", "68", "41", "42", "43", "44"]


def sheet(prefix, ids):
    small = ImageFont.truetype("/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf", 15)
    font = ImageFont.truetype("/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf", 18)
    big = ImageFont.truetype("/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf", 30)
    tiles = []
    for tid in ids:
        if not gc.tile_file(tid):
            continue
        t = Tile(tid)
        tiles.append(t)
        print("tile", tid, [m[0] for m in t.maps], "wormhole" if t.wh else "", flush=True)
    OW, CW = 300, 600
    OH, CH = int(OW * 299 / 345), int(CW * 299 / 345)
    pairs = 2
    rows = (len(tiles) + pairs - 1) // pairs
    Wd = pairs * (OW + CW + 70) + 30
    cv = Image.new("RGB", (Wd, 110 + rows * (CH + 40) + 40), (12, 14, 22))
    dr = ImageDraw.Draw(cv)
    dr.text((30, 24), "CLASSIC tileset - painted draft 2: the printed tile (left), the Classic tile (right)", fill=(235, 238, 245), font=big)
    dr.text((30, 66), "The game's own planet spots and sizes (Hope's End at Mecatol Rex's size). Sky and planets painted from the printed "
            "pictures; the game adds its own numbers, names and markers as on every tileset.", fill=(170, 180, 200), font=small)
    for i, t in enumerate(tiles):
        x = 30 + (i % pairs) * (OW + CW + 70)
        y = 110 + (i // pairs) * (CH + 40)
        o = rgba(t.raw[..., :3], t.raw[..., 3]).resize((OW, OH), Image.LANCZOS)
        cv.paste(o, (x, y + (CH - OH) // 2), o)
        c = rgba(t.frame(), t.alpha).resize((CW, CH), Image.LANCZOS)
        cv.paste(c, (x + OW + 20, y), c)
        dr.text((x, y + CH + 6), "tile %s" % t.tid, fill=(150, 160, 180), font=small)
    cv.save(prefix + "_tiles.png")
    print("wrote", prefix + "_tiles.png", flush=True)
    # the planets close up, and one tile at full size
    full_t = next((t for t in tiles if t.tid == "38"), tiles[0])
    full = rgba(full_t.frame(), full_t.alpha)
    PR = 170
    cols = 5
    picks = []
    want = ["mr", "hopesend", "jord", "abyz", "fria", "accoen", "jeolir", "primor", "quann", "muaat", "cormund", "everra",
            "rigeli", "rigelii", "rigeliii"]
    allm = {m[0]: m for t in tiles for m in t.maps}
    for k in want:
        if k in allm:
            picks.append(allm[k])
    prow = (len(picks) + cols - 1) // cols
    Wd2 = max(full.width + 60, cols * (2 * PR + 50) + 40)
    cv2_ = Image.new("RGB", (Wd2, 110 + full.height + 50 + prow * (2 * PR + 70) + 30), (12, 14, 22))
    dr = ImageDraw.Draw(cv2_)
    dr.text((30, 24), "CLASSIC tileset - painted draft 2: a tile at full size (4K), and the planets close up", fill=(235, 238, 245), font=big)
    dr.text((30, 66), "Each planet: its printed colours and layout, painted finer (ragged edges, its own texture in each region), lit and "
            "turning; Mecatol Rex's cities light its night side.", fill=(170, 180, 200), font=small)
    cv2_.paste(full, (30, 100), full)
    y0 = 100 + full.height + 40
    for i, (key, name, alb, lights, rim, hgt) in enumerate(picks):
        x = 40 + (i % cols) * (2 * PR + 50)
        y = y0 + (i // cols) * (2 * PR + 70)
        im = render2(alb, lights, PR, rim, rot=0.6, height=hgt)
        p = rgba(im[..., :3], im[..., 3])
        cv2_.paste(p, (x, y), p)
        dr.text((x + 10, y + 2 * PR + 14), name, fill=(200, 208, 225), font=font)
    cv2_.save(prefix + "_planets.png")
    print("wrote", prefix + "_planets.png", flush=True)
    return tiles


def clip(out, ids, secs=10.0, fps=30, tiles=None):
    """a short moving clip: 2 x 2 tiles, the clouds drifting, the stars twinkling, the planets turning"""
    tiles = tiles or [Tile(t) for t in ids[:4]]
    CW = 640
    CH = int(CW * 299 / 345)
    Wv, Hv = 2 * CW + 60, 2 * CH + 60
    Wv += Wv % 2
    Hv += Hv % 2
    tmp = out + ".part.mp4"
    p = subprocess.Popen(["ffmpeg", "-y", "-loglevel", "error", "-f", "rawvideo", "-pix_fmt", "rgb24", "-s", "%dx%d" % (Wv, Hv), "-r", str(fps),
                          "-i", "-", "-c:v", "libx264", "-crf", "20", "-preset", "veryfast", "-pix_fmt", "yuv420p", tmp], stdin=subprocess.PIPE)
    bg = np.full((Hv, Wv, 3), (12, 14, 22), np.uint8)
    for f in range(int(secs * fps)):
        t = f / fps + 0.001
        canvas = bg.copy()
        for i, tl in enumerate(tiles[:4]):
            fr = tl.frame(t, veil_shift=(9.0, 4.0))
            a = cv2.resize(tl.alpha, (CW, CH), interpolation=cv2.INTER_AREA)[..., None]
            im = cv2.resize(fr, (CW, CH), interpolation=cv2.INTER_AREA)
            x, y = 20 + (i % 2) * (CW + 20), 20 + (i // 2) * (CH + 20)
            reg = canvas[y:y + CH, x:x + CW].astype(np.float32) / 255
            canvas[y:y + CH, x:x + CW] = to8(reg * (1 - a) + im * a)
        p.stdin.write(canvas.tobytes())
        if f % 30 == 0:
            print("frame", f, flush=True)
    p.stdin.close()
    if p.wait() == 0:
        os.replace(tmp, out)
        print("wrote", out)


if __name__ == "__main__":
    if len(sys.argv) >= 3 and sys.argv[1] == "--sheet":
        sheet(sys.argv[2], sys.argv[3:] or DEFAULT)
    elif len(sys.argv) >= 4 and sys.argv[1] == "--both":  # (the sheets, then the clip from the same tiles)
        ts = sheet(sys.argv[2], DEFAULT)
        pick = [next(t for t in ts if t.tid == k) for k in ("38", "18", "41", "66")]
        clip(sys.argv[3], [], tiles=pick)
    elif len(sys.argv) >= 3 and sys.argv[1] == "--clip":
        clip(sys.argv[2], sys.argv[3:] or ["38", "18", "41", "66"])
    else:
        print(__doc__)
