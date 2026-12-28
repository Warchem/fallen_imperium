#!/usr/bin/env python3
"""The Classic tileset - DRAFT for review (0.91.6x; owner 2026-12-22/23: Matt at Asmodee / FFG cleared using the real TI4 tiles
"as long as we give his company the proper credit"; "the background of the tiles can match the tiles", the planets our own
hi-def 3D renders of the actual planets).

From each printed tile (AsyncTI4's scans, 345 x 299: ASYNC_TILES / ASYNC_RES below):
  * the background: the tile itself with its printed numbers, names and planet icons taken out (the game draws its own),
    scaled up 3x with the print's dot screen smoothed away, and its stars drawn again sharp;
  * every planet: a map of its surface made from the planet as printed - the side we see from the scan, the far side
    mirrored and turned so it doesn't repeat, the printed light taken out - with fine surface detail added for high
    definition, then lit as a sphere (the game turns it).

usage: gen_classic.py --sheet OUT_PREFIX [TILE_IDS...]     (writes OUT_PREFIX_tiles.png and OUT_PREFIX_planets.png)
"""
import glob
import json
import math
import os
import sys

import cv2
import numpy as np
from PIL import Image, ImageDraw, ImageFont

TAU = 2 * math.pi
RES = os.environ.get("ASYNC_RES", os.path.expanduser("~/ext/async/src/main/resources"))
TILES = os.path.join(RES, "tiles")
SC = 3.0           # the scale-up: 345 x 299 -> 1035 x 897 (the game's 4K sky is 1024 x 888)
PW, PH = 512, 256  # a planet's surface map (the 4K pack's size)


# ---------------------------------------------------------------- the printed tile and its planets
def tile_file(tid):
    # the picture AsyncTI4 names for the system (92, 93 and 94 are also the numbers of the Keleres' older home tiles)
    sysf = os.path.join(RES, "systems", "%s.json" % tid)
    if os.path.exists(sysf):
        name = json.load(open(sysf)).get("imagePath") or "-"
        f = os.path.join(TILES, name)
        if name.startswith(tid + "_") and os.path.exists(f):
            return f
    fs = sorted(glob.glob(os.path.join(TILES, "%s_*.png" % tid))) + sorted(glob.glob(os.path.join(TILES, "%s.png" % tid)))
    fs = [f for f in fs if "_xmas" not in f]
    return fs[0] if fs else None


def planets_of(tid):
    """the planets on tile tid: (key, name, cx, cy) in the scan's pixels"""
    sysf = os.path.join(RES, "systems", "%s.json" % tid)
    if not os.path.exists(sysf):
        return []
    s = json.load(open(sysf))
    out = []
    for key in s.get("planets") or []:
        pf = os.path.join(RES, "planets", "%s.json" % key)
        if not os.path.exists(pf):
            continue
        p = json.load(open(pf))
        pos = p.get("positionInTile") or (p.get("planetLayout") or {}).get("centerPosition")
        if pos:
            out.append((key, p.get("name", key), float(pos["x"]), float(pos["y"]), p.get("planetType", "")))
    return out


def lum(a):
    return a[..., 0] * 0.3 + a[..., 1] * 0.59 + a[..., 2] * 0.11


def planet_radius(img, cx, cy):
    """the printed disc's radius: where the brightness falls off outward round most of the planet (70th percentile over
    240 rays of the drop across 1.5 pixels) - the rim, not the half-rings or the labels"""
    L = cv2.GaussianBlur(lum(img).astype(np.float32), (0, 0), 1.0)
    ang = np.linspace(0, TAU, 240, endpoint=False)
    rs = np.arange(14, 150, 0.5)
    R = np.zeros((len(rs), len(ang)), np.float32)
    for j, a in enumerate(ang):
        xs = (cx + np.cos(a) * rs).astype(np.float32)
        ys = (cy + np.sin(a) * rs).astype(np.float32)
        R[:, j] = cv2.remap(L, xs.reshape(1, -1), ys.reshape(1, -1), cv2.INTER_LINEAR, borderValue=-1).ravel()
    valid = R >= 0
    D = -(np.roll(R, -3, 0) - R)
    D[~valid] = 0
    D[-3:] = 0
    s = np.percentile(D, 70, axis=1)
    return float(rs[int(np.argmax(s))]) + 0.75


