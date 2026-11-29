"""Twilight's Fall: the eight Mahact kings' codec portraits for negotiations (owner 2026-11-26 12:23: "Let's do the faction
heads for negotiations"), after his "Faction heads for negotiations" pictures (<the owner's desktop>/Claude TI4 Project/New
Assets/Use for Faction Portrait/Twilight's Fall/Faction heads for negotiations; copies in docs/owner/art/twilights_fall_mahact).
The pictures are REFERENCE ONLY (owner's art rule + Matt / Asmodee): drawn here in code with the kit (pix.py) as our own pixel
art, in the round-2 codec style (faces_v2.py): the kings' colours, crests and signature things kept, our own drawing.

Keys follow the AsyncTI4 Twilight's Fall factions (by colour): avarice = yellow, janovet = pink, viroset = purple, lakoe = green,
aur = orange, ruby = red, saint = blue, lurch = black.

Usage: python3 faces_tf.py OUTDIR  ->  sheet_faces_tf.png (4x, frames t=0 and t=0.5) + anim_<key>.gif (4x)"""
import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import numpy as np  # noqa: E402
from PIL import Image, ImageDraw  # noqa: E402
from scipy import ndimage  # noqa: E402

from pix import (Portrait, ramp, hexrgb, breath, sway, pulse, blink, mix, wave, bezier, ribbon, FRAMES,  # noqa: E402
                 save_gif)
from faces_v2 import painted_bg, bg_px, BAYER, _vnoise  # noqa: E402

TAU = 2 * math.pi


def c3(c):
    return np.array(hexrgb(c) if isinstance(c, str) else c, float)


# ---------------------------------------------------------------------------------------------------------------
# shared Mahact parts
def plate(p, pts, frame, panel, inset=2, r=2.5, depth=2.5, bias=0.0, tilt=(0.0, 0.0), mask=None, hi=True, pr=4.0, pd=2.2):
    """an armour plate: a gold (frame) border round a coloured (panel) facet, the facet turned by tilt (negative = toward the
    light at the upper left), a bright bevel along its lit edges. Returns the plate's mask."""
    m = p.poly(pts) if mask is None else mask
    if not m.any():
        return m
    p.fill(m, frame, radius=r, depth=depth, bias=bias)
    inner = ndimage.binary_erosion(m, iterations=inset)
    if inner.any():
        p.fill(inner, panel, radius=pr, depth=pd, bias=bias + 0.02, tilt=tilt, edge=False)
        if hi and inner.sum() >= 16:   # thin plates: no bevel (it would turn them white)
            up = np.zeros_like(inner)
            up[1:, :] = ~inner[:-1, :]
            lf = np.zeros_like(inner)
            lf[:, 1:] = ~inner[:, :-1]
            dn = np.zeros_like(inner)
            dn[:-1, :] = ~inner[1:, :]
            rt = np.zeros_like(inner)
            rt[:, :-1] = ~inner[:, 1:]
            p.rgb[inner & (up | lf) & ~(dn | rt)] = panel[-1]
            p.rgb[inner & (dn | rt) & ~(up | lf)] = panel[1]
    return m


def chisel(bx, by, ang, L, w, slant=0.9, taper=0.15, side=1):
    """a crest plate: parallel sides, a slanted (chisel) tip; base centre (bx, by), angle (0 = up, + = right), length L"""
    a = math.radians(ang)
    ux, uy = math.sin(a), -math.cos(a)
    nx, ny = -uy, ux
    wt = w * (1 - taper)
    long_, short_ = (L, L - w * slant) if side > 0 else (L - w * slant, L)
    return [(bx - nx * w / 2, by - ny * w / 2), (bx + nx * w / 2, by + ny * w / 2),
            (bx + nx * wt / 2 + ux * long_, by + ny * wt / 2 + uy * long_), (bx - nx * wt / 2 + ux * short_, by - ny * wt / 2 + uy * short_)]


def void(p, mask, t, dots, glow, seed=1, n=7, neb=(40, 50, 140), drift=3.0):
    """the Mahact face: a cosmic void - deep dark space, a faint nebula turning inside, a few lights that twinkle"""
    if not mask.any():
        return
    a = TAU * t
    nz = _vnoise((p.xx + drift * math.cos(a)) / 3.0, (p.yy + drift * math.sin(a)) / 3.0)
    lo = np.array((3, 3, 12), float)
    hi = c3(neb)
    col = lo + (hi - lo) * (np.clip(nz - 0.35, 0, 1) ** 1.4)[..., None] * 0.9
    p.rgb[mask] = col[mask].astype(np.uint8)
    p.a |= mask
    ys, xs = np.nonzero(mask)
    cx, cy = xs.mean(), ys.mean()
    inner = ndimage.binary_erosion(mask)
    rng = np.random.RandomState(seed)
    placed, tries = 0, 0
    while placed < n and tries < 300:
        tries += 1
        x = int(round(cx + rng.normal(0, 1.4)))
        y = int(round(cy - 1 + rng.normal(0, 2.6)))
        if not (0 <= x < 64 and 0 <= y < 64) or not inner[y, x]:
            continue
        k = pulse(t, rng.uniform(0, 1), rng.randint(1, 3))
        p.rgb[y, x] = mix(mix(lo, glow, 0.5), dots, k)
        placed += 1


def helm(p, t, cx, cy, frame, shell, cheek, w=8, top=15, chin=14, vrx=3.6, vry=8.0, tl=0.0, **vk):
    """the Mahact helm at codec size: a pointed-arch shell, two cheek plates closing to a narrow chin, the void
    (cx, cy) = the void's centre"""
    shell_pts = [(cx - w, cy + 10), (cx - w - 1, cy), (cx - w + 1, cy - 7), (cx - w + 4, cy - 12), (cx, cy - top),
                 (cx + w - 4, cy - 12), (cx + w - 1, cy - 7), (cx + w + 1, cy), (cx + w, cy + 10), (cx + 3, cy + chin),
                 (cx - 3, cy + chin)]
    plate(p, shell_pts, frame, shell, inset=2, r=4, depth=4, tilt=(-0.05 + tl, -0.12))
    for side in (-1, 1):
        plate(p, [(cx + side * (w + 1), cy - 4), (cx + side * 4, cy - 8), (cx + side * 2, cy + 7), (cx, cy + chin + 1),
                  (cx + side * 6, cy + chin - 3), (cx + side * w, cy + 6)], frame, cheek, inset=1, r=1.5, depth=1.5,
              bias=0.03 if side < 0 else -0.05, tilt=(side * 0.22 + tl, 0.0))
    vm = (p.ellipse(cx, cy, vrx, vry) & (p.yy < cy + vry * 0.7 + p.dy)) | p.poly([(cx - vrx + 0.5, cy + vry * 0.55),
                                                                                (cx + vrx - 0.5, cy + vry * 0.55),
                                                                                (cx, cy + vry * 1.4)])
    rim = ndimage.binary_dilation(vm) & ~vm
    p.rgb[rim] = frame[0]
    p.a |= rim
    void(p, vm, t, **vk)
    return vm


