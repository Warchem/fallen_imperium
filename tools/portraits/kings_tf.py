"""Twilight's Fall: the eight Mahact kings' faction pictures for the Twilight's Fall faction draft (owner 2026-11-26 11:56:
"these will be displayed when the player is choosing their faction in the twilight fall draft. They will all be side-by-side
each other, highlighted and animated when the mouse hovers over one of the portraits").

The art rule (owner 2026-11-21 + Matt / Asmodee 2026-11-26): the official Mahact pictures are REFERENCE ONLY - never copied,
traced or filtered. Every king is drawn here IN CODE with the portrait kit (pix.py) as our own hi-def Retrowave pixel art: own
poses, own backdrops, the kings' colours and crests kept so a player knows them. Animated like the Blue Reverie unlock pictures
and the monument pictures: N_FRAMES x FRAME_MS, a seamless loop (every motion periodic over the loop).

Size: ART_W x ART_H (tall cards, eight side by side). Each picture is reduced to its own palette (<= 128 colours over all its
frames) for the strip.

Usage: python3 kings_tf.py OUTDIR [key,key,...]
Out:   OUTDIR/<key>_strip.png (1x, N_FRAMES frames side by side), OUTDIR/<key>.gif (2x), OUTDIR/sheet.png (all, frames 0 and
       N/2 at 2x), OUTDIR/draft_mock.png (the eight side by side as the draft might show them, one hovered)
"""
import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import numpy as np  # noqa: E402
from PIL import Image, ImageDraw  # noqa: E402
from scipy import ndimage  # noqa: E402

from pix import Portrait, ramp, hexrgb, mix, bezier, ribbon  # noqa: E402

ART_W, ART_H = 120, 224
N_FRAMES, FRAME_MS = 64, 100
TAU = 2.0 * math.pi
B4 = np.array([[0, 8, 2, 10], [12, 4, 14, 6], [3, 11, 1, 9], [15, 7, 13, 5]], float) / 16.0
YY, XX = np.mgrid[0:ART_H, 0:ART_W]
BAY = B4[YY % 4, XX % 4]


# ------------------------------------------------------------------ motion (t = 0..1 over the loop; integer cycles = seamless)
def wv(t, c=1, ph=0.0):
    return math.sin(TAU * (t * c + ph))


def iw(t, amp, c=1, ph=0.0):
    """whole-pixel sway"""
    return int(round(amp * wv(t, c, ph)))


def pl(t, c=1, ph=0.0):
    """0..1 pulse"""
    return 0.5 + 0.5 * wv(t, c, ph)


def rise(t, c=2, ph=0.0, amp=1):
    """breathing: 0 at rest, -amp at the top"""
    return -int(round(amp * (0.5 - 0.5 * math.cos(TAU * (t * c + ph)))))


def col3(c):
    return np.array(hexrgb(c) if isinstance(c, str) else c, float)


# ------------------------------------------------------------------ value noise that tiles (for nebulae, mist, flesh)
_RNG = np.random.default_rng(91)
_LAT = _RNG.random((64, 64))


def noise(x, y):
    xi, yi = np.floor(x).astype(int), np.floor(y).astype(int)
    xf, yf = x - xi, y - yi
    xf, yf = xf * xf * (3 - 2 * xf), yf * yf * (3 - 2 * yf)

    def g(i, j):
        return _LAT[(yi + j) % 64, (xi + i) % 64]
    return (g(0, 0) * (1 - xf) + g(1, 0) * xf) * (1 - yf) + (g(0, 1) * (1 - xf) + g(1, 1) * xf) * yf


def fbm(x, y, oct_=3):
    v, a, s = 0.0, 0.5, 1.0
    for _ in range(oct_):
        v = v + a * noise(x * s, y * s)
        a *= 0.5
        s *= 2.0
    return v / (1 - 0.5 ** oct_)


# ------------------------------------------------------------------ backgrounds (float H x W x 3, dithered steps)
def stops_at(stops, u):
    u = np.clip(u, 0, 1)
    out = np.zeros(u.shape + (3,))
    for (u0, c0), (u1, c1) in zip(stops[:-1], stops[1:]):
        m = (u >= u0) & (u <= u1)
        k = ((u - u0) / max(u1 - u0, 1e-6))[..., None]
        out[m] = (col3(c0) + (col3(c1) - col3(c0)) * k)[m]
    return out


def vgrad(stops, steps=12):
    u = YY / (ART_H - 1)
    uq = np.floor(u * steps + BAY) / steps
    return stops_at(stops, uq)


def glow_bg(bg, cx, cy, r, col, amt=1.0, steps=6, power=1.4, ry=None):
    ry = r if ry is None else ry
    d = np.sqrt(((XX + 0.5 - cx) / r) ** 2 + ((YY + 0.5 - cy) / ry) ** 2)
    k = np.clip(1 - d, 0, 1) ** power
    kq = np.clip(np.floor(k * steps + BAY) / steps, 0, 1)[..., None] * amt
    return bg * (1 - kq) + col3(col) * kq


def blend_k(bg, k, col, steps=5):
    """blend col over bg by k (0..1 array), dithered into steps"""
    kq = np.clip(np.floor(k * steps + BAY) / steps, 0, 1)[..., None]
    return bg * (1 - kq) + col3(col) * kq


def put(img, x, y, col, a=1.0):
    x, y = int(round(x)), int(round(y))
    if 0 <= x < ART_W and 0 <= y < ART_H:
        img[y, x] = img[y, x] * (1 - a) + col3(col) * a


def twinkles(img, seed, n, t, col, box=(0, 0, ART_W, ART_H), keep=None, big=0.15):
    """stars that twinkle (integer cycles)"""
    rng = np.random.RandomState(seed)
    for _ in range(n):
        x, y = rng.randint(box[0], box[2]), rng.randint(box[1], box[3])
        ph, c = rng.uniform(0, 1), rng.randint(1, 4)
        isbig = rng.uniform() < big
        if keep is not None and keep[min(y, ART_H - 1), min(x, ART_W - 1)]:
            continue
        k = pl(t, c, ph)
        if k > 0.2:
            put(img, x, y, col, 0.3 + 0.7 * k)
            if isbig and k > 0.6:
                for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)):
                    put(img, x + dx, y + dy, col, 0.45 * (k - 0.5) * 2)


# ------------------------------------------------------------------ the figure canvas
class King(Portrait):
    def __init__(self):
        super().__init__(ART_W, ART_H)
        self.metal = np.zeros((ART_H, ART_W), bool)  # gold / trim the light sweep runs over

    def fm(self, mask, rp, metal=False, **kw):
        m = self.fill(mask, rp, **kw)
        if metal:
            self.metal |= m
        return m

    def framed(self, pts, frame, panel, inset=2, r=3.0, depth=3.0, bias=0.0, pbias=0.05, texture=0.0, mask=None,
               tilt=(0.0, 0.0), bevel=True, pr=9.0, pdepth=1.2, engrave=None):
        """an armour plate: a gold (frame) border round a coloured (panel) face - the Mahact plate look. The face is a near
        flat facet turned by `tilt` (negative = toward the light at the upper left), with a bright bevel on its lit edges"""
        m = self.poly(pts) if mask is None else mask
        if not m.any():
            return m
        self.fill(m, frame, radius=r, depth=depth, bias=bias)
        self.metal |= m
        inner = ndimage.binary_erosion(m, iterations=inset)
        if inner.any():
            self.fill(inner, panel, radius=pr, depth=pdepth, bias=bias + pbias, texture=texture, tilt=tilt, edge=False)
            self.metal &= ~inner
            if bevel:
                up = np.zeros_like(inner)
                up[1:, :] = ~inner[:-1, :]
                lf = np.zeros_like(inner)
                lf[:, 1:] = ~inner[:, :-1]
                dn = np.zeros_like(inner)
                dn[:-1, :] = ~inner[1:, :]
                rt = np.zeros_like(inner)
                rt[:, :-1] = ~inner[:, 1:]
                hi = inner & (up | lf) & ~(dn | rt)
                lo = inner & (dn | rt) & ~(up | lf)
                self.rgb[hi] = panel[min(4, len(panel) - 1)]
                self.rgb[lo] = panel[1]
            # an engraved trim line inside big panels (the Mahact inlay)
            if engrave is None:
                engrave = inner.sum() > 160
            if engrave:
                core = ndimage.binary_erosion(inner, iterations=3)
                if core.sum() > 20:
                    line = core & ~ndimage.binary_erosion(core)
                    self.rgb[line] = frame[2]
                    self.metal |= line
        return m

    def ribs(self, x0, x1, y0, y1, step, col_hi, col_lo):
        for y in range(y0, y1, step):
            self.stroke([(x0, y), (x1, y)], col_lo)
            self.stroke([(x0 + 1, y + 1), (x1 - 1, y + 1)], col_hi)


def blade(bx, by, ang, L, w0, w1=None, skew=0.0, cut=0.35):
    """a crest blade / fin: from a base centre (bx, by) along angle ang (degrees, 0 = up, + = toward the viewer's right),
    length L, width w0 at the base, w1 near the tip, the tip cut on a slant"""
    w1 = w0 * 0.6 if w1 is None else w1
    a = math.radians(ang)
    ux, uy = math.sin(a), -math.cos(a)   # along
    nx, ny = -uy, ux                      # across
    p0 = (bx - nx * w0 / 2, by - ny * w0 / 2)
    p1 = (bx + nx * w0 / 2, by + ny * w0 / 2)
    tx, ty = bx + ux * L, by + uy * L
    q1 = (tx + nx * w1 / 2 + ux * skew, ty + ny * w1 / 2 + uy * skew)
    q0 = (tx - nx * w1 / 2 - ux * L * cut * 0.25, ty - ny * w1 / 2 - uy * L * cut * 0.25)
    tip = (tx + ux * L * 0.08 + nx * w1 * 0.1, ty + uy * L * 0.08 + ny * w1 * 0.1)
    return [p0, p1, q1, tip, q0]


def chisel(bx, by, ang, L, w, slant=0.9, taper=0.0, side=1):
    """a long crest plate with parallel sides and a chisel (slanted) tip: base centre (bx, by), angle (0 = up, + = right),
    length L to the long corner, width w; `side` picks which corner is the long one"""
    a = math.radians(ang)
    ux, uy = math.sin(a), -math.cos(a)
    nx, ny = -uy, ux
    p0 = (bx - nx * w / 2, by - ny * w / 2)
    p1 = (bx + nx * w / 2, by + ny * w / 2)
    wt = w * (1 - taper)
    long_, short_ = (L, L - w * slant) if side > 0 else (L - w * slant, L)
    q1 = (bx + nx * wt / 2 + ux * long_, by + ny * wt / 2 + uy * long_)
    q0 = (bx - nx * wt / 2 + ux * short_, by - ny * wt / 2 + uy * short_)
    return [p0, p1, q1, q0]


def void_face(p, mask, t, dots, glow, seed=1, n=12, neb=None, cx=None, cy=None, spread=(0.42, 0.32), drift=1.0):
    """the Mahact face: a cosmic void - deep dark space, a faint nebula drifting inside, a cluster of lights that twinkle"""
    if not mask.any():
        return
    ys, xs = np.nonzero(mask)
    cx = xs.mean() if cx is None else cx
    cy = ys.mean() if cy is None else cy
    rx, ry = (xs.max() - xs.min()) / 2 + 0.5, (ys.max() - ys.min()) / 2 + 0.5
    a = TAU * t
    n_ = fbm(XX / 5.0 + 3 * math.cos(a) * drift, YY / 5.0 + 3 * math.sin(a) * drift, 3)
    dist = ndimage.distance_transform_edt(np.pad(mask, 1))[1:-1, 1:-1]
    depth = np.clip(dist / max(dist.max(), 1), 0, 1)
    base = np.array((4, 4, 12), float)
    nc = col3(neb if neb is not None else glow)
    k = np.clip((n_ - 0.45) * 2.2, 0, 1) * (0.25 + 0.45 * depth)
    kq = np.floor(k * 4 + BAY) / 4 * 0.55
    col = base + (nc * 0.5 - base) * kq[..., None]
    p.rgb[mask] = col[mask].astype(np.uint8)
    p.a |= mask
    rng = np.random.RandomState(seed)
    inner = ndimage.binary_erosion(mask, iterations=2)
    placed = 0
    tries = 0
    gc, dc = col3(glow), col3(dots)
    while placed < n and tries < 400:
        tries += 1
        x = int(round(cx + rng.normal(0, rx * spread[0])))
        y = int(round(cy - ry * 0.08 + rng.normal(0, ry * spread[1])))
        if not (0 <= x < ART_W and 0 <= y < ART_H) or not inner[y, x]:
            continue
        ph, c = rng.uniform(0, 1), rng.randint(1, 3)
        k = pl(t, c, ph)
        p.rgb[y, x] = (gc * 0.45 + (dc - gc * 0.45) * k).astype(np.uint8)
        if placed < 3:  # the brightest few have a halo
            for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)):
                if inner[y + dy, x + dx]:
                    p.rgb[y + dy, x + dx] = (p.rgb[y + dy, x + dx] * (1 - 0.5 * k) + gc * 0.5 * k).astype(np.uint8)
        placed += 1