def ui_mask(img, planets, radii):
    """the printed numbers, names, trait and specialty icons by each planet (the game draws its own): they sit in a band
    just above or below the planet; inside that band, everything that stands out from the sky, closed up and widened"""
    h, w = img.shape[:2]
    rgb8 = (np.clip(img[..., :3], 0, 1) * 255).astype(np.uint8)
    med = cv2.medianBlur(rgb8, 11).astype(np.float32) / 255
    soft = cv2.GaussianBlur(img[..., :3], (0, 0), 1.0)  # (the dot screen would stand out everywhere)
    dev = np.abs(soft - med).sum(-1)
    hsv = cv2.cvtColor(rgb8, cv2.COLOR_RGB2HSV).astype(np.float32)
    hue, sat, val = hsv[..., 0] * 2, hsv[..., 1] / 255, hsv[..., 2] / 255
    warm = (sat > 0.3) & (val > 0.25) & ((hue < 75) | (hue > 290) | ((hue > 75) & (hue < 165)))  # red, yellow, green icons
    red = (sat > 0.25) & (val > 0.13) & ((hue < 22) | (hue > 330))  # (the plates' dark red edges)
    white = (val > 0.75) & (sat < 0.35)
    Lr, Lm = lum(img[..., :3]), lum(med)
    dark = (Lr < 0.55 * Lm) & (Lr < 0.16)  # (the badges' and plates' black, darker than the sky round it)
    crisp = dev > 0.14  # (printed icons and letters have hard edges; fiery or white nebulae don't)
    ui = (dev > 0.30) | ((warm | white | red) & crisp) | dark
    yy, xx = np.mgrid[0:h, 0:w].astype(np.float32)
    out = np.zeros((h, w), np.uint8)
    discs = np.zeros((h, w), bool)
    for (key, name, cx, cy, kind), r in zip(planets, radii):
        discs |= (xx - cx) ** 2 + (yy - cy) ** 2 < (r * 0.98) ** 2
    for (key, name, cx, cy, kind), r in zip(planets, radii):
        dx, dy = xx - cx, yy - cy
        d = np.sqrt(dx * dx + dy * dy)
        band = (d > r * 0.97) & (d < r * 2.1) & ~discs  # (labels sit round the planet - above, below or beside it)
        m = (ui & band).astype(np.uint8)
        m = cv2.morphologyEx(m, cv2.MORPH_CLOSE, cv2.getStructuringElement(cv2.MORPH_RECT, (9, 7)))
        # (stars and specks are no labels: only the bigger clusters)
        n0, lab0, st0, _ = cv2.connectedComponentsWithStats(m, 8)
        for k in range(1, n0):
            if st0[k][4] < 30:
                m[lab0 == k] = 0
        # the plates' insides: they run sideways, so close up sideways, then a little up and down
        m = cv2.morphologyEx(m, cv2.MORPH_CLOSE, cv2.getStructuringElement(cv2.MORPH_RECT, (23, 3)))
        m = cv2.morphologyEx(m, cv2.MORPH_CLOSE, cv2.getStructuringElement(cv2.MORPH_RECT, (3, 9)))
        # the badges' and plates' insides (holes in the mask) too
        n, lab, stats, _ = cv2.connectedComponentsWithStats(1 - m, 4)
        for k in range(1, n):
            if stats[k][4] < 160:
                m[lab == k] = 1
        m = cv2.dilate(m, cv2.getStructuringElement(cv2.MORPH_ELLIPSE, (5, 5)))
        out |= m & cv2.dilate(band.astype(np.uint8), np.ones((5, 5), np.uint8))
    return out