def crown(p, t, cx, cy, frame, panels, n=7, arc=80, rx=8.0, ry=12.0, lens=None, w=4.5, tip='chisel', rise=0.55,
          sway_ids=(), tl=0.0):
    """a Mahact crown seen front-on: plates set round the upper outline of the helm (from temple over the top to temple),
    each pointing up and out - the crown is part of the helm, not a crest along its top. Drawn BEFORE the helm (the shell
    hides their roots). (cx, cy) = the helm's (void's) centre; arc = degrees either side of straight up"""
    lens = lens or [14] * n
    order = sorted(range(n), key=lambda k: -abs(k - (n - 1) / 2.0))   # outer plates first, the middle on top
    for k in order:
        u = (k / (n - 1.0)) * 2 - 1 if n > 1 else 0.0
        a0 = math.radians(u * arc)
        bx, by = cx + rx * math.sin(a0), cy - ry * math.cos(a0)
        d = u * arc * rise
        s = sway(t, 0.17 * k, 1) if k in sway_ids else 0
        L = lens[k]
        a = math.radians(d)
        ux, uy = math.sin(a), -math.cos(a)
        nx, ny = -uy, ux
        if tip == 'chisel':
            pts = chisel(bx, by + s, d, L, w, slant=1.0, taper=0.2, side=1 if u > 0 else -1)
        elif tip == 'diamond':
            pts = [(bx, by + s), (bx + nx * w / 2 + ux * L * 0.5, by + s + ny * w / 2 + uy * L * 0.5), (bx + ux * L, by + s + uy * L),
                   (bx - nx * w / 2 + ux * L * 0.5, by + s - ny * w / 2 + uy * L * 0.5)]
        else:   # a blade: straight sides, a pointed tip
            pts = [(bx - nx * w / 2, by + s - ny * w / 2), (bx - nx * w / 2 + ux * L * 0.72, by + s - ny * w / 2 + uy * L * 0.72),
                   (bx + ux * L, by + s + uy * L), (bx + nx * w / 2 + ux * L * 0.72, by + s + ny * w / 2 + uy * L * 0.72),
                   (bx + nx * w / 2, by + s + ny * w / 2)]
        panel = panels[k % len(panels)]
        plate(p, pts, frame, panel, inset=1, r=1.3, depth=1.7, tilt=(0.22 * math.sin(a) + tl, -0.18),
              bias=0.03 if u < 0 else -0.04)


def circlet(p, t, cx, y, half, frame, gem=None, ph=0.0):
    """the crown's band across the brow of the helm, in front, a gem at its middle"""
    p.fill(p.poly([(cx - half, y + 1), (cx - half + 2, y - 1), (cx, y - 2), (cx + half - 2, y - 1), (cx + half, y + 1),
                   (cx + half - 1, y + 3), (cx, y + 1), (cx - half + 1, y + 3)]), frame, radius=1.5, depth=1.8)
    p.stroke([(cx - half + 2, y), (cx, y - 1), (cx + half - 2, y)], frame[-1])
    if gem is not None:
        g = pulse(t, ph, 2)
        p.fill(p.poly([(cx, y - 3), (cx + 2, y), (cx, y + 2), (cx - 2, y)]), ramp(mix(c3(gem) * 0.5, gem, g), spread=0.6),
               radius=1, depth=1.2, bias=0.1)
        p.px(int(cx) - 1, y - 1, mix(gem, (255, 255, 255), 0.4 + 0.5 * g))


def neck(p, x0, x1, y0, y1, dark):
    p.fill(p.poly([(x0, y0), (x1, y0), (x1 + 1, y1), (x0 - 1, y1)]), dark, radius=2, depth=2)
    for y in range(y0 + 1, y1, 2):
        p.stroke([(x0, y), (x1, y)], dark[0])


def pauldron(p, side, frame, panel, top_panel=None, y=40, tl=None, flare=True, w=22):
    """a rounded shoulder at the frame's edge: a domed plate with a gold rim, a lame under it, and (flare) a pointed plate
    rising at the outer edge; side -1 = the viewer's left"""
    def X(x):
        return x if side < 0 else 63 - x
    b = 0.0 if side < 0 else -0.12
    # the lame
    yy = y + 13
    p.fill(p.poly([(X(-3), yy), (X(13), yy - 1), (X(15), yy + 5), (X(-3), yy + 7)]), panel, radius=2, depth=2, bias=b - 0.1)
    p.stroke([(X(-2), yy + 6), (X(14), yy + 4)], frame[2])
    if flare:
        plate(p, [(X(-2), y + 5), (X(-1), y - 4), (X(1), y - 11), (X(5), y - 5), (X(11), y - 3), (X(9), y + 3)], frame,
              top_panel if top_panel is not None else panel, inset=1, r=1.5, depth=1.5, tilt=(0.15 * side, -0.3), bias=b)
    dome = p.poly([(X(-3), y + 14), (X(-2), y + 4), (X(3), y - 1), (X(10), y - 2), (X(16), y + 1), (X(18), y + 7), (X(16), y + 13),
                   (X(8), y + 15)])
    p.fill(dome, panel, radius=6, depth=4, bias=b - 0.06)
    p.stroke([(X(-2), y + 13), (X(8), y + 14), (X(16), y + 12)], frame[3])
    p.stroke([(X(-2), y + 14), (X(8), y + 15), (X(16), y + 13)], frame[1])
    p.stroke([(X(1), y + 2), (X(8), y - 1), (X(15), y + 2)], frame[3] if side < 0 else frame[2])


def breastplate(p, t, frame, panel, base=None, gem=None, y=40, gem_ph=0.0):
    """the Mahact breastplate at codec size: a base (gold), two pectoral plates, two rows of small belly plates, a keel
    down the middle with a gem that pulses"""
    p.fill(p.poly([(12, 66), (14, 46), (21, y - 2), (43, y - 2), (50, 46), (52, 66)]), base if base is not None else frame,
           radius=5, depth=4)
    plate(p, [(16, y + 9), (22, y + 3), (30, y + 5), (30, y + 15), (19, y + 17)], frame, panel, tilt=(-0.15, -0.1))
    plate(p, [(48, y + 9), (42, y + 3), (34, y + 5), (34, y + 15), (45, y + 17)], frame, panel, tilt=(0.22, 0.0), bias=-0.04)
    for k, yy in enumerate((y + 19, y + 24)):
        plate(p, [(19 + k, yy), (30, yy + 1), (30, yy + 4), (20 + k, yy + 4)], frame, panel, inset=1, pr=2, pd=1.5,
              tilt=(-0.1, 0.1 + 0.1 * k))
        plate(p, [(45 - k, yy), (34, yy + 1), (34, yy + 4), (44 - k, yy + 4)], frame, panel, inset=1, pr=2, pd=1.5,
              tilt=(0.2, 0.1 + 0.1 * k))
    p.stroke([(32, y + 2), (32, 66)], frame[-1])
    p.stroke([(33, y + 3), (33, 66)], frame[1])
    if gem is not None:
        g = pulse(t, gem_ph, 2)
        p.fill(p.poly([(32, y + 7), (35, y + 10), (32, y + 14), (29, y + 10)]), frame, radius=1.5, depth=1.5)
        p.fill(p.poly([(32, y + 8), (34, y + 10), (32, y + 13), (30, y + 10)]), ramp(mix(c3(gem) * 0.45, gem, g), spread=0.6),
               radius=1.2, depth=1.2, bias=0.1)
        p.px(31, y + 9, mix(gem, (255, 255, 255), 0.5 + 0.5 * g))


def gleam(p, t, mask, col=(255, 250, 225), start=0.0, span=0.4, width=1.6, amount=0.6):
    """a band of light crossing the gold once per loop"""
    s = (t - start) % 1.0
    if s > span:
        return
    s /= span
    proj = p.xx * 0.7 + p.yy * 0.7
    c = -6 + (64 * 1.4 + 12) * s
    k = np.exp(-((proj - c) ** 2) / (2 * width * width)) * mask
    hit = k > 0.2
    p.rgb[hit] = (p.rgb[hit] * (1 - k[hit, None] * amount) + c3(col) * k[hit, None] * amount).astype(np.uint8)


def gold_mask(p, gold):
    """the pixels painted in the gold ramp (for the gleam)"""
    g = np.zeros((64, 64), bool)
    for c in gold[2:]:
        g |= np.all(p.rgb == np.array(c, np.uint8), axis=2)
    return g & p.a