def sweep(p, t, col, start=0.0, span=0.35, width=3.0, angle=0.9, amount=0.55, mask=None):
    """a band of light crossing the gold once per loop"""
    s = (t - start) % 1.0
    if s > span:
        return
    s /= span
    m = p.metal if mask is None else mask
    proj = XX * math.cos(angle) + YY * math.sin(angle)
    lo, hi = proj.min() - 3 * width, proj.max() + 3 * width
    c = lo + (hi - lo) * s
    k = np.exp(-((proj - c) ** 2) / (2 * width * width)) * m
    hit = k > 0.2
    cc = col3(col)
    p.rgb[hit] = (p.rgb[hit] * (1 - k[hit, None] * amount) + cc * k[hit, None] * amount).astype(np.uint8)


def helm(p, t, cx, cy, frame, shell, cheek, brow=None, w=16, top=32, chin=31, void=(6.5, 16), dots=(255, 255, 255),
         glow=(200, 200, 255), neb=None, seed=1, ndots=12, cheek_w=None, tl=0.0):
    """the Mahact helm, faceted: a pointed-arch shell, two cheek plates closing to a narrow chin, a brow chevron, the void.
    (cx, cy) = the void's centre; w = half width; top = how far the arch rises above the void's centre; tl tips the light"""
    cw = w + 2 if cheek_w is None else cheek_w
    shell_pts = [(cx - w + 1, cy + 22), (cx - w - 1, cy + 2), (cx - w + 1, cy - 12), (cx - w + 6, cy - 24), (cx, cy - top),
                 (cx + w - 6, cy - 24), (cx + w - 1, cy - 12), (cx + w + 1, cy + 2), (cx + w - 1, cy + 22), (cx + 7, cy + chin),
                 (cx - 7, cy + chin)]
    p.framed(shell_pts, frame, shell, inset=2, r=6, depth=5, tilt=(-0.06 + tl, -0.12), pr=10, pdepth=2.5, engrave=False)
    for side in (-1, 1):
        pts = [(cx + side * cw, cy - 8), (cx + side * 9, cy - 16), (cx + side * 5, cy + 14), (cx, cy + chin + 2),
               (cx + side * 11, cy + chin - 5), (cx + side * (cw - 1), cy + 12)]
        p.framed(pts, frame, cheek, inset=2, r=2.5, depth=2.5, tilt=(side * 0.24 + tl, 0.0), bias=-0.04 if side > 0 else 0.03,
                 engrave=False)
    p.framed([(cx - 9, cy - 20), (cx, cy - 28), (cx + 9, cy - 20), (cx + 5, cy - 16), (cx, cy - 21), (cx - 5, cy - 16)], frame,
             brow if brow is not None else cheek, inset=1, r=2, depth=2, tilt=(tl, -0.45), engrave=False)
    rx, ry = void
    vm = (p.ellipse(cx, cy, rx, ry) & (p.yy < cy + ry * 0.75 + p.dy)) | p.poly([(cx - rx + 1, cy + ry * 0.6), (cx + rx - 1, cy + ry * 0.6),
                                                                              (cx, cy + ry * 1.5)])
    rimm = ndimage.binary_dilation(vm, iterations=1) & ~vm
    p.rgb[rimm] = frame[0]
    p.a |= rimm
    void_face(p, vm, t, dots, glow, seed=seed, n=ndots, neb=neb)
    return vm


def beam(img, fig, t, x, y0, y1, col, width=6.0, amt=0.4, c=2):
    """a soft column of light from y0 up to y1 (behind the figure)"""
    k = np.exp(-((XX + 0.5 - x) / width) ** 2) * np.clip((YY - y1) / float(max(1, y0 - y1)), 0, 1) * (YY <= y0)
    k = k * amt * (0.75 + 0.25 * pl(t, c))
    k[fig] = 0
    return blend_k(img, k, col, steps=5)


def finish(p, bg, back=None, back_r=5.0, back_amt=0.6, rim=None, rim2=None, rim_amt=0.45, rim2_amt=0.25, outline='#07060d',
           fade=None):
    """rim lights, the outline, then the figure over its background with a soft neon backlight round the silhouette.
    fade = (colour, amount, y0, x_weight): the figure sinks into that colour toward the bottom (and the right), dithered"""
    if fade:
        fc, famt, fy0, fxw = fade
        k = np.clip((YY - fy0) / float(ART_H - fy0), 0, 1) ** 1.3 * famt + np.clip((XX - 60) / 60.0, 0, 1) * fxw
        kq = np.clip(np.floor(np.clip(k, 0, 1) * 6 + BAY) / 6, 0, 1)[..., None]
        m = p.a
        p.rgb[m] = (p.rgb.astype(float) * (1 - kq) + col3(fc) * kq)[m].astype(np.uint8)
    if rim:
        p.rim(rim, side=1, amount=rim_amt)
    if rim2:
        p.rim(rim2, side=-1, amount=rim2_amt)
    p.outline(outline)
    fig = p.a.copy()
    out = bg.astype(float).copy()
    if back:
        g = ndimage.gaussian_filter(fig.astype(float), back_r) * 1.8
        g = np.clip(g, 0, 1) * (~fig)
        out = blend_k(out, g * back_amt, back, steps=4)
    out[fig] = p.rgb[fig]
    return out, fig