def fill_space(rgb8, m):
    """what's under a label or a planet: the sky round it, smoothly carried in (no smears), with the print's grain"""
    a = rgb8.astype(np.float32) / 255
    keep = (1 - m).astype(np.float32)
    out = np.zeros_like(a)
    wsum = np.zeros(a.shape[:2], np.float32)
    for sig in (3.0, 8.0, 20.0, 50.0):  # (fine where there is sky close by, coarser further in)
        num = cv2.GaussianBlur(a * keep[..., None], (0, 0), sig)
        den = cv2.GaussianBlur(keep, (0, 0), sig)
        est = num / np.maximum(den, 1e-4)[..., None]
        wgt = np.clip(den * 3.0, 0, 1) * (1 - wsum)
        out += est * wgt[..., None]
        wsum += wgt
    out = out / np.maximum(wsum, 1e-4)[..., None]
    rng = np.random.default_rng(int(m.sum()))
    out = np.clip(out * (1 + (rng.random(out.shape[:2]) - 0.5)[..., None] * 0.08), 0, 1)
    feather = cv2.GaussianBlur(m.astype(np.float32), (0, 0), 1.2)
    feather = np.clip(np.maximum(feather, m), 0, 1)[..., None]
    res = a * (1 - feather) + out * feather
    return (np.clip(res, 0, 1) * 255 + 0.5).astype(np.uint8)


def find_stars(L, mask):
    """small bright points: (x, y, brightness) in the scan's pixels"""
    L = L.astype(np.float32)
    bg = cv2.GaussianBlur(L, (0, 0), 3)
    peak = (L - bg > 0.09) & (L == cv2.dilate(L, np.ones((3, 3), np.uint8))) & (mask == 0)
    ys, xs = np.nonzero(peak)
    out = []
    h, w = L.shape
    ring = [(int(round(3 * math.cos(a))), int(round(3 * math.sin(a)))) for a in np.linspace(0, TAU, 12, endpoint=False)]
    for x, y in zip(xs, ys):
        if x < 4 or y < 4 or x >= w - 4 or y >= h - 4:
            continue
        top = L[y, x] - bg[y, x]
        around = max(L[y + dy, x + dx] - bg[y, x] for dx, dy in ring)
        if around < top * 0.45:  # (a point, not a stretch of line)
            out.append((float(x), float(y), float(top)))
    return out


def background(img, planets, radii, raw):
    """the tile without its printed labels, 3x, dot screen smoothed, stars sharp again"""
    h, w = img.shape[:2]
    m = ui_mask(raw, planets, radii)
    rgb8 = (np.clip(img[..., :3], 0, 1) * 255).astype(np.uint8)
    fill = m.copy()
    for (key, name, cx, cy, kind), r in zip(planets, radii):  # (the discs too: filled from space, not from the planets)
        cv2.circle(fill, (int(round(cx)), int(round(cy))), int(r + 1), 1, -1)
    clean = fill_space(rgb8, fill)
    L = lum(clean.astype(np.float32) / 255)
    pmask = np.zeros((h, w), np.uint8)
    for (key, name, cx, cy, kind), r in zip(planets, radii):
        cv2.circle(pmask, (int(cx), int(cy)), int(r * 1.1), 1, -1)
    stars = find_stars(L, pmask)
    # the stars out (they come back sharp), the print's dot screen smoothed
    star_m = np.zeros((h, w), np.uint8)
    for x, y, b in stars:
        cv2.circle(star_m, (int(x), int(y)), 2, 1, -1)
    clean = cv2.inpaint(clean, star_m, 3, cv2.INPAINT_TELEA)
    soft = cv2.bilateralFilter(clean, 5, 22, 3)
    W, H = int(round(w * SC)), int(round(h * SC))
    big = cv2.resize(soft, (W, H), interpolation=cv2.INTER_LANCZOS4).astype(np.float32) / 255
    blur = cv2.GaussianBlur(big, (0, 0), 2.2)
    big = np.clip(big + (big - blur) * 0.7, 0, 1)
    # stars where the labels were, as many as the rest of the sky has
    rng = np.random.default_rng(len(stars))
    free = float(((pmask == 0) & (m == 0)).sum())
    dens = len(stars) / max(1.0, free)
    ys_, xs_ = np.nonzero(m & (pmask == 0))
    if len(xs_):
        k = rng.random(len(xs_)) < dens
        bs = [b for _, _, b in stars] or [0.15]
        for x, y in zip(xs_[k], ys_[k]):
            stars.append((float(x) + rng.uniform(-0.5, 0.5), float(y) + rng.uniform(-0.5, 0.5), float(rng.choice(bs))))
    # stars again, sharp
    for x, y, b in stars:
        X, Y = x * SC + rng.uniform(-1, 1), y * SC + rng.uniform(-1, 1)
        s = 0.7 + min(2.6, b * 9.0)
        r = int(s * 3) + 2
        x0, y0 = int(X) - r, int(Y) - r
        x1, y1 = x0 + 2 * r + 1, y0 + 2 * r + 1
        if x0 < 0 or y0 < 0 or x1 > W or y1 > H:
            continue
        gy, gx = np.mgrid[y0:y1, x0:x1].astype(np.float32)
        d2 = (gx - X) ** 2 + (gy - Y) ** 2
        core = np.exp(-d2 / (2 * (s * 0.55) ** 2))
        halo = np.exp(-d2 / (2 * (s * 1.6) ** 2)) * 0.25
        a = np.clip((core + halo) * min(1.0, b * 5.0 + 0.35), 0, 1)[..., None]
        tint = np.array([0.85, 0.92, 1.0]) if rng.random() < 0.8 else np.array([1.0, 0.92, 0.8])
        big[y0:y1, x0:x1] = np.clip(big[y0:y1, x0:x1] + a * tint, 0, 1)
    alpha = cv2.resize(img[..., 3].astype(np.float32), (W, H), interpolation=cv2.INTER_LINEAR)
    return big, alpha, m