def grad_bg(p, top, bottom, steps=6, glow=None):
    """a dithered vertical gradient backdrop (+ optional glow (cx, cy, r, colour, amount))"""
    yy, xx = p.yy, p.xx
    u = yy / 63.0
    uq = np.floor(u * steps + BAYER[yy % 4, xx % 4]) / steps
    bg = c3(top) + (c3(bottom) - c3(top)) * uq[..., None]
    if glow:
        cx, cy, r, col, amt = glow
        k = np.clip(1 - np.hypot(xx + 0.5 - cx, yy + 0.5 - cy) / r, 0, 1) ** 1.4
        kq = np.floor(k * 5 + BAYER[yy % 4, xx % 4]) / 5 * amt
        bg = bg * (1 - kq[..., None]) + c3(col) * kq[..., None]
    p.bg = bg.clip(0, 255).astype(np.uint8)
    p.backdrop = tuple(int(v) for v in c3(top))


def stars(p, seed, n, t, col=(220, 220, 255), box=(0, 0, 64, 64)):
    rng = np.random.RandomState(seed)
    for _ in range(n):
        x, y = rng.randint(box[0], box[2]), rng.randint(box[1], box[3])
        k = pulse(t, rng.uniform(0, 1), rng.randint(1, 3))
        if k > 0.25:
            bg_px(p, x, y, mix(tuple(int(v) for v in p.bg[y, x]), col, 0.3 + 0.7 * k))


def motes(p, t, seed, n, col_a, col_b, rise=64, up=True, box=(0, 64), cycles=(1, 3)):
    """particles drifting up (or falling), drawn last"""
    rng = np.random.RandomState(seed)
    for _ in range(n):
        x0, ph, c = rng.uniform(box[0], box[1]), rng.uniform(0, 1), rng.randint(cycles[0], cycles[1])
        u = (t * c + ph) % 1.0
        y = (66 - u * (rise + 4)) if up else (-2 + u * (rise + 4))
        x = x0 + sway(t, ph, 1, 2)
        if 0 <= y < 64 and u < 0.92:
            p.px(int(round(x)), int(round(y)), mix(col_a, col_b, u))


def light(p, x, y, col, k=1.0):
    """a single bright pixel blended over whatever is there"""
    if 0 <= x < 64 and 0 <= y < 64:
        p.rgb[y, x] = (p.rgb[y, x] * (1 - k) + c3(col) * k).astype(np.uint8)
        p.a[y, x] = True


# ---------------------------------------------------------------------------------------------------------------
def avarice(t=0.0):
    """AVARICE REX (yellow) - the gold king: ivory-silver plates in heavy gold frames, a yellow silk mantle at the throat, a
    crest of plates swept back to the left (he faces a little to the right), a void lit with green stars; a gold trident
    sceptre at his side; a dark gold curtain behind. Moves: breathing, the head a beat later, the void twinkles, the
    sceptre's gem pulses, a gleam runs over the gold, coins glint as they fall."""
    p = Portrait()
    grad_bg(p, (34, 22, 12), (70, 46, 18), steps=5, glow=(34, 18, 34, (150, 110, 46), 0.7))
    for x in range(64):  # curtain folds
        f = math.sin(x * 0.9) * 0.5 + 0.5
        for y in range(64):
            if f > 0.75:
                bg_px(p, x, y, mix(tuple(int(v) for v in p.bg[y, x]), (170, 126, 54), 0.35))
            elif f < 0.2:
                bg_px(p, x, y, mix(tuple(int(v) for v in p.bg[y, x]), (16, 8, 10), 0.4))
    gold = ramp('#d6a238', spread=0.82, hue_shift=0.07)
    silver = ramp('#959bb0', spread=0.6, hue_shift=0.12)
    silk = ramp('#f0c414', spread=0.6)
    dark = ramp('#24202c', spread=0.6)
    green = (140, 255, 90)
    body, head = breath(t), breath(t, -0.1)
    with p.at(0, body):
        # the trident sceptre at his right side (viewer's left), behind the pauldron
        p.fill(p.poly([(6, 66), (8, 66), (8, 10), (6, 10)]), gold, radius=1, depth=1.2, bias=0.1)
        for dx in (-3, 0, 3):
            p.stroke([(7, 11), (7 + dx, 6), (7 + dx, 2)], gold[3])
        p.fill(p.ellipse(7.5, 12, 2.2, 2.2), gold, radius=1, depth=1.5, bias=0.15)
        g = pulse(t, 0.1, 2)
        p.px(7, 12, mix((60, 160, 60), green, g))
        breastplate(p, t, gold, silver, gem=green, y=40)
        pauldron(p, -1, gold, gold, top_panel=silver)
        pauldron(p, 1, gold, gold, top_panel=silver)
        # the yellow silk at the throat
        p.fill(p.poly([(22, 40), (26, 34), (32, 36), (38, 34), (42, 40), (36, 43), (32, 41), (28, 43)]), silk, radius=2,
               depth=2, texture=0.05)
        p.stroke([(26, 36), (28, 42)], silk[1])
        p.stroke([(38, 36), (36, 42)], silk[1])
    with p.at(0, head):
        neck(p, 28, 36, 28, 37, dark)
        # the crown: chisel plates of silver in gold round the top of the helm, the middle ones tallest
        crown(p, t, 32, 21, gold, [silver], n=7, arc=80, rx=7.5, ry=11, lens=[12, 16, 19, 21, 19, 16, 12], w=5,
              tip='chisel', rise=0.5, sway_ids=(1, 5))
        helm(p, t, 32, 21, gold, silver, silver, w=8, top=14, chin=14, dots=(220, 255, 170), glow=green,
             neb=(40, 110, 40), seed=3, n=7)
        circlet(p, t, 32, 11, 8, gold, gem=green, ph=0.1)
    gleam(p, t, gold_mask(p, gold), start=0.1)
    p.rim('#ff70d0', side=1, amount=0.35)
    p.rim('#ffe6a0', side=-1, amount=0.2)
    p.outline('#07050c')
    # coins glinting as they fall past
    rng = np.random.RandomState(5)
    for i in range(4):
        x0, ph = rng.uniform(4, 60), rng.uniform(0, 1)
        u = (t + ph) % 1.0
        y = int(-3 + u * 70)
        x = int(round(x0 + 2 * math.sin(TAU * u * 2)))
        if 0 <= y < 64:
            w_ = abs(math.cos(TAU * (t * 3 + ph)))
            p.px(x, y, (255, 214, 90))
            if w_ > 0.5:
                p.px(x - 1, y, (200, 140, 40))
                p.px(x + 1, y, (255, 246, 200))
    p.backdrop = (34, 22, 12)
    return p