# ------------------------------------------------------------------ shared Mahact parts
def neck(p, x0, x1, y0, y1, dark, ring=None):
    """the dark ribbed neck"""
    p.fm(p.poly([(x0, y0), (x1, y0), (x1 + 2, y1), (x0 - 2, y1)]), dark, radius=4, depth=3)
    for y in range(y0 + 2, y1, 3):
        p.stroke([(x0 - 1 + (y - y0) * 2 // max(1, y1 - y0), y), (x1 + 1 - (y - y0) * 2 // max(1, y1 - y0), y)], dark[0])
        p.stroke([(x0 + 1, y + 1), (x1 - 1, y + 1)], ring if ring else dark[3])


# ================================================================== the kings
def columns(bg, t, xs, col_lo, col_hi, w=14, steps=6):
    """fluted gold columns in the background (cylinders, dithered)"""
    for x0 in xs:
        for i in range(w):
            x = x0 + i
            if not 0 <= x < ART_W:
                continue
            u = (i + 0.5) / w
            k = math.sin(u * math.pi) ** 0.8 * (1 - 0.55 * u)   # lit from the left
            if i % 4 == 3:
                k *= 0.55                                        # the flutes
            kk = np.floor(k * steps + BAY[:, x]) / steps
            c = col3(col_lo) + (col3(col_hi) - col3(col_lo)) * kk[:, None]
            bg[:, x] = bg[:, x] * 0.1 + c * 0.9
    return bg


def rays(bg, t, x0, y0, angs, col, amt=0.22, width=0.07, c=1):
    """soft shafts of light from (x0, y0), breathing in strength"""
    a = np.arctan2(XX + 0.5 - x0, YY + 0.5 - y0)
    k = np.zeros((ART_H, ART_W))
    for i, ang in enumerate(angs):
        d = np.angle(np.exp(1j * (a - math.radians(ang))))
        k = np.maximum(k, np.exp(-(d / width) ** 2) * (0.6 + 0.4 * pl(t, c, i * 0.37)))
    fall = np.clip(1 - np.hypot(XX - x0, YY - y0) / 260.0, 0, 1)
    return blend_k(bg, k * fall * amt, col, steps=4)


def avarice_rex(t):
    """AVARICE REX - the gold king. Gold-framed silver plates, a fan of crest blades swept up to the LEFT (the reference
    sweeps right), a green-lit void, a yellow silk mantle at the throat; a sceptre crowned with a coin in his right hand.
    Behind him a vault of gold: fluted columns, shafts of light, coins falling and turning. Moves: breathing, the head a beat
    behind, the void's lights twinkle, the gem pulses, a gleam runs over the gold, coins fall, the light shafts breathe."""
    gold = ramp('#dca43a', spread=0.85, hue_shift=0.07)
    silver = ramp('#9ca2b6', spread=0.6, hue_shift=0.12)
    silk = ramp('#f2c81c', spread=0.65)
    dark = ramp('#2c2834', spread=0.6)
    green = (150, 255, 90)
    # ---- the vault
    bg = vgrad([(0.0, (20, 8, 30)), (0.4, (78, 34, 44)), (0.75, (150, 86, 44)), (1.0, (190, 120, 50))], steps=16)
    bg = columns(bg, t, (2, 104), (40, 18, 30), (214, 150, 66), w=14)
    bg = glow_bg(bg, 60, 58, 64, (255, 206, 110), amt=0.5, steps=8)
    bg = rays(bg, t, 30, -30, (-8, 6, 20, 34), (255, 236, 170), amt=0.3, width=0.06)
    rng = np.random.RandomState(4)
    coins = [(rng.uniform(4, ART_W - 4), rng.uniform(0, 1), rng.randint(1, 3), rng.uniform(0, 1)) for _ in range(18)]
    for x0, ph, c, fl in coins:
        u = (t * c + ph) % 1.0
        y = -6 + u * (ART_H + 12)
        x = x0 + 2 * math.sin(TAU * (u * 2 + fl))
        w = abs(math.cos(TAU * (t * 4 + fl)))
        hw = 0 if w < 0.3 else 1
        for dx in range(-hw, hw + 1):
            for dy in (-1, 0, 1):
                put(bg, x + dx, y + dy, (200, 140, 50) if (abs(dx) == hw and hw > 0) else (255, 214, 96), 0.8)
        put(bg, x, y - 1, (255, 250, 214), 0.9 if w > 0.75 else 0.4)
    twinkles(bg, 21, 40, t, (255, 236, 170), box=(0, 0, ART_W, 150))

    p = King()
    by, hy = rise(t, 2), rise(t, 2, -0.08)
    with p.at(0, by):
        # the arms under the pauldrons
        for side in (-1, 1):
            def X(x):
                return x if side < 0 else ART_W - x
            if side < 0:
                p.framed([(X(10), 228), (X(8), 160), (X(24), 150), (X(34), 158), (X(32), 228)], gold, silver, inset=2,
                         r=3, depth=3, tilt=(0.1, 0.2), bias=-0.05)
        # ---- the torso under the plates
        p.fm(p.poly([(26, 124), (34, 108), (86, 108), (94, 124), (90, 166), (84, 228), (36, 228), (30, 166)]), gold, metal=True,
             radius=8, depth=5)
        # pectorals: big chevron plates, the left one facing the light
        p.framed([(30, 122), (54, 116), (58, 120), (58, 150), (42, 160), (30, 150)], gold, silver, inset=2, r=3,
                 tilt=(-0.18, -0.12))
        p.framed([(90, 122), (66, 116), (62, 120), (62, 150), (78, 160), (90, 150)], gold, silver, inset=2, r=3,
                 tilt=(0.22, 0.05), bias=-0.04)
        # the abdomen: chevron bands narrowing to the waist
        for k_, y_ in enumerate((160, 178, 196)):
            xin = 33 + k_ * 3
            p.framed([(xin, y_), (60, y_ + 7), (120 - xin, y_), (120 - xin - 1, y_ + 13), (60, y_ + 20), (xin + 1, y_ + 13)],
                     gold, silver, inset=2, r=3, tilt=(-0.08 + 0.04 * k_, 0.05 + 0.05 * k_))
        p.framed([(42, 214), (60, 220), (78, 214), (80, 228), (40, 228)], gold, silver, inset=2, r=3, tilt=(0.1, 0.3))
        # the keel and its green studs
        p.stroke([(60, 120), (60, 158)], gold[4])
        p.stroke([(61, 121), (61, 157)], gold[1])
        for y_ in (126, 146):
            p.fm(p.ellipse(60.5, y_, 2.4, 2.4), ramp((60, 200, 70), spread=0.6), radius=1.5, depth=1.5)
            p.px(59, y_ - 1, (220, 255, 190))
        # ---- the pauldrons: three stacked plates each, the top one flaring up at the outer edge
        for side in (-1, 1):
            def X(x):
                return x if side < 0 else ART_W - x
            tl = (-0.15, -0.1) if side < 0 else (0.22, 0.0)
            b = 0.04 if side < 0 else -0.08
            p.framed([(X(6), 164), (X(4), 148), (X(24), 142), (X(40), 136), (X(40), 152), (X(24), 166)], gold, silver,
                     inset=2, r=3, tilt=(tl[0], 0.25), bias=b)
            p.framed([(X(4), 150), (X(2), 126), (X(12), 108), (X(32), 102), (X(46), 110), (X(42), 136), (X(22), 152)], gold,
                     silver, inset=2, r=3.5, tilt=tl, bias=b)
            p.framed([(X(0), 118), (X(4), 96), (X(10), 82), (X(16), 92), (X(36), 98), (X(30), 110), (X(10), 120)], gold, silver,
                     inset=2, r=3, tilt=(tl[0], -0.35), bias=b + 0.04)
        # ---- the gorget over the silk
        p.fm(p.poly([(38, 110), (46, 98), (60, 102), (74, 98), (82, 110), (70, 116), (60, 112), (50, 116)]), silk, radius=4,
             depth=3, texture=0.06)
        for pts in ([(45, 101), (49, 113)], [(75, 101), (71, 113)], [(57, 104), (58, 110)]):
            p.stroke(pts, silk[1])
        p.framed([(36, 112), (48, 106), (60, 112), (72, 106), (84, 112), (80, 120), (60, 122), (40, 120)], gold, silver, inset=2,
                 r=3, tilt=(-0.1, -0.3))
    with p.at(0, hy):
        neck(p, 52, 68, 84, 106, dark)
        # ---- the crest: broad chisel plates swept up to the left, layered back to front, the tallest in front
        crest = [(47, 70, -62, 30, 11), (48, 60, -50, 38, 12), (50, 50, -37, 46, 12), (54, 42, -24, 50, 12),
                 (60, 37, -11, 50, 12), (66, 36, 2, 40, 11)]
        for k_, (bx, by_, ang, L, w) in enumerate(crest):
            sw = iw(t, 1, 1, 0.15 * k_) if k_ in (1, 3) else 0
            p.framed(chisel(bx + sw, by_, ang, L, w, slant=1.1, taper=0.15, side=-1), gold, silver, inset=2, r=2.5, depth=2.5,
                     bias=0.08 - 0.02 * k_, tilt=(-0.15 + 0.05 * k_, -0.12), engrave=False)
        # right side fins: short, low
        for k_, (bx, by_, ang, L, w) in enumerate(((75, 56, 48, 18, 9), (76, 68, 66, 15, 8))):
            p.framed(chisel(bx, by_, ang, L, w, slant=1.0, side=1), gold, silver, inset=2, r=2, depth=2, bias=-0.1,
                     tilt=(0.25, 0.0), engrave=False)
        # ---- the helm: a tall shell round the void
        shell = [(46, 88), (43, 68), (44, 52), (49, 40), (56, 34), (64, 34), (71, 40), (76, 52), (77, 68), (74, 88), (66, 98),
                 (54, 98)]
        p.framed(shell, gold, silver, inset=2, r=6, depth=5, tilt=(-0.1, -0.1), pr=10, pdepth=2.5)
        # cheek guards: angled plates that close to a pointed jaw
        p.framed([(43, 60), (51, 54), (56, 84), (60, 100), (50, 94), (44, 80)], gold, silver, inset=2, r=2.5, depth=2.5,
                 tilt=(-0.22, -0.05), bias=0.03)
        p.framed([(77, 60), (69, 54), (64, 84), (60, 100), (70, 94), (76, 80)], gold, silver, inset=2, r=2.5, depth=2.5,
                 tilt=(0.28, 0.05), bias=-0.05)
        # brow plate
        p.framed([(49, 46), (60, 38), (71, 46), (67, 50), (60, 46), (53, 50)], gold, silver, inset=1, r=2, depth=2,
                 tilt=(-0.2, -0.5))
        # ---- the void
        vm = (p.ellipse(60, 66, 6.5, 16) & (p.yy < 82 + p.dy)) | p.poly([(55, 76), (65, 76), (60, 90)])
        rimm = ndimage.binary_dilation(vm, iterations=1) & ~vm
        p.rgb[rimm] = gold[0]
        p.a |= rimm
        void_face(p, vm, t, (225, 255, 170), green, seed=11, n=14)
    with p.at(0, by):
        # ---- the sceptre in his right hand (the viewer's right): a staff crowned with a coin
        sx = 101
        p.fm(p.poly([(sx - 1, 228), (sx + 2, 228), (sx + 2, 48), (sx - 1, 48)]), gold, metal=True, radius=1.5, depth=1.5,
             bias=0.1)
        p.stroke([(sx, 226), (sx, 50)], gold[4])
        for y_ in (74, 104, 136):
            p.fm(p.poly([(sx - 3, y_), (sx + 4, y_), (sx + 3, y_ + 4), (sx - 2, y_ + 4)]), gold, metal=True, radius=1.5,
                 depth=1.5)
        p.fm(p.ellipse(sx + 0.5, 36, 10, 10), gold, metal=True, radius=3, depth=3.5)
        p.fm(p.ellipse(sx + 0.5, 36, 6.5, 6.5), ramp('#a8701e', spread=0.65), radius=3, depth=2, bias=-0.08)
        for ang in range(0, 360, 30):
            a = math.radians(ang)
            p.stroke([(sx + 0.5 + 7.5 * math.cos(a), 36 + 7.5 * math.sin(a)), (sx + 0.5 + 9 * math.cos(a), 36 + 9 * math.sin(a))],
                     gold[4] if 100 < ang < 280 else gold[1])
        for dx in (-5, 0, 5):
            p.stroke([(sx + 0.5 + dx * 0.6, 27), (sx + 0.5 + dx * 1.1, 19)], gold[3])
            p.px(int(round(sx + 0.5 + dx * 1.1)), 18, gold[4])
        g = pl(t, 2, 0.1)
        p.fm(p.ellipse(sx + 0.5, 36, 3.2, 3.2), ramp(mix((40, 140, 50), green, g), spread=0.7), radius=1.6, depth=1.6, bias=0.15)
        p.glow(sx, 35, (240, 255, 220), mix((90, 200, 80), green, g), r=1, strength=0.6 + 0.4 * g)
        # the forearm and the gauntlet gripping it
        p.framed([(90, 176), (84, 146), (92, 132), (106, 136), (112, 160), (108, 172)], gold, silver, inset=2, r=3, depth=3,
                 tilt=(0.2, 0.0), bias=-0.04)
        p.framed([(92, 174), (96, 166), (109, 166), (111, 174), (109, 186), (95, 186)], gold, silver, inset=1, r=3, depth=3,
                 tilt=(0.2, -0.2))
        for y_ in (171, 176, 181):
            p.stroke([(96, y_), (108, y_)], gold[1])
    sweep(p, t, (255, 250, 222), start=0.12, span=0.42, width=3.5, angle=0.8, amount=0.65)
    out, fig = finish(p, bg, back=(255, 120, 220), back_r=4.0, back_amt=0.5, rim=(255, 100, 210), rim2=(255, 232, 160),
                      fade=((40, 14, 52), 0.55, 120, 0.12))
    # a few coins tumbling past in front
    for i, (x0, ph, c, fl) in enumerate(coins[:3]):
        u = (t + i / 3.0) % 1.0
        y = -6 + u * (ART_H + 12)
        x = (x0 * 1.7 + 29 * i) % ART_W
        w = abs(math.cos(TAU * (t * 3 + fl)))
        hw = 1 if w < 0.5 else 2
        for dx in range(-hw, hw + 1):
            for dy in (-2, -1, 0, 1, 2):
                if abs(dy) == 2 and abs(dx) == hw:
                    continue
                put(out, x + dx, y + dy, (255, 212, 84) if abs(dx) < hw else (186, 124, 40))
        put(out, x - 1, y - 1, (255, 255, 232))
    return out


def nebula(t, lo, mid, hi, scale=16.0, steps=9, drift=2.0, warp=0.8, seed=0.0, bias=0.0):
    """a drifting nebula: fbm clouds from lo (dark) through mid to hi, dithered; drifts round a small circle per loop"""
    a = TAU * t
    x = XX / scale + drift * math.cos(a) + seed
    y = YY / scale + drift * math.sin(a) + seed * 0.7
    w = fbm(x * 0.5 + 7, y * 0.5 + 3, 2)
    n = fbm(x + warp * w, y - warp * w, 4)
    k = np.clip((n - 0.3) * 1.9 + bias, 0, 1)
    kq = np.clip(np.floor(k * steps + BAY) / steps, 0, 1)
    return stops_at([(0.0, lo), (0.55, mid), (1.0, hi)], kq)


def el_nen_janovet(t):
    """EL'NEN JANOVET - the floating king: magenta plates in gold frames, and no neck at all - his crowned helm floats above
    an empty collar that pours out light, in a pink nebula. Our pose: a crown of three diamond plates (the reference's crest
    is one fan), the shoulders layered and flaring. Moves: the helm bobs on its own slow rhythm, a column of light and motes
    rise from the collar into it, the nebula drifts, stars twinkle, the body breathes, a gleam crosses the gold."""
    gold = ramp('#e0aa40', spread=0.8, hue_shift=0.07)
    mag = ramp('#b8308e', spread=0.6, hue_shift=0.1)
    pale = ramp('#ec82c6', spread=0.5, hue_shift=0.08)
    dark = ramp('#2a1c30', spread=0.6)
    lightc = (255, 214, 246)
    # ---- the nebula
    bg = nebula(t, (22, 8, 42), (116, 34, 124), (246, 150, 226), scale=15.0, drift=1.6)
    bg = glow_bg(bg, 60, 112, 56, (255, 196, 244), amt=0.7, steps=8, power=1.7, ry=60)
    twinkles(bg, 33, 70, t, (255, 236, 255), big=0.2)
    p = King()
    by = rise(t, 2)
    hb = iw(t, 2, 1, 0.0)            # the helm's bob
    with p.at(0, by):
        # ---- the pauldrons: layered, the top plate flaring into a tall point
        for side in (-1, 1):
            def X(x):
                return x if side < 0 else ART_W - x
            tl = (-0.15, -0.1) if side < 0 else (0.22, 0.0)
            b = 0.04 if side < 0 else -0.08
            p.framed([(X(6), 190), (X(4), 172), (X(24), 166), (X(40), 160), (X(40), 176), (X(24), 192)], gold, mag,
                     inset=2, r=3, tilt=(tl[0], 0.25), bias=b)
            p.framed([(X(4), 174), (X(2), 150), (X(12), 132), (X(32), 128), (X(46), 136), (X(42), 160), (X(22), 176)], gold,
                     mag, inset=3, r=3.5, tilt=tl, bias=b)
            p.framed([(X(2), 140), (X(6), 112), (X(12), 96), (X(18), 108), (X(34), 120), (X(28), 132), (X(10), 144)], gold, pale,
                     inset=2, r=3, tilt=(tl[0], -0.35), bias=b + 0.04, engrave=False)
        # ---- the torso: magenta under gold-framed panels
        p.fm(p.poly([(30, 150), (38, 134), (82, 134), (90, 150), (88, 192), (84, 228), (36, 228), (32, 192)]), mag, radius=8,
             depth=5)
        cxb, cyb = 60, 166
        spokes = [(-80, 26), (-55, 30), (-30, 32), (-8, 30), (8, 30), (30, 32), (55, 30), (80, 26)]
        for k_, (ang, L) in enumerate(spokes):
            a = math.radians(ang + 180)
            a1, a2 = a - 0.16, a + 0.16
            pts = [(cxb + 9 * math.sin(a1), cyb - 9 * math.cos(a1)), (cxb + L * math.sin(a1), cyb - L * math.cos(a1)),
                   (cxb + L * math.sin(a2), cyb - L * math.cos(a2)), (cxb + 9 * math.sin(a2), cyb - 9 * math.cos(a2))]
            p.framed(pts, gold, pale if k_ in (3, 4) else mag, inset=1, r=2, depth=2,
                     tilt=(0.16 * math.sin(a), -0.16 * math.cos(a)), engrave=False)
        for k_, y_ in enumerate((196, 212)):
            xin = 38 + 3 * k_
            p.framed([(xin, y_), (60, y_ + 6), (120 - xin, y_), (119 - xin, y_ + 12), (60, y_ + 18), (xin + 1, y_ + 12)], gold,
                     mag, inset=2, r=3, tilt=(0.0, 0.1 + 0.05 * k_), engrave=False)
        p.fm(p.ellipse(60.5, cyb, 8, 8), gold, metal=True, radius=4, depth=4)
        g = pl(t, 2, 0.2)
        p.fm(p.ellipse(60.5, cyb, 4, 4), ramp(mix((200, 60, 160), (255, 190, 240), g), spread=0.6), radius=2, depth=2, bias=0.1)
        p.glow(60, cyb - 1, (255, 245, 255), (255, 170, 230), r=1, strength=0.5 + 0.5 * g)
        # ---- the gorget and the empty collar: a dark ribbed ring, light pouring out of it
        p.framed([(34, 140), (46, 130), (60, 136), (74, 130), (86, 140), (80, 150), (60, 152), (40, 150)], gold, mag, inset=3,
                 r=3, tilt=(-0.05, -0.25), engrave=False)
        p.fm(p.poly([(47, 134), (49, 120), (71, 120), (73, 134), (60, 138)]), dark, radius=4, depth=3)
        for y_ in (123, 126, 129, 132):
            p.stroke([(49, y_), (71, y_)], dark[0])
            p.stroke([(50, y_ + 1), (70, y_ + 1)], dark[3])
        op = p.ellipse(60, 120, 11, 3.4)
        p.rgb[op] = mix((255, 150, 220), lightc, 0.5 + 0.5 * pl(t, 2))
        p.a |= op
        p.rgb[p.ellipse(60, 120, 7, 2)] = (255, 250, 255)
    # ---- the floating helm, its crown first
    with p.at(0, hb):
        for k_, (bx, by_, ang, L, w) in enumerate(((50, 40, -26, 30, 13), (70, 40, 26, 30, 13), (60, 38, 0, 38, 14))):
            sw = iw(t, 1, 1, 0.25 * k_) if k_ < 2 else 0
            a = math.radians(ang)
            ux, uy = math.sin(a), -math.cos(a)
            nx, ny = -uy, ux
            c = (bx + sw, by_)
            pts = [c, (c[0] + nx * w / 2 + ux * L * 0.5, c[1] + ny * w / 2 + uy * L * 0.5), (c[0] + ux * L, c[1] + uy * L),
                   (c[0] - nx * w / 2 + ux * L * 0.5, c[1] - ny * w / 2 + uy * L * 0.5)]
            p.framed(pts, gold, pale if k_ == 2 else mag, inset=2, r=2.5, depth=2.5, tilt=(0.2 * ux, -0.25), engrave=False)
        # side fins sweeping up and out from the temples
        for side in (-1, 1):
            for k_, (dy, ang, L, w) in enumerate(((-6, 38, 24, 9), (6, 58, 18, 8))):
                sw = iw(t, 1, 1, 0.3 + 0.2 * k_)
                p.framed(chisel(60 + side * 13, 64 + dy + sw, side * ang, L, w, slant=1.0, taper=0.2, side=side), gold,
                         mag if k_ else pale, inset=2, r=2, depth=2, tilt=(side * 0.25, -0.2), engrave=False)
        helm(p, t, 60, 64, gold, mag, pale, brow=pale, w=16, top=30, chin=30, void=(6, 15), dots=(255, 214, 250),
             glow=(240, 90, 210), neb=(170, 60, 200), seed=5)
    sweep(p, t, (255, 246, 230), start=0.55, span=0.4, width=3.5, angle=0.8, amount=0.6)
    out, fig = finish(p, bg, back=(255, 170, 240), back_r=4.0, back_amt=0.5, rim=(120, 230, 255), rim2=(255, 220, 160),
                      rim_amt=0.35, fade=((34, 10, 50), 0.55, 140, 0.1))
    out = beam(out, fig, t, 60, 118 + by, 90 + hb, (255, 214, 248), width=8.0, amt=0.8)
    rng = np.random.RandomState(8)
    for i in range(16):
        ph, c, x0 = rng.uniform(0, 1), rng.randint(1, 3), rng.uniform(-8, 8)
        u = (t * c + ph) % 1.0
        y = 118 + by - u * 30
        x = 60 + x0 * (1 - u * 0.6) + 1.2 * math.sin(TAU * (u * 2 + ph))
        if not fig[int(min(max(y, 0), ART_H - 1)), int(min(max(x, 0), ART_W - 1))] or u < 0.05:
            put(out, x, y, mix((255, 150, 230), (255, 255, 255), 1 - u), 0.9 * (1 - u * 0.7))
    return out


def moon(bg, cx, cy, r, lit, shade, phase_dx, t, steps=7):
    """a big crescent moon / planet: lit disc with the shadow disc offset by phase_dx, dithered limb"""
    d = np.hypot(XX + 0.5 - cx, YY + 0.5 - cy) / r
    disc = d <= 1
    ds = np.hypot(XX + 0.5 - cx - phase_dx, YY + 0.5 - cy + phase_dx * 0.3) / (r * 1.02)
    k = np.clip((ds - 0.9) * 4, 0, 1) * np.clip(1.15 - d * 0.5, 0, 1)
    tex = fbm(XX / 6.0 + 5, YY / 6.0 + 2, 3)
    k = k * (0.8 + 0.35 * tex)
    kq = np.clip(np.floor(k * steps + BAY) / steps, 0, 1)
    c = col3(shade) + (col3(lit) - col3(shade)) * kq[..., None]
    out = bg.copy()
    out[disc] = c[disc]
    halo = np.clip(1 - (d - 1) * 3, 0, 1) * (d > 1)
    return blend_k(out, halo * 0.45, lit, steps=4)


def il_na_viroset(t):
    """IL NA VIROSET - the winged king: lavender plates in gold frames, a violet cape, and great wings of long plates rising
    behind him (our own - the reference has small shoulder fins); a winged helm, its swept plates on both sides. A violet
    night behind, a pale moon. Moves: the wings open and close a little, the cape stirs, breathing, the void twinkles, a gleam
    runs along the wing plates, stars twinkle."""
    gold = ramp('#d8a640', spread=0.8, hue_shift=0.07)
    lav = ramp('#a283d6', spread=0.6, hue_shift=0.1)
    deep = ramp('#6a44a8', spread=0.6, hue_shift=0.1)
    cape = ramp('#4a2470', spread=0.65, hue_shift=0.06)
    dark = ramp('#241c34', spread=0.6)
    bg = vgrad([(0.0, (8, 6, 26)), (0.5, (38, 16, 70)), (1.0, (92, 40, 120))], steps=14)
    bg = moon(bg, 60, 34, 27, (236, 214, 255), (40, 24, 80), -12, t)
    bg = glow_bg(bg, 60, 70, 60, (190, 120, 255), amt=0.4, steps=7)
    twinkles(bg, 51, 80, t, (240, 230, 255), big=0.2)
    p = King()
    by, hy = rise(t, 2), rise(t, 2, -0.08)
    op = wv(t, 1, 0.1)   # the wings' slow open / close
    with p.at(0, by):
        # ---- the wings: long plates fanning up from behind the shoulders
        for side in (-1, 1):
            base = (60 + side * 30, 134)
            feathers = [(10, 120, 12), (20, 112, 12), (32, 98, 12), (46, 80, 12), (62, 62, 11), (80, 46, 11)]
            for k_, (ang, L, w) in enumerate(feathers):
                a = side * (ang + op * (1.5 + k_ * 0.8))
                bx = base[0] + side * k_ * 1
                p.framed(chisel(bx, base[1] + k_ * 3, a, L, w, slant=1.3, taper=0.2, side=-side), gold,
                         lav if k_ % 2 == 0 else deep, inset=2, r=2.5, depth=2.5, tilt=(side * (0.1 + 0.03 * k_), -0.15),
                         bias=0.02 if side < 0 else -0.06, engrave=False)
        # ---- the cape behind the body
        sw = iw(t, 1, 1, 0.3)
        p.fm(p.poly([(22, 228 + 2), (26, 140), (40, 124), (80, 124), (94, 140), (98 + sw, 230), (60, 222)]), cape, radius=6,
             depth=4, texture=0.05)
        for x_ in (30, 38, 82, 90):
            p.stroke([(x_, 150), (x_ + (sw if x_ > 60 else 0) + (2 if x_ > 60 else -2), 226)], cape[1])
        # ---- the torso: a central sternum plate, angled side plates, a belt
        p.fm(p.poly([(32, 150), (40, 132), (80, 132), (88, 150), (86, 196), (82, 228), (38, 228), (34, 196)]), gold, metal=True,
             radius=8, depth=5)
        p.framed([(52, 134), (68, 134), (70, 186), (60, 196), (50, 186)], gold, lav, inset=2, r=3, tilt=(-0.05, -0.1))
        p.framed([(34, 150), (40, 136), (50, 136), (48, 184), (36, 180)], gold, lav, inset=2, r=3, tilt=(-0.2, -0.05))
        p.framed([(86, 150), (80, 136), (70, 136), (72, 184), (84, 180)], gold, deep, inset=2, r=3, tilt=(0.24, 0.0), bias=-0.04)
        p.framed([(36, 196), (60, 202), (84, 196), (84, 208), (60, 214), (36, 208)], gold, deep, inset=2, r=3, tilt=(0, 0.1),
                 engrave=False)
        p.framed([(40, 214), (60, 220), (80, 214), (80, 230), (40, 230)], gold, lav, inset=2, r=3, tilt=(0, 0.2), engrave=False)
        g = pl(t, 2, 0.4)
        p.fm(p.poly([(60, 202), (65, 207), (60, 213), (55, 207)]), ramp(mix((120, 60, 200), (230, 190, 255), g), spread=0.6),
             radius=2, depth=2, bias=0.1)
        # ---- the pauldrons: rounded, three rims
        for side in (-1, 1):
            def X(x):
                return x if side < 0 else ART_W - x
            tl = (-0.15, -0.1) if side < 0 else (0.22, 0.0)
            b = 0.04 if side < 0 else -0.08
            p.framed([(X(12), 170), (X(10), 152), (X(28), 148), (X(42), 146), (X(42), 160), (X(28), 172)], gold, deep, inset=2,
                     r=3, tilt=(tl[0], 0.25), bias=b, engrave=False)
            p.framed([(X(10), 156), (X(10), 136), (X(18), 124), (X(32), 118), (X(46), 124), (X(44), 146), (X(26), 158)], gold,
                     lav, inset=3, r=4, tilt=tl, bias=b)
        # ---- the gorget
        p.framed([(38, 132), (48, 124), (60, 128), (72, 124), (82, 132), (76, 140), (60, 142), (44, 140)], gold, lav, inset=2,
                 r=3, tilt=(-0.05, -0.3), engrave=False)
    with p.at(0, hy):
        neck(p, 52, 68, 100, 126, dark)
        # ---- the helm's crest: plates swept up to the right (Avarice sweeps left)
        for k_, (bx, by_, ang, L, w) in enumerate(((54, 54, -2, 30, 10), (60, 52, 12, 40, 11), (66, 56, 26, 42, 11),
                                                   (71, 62, 40, 38, 10), (74, 70, 56, 30, 10), (75, 80, 72, 22, 9))):
            sw = iw(t, 1, 1, 0.2 * k_) if k_ in (2, 4) else 0
            p.framed(chisel(bx, by_ + sw, ang, L, w, slant=1.1, taper=0.2, side=1), gold, lav if k_ % 2 else deep, inset=2,
                     r=2.5, depth=2.5, tilt=(0.1 + 0.04 * k_, -0.15), bias=0.02 - 0.02 * k_, engrave=False)
        helm(p, t, 60, 80, gold, deep, lav, brow=lav, w=15, top=30, chin=30, void=(6, 15), dots=(240, 230, 255),
             glow=(170, 110, 255), neb=(120, 60, 200), seed=9)
    sweep(p, t, (255, 246, 230), start=0.3, span=0.45, width=4.0, angle=1.2, amount=0.55)
    out, fig = finish(p, bg, back=(190, 120, 255), back_r=4.0, back_amt=0.5, rim=(110, 240, 255), rim2=(255, 220, 160),
                      rim_amt=0.35, fade=((24, 10, 44), 0.6, 140, 0.1))
    # a few feather-motes of light drifting down
    rng = np.random.RandomState(15)
    for i in range(10):
        ph, c, x0 = rng.uniform(0, 1), rng.randint(1, 3), rng.uniform(6, ART_W - 6)
        u = (t * c + ph) % 1.0
        y = -4 + u * (ART_H + 8)
        x = x0 + 3 * math.sin(TAU * (u * 2 + ph))
        put(out, x, y, (230, 210, 255), 0.75)
        put(out, x + 1, y - 1, (200, 170, 255), 0.4)
    return out


def branch(p, pts, w0, w1, rp, n=20, radius=2.5, depth=2.5, bias=0.0, texture=0.06):
    """a tapering limb (antler beam, tine, root, rib) along a Bezier through pts"""
    path = bezier(pts, n)
    return p.fm(p.poly(ribbon(path, w0, w1)), rp, radius=radius, depth=depth, bias=bias, texture=texture)


def trees(bg, t, seed, n, col, y_top, sway_amt=0.0):
    """silhouettes of bare trees: a trunk and a few crooked branches"""
    rng = np.random.RandomState(seed)
    im = Image.new('L', (ART_W, ART_H), 0)
    d = ImageDraw.Draw(im)
    for i in range(n):
        x = rng.uniform(0, ART_W)
        top = y_top + rng.uniform(-10, 30)
        wdt = rng.randint(2, 5)
        d.line([(x, ART_H), (x + rng.uniform(-4, 4), top)], fill=255, width=wdt)
        for j in range(rng.randint(3, 6)):
            yb = top + rng.uniform(5, 80)
            sx = rng.choice([-1, 1])
            L = rng.uniform(8, 22)
            d.line([(x, yb), (x + sx * L, yb - L * rng.uniform(0.4, 1.0))], fill=255, width=max(1, wdt - 2))
    m = np.array(im) > 0
    out = bg.copy()
    out[m] = out[m] * 0.35 + col3(col) * 0.65
    return out


def il_sai_lakoe(t):
    """IL SAI LAKOE - the bone king of the deep wood: no armour - a skull of bone crowned with great antlers, three green
    eyes on the brow, and where a face would be a gaping mouth full of the green-lit void; a ribcage of bone bound with roots,
    a mantle of moss. A misted dead forest behind. Our pose: front-on, the antlers spread wide, the ribs bound with roots (the
    reference grips its chest with bony hands). Moves: the eyes and the void pulse green, spores drift up and glow, mist
    rolls past, breathing, a few leaves fall."""
    bone = ramp('#d6c8a0', spread=0.62, hue_shift=0.08)
    bone2 = ramp('#b8a882', spread=0.6, hue_shift=0.08)
    moss = ramp('#2c6a54', spread=0.65, hue_shift=0.08)
    root = ramp('#4a3a48', spread=0.55)
    green = (110, 255, 140)
    bg = vgrad([(0.0, (10, 16, 20)), (0.45, (34, 52, 54)), (1.0, (14, 24, 26))], steps=12)
    bg = trees(bg, t, 3, 5, (20, 30, 32), 30)
    bg = glow_bg(bg, 60, 80, 60, (120, 200, 170), amt=0.3, steps=6)
    a = TAU * t
    mist = fbm(XX / 14.0 + 6 * t * 2 % 64, YY / 6.0, 3)
    mist = np.clip((mist - 0.45) * 2.5, 0, 1) * np.clip(1 - np.abs(YY - 150) / 90.0, 0, 1)
    bg = blend_k(bg, mist * 0.45, (150, 190, 180), steps=4)
    bg = trees(bg, t, 9, 3, (8, 12, 14), 60)
    p = King()
    by, hy = rise(t, 2), rise(t, 2, -0.08)
    with p.at(0, by):
        # shoulder horns: bone spikes curving up from the shoulders
        for side in (-1, 1):
            def X(x):
                return x if side < 0 else ART_W - x
            branch(p, [(X(14), 140), (X(6), 118), (X(8), 96)], 9, 1, bone2, bias=0.02 * -side)
            branch(p, [(X(24), 136), (X(20), 116), (X(24), 104)], 6, 1, bone2, bias=0.02 * -side)
        # the body: dark moss and sinew
        p.fm(p.poly([(10, 230), (12, 150), (24, 130), (44, 122), (76, 122), (96, 130), (108, 150), (110, 230)]), moss, radius=10,
             depth=6, texture=0.16)
        # the chest cavity: dark inside, a green light pulsing deep within
        cav = p.ellipse(60, 186, 30, 52) & (p.yy > 136 + p.dy)
        g = pl(t, 2, 0.05)
        d = np.hypot((XX - 60) / 30.0, (YY - 186 - p.dy) / 52.0)
        k = np.clip(1.1 - d, 0, 1) ** 0.9 * (0.6 + 0.4 * g)
        kq = np.floor(k * 5 + BAY) / 5
        cc = col3((8, 18, 14)) + (col3((130, 255, 160)) - col3((8, 18, 14))) * kq[..., None]
        p.rgb[cav] = cc[cav].astype(np.uint8)
        p.a |= cav
        # the ribcage: thick curved ribs from a spine of bone down the middle
        for k_, y_ in enumerate(range(140, 222, 12)):
            sp = 28 - abs(k_ - 3) * 2
            for side in (-1, 1):
                branch(p, [(60 + side * 3, y_), (60 + side * (sp * 0.7), y_ - 7), (60 + side * (sp + 7), y_ + 3),
                           (60 + side * (sp + 3), y_ + 12)], 8, 3, bone, radius=3, depth=3, bias=0.04 if side < 0 else -0.06)
        branch(p, [(60, 132), (60, 180), (60, 228)], 8, 7, bone2, radius=3, depth=3)
        for y_ in range(136, 226, 6):
            p.stroke([(57, y_), (63, y_)], bone2[1])
        # roots binding the ribs, with small leaves
        for k_, pts in enumerate(([(18, 150), (40, 160), (60, 150), (84, 170), (104, 160)],
                                  [(14, 196), (36, 186), (58, 200), (80, 186), (106, 200)],
                                  [(30, 226), (44, 210), (66, 220), (88, 212)])):
            branch(p, pts, 4, 2, root, radius=1.5, depth=1.5, texture=0.0)
        for (lx, ly) in ((40, 160), (84, 170), (36, 187), (80, 187), (66, 219)):
            p.fm(p.poly([(lx, ly), (lx + 3, ly - 4), (lx + 6, ly - 2), (lx + 3, ly + 1)]), moss, radius=1.5, depth=1.5, bias=0.2)
        # shoulder blades of bone over the moss
        for side in (-1, 1):
            def X(x):
                return x if side < 0 else ART_W - x
            p.fm(p.poly([(X(6), 168), (X(8), 144), (X(18), 132), (X(34), 128), (X(40), 138), (X(30), 156), (X(16), 170)]), bone2,
                 radius=4, depth=4, bias=0.03 if side < 0 else -0.08, texture=0.08)
            p.stroke([(X(12), 150), (X(22), 140), (X(34), 134)], bone2[1])
        # the mantle of moss round the neck
        mant = [(12, 154), (20, 132), (40, 116), (52, 112), (68, 112), (80, 116), (100, 132), (108, 154)]
        for k_ in range(17):   # a shaggy hem
            x_ = 106 - k_ * 6
            mant.append((x_ - 3, 146 + (k_ % 2) * 7 - abs(x_ - 60) // 5))
        p.fm(p.poly(mant), moss, radius=6, depth=4, texture=0.22, bias=0.05)
        for x_ in range(30, 92, 5):
            p.stroke([(x_, 132 - abs(x_ - 60) // 4), (x_ + 1, 138 - abs(x_ - 60) // 5)], moss[1])
    with p.at(0, hy):
        # ---- the antlers: two great beams with tines, spread wide
        for side in (-1, 1):
            def X(x):
                return x if side < 0 else ART_W - x
            branch(p, [(X(52), 46), (X(36), 30), (X(20), 26), (X(10), 8), (X(14), -6)], 11, 4, bone, bias=0.04 if side < 0 else -0.06)
            for pts, w0 in (([(X(30), 30), (X(30), 14), (X(36), 2)], 7), ([(X(19), 25), (X(6), 22), (X(-2), 30)], 7),
                            ([(X(42), 37), (X(46), 24), (X(44), 14)], 6), ([(X(13), 13), (X(4), 6), (X(0), -4)], 6)):
                branch(p, pts, w0, 1, bone, bias=0.03 if side < 0 else -0.06)
            # a brow tine curving forward
            branch(p, [(X(50), 50), (X(40), 52), (X(34), 62)], 5, 1, bone2, bias=0.0)
        # ---- the skull
        skull = [(44, 92), (40, 70), (42, 54), (50, 42), (60, 38), (70, 42), (78, 54), (80, 70), (76, 92), (68, 104), (52, 104)]
        p.fm(p.poly(skull), bone, radius=10, depth=6, texture=0.08)
        # cheekbones and brow ridge
        for side in (-1, 1):
            p.fm(p.poly([(60 + side * 20, 70), (60 + side * 12, 64), (60 + side * 9, 82), (60 + side * 15, 92), (60 + side * 21, 84)]),
                 bone2, radius=3, depth=3, bias=0.05 if side < 0 else -0.08, texture=0.06)
        p.stroke([(46, 58), (54, 55), (60, 57), (66, 55), (74, 58)], bone[1])
        p.stroke([(46, 57), (54, 54), (60, 56), (66, 54), (74, 57)], bone[4])
        # sutures
        p.stroke([(60, 40), (58, 44), (61, 48), (59, 52)], bone[1])
        # three green eyes in a triangle on the brow
        g = pl(t, 2, 0.0)
        for (ex, ey, ph) in ((52, 62, 0.0), (68, 62, 0.1), (60, 50, 0.2)):
            k = pl(t, 2, ph)
            p.fm(p.ellipse(ex, ey, 2.6, 2.4), ramp((20, 40, 30), spread=0.5), radius=1.5, depth=1.5)
            p.glow(ex, ey, (230, 255, 230), mix((40, 160, 80), green, k), r=1, strength=0.7 + 0.3 * k)
        # the gaping mouth: the void, fringed with bony teeth
        vm = p.ellipse(60, 84, 8, 13) & (p.yy > 70 + p.dy)
        rimm = ndimage.binary_dilation(vm, iterations=1) & ~vm
        p.rgb[rimm] = bone[0]
        p.a |= rimm
        void_face(p, vm, t, (210, 255, 220), green, seed=21, n=12, neb=(40, 200, 110))
        for (tx, ty, dx, dy) in ((53, 74, 2, 4), (57, 72, 1, 4), (63, 72, -1, 4), (67, 74, -2, 4), (54, 96, 2, -3), (66, 96, -2, -3)):
            p.stroke([(tx, ty), (tx + dx, ty + dy)], bone[3])
    out, fig = finish(p, bg, back=(110, 255, 160), back_r=4.0, back_amt=0.4, rim=(120, 255, 200), rim2=(255, 220, 170),
                      rim_amt=0.3, fade=((10, 20, 24), 0.6, 130, 0.08))
    # the green glow of the eyes and mouth spilling out
    for (ex, ey) in ((52, 62), (68, 62), (60, 50)):
        put(out, ex, ey + hy, (240, 255, 240))
    # spores drifting up, glowing
    rng = np.random.RandomState(27)
    for i in range(26):
        ph, c, x0 = rng.uniform(0, 1), rng.randint(1, 3), rng.uniform(2, ART_W - 2)
        u = (t * c + ph) % 1.0
        y = ART_H + 4 - u * (ART_H + 8)
        x = x0 + 3 * math.sin(TAU * (u * 2 + ph))
        k = math.sin(math.pi * u)
        put(out, x, y, mix((40, 120, 70), (190, 255, 200), k), 0.4 + 0.6 * k)
    # leaves falling
    for i in range(4):
        ph, x0 = rng.uniform(0, 1), rng.uniform(10, ART_W - 10)
        u = (t + ph) % 1.0
        y = -4 + u * (ART_H + 8)
        x = x0 + 6 * math.sin(TAU * (u * 2 + ph))
        put(out, x, y, (60, 110, 70))
        put(out, x + (1 if math.sin(TAU * (u * 4)) > 0 else -1), y, (40, 80, 54))
    return out


def synth_sun(bg, t, cx, cy, r, top, bot, gap_col, n_gaps=6, gap_from=0.1):
    """the Retrowave sun: a disc graded top -> bottom, its lower part cut by bands that thicken downward and scroll down"""
    d = np.hypot(XX + 0.5 - cx, YY + 0.5 - cy)
    disc = d <= r
    u = np.clip((YY + 0.5 - (cy - r)) / (2 * r), 0, 1)
    uq = np.floor(u * 10 + BAY) / 10
    c = col3(top) + (col3(bot) - col3(top)) * uq[..., None]
    out = bg.copy()
    # the bands: in sun-space v = (y - cy) / r from gap_from to 1, each band's phase moves one band per loop
    v = (YY + 0.5 - cy) / r
    span = (1.0 - gap_from) / n_gaps
    ph = ((v - gap_from) / span - t) % 1.0
    thick = 0.12 + 0.45 * np.clip((v - gap_from) / (1 - gap_from), 0, 1)
    cut = (v > gap_from) & (ph < thick)
    m = disc & ~cut
    out[m] = c[m]
    halo = np.clip(1 - (d - r) / (r * 0.6), 0, 1) * (d > r)
    return blend_k(out, halo ** 1.5 * 0.55, top, steps=5)


def sun_rays(bg, t, cx, cy, n, col, amt=0.25, width=0.12, rmin=0.0):
    a = np.arctan2(XX + 0.5 - cx, -(YY + 0.5 - cy))
    rot = TAU * t / n
    k = np.cos((a - rot) * n) * 0.5 + 0.5
    k = np.clip((k - (1 - width * 2)) / (width * 2), 0, 1)
    d = np.hypot(XX - cx, YY - cy)
    k = k * np.clip(d / 20.0, 0, 1) * np.clip(1 - d / 150.0, 0, 1) * (d > rmin)
    return blend_k(bg, k * amt, col, steps=4)


def radiant_aur(t):
    """RADIANT AUR - the sun king: silver plates in burnished orange-gold frames, an orange mantle thrown over one shoulder,
    a sunburst crest of plates radiating round the helm, a void lit with ember-red stars. Behind him a Retrowave sunset: a
    banded sun, its rays turning. Our pose: he holds up a small sun in his left hand (the reference carries a staff).
    Moves: the sun's bands scroll down, the rays turn, the held sun pulses and throws sparks, embers rise, the mantle stirs."""
    gold = ramp('#e89232', spread=0.8, hue_shift=0.06)
    silver = ramp('#a8acbc', spread=0.6, hue_shift=0.12)
    cloth = ramp('#d0601c', spread=0.62, hue_shift=0.06)
    dark = ramp('#30222a', spread=0.6)
    ember = (255, 110, 60)
    bg = vgrad([(0.0, (26, 6, 48)), (0.3, (110, 20, 96)), (0.55, (226, 80, 84)), (0.75, (255, 160, 90)), (1.0, (120, 30, 80))],
               steps=16)
    bg = sun_rays(bg, t, 60, 66, 12, (255, 220, 150), amt=0.28, width=0.16)
    bg = synth_sun(bg, t, 60, 66, 44, (255, 236, 130), (255, 70, 130), (120, 20, 90), n_gaps=6, gap_from=0.05)
    twinkles(bg, 61, 30, t, (255, 230, 255), box=(0, 0, ART_W, 60))
    p = King()
    by, hy = rise(t, 2), rise(t, 2, -0.08)
    with p.at(0, by):
        # ---- the right pauldron (viewer's right): silver plates
        def X(x):
            return ART_W - x
        p.framed([(X(6), 190), (X(4), 174), (X(24), 168), (X(40), 162), (X(40), 178), (X(24), 192)], gold, silver,
                 inset=2, r=3, tilt=(0.22, 0.25), bias=-0.08, engrave=False)
        p.framed([(X(4), 176), (X(2), 152), (X(12), 134), (X(32), 128), (X(46), 136), (X(42), 162), (X(22), 178)], gold,
                 silver, inset=3, r=3.5, tilt=(0.22, 0.0), bias=-0.08)
        p.framed([(X(0), 144), (X(4), 122), (X(10), 108), (X(16), 118), (X(36), 124), (X(30), 136), (X(10), 146)], gold, silver,
                 inset=2, r=3, tilt=(0.22, -0.35), bias=-0.04, engrave=False)
        # ---- the torso: silver plates, a sun boss
        p.fm(p.poly([(28, 150), (36, 132), (84, 132), (92, 150), (90, 196), (86, 228), (34, 228), (30, 196)]), gold, metal=True,
             radius=8, depth=5)
        p.framed([(62, 136), (86, 140), (90, 170), (74, 186), (62, 182)], gold, silver, inset=2, r=3, tilt=(0.22, 0.0),
                 bias=-0.04)
        for k_, y_ in enumerate((190, 208)):
            p.framed([(60, y_), (88, y_ - 4), (86, y_ + 12), (60, y_ + 16)], gold, silver, inset=2, r=3, tilt=(0.18, 0.1),
                     engrave=False)
        # ---- the mantle: over the left shoulder and across the chest, its hem stirring
        sw = iw(t, 1, 1, 0.2)
        mantle = [(0, 230), (0, 150), (6, 128), (22, 114), (40, 112), (56, 120), (64, 134), (70, 160), (72 + sw, 196),
                  (66 + sw, 230)]
        mm = p.fm(p.poly(mantle), cloth, radius=8, depth=5, texture=0.06, bias=0.04)
        # folds: each a dark valley with a lit ridge beside it, falling from the shoulder
        for k_, (x0, y0, x1, y1) in enumerate(((10, 132, 8, 230), (20, 122, 18, 230), (31, 116, 30 + sw, 230),
                                               (42, 116, 44 + sw, 230), (52, 122, 58 + sw, 230), (62, 140, 68 + sw, 214))):
            mid = ((x0 + x1) / 2 + (2 if k_ % 2 else -2), (y0 + y1) / 2)
            path = bezier([(x0, y0), mid, (x1, y1)], 20)
            vm_ = p.poly(ribbon(path, 1.6, 3.2)) & mm
            p.rgb[vm_] = cloth[1]
            path2 = [(x + 2.5, y) for x, y in path]
            hm_ = p.poly(ribbon(path2, 1.2, 2.4)) & mm & ~vm_
            p.rgb[hm_] = cloth[3]
        # the shoulder under the cloth catches the light
        sh = p.ellipse(20, 136, 16, 12) & mm
        p.rgb[sh & (p.yy < 132 + p.dy)] = cloth[4]
        # a gold sun brooch pinning it
        p.fm(p.ellipse(54, 128, 6, 6), gold, metal=True, radius=3, depth=3)
        for ang in range(0, 360, 45):
            a = math.radians(ang)
            p.px(int(round(54 + 7.5 * math.cos(a))), int(round(128 + 7.5 * math.sin(a))), gold[4])
        p.fm(p.ellipse(54, 128, 2.5, 2.5), ramp(ember, spread=0.6), radius=1.5, depth=1.5, bias=0.15)
        # ---- the gorget
        p.framed([(40, 132), (50, 124), (60, 128), (70, 124), (80, 132), (74, 140), (60, 142), (46, 140)], gold, silver, inset=2,
                 r=3, tilt=(-0.05, -0.3), engrave=False)
    with p.at(0, hy):
        neck(p, 52, 68, 104, 126, dark)
        # ---- the sunburst crest: plates radiating round the top of the helm
        n = 11
        for k_ in range(n):
            ang = -100 + 200 * k_ / (n - 1)
            L = 34 if k_ % 2 == 0 else 26
            L += 4 if 3 <= k_ <= 7 else 0
            a = math.radians(ang)
            bx, by_ = 60 + 10 * math.sin(a), 80 - 12 * math.cos(a)
            sw = iw(t, 1, 1, k_ / n) if k_ % 3 == 1 else 0
            p.framed(chisel(bx, by_, ang + sw * 2, L, 9 if k_ % 2 == 0 else 8, slant=0.9, taper=0.3, side=1 if ang > 0 else -1),
                     gold, silver, inset=2, r=2.5, depth=2.5, tilt=(0.25 * math.sin(a), -0.2 * math.cos(a)), engrave=False)
        helm(p, t, 60, 82, gold, silver, silver, brow=silver, w=15, top=30, chin=30, void=(6, 15), dots=(255, 220, 160),
             glow=ember, neb=(200, 60, 40), seed=17)
    with p.at(0, by):
        # ---- his left hand raised (viewer's left), a small sun floating over the palm
        p.framed([(10, 230), (8, 196), (16, 178), (30, 180), (32, 204), (28, 230)], gold, silver, inset=2, r=3, tilt=(-0.2, 0.05))
        p.framed([(12, 186), (14, 172), (26, 168), (32, 174), (30, 186)], gold, silver, inset=1, r=2.5, depth=2.5,
                 tilt=(-0.15, -0.2), engrave=False)
        for x_ in (16, 20, 24, 28):
            p.fm(p.poly([(x_ - 1, 172), (x_ + 2, 172), (x_ + 2, 164 + abs(x_ - 22) // 2), (x_ - 1, 164 + abs(x_ - 22) // 2)]),
                 silver, radius=1.2, depth=1.2)
    g = pl(t, 4, 0.0)
    out, fig = finish(p, bg, back=(255, 200, 120), back_r=4.0, back_amt=0.45, rim=(255, 90, 200), rim2=(255, 230, 160),
                      rim_amt=0.4, fade=((50, 10, 46), 0.55, 140, 0.1))
    # the held sun: a disc of light with flickering rays
    sx, sy = 22, 152 + by
    out = glow_bg(out, sx, sy, 22 + 2 * g, (255, 200, 110), amt=0.65, steps=5)
    for k_, ang in enumerate(range(0, 360, 30)):
        a = math.radians(ang + 30 * t)
        L = 12 + 4 * pl(t, 4, k_ / 12.0)
        for rr in range(8, int(L)):
            put(out, sx + rr * math.cos(a), sy + rr * math.sin(a), (255, 236, 160), 0.85 * (1 - (rr - 8) / (L - 7)))
    for yy_ in range(-7, 8):
        for xx_ in range(-7, 8):
            dd = math.hypot(xx_, yy_)
            if dd <= 7:
                kk = math.floor((1 - dd / 7.5) * 4 + B4[yy_ % 4, xx_ % 4]) / 4
                put(out, sx + xx_, sy + yy_, mix((255, 90, 70), (255, 255, 225), kk))
    # embers rising
    rng = np.random.RandomState(31)
    for i in range(22):
        ph, c, x0 = rng.uniform(0, 1), rng.randint(1, 3), rng.uniform(2, ART_W - 2)
        u = (t * c + ph) % 1.0
        y = ART_H + 2 - u * (ART_H + 6)
        x = x0 + 4 * math.sin(TAU * (u * 2 + ph))
        put(out, x, y, mix((255, 200, 90), (255, 70, 60), u), 0.9 - 0.6 * u)
    return out


def serrated(bx, by, h, w, teeth=4, side=1, lean=0.0):
    """a tall crown spike with saw teeth along one edge (side 1 = right edge, -1 = left, 2 = both)"""
    left = [(bx - w / 2, by)]
    right = [(bx + w / 2, by)]
    tip = (bx + lean, by - h)
    for i in range(1, teeth + 1):
        u = i / (teeth + 1.0)
        y = by - h * u
        half = w / 2 * (1 - u)
        xl, xr = bx - half + lean * u, bx + half + lean * u
        if side in (-1, 2):
            left += [(xl - 2.5, y + 1), (xl, y - 2)]
        else:
            left += [(xl, y)]
        if side in (1, 2):
            right += [(xr + 2.5, y + 1), (xr, y - 2)]
        else:
            right += [(xr, y)]
    return left + [tip] + right[::-1]


def cable(p, t, pts, rp, ph=0.0, amp=1.5, width=2.0, spark=None, out=None):
    """a hanging cable through pts, its middle swaying; returns the path for sparks"""
    s = amp * wv(t, 1, ph)
    q = [pts[0]] + [(x + s * (i / (len(pts) - 1)), y) for i, (x, y) in enumerate(pts[1:-1], 1)] + [pts[-1]]
    path = bezier(q, 28)
    p.fm(p.poly(ribbon(path, width, width)), rp, radius=1.2, depth=1.5, edge=True)
    return path


def ruby_monarch(t):
    """RUBY MONARCH - the crimson king: red plates in pale steel frames over black, a crown of serrated black spikes, a void
    that burns red, and cables hanging from crown and shoulders like a machine's veins. A crimson dark behind, smoke and
    scanlines. Our pose: front-on, the cables in our own pattern. Moves: the void's red light pulses and a scan bar crosses
    it, sparks run down the cables, the cables sway, smoke drifts, scanlines roll, breathing."""
    steel = ramp('#d4ccd4', spread=0.55, hue_shift=0.1)
    red = ramp('#b8162a', spread=0.62, hue_shift=0.06)
    black = ramp('#2c2430', spread=0.6, hue_shift=0.05)
    wire = ramp('#5a1420', spread=0.6)
    redglow = (255, 40, 60)
    bg = vgrad([(0.0, (16, 2, 8)), (0.45, (84, 6, 20)), (1.0, (30, 2, 10))], steps=14)
    bg = glow_bg(bg, 60, 74, 66, (230, 30, 50), amt=0.55, steps=8)
    sm = fbm(XX / 10.0 + 4 * math.cos(TAU * t), YY / 10.0 + 4 * math.sin(TAU * t), 3)
    bg = blend_k(bg, np.clip((sm - 0.5) * 2.0, 0, 1) * 0.5, (10, 0, 4), steps=4)
    scan = ((YY + int(t * 8 * 4)) % 8 < 1)
    bg[scan] = bg[scan] * 0.75
    p = King()
    by, hy = rise(t, 2), rise(t, 2, -0.08)
    paths = []
    with p.at(0, by):
        # ---- the torso: black under red plates
        p.fm(p.poly([(26, 150), (34, 130), (86, 130), (94, 150), (90, 196), (86, 228), (34, 228), (30, 196)]), black, radius=8,
             depth=5)
        p.framed([(32, 146), (56, 136), (58, 172), (38, 168)], steel, red, inset=2, r=3, tilt=(-0.15, -0.1))
        p.framed([(88, 146), (64, 136), (62, 172), (82, 168)], steel, red, inset=2, r=3, tilt=(0.24, 0.0), bias=-0.04)
        p.framed([(36, 174), (58, 178), (58, 196), (40, 190)], steel, red, inset=2, r=3, tilt=(-0.1, 0.1), engrave=False)
        p.framed([(84, 174), (62, 178), (62, 196), (80, 190)], steel, red, inset=2, r=3, tilt=(0.2, 0.1), engrave=False)
        p.framed([(40, 200), (58, 204), (58, 230), (42, 230)], steel, black, inset=2, r=3, tilt=(-0.05, 0.2), engrave=False)
        p.framed([(80, 200), (62, 204), (62, 230), (78, 230)], steel, black, inset=2, r=3, tilt=(0.15, 0.2), engrave=False)
        # the red core between the plates
        g = pl(t, 2, 0.0)
        core = p.poly([(58, 140), (62, 140), (63, 196), (57, 196)])
        p.rgb[core] = mix((120, 10, 24), redglow, g)
        p.a |= core
        p.stroke([(60, 142), (60, 194)], mix((255, 120, 130), (255, 230, 230), g))
        # ---- the pauldrons: sharp, layered, a spike at the top
        for side in (-1, 1):
            def X(x):
                return x if side < 0 else ART_W - x
            tl = (-0.15, -0.1) if side < 0 else (0.22, 0.0)
            b = 0.04 if side < 0 else -0.08
            p.framed([(X(4), 186), (X(2), 164), (X(18), 158), (X(38), 152), (X(38), 170), (X(20), 188)], steel, red, inset=2,
                     r=3, tilt=(tl[0], 0.25), bias=b, engrave=False)
            p.framed([(X(2), 168), (X(0), 140), (X(12), 124), (X(36), 120), (X(46), 130), (X(40), 152), (X(18), 166)], steel,
                     red, inset=3, r=3, tilt=tl, bias=b)
            p.framed([(X(8), 130), (X(10), 96), (X(16), 116), (X(26), 118)], black, black, inset=1, r=2, depth=2,
                     tilt=(tl[0], -0.3), engrave=False)
        # the gorget
        p.framed([(38, 132), (48, 124), (60, 128), (72, 124), (82, 132), (76, 140), (60, 142), (44, 140)], steel, black,
                 inset=2, r=3, tilt=(-0.05, -0.3), engrave=False)
    with p.at(0, hy):
        neck(p, 52, 68, 104, 126, black)
        # ---- the crown: serrated black spikes rising from a band
        for k_, (bx, h, w, lean, side) in enumerate(((34, 30, 8, -6, -1), (44, 46, 9, -3, -1), (60, 64, 11, 0, 2),
                                                      (76, 46, 9, 3, 1), (86, 30, 8, 6, 1))):
            p.fm(p.poly(serrated(bx, 58, h, w, teeth=4 if h > 40 else 3, side=side, lean=lean)), black, radius=2, depth=2.5,
                 bias=0.05 if bx < 60 else -0.05, texture=0.04)
            # red light catching the inner edge
            p.stroke([(bx + (1 if bx < 60 else -1), 56), (bx + lean * 0.7, 58 - h * 0.7)], red[2])
        p.fm(p.poly([(34, 62), (44, 54), (60, 52), (76, 54), (86, 62), (76, 66), (60, 62), (44, 66)]), black, radius=3, depth=3)
        for gx in (44, 60, 76):
            gg = pl(t, 2, gx / 100.0)
            p.px(gx, 58 if gx != 60 else 56, mix((140, 10, 30), (255, 120, 140), gg))
        vm = helm(p, t, 60, 84, steel, black, red, brow=red, w=15, top=26, chin=30, void=(6.5, 15), dots=(255, 200, 210),
                  glow=redglow, neb=(255, 50, 70), seed=23, ndots=10)
        # the void burns red: a pulse from within and a scan bar
        d = np.hypot((XX - 60) / 7.0, (YY - 84 - p.dy) / 16.0)
        k = np.clip(1 - d, 0, 1) * (0.45 + 0.3 * pl(t, 2))
        sy_ = 70 + p.dy + int(((t * 2) % 1.0) * 34)
        k = k + 0.5 * (np.abs(YY - sy_) < 1) * (d < 1)
        kq = np.clip(np.floor(k * 5 + BAY) / 5, 0, 1)[..., None]
        p.rgb[vm] = (p.rgb.astype(float) * (1 - kq) + col3((255, 40, 70)) * kq)[vm].astype(np.uint8)
        # the cables from the crown, hanging to the shoulders
        for k_, pts in enumerate(([(40, 64), (16, 76), (12, 104), (24, 124)], [(46, 70), (34, 94), (40, 112), (34, 128)],
                                  [(74, 70), (88, 92), (80, 112), (88, 130)], [(80, 64), (106, 78), (110, 104), (98, 124)])):
            paths.append((cable(p, t, pts, wire, ph=0.2 * k_, amp=1.5, width=1.8), k_, hy))
    with p.at(0, by):
        # cables from the shoulders down the body
        for k_, pts in enumerate(([(18, 160), (2, 186), (24, 206), (10, 232)], [(102, 160), (118, 190), (96, 210), (108, 232)],
                                  [(34, 168), (50, 200), (30, 214), (44, 232)])):
            paths.append((cable(p, t, pts, wire, ph=0.5 + 0.2 * k_, amp=1.2, width=1.8), 4 + k_, by))
    sweep(p, t, (255, 230, 236), start=0.4, span=0.4, width=3.5, angle=0.8, amount=0.5)
    out, fig = finish(p, bg, back=(255, 40, 70), back_r=4.0, back_amt=0.5, rim=(255, 110, 140), rim2=(160, 200, 255),
                      rim_amt=0.4, fade=((24, 2, 10), 0.6, 140, 0.1))
    # sparks running down the cables
    for path, k_, dy in paths:
        for j in range(2):
            u = (t * 2 + k_ * 0.37 + j * 0.5) % 1.0
            i = min(len(path) - 1, int(u * (len(path) - 1)))
            x, y = path[i]
            put(out, x, y + dy, (255, 240, 220))
            put(out, x, y + dy - 1, (255, 120, 120), 0.6)
    # embers of sparks falling
    rng = np.random.RandomState(41)
    for i in range(12):
        ph, c, x0 = rng.uniform(0, 1), rng.randint(1, 3), rng.uniform(4, ART_W - 4)
        u = (t * c + ph) % 1.0
        put(out, x0 + 2 * math.sin(TAU * u * 2), -2 + u * (ART_H + 4), (255, 90, 90), 0.7 * (1 - u * 0.5))
    return out


def light_bar(img, t, x0, y0, x1, y1, core, halo, width=2.5, amt=0.8, ph=0.0, fig=None):
    """a long beam of light (a light-blade in the sky): a thin bright core, a soft halo, a glint running along it"""
    dx, dy = x1 - x0, y1 - y0
    L = math.hypot(dx, dy)
    ux, uy = dx / L, dy / L
    s = (XX + 0.5 - x0) * ux + (YY + 0.5 - y0) * uy
    d = np.abs((XX + 0.5 - x0) * -uy + (YY + 0.5 - y0) * ux)
    inside = (s >= 0) & (s <= L)
    k = np.exp(-(d / width) ** 2) * inside * (0.75 + 0.25 * pl(t, 2, ph))
    g = ((t * 1 + ph) % 1.0) * L
    k = k + 0.6 * np.exp(-((s - g) / 6.0) ** 2) * np.exp(-(d / (width * 1.5)) ** 2) * inside
    if fig is not None:
        k[fig] = 0
    out = blend_k(img, np.clip(k * 0.7, 0, 1) * amt, halo, steps=4)
    cm = (d < 0.8) & inside
    if fig is not None:
        cm &= ~fig
    out[cm] = out[cm] * 0.2 + col3(core) * 0.8
    return out


def saint_of_swords(t):
    """SAINT OF SWORDS - the blue king: royal blue plates in gold frames, a tall tiara of sword-like spikes, a void lit with
    pale blue stars. Our pose: his gauntlets rest on the pommel of a great sword of blue light held point-down before him
    (the reference shows light-blades in the sky only). Beams of light cross the night behind. Moves: light runs down the
    blade and its edges shimmer, glints run along the beams, breathing, the void twinkles, a gleam crosses the gold."""
    gold = ramp('#dcaa44', spread=0.8, hue_shift=0.07)
    blue = ramp('#2a5ac8', spread=0.62, hue_shift=0.08)
    pale = ramp('#7aa6e8', spread=0.5, hue_shift=0.08)
    steel = ramp('#a8b8d8', spread=0.55, hue_shift=0.1)
    dark = ramp('#1c2034', spread=0.6)
    bg = vgrad([(0.0, (6, 8, 30)), (0.5, (26, 36, 100)), (1.0, (10, 14, 50))], steps=14)
    bg = glow_bg(bg, 60, 70, 60, (90, 140, 255), amt=0.4, steps=7)
    twinkles(bg, 71, 60, t, (220, 236, 255), big=0.2)
    p = King()
    by, hy = rise(t, 2), rise(t, 2, -0.08)
    with p.at(0, by):
        # ---- the pauldrons
        for side in (-1, 1):
            def X(x):
                return x if side < 0 else ART_W - x
            tl = (-0.15, -0.1) if side < 0 else (0.22, 0.0)
            b = 0.04 if side < 0 else -0.08
            p.framed([(X(4), 180), (X(2), 160), (X(20), 154), (X(38), 148), (X(38), 166), (X(20), 182)], gold, blue, inset=2,
                     r=3, tilt=(tl[0], 0.25), bias=b, engrave=False)
            p.framed([(X(2), 164), (X(0), 138), (X(10), 120), (X(32), 116), (X(46), 124), (X(42), 148), (X(20), 164)], gold,
                     blue, inset=3, r=3.5, tilt=tl, bias=b)
            p.framed([(X(4), 130), (X(10), 104), (X(16), 112), (X(30), 112), (X(24), 124), (X(10), 134)], gold, pale, inset=2,
                     r=3, tilt=(tl[0], -0.35), bias=b + 0.04, engrave=False)
        # ---- the torso
        p.fm(p.poly([(28, 148), (36, 128), (84, 128), (92, 148), (90, 196), (86, 228), (34, 228), (30, 196)]), gold, metal=True,
             radius=8, depth=5)
        p.framed([(32, 146), (44, 134), (58, 138), (58, 160), (36, 166)], gold, blue, inset=2, r=3, tilt=(-0.15, -0.1))
        p.framed([(88, 146), (76, 134), (62, 138), (62, 160), (84, 166)], gold, blue, inset=2, r=3, tilt=(0.24, 0.0),
                 bias=-0.04)
        for k_, y_ in enumerate((178, 196, 214)):
            xin = 34 + 2 * k_
            p.framed([(xin, y_), (52, y_ - 4), (52, y_ + 12), (xin + 1, y_ + 14)], gold, blue, inset=2, r=3,
                     tilt=(-0.1, 0.1), engrave=False)
            p.framed([(120 - xin, y_), (68, y_ - 4), (68, y_ + 12), (119 - xin, y_ + 14)], gold, blue, inset=2, r=3,
                     tilt=(0.2, 0.1), engrave=False)
        # the great gold V collar
        p.framed([(30, 130), (42, 122), (60, 136), (78, 122), (90, 130), (72, 150), (60, 160), (48, 150)], gold, pale, inset=3,
                 r=3, tilt=(-0.05, -0.25), engrave=False)
    with p.at(0, hy):
        neck(p, 52, 68, 102, 128, dark)
        # ---- the tiara: sword-like spikes, the middle tallest
        for k_, (dx, h, w) in enumerate(((-24, 26, 6), (-17, 36, 7), (-9, 46, 7), (0, 56, 8), (9, 46, 7), (17, 36, 7),
                                        (24, 26, 6))):
            bx = 60 + dx
            lean = dx * 0.25
            pts = [(bx - w / 2, 64), (bx - w / 2 + lean * 0.7 + 0.8, 64 - h * 0.7), (bx + lean, 64 - h),
                   (bx + w / 2 + lean * 0.7 - 0.8, 64 - h * 0.7), (bx + w / 2, 64)]
            p.framed(pts, gold, steel, inset=1, r=1.5, depth=2, tilt=(0.02 * dx, -0.2), engrave=False)
            # the fuller: a dark groove down the middle, lit on one side
            p.stroke([(bx, 60), (bx + lean * 0.75, 64 - h * 0.75)], steel[1])
            p.stroke([(bx - 1, 60), (bx - 1 + lean * 0.75, 64 - h * 0.75)], steel[4] if dx <= 0 else steel[3])
            # a gold collar at the base of each
            p.fm(p.poly([(bx - w / 2 - 1, 66), (bx + w / 2 + 1, 66), (bx + w / 2, 60), (bx - w / 2, 60)]), gold, metal=True,
                 radius=1.5, depth=1.5)
        helm(p, t, 60, 82, gold, blue, pale, brow=pale, w=15, top=28, chin=30, void=(6, 15), dots=(230, 240, 255),
             glow=(110, 170, 255), neb=(60, 110, 230), seed=29)
    with p.at(0, by):
        # ---- the great sword, point down: blade of light below the guard, the hilt in his gauntlets
        bx = 60
        blade_m = p.poly([(bx - 6, 186), (bx + 7, 186), (bx + 6, 232), (bx - 5, 232)])
        sh = pl(t, 4, 0.0)
        u = (XX - bx - 0.5) / 6.0
        k = np.clip(1 - np.abs(u), 0, 1)
        run = np.exp(-(((YY - 186 - p.dy) - ((t * 2) % 1.0) * 60) / 6.0) ** 2)
        lev = np.clip(k * 0.8 + 0.25 * run + 0.1 * sh, 0, 1)
        levq = np.floor(lev * 4 + BAY) / 4
        cc = stops_at([(0.0, (30, 80, 220)), (0.5, (110, 200, 255)), (1.0, (240, 250, 255))], levq)
        p.rgb[blade_m] = cc[blade_m].astype(np.uint8)
        p.a |= blade_m
        # the crossguard
        p.framed([(bx - 22, 180), (bx - 8, 176), (bx + 8, 176), (bx + 22, 180), (bx + 24, 186), (bx + 8, 188), (bx - 8, 188),
                  (bx - 24, 186)], gold, steel, inset=2, r=2.5, depth=2.5, tilt=(0, -0.3), engrave=False)
        gg = pl(t, 2, 0.3)
        p.fm(p.ellipse(bx + 0.5, 182, 3.4, 3.4), ramp(mix((40, 90, 220), (160, 220, 255), gg), spread=0.6), radius=1.6,
             depth=1.6, bias=0.15)
        # the grip and the pommel
        p.fm(p.poly([(bx - 2, 150), (bx + 3, 150), (bx + 3, 177), (bx - 2, 177)]), dark, radius=1.5, depth=1.5)
        p.fm(p.ellipse(bx + 0.5, 148, 5, 5), gold, metal=True, radius=2.5, depth=2.5)
        p.px(bx - 1, 146, gold[4])
        # forearms from the pauldrons, the gauntlets folded over the grip
        for side in (-1, 1):
            def X(x):
                return x if side < 0 else ART_W - x
            p.framed([(X(16), 196), (X(10), 176), (X(22), 162), (X(48), 156), (X(54), 168), (X(30), 190)], gold, blue, inset=2,
                     r=3, tilt=((-0.1 if side < 0 else 0.2), 0.0), engrave=False)
        p.framed([(bx - 10, 158), (bx + 10, 156), (bx + 12, 166), (bx - 10, 168)], gold, steel, inset=2, r=2.5, depth=2.5,
                 tilt=(0.1, -0.2), engrave=False)
        p.framed([(bx - 11, 166), (bx + 11, 165), (bx + 10, 175), (bx - 10, 176)], gold, steel, inset=2, r=2.5, depth=2.5,
                 tilt=(-0.05, -0.1), engrave=False)
        for x_ in (bx - 5, bx, bx + 5):
            p.stroke([(x_, 159), (x_, 166)], steel[1])
    sweep(p, t, (255, 248, 230), start=0.6, span=0.4, width=3.5, angle=0.8, amount=0.55)
    out, fig = finish(p, bg, back=(110, 170, 255), back_r=4.0, back_amt=0.5, rim=(120, 240, 255), rim2=(255, 220, 160),
                      rim_amt=0.4, fade=((8, 10, 40), 0.55, 140, 0.08))
    # beams of light behind (drawn over the background only)
    for (x0, y0, x1, y1, ph) in ((-10, 20, 130, 110, 0.0), (130, 6, -10, 150, 0.4), (-10, 120, 50, -10, 0.7)):
        out = light_bar(out, t, x0, y0, x1, y1, (230, 245, 255), (80, 150, 255), width=2.5, amt=0.75, ph=ph, fig=fig)
    # the blade's glow on the armour round it
    d = np.abs(XX - 60.5)
    k = np.clip(1 - (d - 6) / 9.0, 0, 1) * (YY >= 188 + by) * (d > 6.5) * (0.45 + 0.15 * pl(t, 4))
    out = blend_k(out, k, (90, 180, 255), steps=4)
    return out


def black_hole(bg, t, cx, cy, r, ring, disk_hot, disk_cool, tilt=0.22):
    """a black hole: a dark disc, a thin bright photon ring, a tilted accretion disc whose bright clumps go round once
    per loop (the near side drawn by the caller in front of the figure if wanted), a lensing glow"""
    d = np.hypot(XX + 0.5 - cx, YY + 0.5 - cy)
    out = glow_bg(bg, cx, cy, r * 2.4, ring, amt=0.35, steps=6, power=2.0)
    # the accretion disc: an ellipse band; angle round the centre gives the clump pattern and the doppler brightening
    ex = (XX + 0.5 - cx) / (r * 2.0)
    ey = (YY + 0.5 - cy) / (r * 2.0 * tilt)
    rr = np.hypot(ex, ey)
    ang = np.arctan2(ey, ex)
    band = np.clip(1 - np.abs(rr - 0.72) / 0.26, 0, 1)
    clumps = 0.6 + 0.4 * np.cos(5 * (ang - TAU * t)) * np.cos(3 * (ang - TAU * t) + 1.0)
    dop = 0.55 + 0.45 * np.cos(ang + 0.3)
    k = band * clumps * dop
    behind = (YY + 0.5 < cy)   # the far half passes behind the hole
    kq = np.clip(np.floor(k * 6 + BAY) / 6, 0, 1)
    c = stops_at([(0.0, disk_cool), (0.6, disk_hot), (1.0, (255, 250, 240))], kq)
    m = kq > 0
    far = m & behind
    out[far] = out[far] * (1 - kq[far, None]) + c[far] * kq[far, None]
    # the hole and its ring
    hole = d <= r
    out[hole] = (2, 0, 4)
    ringm = (d > r) & (d <= r + 1.6)
    out[ringm] = out[ringm] * 0.2 + col3(ring) * 0.8
    near = m & ~behind
    out[near] = out[near] * (1 - kq[near, None]) + c[near] * kq[near, None]
    return out


def sickening_lurch(t):
    """SICKENING LURCH - the flesh king: the Mahact void face and a crest of black plates half swallowed by a swelling mass
    of pink flesh studded with red eyes; teal plates of armour on the other side, fronds along the flesh. A black hole
    behind, its disc turning. Our pose: the flesh climbs the LEFT side (the reference: the right), the crest fans right.
    Moves: the flesh swells and settles in slow waves, the eyes blink each on its own beat, the fronds sway, the black hole's
    disc turns, the void twinkles."""
    flesh = ramp('#c47888', spread=0.6, hue_shift=0.08)
    flesh2 = ramp('#a85a72', spread=0.6, hue_shift=0.08)
    teal = ramp('#2e7a76', spread=0.6, hue_shift=0.08)
    tealf = ramp('#1a3a3c', spread=0.6)
    black = ramp('#24202a', spread=0.6, hue_shift=0.05)
    steel = ramp('#8a8c9c', spread=0.55)
    eye = ramp('#d01a2a', spread=0.6)
    bg = vgrad([(0.0, (10, 4, 22)), (0.5, (46, 16, 56)), (1.0, (16, 8, 26))], steps=12)
    twinkles(bg, 81, 70, t, (240, 220, 255), big=0.15)
    bg = black_hole(bg, t, 60, 66, 36, (255, 200, 230), (255, 170, 120), (160, 40, 120), tilt=0.2)
    p = King()
    by, hy = rise(t, 2), rise(t, 2, -0.08)

    def mass(lumps, amp=1.0, rp=flesh):
        """one organic mass from swelling lumps: filled as one, with folds where the lumps overlap"""
        ms = []
        for (cx, cy, rx, ry, ph) in lumps:
            s = amp * wv(t, 1, ph)
            ms.append(p.ellipse(cx, cy, rx + s, ry + s * 0.8))
        u = np.zeros_like(ms[0])
        for m in ms:
            u |= m
        p.fm(u, rp, radius=12, depth=7, texture=0.12, seed=3)
        for i, m in enumerate(ms):
            others = np.zeros_like(m)
            for j, m2 in enumerate(ms):
                if j < i:
                    others |= m2
            edge = m & ~ndimage.binary_erosion(m) & others
            p.rgb[edge] = rp[1]
            lit = np.zeros_like(edge)
            lit[1:, :] = edge[:-1, :]
            lit &= m & ~edge
            p.rgb[lit] = rp[3]
        return u

    with p.at(0, by):
        # ---- teal armour on the right side (viewer's right): chest plates and a layered pauldron
        p.fm(p.poly([(64, 140), (96, 134), (100, 232), (64, 232)]), tealf, radius=6, depth=4)
        for k_, y_ in enumerate((150, 172, 194, 216)):
            p.framed([(66, y_), (98, y_ - 4), (98, y_ + 16), (66, y_ + 20)], tealf, teal, inset=2, r=3, tilt=(0.16, 0.05 * k_),
                     engrave=False)

        def X(x):
            return ART_W - x
        p.framed([(X(4), 190), (X(2), 168), (X(20), 162), (X(38), 156), (X(38), 174), (X(20), 192)], tealf, teal, inset=2,
                 r=3, tilt=(0.22, 0.25), bias=-0.08, engrave=False)
        p.framed([(X(2), 172), (X(0), 146), (X(10), 128), (X(32), 122), (X(46), 130), (X(42), 154), (X(20), 172)], tealf,
                 teal, inset=3, r=3.5, tilt=(0.22, 0.0), bias=-0.08)
        p.framed([(X(4), 138), (X(10), 112), (X(16), 120), (X(30), 120), (X(24), 132), (X(10), 142)], tealf, teal, inset=2,
                 r=3, tilt=(0.22, -0.35), bias=-0.04, engrave=False)
        # ---- the flesh: lumps swelling up the left side of the body
        mass(((30, 214, 30, 26, 0.0), (52, 196, 26, 24, 0.2), (22, 170, 22, 22, 0.35), (46, 158, 20, 18, 0.5),
              (68, 216, 16, 18, 0.65), (32, 132, 18, 16, 0.8), (14, 196, 14, 18, 0.1), (50, 132, 12, 12, 0.9)))
        # veins
        for pts in ([(10, 180), (24, 170), (34, 176), (44, 168)], [(26, 220), (40, 206), (56, 210)], [(30, 146), (38, 136)],
                    [(56, 186), (64, 178)]):
            p.stroke(pts, flesh2[1])
    with p.at(0, hy):
        # ---- the crest: black plates fanning up to the right from behind the head
        for k_, (bx, by_, ang, L, w) in enumerate(((60, 58, 2, 44, 10), (66, 58, 16, 46, 10), (71, 62, 30, 42, 10),
                                                   (74, 70, 46, 34, 9), (76, 78, 62, 26, 8))):
            sw = iw(t, 1, 1, 0.2 * k_) if k_ in (1, 3) else 0
            p.framed(chisel(bx, by_ + sw, ang, L, w, slant=1.0, taper=0.15, side=1), steel, black, inset=2, r=2, depth=2.5,
                     tilt=(0.1, -0.2), engrave=False)
        # the dark helm shell, the void
        shell = [(46, 96), (44, 72), (48, 56), (60, 50), (72, 56), (76, 72), (74, 96), (66, 106), (54, 106)]
        p.framed(shell, steel, black, inset=2, r=5, depth=4, tilt=(0.0, -0.1), pr=10, pdepth=2.5, engrave=False)
        vm = (p.ellipse(60, 78, 8, 18) & (p.yy < 94 + p.dy)) | p.poly([(53, 90), (67, 90), (60, 102)])
        void_face(p, vm, t, (250, 250, 255), (200, 190, 255), seed=37, n=10, neb=(60, 40, 90))
        # fangs at the edge of the void
        for (fx, fy, dx) in ((52, 84, 3), (53, 90, 3), (68, 84, -3)):
            p.fm(p.poly([(fx, fy), (fx, fy + 3), (fx + dx, fy + 2)]), ramp('#e8d8a0', spread=0.5), radius=1, depth=1)
        # ---- the flesh swallowing the left side of the head
        mass(((40, 86, 13, 22, 0.15), (44, 64, 10, 12, 0.45), (36, 110, 15, 14, 0.7), (48, 104, 8, 8, 0.3)), amp=0.8)
        p.stroke([(34, 70), (40, 80), (38, 96)], flesh2[1])
    # ---- the red eyes, each blinking on its own beat
    eyes = ((40, 66, 2.6, 0.1, hy), (44, 80, 3.0, 0.35, hy), (36, 92, 2.4, 0.6, hy), (26, 168, 4.2, 0.2, by),
            (46, 196, 4.6, 0.5, by), (20, 210, 3.4, 0.8, by), (60, 214, 3.0, 0.05, by))
    for (ex, ey, er, ph, dy) in eyes:
        with p.at(0, dy):
            p.fm(p.ellipse(ex, ey, er + 1.2, er + 1.0), flesh2, radius=2, depth=2)
            u = (t * 1 + ph) % 1.0
            shut = u < 0.06
            if shut:
                p.stroke([(ex - er, ey), (ex + er, ey)], flesh2[0])
            else:
                p.fm(p.ellipse(ex, ey, er, er * 0.9), eye, radius=er, depth=er * 0.8, bias=0.05)
                p.px(int(ex - er * 0.4), int(ey - er * 0.4), (255, 230, 230))
                if er > 3.5:
                    p.px(int(ex - er * 0.4) + 1, int(ey - er * 0.4), (255, 180, 180))
    # ---- fronds along the flesh edge, swaying
    with p.at(0, by):
        for k_, (x0, y0, ang, L) in enumerate(((10, 150, -40, 14), (16, 136, -20, 12), (6, 176, -70, 12), (62, 186, 20, 10),
                                               (70, 206, 40, 12), (40, 122, -10, 10))):
            s = wv(t, 1, k_ * 0.17) * 6
            a = math.radians(ang + s)
            tip = (x0 + L * math.sin(a), y0 - L * math.cos(a))
            mid = (x0 + L * 0.5 * math.sin(a - 0.3), y0 - L * 0.5 * math.cos(a - 0.3))
            p.fm(p.poly(ribbon(bezier([(x0, y0), mid, tip], 12), 3, 1)), teal, radius=1.5, depth=1.5)
    sweep(p, t, (220, 255, 250), start=0.2, span=0.4, width=3.5, angle=0.8, amount=0.45)
    out, fig = finish(p, bg, back=(255, 140, 200), back_r=4.0, back_amt=0.45, rim=(120, 255, 230), rim2=(255, 200, 220),
                      rim_amt=0.35, fade=((14, 6, 22), 0.55, 140, 0.06))
    return out


KINGS = [
    ('avarice', 'Avarice Rex', avarice_rex),
    ('janovet', "El'Nen Janovet", el_nen_janovet),
    ('viroset', 'Il Na Viroset', il_na_viroset),
    ('lakoe', 'Il Sai Lakoe', il_sai_lakoe),
    ('aur', 'Radiant Aur', radiant_aur),
    ('ruby', 'Ruby Monarch', ruby_monarch),
    ('saint', 'Saint of Swords', saint_of_swords),
    ('lurch', 'Sickening Lurch', sickening_lurch),
]


# ------------------------------------------------------------------ output
def palette_of(frames, n=128):
    """one palette for every frame of a picture (median cut over a montage of them)"""
    sample = np.concatenate([f for f in frames[::4]], axis=1).astype(np.uint8)
    pim = Image.fromarray(sample).quantize(colors=n, method=Image.MEDIANCUT, dither=Image.Dither.NONE)
    return pim


def render(fn, n=N_FRAMES):
    return [np.clip(fn(i / n), 0, 255) for i in range(n)]


def main():
    out = sys.argv[1] if len(sys.argv) > 1 else '.'
    want = sys.argv[2].split(',') if len(sys.argv) > 2 else None
    os.makedirs(out, exist_ok=True)
    sheet = []
    for key, name, fn in KINGS:
        if want and key not in want:
            continue
        fr = render(fn)
        pal = palette_of(fr)
        q = [Image.fromarray(f.astype(np.uint8)).quantize(palette=pal, dither=Image.Dither.NONE) for f in fr]
        strip = Image.new('P', (ART_W * len(q), ART_H))
        strip.putpalette(pal.getpalette())
        for i, im in enumerate(q):
            strip.paste(im, (i * ART_W, 0))
        strip.save(os.path.join(out, key + '_strip.png'), optimize=True)
        rgb = [im.convert('RGB').resize((ART_W * 2, ART_H * 2), Image.NEAREST) for im in q]
        rgb[0].save(os.path.join(out, key + '.gif'), save_all=True, append_images=rgb[1:], duration=FRAME_MS, loop=0)
        sheet.append((name, q[0].convert('RGB'), q[len(q) // 2].convert('RGB')))
        print(key, 'colours', len(set(strip.getdata())))
    if sheet:
        S = 2
        cw = ART_W * S
        im = Image.new('RGB', (len(sheet) * (cw + 8) + 8, 2 * (ART_H * S + 8) + 28), (16, 14, 22))
        d = ImageDraw.Draw(im)
        for i, (name, a, b) in enumerate(sheet):
            x = 8 + i * (cw + 8)
            im.paste(a.resize((cw, ART_H * S), Image.NEAREST), (x, 8))
            im.paste(b.resize((cw, ART_H * S), Image.NEAREST), (x, 16 + ART_H * S))
            d.text((x + 4, 2 * (ART_H * S + 8) + 10), name, fill=(230, 220, 255))
        im.save(os.path.join(out, 'sheet.png'))


if __name__ == '__main__':
    main()