# ---------------------------------------------------------------- the planets: a surface map from the printed planet
def fbm3(p, seed, octaves=5, freq=6.0):
    """value noise on 3D points (N x 3) -> 0..1, cheap and seamless on the sphere"""
    rng = np.random.default_rng(seed)
    out = np.zeros(p.shape[0], np.float32)
    amp, tot = 1.0, 0.0
    for o in range(octaves):
        G = 32
        lat = rng.random((G, G, G)).astype(np.float32)
        q = (p * freq * (2 ** o) + rng.uniform(0, 100, 3)) % G
        i = np.floor(q).astype(int)
        f = q - i
        f = f * f * (3 - 2 * f)
        v = 0
        for dx in (0, 1):
            for dy in (0, 1):
                for dz in (0, 1):
                    wgt = (f[:, 0] if dx else 1 - f[:, 0]) * (f[:, 1] if dy else 1 - f[:, 1]) * (f[:, 2] if dz else 1 - f[:, 2])
                    v = v + wgt * lat[(i[:, 0] + dx) % G, (i[:, 1] + dy) % G, (i[:, 2] + dz) % G]
        out += amp * v
        tot += amp
        amp *= 0.55
    return out / tot


def surface_map(img, cx, cy, r, seed, pw=PW, ph=PH, detail=True):
    """equirectangular map (ph x pw x 3) of the planet printed at (cx, cy) radius r (detail=False: the plain guide for painting)"""
    h, w = img.shape[:2]
    # the printed light: fit brightness ~ a + b.n over the disc, divide part of it out
    n = int(r * 2) + 1
    yy, xx = np.mgrid[0:h, 0:w].astype(np.float32)
    dx, dy = (xx - cx) / r, (yy - cy) / r
    d2 = dx * dx + dy * dy
    inside = d2 < 0.85 ** 2
    nz = np.sqrt(np.clip(1 - d2, 0, 1))
    A = np.stack([np.ones(inside.sum()), dx[inside], dy[inside], nz[inside]], 1)
    Lv = lum(img)[inside]
    coef, *_ = np.linalg.lstsq(A, Lv, rcond=None)
    Ld = coef[1:]
    Ln = Ld / (np.linalg.norm(Ld) + 1e-6)
    shade = np.clip(dx * Ln[0] + dy * Ln[1] + nz * Ln[2], 0, 1)
    flat = img[..., :3] / (0.5 + 0.5 * shade)[..., None]
    flat = flat / max(1e-3, np.percentile(lum(flat)[inside], 97)) * np.percentile(lum(img)[inside], 97)
    # sphere points of the map
    PW_, PH_ = pw, ph
    u = (np.arange(PW_) + 0.5) / PW_
    v = (np.arange(PH_) + 0.5) / PH_
    lon, la = np.meshgrid((u - 0.5) * TAU, (v - 0.5) * math.pi)
    X, Y, Z = np.cos(la) * np.sin(lon), np.sin(la), np.cos(la) * np.cos(lon)
    P = np.stack([X, Y, Z], -1).reshape(-1, 3)
    # the far side: the near side seen through the planet, turned and warped so it doesn't repeat
    back = Z < 0
    wob = (fbm3(P, seed + 7, 3, 1.6).reshape(PH_, PW_) - 0.5) * 0.35
    ang = 0.9
    Xb = X * math.cos(ang) - Y * math.sin(ang) + wob
    Yb = X * math.sin(ang) + Y * math.cos(ang) - wob * 0.6
    k = np.clip(-Z, 0, 1)  # (no turn at the rim: the two sides meet there)
    sx = np.where(back, X * (1 - k) + Xb * k, X)
    sy = np.where(back, Y * (1 - k) + Yb * k, Y)
    rr = np.sqrt(sx * sx + sy * sy)
    s = np.where(rr > 1, 1 / np.maximum(rr, 1e-6), 1.0)
    sx, sy = sx * s * 0.86, sy * s * 0.86  # (inside the printed rim's glow)
    mx, my = cx + sx * r, cy - sy * r * -1  # (map y down = south: the scan's y grows downwards)
    my = cy + sy * r
    if detail:  # high definition (1): the lookups jittered by fine noise, so the planet's own colours make fine crisp structure
        jx = (fbm3(P, seed + 11, 4, 22.0).reshape(PH_, PW_) - 0.5) * 2.4
        jy = (fbm3(P, seed + 12, 4, 22.0).reshape(PH_, PW_) - 0.5) * 2.4
        mx, my = mx + jx * (r / 58.0), my + jy * (r / 58.0)
    alb = np.stack([cv2.remap(flat[..., c].astype(np.float32), mx.astype(np.float32), my.astype(np.float32), cv2.INTER_CUBIC,
                              borderMode=cv2.BORDER_REFLECT) for c in range(3)], -1)
    if not detail:
        return np.clip(alb, 0, 1).astype(np.float32)
    # high definition (2): fine surface relief where the printed planet has detail
    det = fbm3(P, seed, 5, 18.0).reshape(PH_, PW_) - 0.5
    det2 = fbm3(P, seed + 3, 4, 48.0).reshape(PH_, PW_) - 0.5
    Lm = lum(alb)
    busy = cv2.GaussianBlur(np.abs(Lm - cv2.GaussianBlur(Lm, (0, 0), 3)), (0, 0), 4)
    amt = np.clip(0.25 + busy * 6.0, 0.25, 1.0)
    alb = alb * (1 + (det * 0.22 + det2 * 0.12) * amt)[..., None]
    blur = cv2.GaussianBlur(alb, (0, 0), 2.0)
    alb = np.clip(alb + (alb - blur) * 0.6, 0, 1)
    return alb.astype(np.float32)