def janovet(t=0.0):
    """EL'NEN JANOVET (pink) - the king without a neck: magenta plates in gold frames, the crowned helm floating above an
    empty collar that pours out light; smaller echoes of the helm hang in the nebula behind. Moves: the helm bobs on its own
    rhythm, the echoes drift, light and motes rise from the collar, the nebula's stars twinkle."""
    p = Portrait()
    yy, xx = p.yy, p.xx
    n = _vnoise(xx / 6.0 + 2 * math.cos(TAU * t), yy / 6.0 + 2 * math.sin(TAU * t))
    k = np.clip((n - 0.25) * 1.8, 0, 1)
    k = np.floor(k * 5 + BAYER[yy % 4, xx % 4]) / 5
    lo, mid = c3((24, 6, 40)), c3((130, 34, 130))
    bg = lo + (mid - lo) * k[..., None]
    g0 = np.clip(1 - np.hypot(xx - 32, yy - 44) / 26.0, 0, 1) ** 1.3
    g0 = np.floor(g0 * 5 + BAYER[yy % 4, xx % 4]) / 5
    bg = bg * (1 - g0[..., None] * 0.75) + c3((255, 190, 240)) * g0[..., None] * 0.75
    p.bg = bg.clip(0, 255).astype(np.uint8)
    stars(p, 13, 26, t, (255, 230, 255))
    gold = ramp('#e0aa40', spread=0.8, hue_shift=0.07)
    mag = ramp('#bc3290', spread=0.6, hue_shift=0.1)
    pale = ramp('#ee86c8', spread=0.5, hue_shift=0.08)
    dark = ramp('#2a1c30', spread=0.6)
    body = breath(t)
    hb = sway(t, 0.0, 1)
    # the echoes: small helms drifting in the nebula behind
    for (ex, ey, ph) in ((9, 12, 0.3), (55, 10, 0.65)):
        with p.at(0, sway(t, ph, 1)):
            plate(p, [(ex - 4, ey + 4), (ex - 4, ey - 2), (ex, ey - 7), (ex + 4, ey - 2), (ex + 4, ey + 4), (ex, ey + 7)],
                  ramp('#9a7a3a', spread=0.6), ramp('#8a2a72', spread=0.5), inset=1, r=1.5, depth=1.5)
            vm = p.poly([(ex - 1, ey - 2), (ex + 1, ey - 2), (ex + 1, ey + 3), (ex, ey + 5), (ex - 1, ey + 3)])
            p.rgb[vm] = (8, 4, 16)
            light(p, ex, ey, mix((120, 40, 120), (255, 180, 240), pulse(t, ph, 2)))
    with p.at(0, body):
        p.fill(p.poly([(10, 66), (12, 50), (20, 44), (44, 44), (52, 50), (54, 66)]), gold, radius=5, depth=4)
        for k_, ang in enumerate((-60, -30, 0, 30, 60)):
            a = math.radians(ang)
            pts = [(32 + 3 * math.sin(a - 0.3), 58 - 3 * math.cos(a - 0.3)), (32 + 14 * math.sin(a - 0.22), 58 - 14 * math.cos(a - 0.22)),
                   (32 + 14 * math.sin(a + 0.22), 58 - 14 * math.cos(a + 0.22)), (32 + 3 * math.sin(a + 0.3), 58 - 3 * math.cos(a + 0.3))]
            plate(p, pts, gold, pale if k_ == 2 else mag, inset=1, r=1.5, depth=1.5, tilt=(0.15 * math.sin(a), -0.15))
        p.fill(p.ellipse(32.5, 58, 3, 3), gold, radius=1.5, depth=1.5)
        pauldron(p, -1, gold, mag, top_panel=pale, y=44)
        pauldron(p, 1, gold, mag, top_panel=pale, y=44)
        # the empty collar: a dark ribbed ring, light pouring out of it
        plate(p, [(20, 46), (26, 41), (32, 43), (38, 41), (44, 46), (40, 50), (32, 51), (24, 50)], gold, mag, inset=1, r=1.5)
        p.fill(p.poly([(26, 43), (27, 37), (37, 37), (38, 43), (32, 45)]), dark, radius=2, depth=2)
        for y in (39, 41):
            p.stroke([(27, y), (37, y)], dark[0])
        op = p.ellipse(32, 37, 5.5, 1.6)
        p.rgb[op] = mix((255, 150, 220), (255, 240, 252), pulse(t, 0, 2))
        p.a |= op
    with p.at(0, hb):
        # the floating helm and its crown of diamond plates
        crown(p, t, 32, 20, gold, [mag, pale], n=5, arc=84, rx=7, ry=9.5, lens=[12, 15, 17, 15, 12], w=8, tip='diamond',
              rise=0.62, sway_ids=(0, 4))
        helm(p, t, 32, 20, gold, mag, pale, w=7, top=12, chin=11, dots=(255, 214, 250), glow=(240, 90, 210), neb=(120, 40, 150),
             seed=5, n=6)
        circlet(p, t, 32, 11, 7, gold, gem=(255, 120, 220), ph=0.3)
    gleam(p, t, gold_mask(p, gold), start=0.5)
    p.rim('#78e6ff', side=1, amount=0.3)
    p.rim('#ffdca0', side=-1, amount=0.2)
    p.outline('#07050c')
    # the light between collar and helm, motes rising into it
    for y in range(32 + hb, 37 + body):
        for x in range(30, 35):
            if not p.a[y, x] or y > 34 + hb:
                light(p, x, y, (255, 210, 246), 0.25 * (1 - abs(x - 32) / 3.0) * (0.7 + 0.3 * pulse(t, 0, 2)))
    rng = np.random.RandomState(9)
    for i in range(5):
        ph, x0 = rng.uniform(0, 1), rng.uniform(-3, 3)
        u = (t * 2 + ph) % 1.0
        light(p, int(round(32 + x0 * (1 - u))), int(round(36 + body - u * 6)), (255, 240, 255), 0.8 * (1 - u))
    p.backdrop = (24, 6, 40)
    return p


def viroset(t=0.0):
    """IL NA VIROSET (purple) - the winged king: lavender plates in gold frames, great wings of long plates rising behind his
    shoulders, a violet cape between them, a Mahact crown of plates round the top of his helm. Moves: the wings flex a little, the cape
    stirs, breathing, the void twinkles, a gleam runs along the gold."""
    p = Portrait()
    grad_bg(p, (12, 6, 30), (50, 20, 86), steps=5, glow=(32, 22, 30, (130, 70, 200), 0.6))
    stars(p, 17, 22, t, (236, 224, 255))
    gold = ramp('#d8a640', spread=0.8, hue_shift=0.07)
    lav = ramp('#a283d6', spread=0.6, hue_shift=0.1)
    deep = ramp('#6a44a8', spread=0.6, hue_shift=0.1)
    cape = ramp('#5a2a86', spread=0.62, hue_shift=0.06)
    wingc = ramp('#7a52b8', spread=0.55, hue_shift=0.1)
    wingd = ramp('#4c2e84', spread=0.55, hue_shift=0.1)
    pale = ramp('#cdb6f4', spread=0.45, hue_shift=0.08)
    dark = ramp('#241c34', spread=0.6)
    body, head = breath(t), breath(t, -0.1)
    op = wave(t, 0.1)
    with p.at(0, body):
        # the wings: long plates fanning up from behind the shoulders
        for side in (-1, 1):
            for k_, (ang, L, w) in enumerate(((14, 44, 6), (28, 40, 6), (44, 32, 6), (62, 24, 5))):
                a = side * (ang + op * (1.2 + 0.6 * k_))
                plate(p, chisel(32 + side * (13 + k_), 44 + k_ * 2, a, L, w, slant=1.3, taper=0.2, side=-side), gold,
                      wingc if k_ % 2 == 0 else wingd, inset=1, r=1.5, depth=1.8, tilt=(side * 0.15, -0.15),
                      bias=0.02 if side < 0 else -0.05)
        # the cape between them
        s = sway(t, 0.3, 1)
        p.fill(p.poly([(10, 66), (13, 46), (22, 40), (42, 40), (51, 46), (54 + s, 66)]), cape, radius=4, depth=3, texture=0.05)
        for x in (15, 49):
            p.stroke([(x, 48), (x + (s if x > 32 else -1), 65)], cape[1])
        # the breastplate
        p.fill(p.poly([(16, 66), (18, 48), (24, 42), (40, 42), (46, 48), (48, 66)]), gold, radius=4, depth=4)
        plate(p, [(26, 43), (38, 43), (39, 58), (32, 63), (25, 58)], gold, lav, tilt=(-0.05, -0.1))
        plate(p, [(17, 50), (22, 44), (25, 44), (24, 60), (18, 59)], gold, deep, inset=1, tilt=(-0.2, 0.0))
        plate(p, [(47, 50), (42, 44), (39, 44), (40, 60), (46, 59)], gold, deep, inset=1, tilt=(0.25, 0.0))
        g = pulse(t, 0.4, 2)
        p.fill(p.poly([(32, 54), (34, 56), (32, 59), (30, 56)]), ramp(mix((120, 60, 200), (230, 190, 255), g), spread=0.6),
               radius=1, depth=1, bias=0.1)
        pauldron(p, -1, gold, lav, top_panel=deep, y=42, flare=False)
        pauldron(p, 1, gold, lav, top_panel=deep, y=42, flare=False)
        plate(p, [(22, 43), (27, 39), (32, 41), (37, 39), (42, 43), (38, 46), (32, 47), (26, 46)], gold, lav, inset=1)
    with p.at(0, head):
        neck(p, 28, 36, 30, 40, dark)
        # the crown, front-on: chisel plates of lavender and violet in gold round the top of the helm, echoing his wings
        crown(p, t, 32, 22, gold, [pale, lav], n=7, arc=86, rx=7, ry=10.5, lens=[10, 13, 16, 18, 16, 13, 10], w=5,
              tip='chisel', rise=0.55, sway_ids=(1, 5))
        helm(p, t, 32, 22, gold, deep, lav, w=7, top=13, chin=13, dots=(240, 230, 255), glow=(170, 110, 255),
             neb=(90, 50, 170), seed=9, n=6)
        circlet(p, t, 32, 13, 7, gold, gem=(200, 140, 255), ph=0.4)
    gleam(p, t, gold_mask(p, gold), start=0.3)
    p.rim('#70f0ff', side=1, amount=0.3)
    p.rim('#ffdca0', side=-1, amount=0.2)
    p.outline('#07050c')
    p.backdrop = (12, 6, 30)
    return p


def lakoe(t=0.0):
    """IL SAI LAKOE (green) - the bone king of the deep wood: no armour - a skull crowned with great antlers, three green eyes
    on the brow, a gaping mouth that is the green-lit void; a ribcage of bone over green sinew, roots binding it; a misted
    dead forest behind. Moves: the eyes and the void pulse, spores drift up, the mist rolls, breathing."""
    p = Portrait()
    grad_bg(p, (10, 18, 20), (30, 46, 46), steps=5, glow=(32, 26, 30, (70, 120, 104), 0.5))
    rng = np.random.RandomState(3)
    for i in range(4):  # bare trees in the mist
        x = int(rng.uniform(2, 62))
        for y in range(10, 64):
            bg_px(p, x + (y % 9 == 0), y, (16, 26, 28))
        for j in range(3):
            yb, sx = int(rng.uniform(14, 50)), rng.choice([-1, 1])
            for d in range(int(rng.uniform(3, 7))):
                bg_px(p, x + sx * d, yb - d // 2, (16, 26, 28))
    yy, xx = p.yy, p.xx
    m = _vnoise(xx / 5.0 + 64 * t / 8.0 * 2, yy / 3.0)
    mk = np.clip((m - 0.5) * 2.5, 0, 1) * np.clip(1 - np.abs(yy - 46) / 20.0, 0, 1)
    mk = np.floor(mk * 3 + BAYER[yy % 4, xx % 4]) / 3 * 0.35
    p.bg = (p.bg * (1 - mk[..., None]) + c3((140, 180, 170)) * mk[..., None]).astype(np.uint8)
    bone = ramp('#d6c8a0', spread=0.62, hue_shift=0.08)
    bone2 = ramp('#b4a47e', spread=0.6, hue_shift=0.08)
    sinew = ramp('#2a7a4c', spread=0.65, hue_shift=0.08)
    root = ramp('#4a3a48', spread=0.55)
    green = (110, 255, 140)
    body, head = breath(t), breath(t, -0.1)

    def limb(pts, w0, w1, rp, **kw):
        p.fill(p.poly(ribbon(bezier(pts, 14), w0, w1)), rp, radius=1.5, depth=1.8, texture=0.05, **kw)

    with p.at(0, body):
        p.fill(p.poly([(4, 66), (6, 48), (16, 40), (48, 40), (58, 48), (60, 66)]), sinew, radius=6, depth=4, texture=0.12)
        # a green glow from inside the ribs
        g = pulse(t, 0.05, 2)
        cav = p.ellipse(32, 56, 13, 13) & (p.yy > 44 + p.dy)
        d = np.hypot((p.xx - 32) / 13.0, (p.yy - 56 - p.dy) / 13.0)
        kk = np.floor(np.clip(1.05 - d, 0, 1) * (0.6 + 0.4 * g) * 4 + BAYER[p.yy % 4, p.xx % 4]) / 4
        cc = c3((8, 22, 14)) + (c3((120, 255, 150)) - c3((8, 22, 14))) * kk[..., None]
        p.rgb[cav] = cc[cav].astype(np.uint8)
        # ribs
        for k_, y in enumerate((46, 51, 56, 61)):
            sp = 12 - abs(k_ - 1)
            for side in (-1, 1):
                limb([(32 + side * 1, y), (32 + side * sp * 0.7, y - 3), (32 + side * (sp + 3), y + 1), (32 + side * (sp + 1), y + 5)],
                     3, 1.5, bone, bias=0.04 if side < 0 else -0.05)
        limb([(32, 42), (32, 54), (32, 66)], 3, 3, bone2)
        limb([(8, 52), (20, 56), (32, 50), (46, 58), (58, 52)], 1.6, 1.2, root)
        # bony shoulders
        for side in (-1, 1):
            def X(x):
                return x if side < 0 else 63 - x
            limb([(X(6), 46), (X(3), 36), (X(6), 28)], 4, 1, bone2)
            limb([(X(13), 43), (X(12), 36), (X(15), 31)], 3, 1, bone2)
            p.fill(p.poly([(X(-2), 60), (X(-1), 48), (X(6), 41), (X(16), 39), (X(20), 43), (X(17), 50), (X(8), 57)]), bone2,
                   radius=4, depth=3.5, bias=0.03 if side < 0 else -0.08, texture=0.07)
            p.stroke([(X(2), 50), (X(9), 45), (X(17), 43)], bone2[1])
    with p.at(0, head):
        # the antlers: two beams with tines spreading to the corners
        for side in (-1, 1):
            def X(x):
                return x if side < 0 else 63 - x
            limb([(X(27), 12), (X(18), 6), (X(10), 5), (X(4), -2)], 4, 2, bone, bias=0.03 if side < 0 else -0.05)
            for pts in ([(X(16), 6), (X(15), -1)], [(X(9), 5), (X(2), 7), (X(-1), 11)], [(X(21), 8), (X(23), 2)]):
                limb(pts, 2.5, 1, bone, bias=0.03 if side < 0 else -0.05)
        # the skull: a narrow cranium, broad cheekbones, a long jaw hanging open
        p.fill(p.poly([(25, 22), (24, 14), (27, 8), (32, 6), (37, 8), (40, 14), (39, 22), (42, 26), (39, 31), (36, 39), (28, 39),
                       (25, 31), (22, 26)]), bone, radius=5, depth=4.5, texture=0.07)
        for side in (-1, 1):
            p.fill(p.poly([(32 + side * 10, 25), (32 + side * 6, 21), (32 + side * 4, 30), (32 + side * 6, 34), (32 + side * 9, 30)]),
                   bone2, radius=2, depth=2, bias=0.04 if side < 0 else -0.06)
        p.stroke([(26, 17), (29, 16), (32, 17), (35, 16), (38, 17)], bone[1])
        p.stroke([(32, 7), (31, 10), (33, 12)], bone[1])
        # three green eyes in dark sockets: two on the brow, one above between them
        for (ex, ey, ph) in ((28, 14, 0.0), (36, 14, 0.15), (32, 10, 0.3)):
            k = pulse(t, ph, 2)
            p.fill(p.ellipse(ex + 0.5, ey + 0.5, 1.8, 1.6), ramp((20, 40, 30), spread=0.4), radius=1, depth=1)
            p.px(ex, ey, mix((60, 200, 100), (230, 255, 230), k))
            light(p, ex + 1, ey, mix((30, 90, 50), green, k), 0.7)
        # the gaping mouth = the void, fringed with teeth
        vm = p.ellipse(32, 28, 4.2, 8) & (p.yy > 20 + p.dy)
        rim = ndimage.binary_dilation(vm) & ~vm
        p.rgb[rim] = bone[0]
        void(p, vm, t, (210, 255, 220), green, seed=44, n=5, neb=(30, 140, 70))
        for (tx, ty, dx, dy) in ((29, 21, 1, 2), (35, 21, -1, 2), (29, 35, 1, -2), (35, 35, -1, -2)):
            p.stroke([(tx, ty), (tx + dx, ty + dy)], bone[3])
    p.rim('#70ffc0', side=1, amount=0.25)
    p.rim('#ffe0b0', side=-1, amount=0.15)
    p.outline('#06080a')
    motes(p, t, 27, 10, (190, 255, 200), (40, 110, 70), up=True)
    p.backdrop = (10, 18, 20)
    return p


def aur(t=0.0):
    """RADIANT AUR (orange) - the sun king: silver plates in burnished orange-gold frames, an orange mantle sweeping off his
    shoulders, a sunburst crest of plates swept up to the right, a void lit with ember-red stars; a setting sun glows behind.
    Moves: the sun's rays turn, embers rise, the mantle stirs, breathing, the void twinkles."""
    p = Portrait()
    grad_bg(p, (40, 12, 30), (110, 40, 34), steps=6, glow=(36, 20, 30, (255, 150, 70), 0.75))
    yy, xx = p.yy, p.xx
    a = np.arctan2(xx + 0.5 - 36, -(yy + 0.5 - 20))
    k = (np.cos((a - TAU * t / 10) * 10) > 0.6) * np.clip(1 - np.hypot(xx - 36, yy - 20) / 50.0, 0, 1)
    kq = np.floor(k * 3 + BAYER[yy % 4, xx % 4]) / 3 * 0.3
    p.bg = (p.bg * (1 - kq[..., None]) + c3((255, 210, 140)) * kq[..., None]).astype(np.uint8)
    gold = ramp('#e88e30', spread=0.8, hue_shift=0.06)
    silver = ramp('#959bb0', spread=0.6, hue_shift=0.12)
    cloth = ramp('#d0601c', spread=0.62, hue_shift=0.06)
    dark = ramp('#30222a', spread=0.6)
    ember = (255, 110, 60)
    body, head = breath(t), breath(t, -0.1)
    with p.at(0, body):
        # the mantle behind: falling wide off both shoulders, the hem stirring
        s = sway(t, 0.2, 1)
        p.fill(p.poly([(-2, 66), (1, 48), (10, 40), (54, 40), (62, 48), (66 + s, 66)]), cloth, radius=5, depth=3, texture=0.05)
        breastplate(p, t, gold, silver, gem=(255, 120, 60), y=40)
        pauldron(p, 1, gold, silver, y=40)
        # the mantle thrown over his right shoulder (viewer's left) and across the chest
        mm = p.fill(p.poly([(-2, 66), (-2, 46), (4, 38), (14, 35), (24, 38), (29, 44), (31, 54), (30, 66)]), cloth, radius=5,
                    depth=4, texture=0.05, bias=0.04)
        for (x0, y0, x1, y1) in ((4, 42, 2, 66), (10, 39, 9 + s, 66), (17, 38, 17 + s, 66), (24, 42, 25 + s, 66)):
            path = bezier([(x0, y0), ((x0 + x1) / 2 + 1, (y0 + y1) / 2), (x1, y1)], 12)
            vm_ = p.poly(ribbon(path, 1.0, 1.6)) & mm
            p.rgb[vm_] = cloth[1]
            hm_ = p.poly(ribbon([(x + 1.5, y) for x, y in path], 0.8, 1.2)) & mm & ~vm_
            p.rgb[hm_] = cloth[3]
        # the sun brooch pinning it
        p.fill(p.ellipse(27.5, 41, 2.6, 2.6), gold, radius=1.3, depth=1.5)
        p.px(27, 40, mix((255, 120, 60), (255, 230, 170), pulse(t, 0.3, 2)))
        plate(p, [(24, 40), (28, 37), (32, 39), (37, 37), (42, 41), (38, 44), (32, 45), (27, 43)], gold, silver, inset=1)
    with p.at(0, head):
        neck(p, 28, 36, 30, 39, dark)
        # the sunburst crown: plates radiating all round the top of the helm like a sun's rays, long and short
        crown(p, t, 32, 21, gold, [silver], n=9, arc=100, rx=7, ry=10, lens=[9, 12, 11, 15, 17, 15, 11, 12, 9], w=4.5,
              tip='blade', rise=0.85, sway_ids=(2, 6))
        helm(p, t, 32, 21, gold, silver, silver, w=7, top=13, chin=13, dots=(255, 220, 150), glow=ember, neb=(150, 40, 30),
             seed=17, n=7)
        circlet(p, t, 32, 12, 7, gold, gem=(255, 110, 60), ph=0.6)
    gleam(p, t, gold_mask(p, gold), start=0.6)
    p.rim('#ff60c0', side=1, amount=0.35)
    p.rim('#ffe8a0', side=-1, amount=0.25)
    p.outline('#0a0408')
    motes(p, t, 31, 10, (255, 220, 120), (255, 70, 50), up=True)
    p.backdrop = (40, 12, 30)
    return p


def ruby(t=0.0):
    """RUBY MONARCH (red) - the crimson king: red plates in pale steel frames over black, a crown of serrated black spikes, a
    face that burns red, cables hanging from the crown like a machine's veins. Moves: the red face pulses and a scan bar
    crosses it, sparks run down the cables, the cables sway, breathing."""
    p = Portrait()
    grad_bg(p, (24, 2, 8), (70, 6, 18), steps=5, glow=(32, 20, 30, (200, 20, 40), 0.65))
    for y in range(64):
        if (y + int(t * 16)) % 4 == 0:
            for x in range(64):
                bg_px(p, x, y, tuple(int(v * 0.75) for v in p.bg[y, x]))
    steel = ramp('#d6ced6', spread=0.55, hue_shift=0.1)
    red = ramp('#c0182c', spread=0.62, hue_shift=0.06)
    black = ramp('#2a222e', spread=0.6, hue_shift=0.05)
    wire = ramp('#6a1424', spread=0.6)
    body, head = breath(t), breath(t, -0.1)
    paths = []
    with p.at(0, body):
        p.fill(p.poly([(12, 66), (14, 46), (22, 38), (42, 38), (50, 46), (52, 66)]), black, radius=5, depth=4)
        plate(p, [(16, 48), (28, 42), (30, 56), (18, 58)], steel, red, tilt=(-0.15, -0.1))
        plate(p, [(48, 48), (36, 42), (34, 56), (46, 58)], steel, red, tilt=(0.22, 0.0), bias=-0.04)
        plate(p, [(18, 60), (30, 59), (30, 66), (18, 66)], steel, red, inset=1, tilt=(-0.05, 0.1))
        plate(p, [(46, 60), (34, 59), (34, 66), (46, 66)], steel, red, inset=1, tilt=(0.2, 0.1))
        g = pulse(t, 0, 2)
        core = p.poly([(31, 42), (33, 42), (33, 66), (31, 66)])
        p.rgb[core] = mix((110, 10, 24), (255, 60, 80), g)
        pauldron(p, -1, steel, red, top_panel=black, y=40)
        pauldron(p, 1, steel, red, top_panel=black, y=40)
        plate(p, [(22, 40), (27, 36), (32, 38), (37, 36), (42, 40), (38, 44), (32, 45), (26, 44)], steel, black, inset=1)
    with p.at(0, head):
        neck(p, 28, 36, 30, 38, black)
        # the crown: serrated black spikes
        for k_, (bx, h, w, lean) in enumerate(((22, 12, 4, -3), (27, 18, 4, -1), (32, 24, 5, 0), (37, 18, 4, 1), (42, 12, 4, 3))):
            pts = [(bx - w / 2, 14)]
            for i in range(1, 4):
                u = i / 4.0
                yv = 14 - h * u
                pts += [(bx - w / 2 * (1 - u) + lean * u - 1.5, yv + 1), (bx - w / 2 * (1 - u) + lean * u, yv - 1)]
            pts += [(bx + lean, 14 - h), (bx + w / 2, 14)]
            p.fill(p.poly(pts), black, radius=1.2, depth=1.8, bias=0.04 if bx < 32 else -0.04)
            p.stroke([(bx + (1 if bx < 32 else -1), 13), (bx + lean * 0.7, 14 - h * 0.7)], red[2])
        p.fill(p.poly([(21, 15), (26, 11), (32, 10), (38, 11), (43, 15), (38, 17), (32, 15), (26, 17)]), black, radius=2, depth=2)
        vm = helm(p, t, 32, 24, steel, black, red, w=8, top=11, chin=13, vrx=4.0, vry=8.0, dots=(255, 200, 210),
                  glow=(255, 40, 60), neb=(200, 30, 50), seed=23, n=5)
        # the face burns red, a scan bar crossing it
        d = np.hypot((p.xx - 32) / 4.5, (p.yy - 24 - p.dy) / 8.5)
        k = np.clip(1 - d, 0, 1) * (0.5 + 0.35 * pulse(t, 0, 2))
        sy = 17 + p.dy + int((t * 2 % 1.0) * 16)
        k = k + 0.6 * (p.yy == sy)
        kq = np.clip(np.floor(k * 4 + BAYER[p.yy % 4, p.xx % 4]) / 4, 0, 1)[..., None]
        p.rgb[vm] = (p.rgb * (1 - kq) + c3((255, 40, 70)) * kq)[vm].astype(np.uint8)
        # cables from the crown down to the shoulders
        for k_, pts in enumerate(([(22, 16), (12, 24), (10, 34), (16, 42)], [(25, 18), (20, 30), (24, 38)],
                                  [(39, 18), (44, 30), (40, 38)], [(42, 16), (52, 24), (54, 34), (48, 42)])):
            s = sway(t, 0.25 * k_, 1)
            q = [pts[0]] + [(x + s * (i / (len(pts) - 1)), y) for i, (x, y) in enumerate(pts[1:-1], 1)] + [pts[-1]]
            path = bezier(q, 18)
            p.fill(p.poly(ribbon(path, 1.6, 1.6)), wire, radius=1, depth=1)
            paths.append((path, k_, p.dy))
    gleam(p, t, gold_mask(p, steel), col=(255, 236, 240), start=0.4)
    p.rim('#ff6e8c', side=1, amount=0.35)
    p.rim('#a0c8ff', side=-1, amount=0.2)
    p.outline('#060206')
    for path, k_, dy in paths:
        u = (t * 2 + k_ * 0.37) % 1.0
        x, y = path[min(len(path) - 1, int(u * (len(path) - 1)))]
        p.px(int(round(x)), int(round(y)), (255, 240, 220))
    p.backdrop = (24, 2, 8)
    return p


def saint(t=0.0):
    """SAINT OF SWORDS (blue) - the blue king: royal blue plates in gold frames, a great gold collar, a tall tiara of
    sword-blade spikes, a void lit with pale blue stars; blades of light cross the night behind him. Moves: glints run
    along the light-blades, breathing, the void twinkles, a gleam crosses the gold."""
    p = Portrait()
    grad_bg(p, (6, 8, 30), (22, 30, 84), steps=5, glow=(32, 22, 30, (70, 110, 230), 0.5))
    stars(p, 71, 20, t, (220, 236, 255))
    yy, xx = p.yy, p.xx
    for k_, (x0, y0, x1, y1) in enumerate(((-4, 8, 68, 46), (68, 2, -4, 58), (-4, 50, 30, -4))):
        dx, dy = x1 - x0, y1 - y0
        L = math.hypot(dx, dy)
        ux, uy = dx / L, dy / L
        s = (xx + 0.5 - x0) * ux + (yy + 0.5 - y0) * uy
        d = np.abs((xx + 0.5 - x0) * -uy + (yy + 0.5 - y0) * ux)
        g = ((t + k_ * 0.33) % 1.0) * L
        kk = np.exp(-(d / 1.3) ** 2) * (0.55 + 0.6 * np.exp(-((s - g) / 5.0) ** 2))
        kq = np.clip(np.floor(kk * 4 + BAYER[yy % 4, xx % 4]) / 4, 0, 1)[..., None]
        p.bg = (p.bg * (1 - kq * 0.85) + c3((150, 200, 255)) * kq * 0.85).astype(np.uint8)
        core = d < 0.6
        p.bg[core] = (230, 245, 255)
    gold = ramp('#dcaa44', spread=0.8, hue_shift=0.07)
    blue = ramp('#2a5ac8', spread=0.62, hue_shift=0.08)
    pale = ramp('#7aa6e8', spread=0.5, hue_shift=0.08)
    steel = ramp('#b0c0e0', spread=0.55, hue_shift=0.1)
    dark = ramp('#1c2034', spread=0.6)
    body, head = breath(t), breath(t, -0.1)
    with p.at(0, body):
        p.fill(p.poly([(12, 66), (14, 46), (22, 38), (42, 38), (50, 46), (52, 66)]), gold, radius=5, depth=4)
        plate(p, [(16, 50), (22, 44), (30, 48), (30, 58), (18, 60)], gold, blue, tilt=(-0.15, -0.1))
        plate(p, [(48, 50), (42, 44), (34, 48), (34, 58), (46, 60)], gold, blue, tilt=(0.22, 0.0), bias=-0.04)
        plate(p, [(18, 62), (30, 60), (30, 66), (18, 66)], gold, blue, inset=1, tilt=(-0.05, 0.1))
        plate(p, [(46, 62), (34, 60), (34, 66), (46, 66)], gold, blue, inset=1, tilt=(0.2, 0.1))
        pauldron(p, -1, gold, blue, top_panel=pale, y=40)
        pauldron(p, 1, gold, blue, top_panel=pale, y=40)
        # the great gold V collar
        plate(p, [(17, 42), (24, 38), (32, 46), (40, 38), (47, 42), (38, 52), (32, 56), (26, 52)], gold, pale, inset=2, r=2,
              tilt=(-0.05, -0.25))
    with p.at(0, head):
        neck(p, 28, 36, 31, 40, dark)
        # the crown makes up the helm: sword-blade plates of steel and pale blue in gold, set round the face from temple to
        # temple, the middle one tallest; a narrow shell under them, a circlet across the brow
        crown(p, t, 32, 24, gold, [steel, pale], n=9, arc=104, rx=6.5, ry=10.5, lens=[8, 11, 14, 17, 21, 17, 14, 11, 8], w=4.5,
              tip='blade', rise=0.45)
        helm(p, t, 32, 24, gold, blue, pale, w=7, top=12, chin=13, dots=(230, 240, 255), glow=(110, 170, 255), neb=(50, 90, 210),
             seed=33, n=7)
        circlet(p, t, 32, 14, 7, gold, gem=(120, 190, 255), ph=0.2)
    gleam(p, t, gold_mask(p, gold), start=0.6)
    p.rim('#78f0ff', side=1, amount=0.35)
    p.rim('#ffdca0', side=-1, amount=0.2)
    p.outline('#04050e')
    p.backdrop = (6, 8, 30)
    return p


def lurch(t=0.0):
    """SICKENING LURCH (black) - the flesh king: the void face and a crest of black plates half swallowed by a swelling mass
    of pink flesh studded with red eyes; teal armour on the other shoulder; a black hole ringed with light behind. Moves:
    the flesh swells in slow waves, the eyes blink each on its own beat, fronds sway, the black hole's ring turns."""
    p = Portrait()
    grad_bg(p, (14, 6, 26), (40, 16, 50), steps=5)
    stars(p, 81, 22, t, (240, 220, 255))
    yy, xx = p.yy, p.xx
    d = np.hypot(xx + 0.5 - 34, yy + 0.5 - 22)
    a = np.arctan2(yy + 0.5 - 22, xx + 0.5 - 34)
    halo = np.clip(1 - (d - 20) / 10.0, 0, 1) * (d > 20)
    hq = np.floor(halo * 4 + BAYER[yy % 4, xx % 4]) / 4 * 0.6
    p.bg = (p.bg * (1 - hq[..., None]) + c3((255, 170, 220)) * hq[..., None]).astype(np.uint8)
    ring = (d > 18.5) & (d <= 20.5)
    bright = 0.55 + 0.45 * np.cos(3 * (a - TAU * t))
    rc = c3((140, 60, 120)) + (c3((255, 236, 246)) - c3((140, 60, 120))) * bright[..., None]
    p.bg[ring] = rc[ring].astype(np.uint8)
    p.bg[d <= 18.5] = (2, 0, 6)
    flesh = ramp('#c87a8a', spread=0.6, hue_shift=0.08)
    teal = ramp('#2e7a76', spread=0.6, hue_shift=0.08)
    tealf = ramp('#16343a', spread=0.6)
    black = ramp('#3a3442', spread=0.6, hue_shift=0.05)
    steel = ramp('#a8aabc', spread=0.6)
    eye = ramp('#d01a2a', spread=0.6)
    body, head = breath(t), breath(t, -0.1)

    def mass(lumps, amp=1.0):
        ms = [p.ellipse(cx, cy, rx + amp * wave(t, ph), ry + amp * 0.8 * wave(t, ph)) for (cx, cy, rx, ry, ph) in lumps]
        u = np.zeros((64, 64), bool)
        for m in ms:
            u |= m
        p.fill(u, flesh, radius=7, depth=5, texture=0.12)
        for i, m in enumerate(ms):
            prev = np.zeros_like(m)
            for m2 in ms[:i]:
                prev |= m2
            edge = m & ~ndimage.binary_erosion(m) & prev
            p.rgb[edge] = flesh[1]
        return u

    with p.at(0, body):
        # teal armour on the right shoulder (viewer's right)
        p.fill(p.poly([(34, 66), (36, 46), (44, 40), (54, 40), (62, 48), (64, 66)]), tealf, radius=4, depth=3)
        plate(p, [(38, 52), (50, 48), (52, 66), (38, 66)], tealf, teal, tilt=(0.2, 0.05))
        pauldron(p, 1, tealf, teal, y=40)
        # the flesh, swelling up the left side
        mass(((12, 58, 14, 12, 0.0), (24, 50, 11, 10, 0.25), (8, 44, 9, 9, 0.5), (30, 62, 9, 8, 0.75)))
    with p.at(0, head):
        for k_, (bx, by, ang, L, w) in enumerate(((33, 8, 4, 18, 5), (37, 9, 20, 18, 5), (40, 13, 38, 15, 5), (42, 19, 58, 12, 5))):
            s = sway(t, 0.2 * k_, 1) if k_ in (1, 3) else 0
            plate(p, chisel(bx, by + s, ang, L, w, slant=1.0, side=1), steel, black, inset=1, r=1.2, depth=1.6, tilt=(0.1, -0.2))
        shell = [(25, 32), (24, 20), (27, 13), (33, 10), (39, 13), (42, 20), (41, 32), (36, 38), (30, 38)]
        plate(p, shell, steel, black, inset=1, r=3, depth=3)
        vm = (p.ellipse(33, 24, 4.2, 9) & (p.yy < 31 + p.dy)) | p.poly([(30, 29), (36, 29), (33, 36)])
        void(p, vm, t, (250, 250, 255), (200, 190, 255), seed=37, n=6, neb=(40, 30, 70))
        for (fx, fy, dx) in ((29, 27, 2), (37, 27, -2)):
            p.fill(p.poly([(fx, fy), (fx, fy + 2), (fx + dx, fy + 1)]), ramp('#e8d8a0', spread=0.5), radius=1, depth=1)
        # the flesh swallowing the left of the head
        mass(((22, 26, 7, 12, 0.15), (24, 14, 5, 6, 0.45), (20, 38, 8, 7, 0.7)), amp=0.6)
    # red eyes blinking on their own beats
    for (ex, ey, er, ph, dy) in ((22, 16, 1.6, 0.1, head), (24, 26, 2.0, 0.4, head), (20, 34, 1.6, 0.7, head),
                                 (10, 46, 2.6, 0.2, body), (22, 53, 2.8, 0.55, body), (9, 60, 2.2, 0.85, body)):
        with p.at(0, dy):
            if (t + ph) % 1.0 < 0.08:
                p.stroke([(ex - er, ey), (ex + er, ey)], flesh[0])
            else:
                p.fill(p.ellipse(ex, ey, er + 0.6, er + 0.5), flesh, radius=1, depth=1, bias=-0.15)
                p.fill(p.ellipse(ex, ey, er, er * 0.9), eye, radius=er, depth=er * 0.8, bias=0.05)
                p.px(int(ex - er * 0.4), int(ey - er * 0.4), (255, 230, 230))
    # fronds along the flesh
    with p.at(0, body):
        for k_, (x0, y0, ang) in enumerate(((4, 38, -30), (14, 40, -10), (30, 54, 20), (2, 52, -60))):
            s = wave(t, k_ * 0.2) * 12
            aa = math.radians(ang + s)
            tip = (x0 + 6 * math.sin(aa), y0 - 6 * math.cos(aa))
            p.fill(p.poly(ribbon(bezier([(x0, y0), (x0 + 3 * math.sin(aa - 0.4), y0 - 3 * math.cos(aa - 0.4)), tip], 8), 2, 0.8)),
                   teal, radius=1, depth=1)
    p.rim('#78ffe6', side=1, amount=0.3)
    p.rim('#ffc8dc', side=-1, amount=0.2)
    p.outline('#06040a')
    p.backdrop = (14, 6, 26)
    return p


ALL = [('avarice', 'Avarice Rex', avarice), ('janovet', "El'Nen Janovet", janovet), ('viroset', 'Il Na Viroset', viroset),
       ('lakoe', 'Il Sai Lakoe', lakoe), ('aur', 'Radiant Aur', aur), ('ruby', 'Ruby Monarch', ruby),
       ('saint', 'Saint of Swords', saint), ('lurch', 'Sickening Lurch', lurch)]


def main():
    out = sys.argv[1] if len(sys.argv) > 1 else '.'
    want = sys.argv[2].split(',') if len(sys.argv) > 2 else None
    os.makedirs(out, exist_ok=True)
    items = [(k, n, f) for k, n, f in ALL if not want or k in want]
    S = 4
    W = 64 * S
    sheet = Image.new('RGB', (len(items) * (2 * W + 24) + 12, W + 40), (16, 14, 22))
    d = ImageDraw.Draw(sheet)
    for i, (key, name, fn) in enumerate(items):
        x = 12 + i * (2 * W + 24)
        for j, t in enumerate((0.0, 0.5)):
            p = fn(t)
            sheet.paste(p.image(S, bg=tuple(p.backdrop) + (255,)).convert('RGB'), (x + j * (W + 4), 8))
        d.text((x, W + 16), name, fill=(230, 220, 255))
        save_gif(fn, os.path.join(out, 'anim_%s.gif' % key), scale=4)
    sheet.save(os.path.join(out, 'sheet_faces_tf.png'))


if __name__ == '__main__':
    main()