def rim_colour(img, cx, cy, r):
    """the printed atmosphere's colour: the glow just outside the disc"""
    ang = np.linspace(0, TAU, 90, endpoint=False)
    cols = []
    for a in ang:
        x, y = int(cx + math.cos(a) * r * 1.04), int(cy + math.sin(a) * r * 1.04)
        if 0 <= x < img.shape[1] and 0 <= y < img.shape[0]:
            cols.append(img[y, x, :3])
    c = np.median(np.array(cols), 0) if cols else np.array([0.4, 0.7, 1.0])
    c = c / max(1e-3, c.max())
    return c


def render(alb, R, rim, rot=0.0, L=(-0.55, -0.5, 0.67), ambient=0.16):
    """the planet as a lit sphere (as the game turns it), RGBA, radius R pixels"""
    n = int(2 * R + 6)
    yy, xx = np.mgrid[0:n, 0:n].astype(np.float32)
    dx, dy = (xx + 0.5 - n / 2) / R, (yy + 0.5 - n / 2) / R
    d2 = dx * dx + dy * dy
    d = np.sqrt(d2)
    cov = np.clip((1 - d) * R + 0.5, 0, 1)
    nz = np.sqrt(np.clip(1 - d2, 0, 1))
    lon = np.arctan2(dx, nz) + rot
    la = np.arcsin(np.clip(dy, -1, 1))
    mu = (((lon / TAU + 0.5) % 1.0) * PW).astype(np.float32)
    mv = (np.clip(la / math.pi + 0.5, 0, 0.9999) * PH).astype(np.float32)
    col = np.stack([cv2.remap(alb[..., c], mu, mv, cv2.INTER_CUBIC, borderMode=cv2.BORDER_WRAP) for c in range(3)], -1)
    Lv = np.array(L, np.float32)
    Lv /= np.linalg.norm(Lv)
    ndl = dx * Lv[0] + dy * Lv[1] + nz * Lv[2]
    lam = np.clip(ndl, 0, 1)
    soft = np.clip((ndl + 0.12) / 0.3, 0, 1)  # (a soft terminator)
    lit = ambient + (1 - ambient) * lam * soft
    # oceans and ice shine a little
    h_ = np.array([0, 0, 1.0])
    H = Lv + h_
    H /= np.linalg.norm(H)
    spec = np.clip(dx * H[0] + dy * H[1] + nz * H[2], 0, 1) ** 40
    blue = np.clip((col[..., 2] - col[..., 0]) * 3, 0, 1)
    out = col * lit[..., None] + spec[..., None] * (0.08 + 0.35 * blue[..., None]) * soft[..., None]
    # the atmosphere: a rim of the printed glow's colour, brighter on the lit side
    fres = np.clip(1 - nz, 0, 1) ** 2.6
    out = out + rim[None, None, :] * (fres * (0.35 + 0.9 * np.clip(ndl + 0.3, 0, 1)))[..., None]
    halo = np.clip(1 - (d - 1) * R / (R * 0.06 + 1.5), 0, 1) * (d > 1)
    a = np.maximum(cov, halo * 0.55)
    out = out * cov[..., None] + rim[None, None, :] * (halo * 0.55 * (1 - cov))[..., None]
    return np.dstack([np.clip(out / np.maximum(a, 1e-4)[..., None], 0, 1), a])


def paste(dst, src, x, y):
    n = src.shape[0]
    x0, y0 = int(round(x - n / 2)), int(round(y - n / 2))
    sx0, sy0 = max(0, -x0), max(0, -y0)
    x0c, y0c = max(0, x0), max(0, y0)
    x1, y1 = min(dst.shape[1], x0 + n), min(dst.shape[0], y0 + n)
    if x1 <= x0c or y1 <= y0c:
        return
    s = src[sy0:sy0 + (y1 - y0c), sx0:sx0 + (x1 - x0c)]
    a = s[..., 3:4]
    dst[y0c:y1, x0c:x1] = dst[y0c:y1, x0c:x1] * (1 - a) + s[..., :3] * a


def descreen(img, sigma=1.05):
    """the scans show the print's dot screen (about 3 pixels apart): smoothed away before anything else"""
    out = img.copy()
    out[..., :3] = cv2.GaussianBlur(img[..., :3], (0, 0), sigma)
    return out


def classic_tile(tid):
    f = tile_file(tid)
    raw = np.asarray(Image.open(f).convert("RGBA")).astype(np.float32) / 255
    img = descreen(raw)
    planets = planets_of(tid)
    radii = [planet_radius(img, cx, cy) for (_, _, cx, cy, _) in planets]
    big, alpha, mask = background(img, planets, radii, raw)
    out = big.copy()
    maps = []
    src = descreen(raw, 1.45)
    for i, ((key, name, cx, cy, kind), r) in enumerate(zip(planets, radii)):
        alb = surface_map(src, cx, cy, r, 1000 + i + int(sum(map(ord, key))))
        rim = rim_colour(img, cx, cy, r)
        pl = render(alb, r * SC * 1.01, rim)
        paste(out, pl, cx * SC, cy * SC)
        maps.append((key, name, alb, rim, r))
    return raw, out, alpha, maps, mask


def to8(a):
    return (np.clip(a, 0, 1) * 255 + 0.5).astype(np.uint8)


def rgba_im(rgb, a):
    im = Image.fromarray(to8(rgb)).convert("RGBA")
    im.putalpha(Image.fromarray(to8(a)))
    return im


DEFAULT = ["01", "18", "25", "26", "38", "30", "36", "27", "28", "19", "20", "24", "64", "65", "66", "67", "68", "69", "76",
           "04", "10", "41", "42", "43", "44"]


def sheet(prefix, ids):
    font = ImageFont.truetype("/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf", 18)
    small = ImageFont.truetype("/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf", 15)
    big = ImageFont.truetype("/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf", 30)
    done = []
    gallery = []
    for tid in ids:
        if not tile_file(tid):
            print("no tile", tid)
            continue
        img, out, alpha, maps, mask = classic_tile(tid)
        done.append((tid, img, out, alpha))
        gallery += maps
        print("tile", tid, [m[0] for m in maps], flush=True)
    # sheet 1: the printed tile and the Classic tile side by side
    OW, CW = 300, 600
    OH, CH = int(OW * 299 / 345), int(CW * 299 / 345)
    pairs = 2
    rows = (len(done) + pairs - 1) // pairs
    Wd = pairs * (OW + CW + 70) + 30
    Hd = 110 + rows * (CH + 40) + 60
    cv = Image.new("RGB", (Wd, Hd), (12, 14, 22))
    dr = ImageDraw.Draw(cv)
    dr.text((30, 24), "CLASSIC tileset - draft: the printed tiles (left) and the Classic tiles (right)", fill=(235, 238, 245), font=big)
    dr.text((30, 66), "Backgrounds from the real tiles, scaled up 3x, printed numbers / names / icons taken out (the game draws its own), stars "
            "sharp again. Planets: our 3D renders made from each printed planet (the game turns them).", fill=(170, 180, 200), font=small)
    for i, (tid, img, out, alpha) in enumerate(done):
        x = 30 + (i % pairs) * (OW + CW + 70)
        y = 110 + (i // pairs) * (CH + 40)
        o = Image.fromarray(to8(img[..., :3])).convert("RGBA")
        o.putalpha(Image.fromarray(to8(img[..., 3])))
        o = o.resize((OW, OH), Image.LANCZOS)
        cv.paste(o, (x, y + (CH - OH) // 2), o)
        c = rgba_im(out, alpha).resize((CW, CH), Image.LANCZOS)
        cv.paste(c, (x + OW + 20, y), c)
        dr.text((x, y + CH + 6), "tile %s" % tid, fill=(150, 160, 180), font=small)
    cv.save(prefix + "_tiles.png")
    print("wrote", prefix + "_tiles.png")
    # sheet 2: planets close up, and one tile at full size
    pick = [d for d in done if d[0] == "69"] or done[:1]  # (one tile at full size)
    tid, img, out, alpha = pick[0]
    full = rgba_im(out, alpha)
    PR = 150
    cols = 6
    picks = gallery[:18]
    prow = (len(picks) + cols - 1) // cols
    Wd2 = max(full.width + 60, cols * (2 * PR + 40) + 40)
    Hd2 = 100 + full.height + 60 + prow * (2 * PR + 60) + 40
    cv2_ = Image.new("RGB", (Wd2, Hd2), (12, 14, 22))
    dr = ImageDraw.Draw(cv2_)
    dr.text((30, 24), "CLASSIC tileset - draft: a tile at full size (4K), and the planets close up", fill=(235, 238, 245), font=big)
    dr.text((30, 66), "Each planet: a surface map from the printed planet (far side mirrored and turned), fine detail added, lit as a "
            "sphere; the atmosphere in the printed glow's colour.", fill=(170, 180, 200), font=small)
    cv2_.paste(full, (30, 100), full)
    y = 100 + full.height + 40
    for i, (key, name, alb, rim, r) in enumerate(picks):
        x = 40 + (i % cols) * (2 * PR + 40)
        yy = y + (i // cols) * (2 * PR + 60)
        im = render(alb, PR, rim, rot=0.0)
        pim = rgba_im(im[..., :3], im[..., 3])
        cv2_.paste(pim, (x, yy), pim)
        dr.text((x + 10, yy + 2 * PR + 10), name, fill=(200, 208, 225), font=font)
    cv2_.save(prefix + "_planets.png")
    print("wrote", prefix + "_planets.png")


if __name__ == "__main__":
    if len(sys.argv) >= 3 and sys.argv[1] == "--sheet":
        sheet(sys.argv[2], sys.argv[3:] or DEFAULT)
    else:
        print(__doc__)
