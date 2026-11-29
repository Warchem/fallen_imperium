#!/usr/bin/env python3
"""Mobius's card art as animated pixel art (0.89.92 drafts; owner 2026-11-28 21:52: "lets do the pixel art from Mobius (the
tester) card art ... they would love to see the art get the same treatment that the monuments+ art had. The art is used for
when the public objective is first revealed ... He also has relics ... The art will show if the relic is first revealed and if
the relic is in the play area").

The same treatment as the Monuments+ pictures (tools/gen_monument_anim.py, whose building blocks this uses): the whole card -
Mobius's frame and his picture - shrunk to a small pixel card, graded toward the Retrowave look, reduced to its own palette
(k-means over the frames) with ordered dithering, and animated: 64 frames x 100 ms, a seamless loop. His frame comes alive too:
light running up the circuit traces, a glint along the gold line, the stage numeral breathing. The words (title, STATUS PHASE,
the card's text) are NOT in the pixels: the game draws them sharp on top, in English (his reference cards are in Spanish).
This tool also writes review copies with the words laid on top the way the game will (DejaVu Sans, as the game's HD text).

Usage:  python3 tools/gen_card_anim.py SRC_DIR OUTDIR [key,key,...]   (keys: objective keys, relic:<key>; none = all 70)
        python3 tools/gen_card_anim.py --backs SRC_DIR OUTDIR            (the two objective backs, still)
        python3 tools/gen_card_anim.py --pack OUTDIR assets/cards        (the game's copies; CARD_GIF=0 skips the review GIFs)
        SRC_DIR = docs/owner/mobius/art_src (the blank cards: Mobius's frame and picture, no words)
Out:    OUTDIR/<key>_strip.png (the frames side by side, 1x), <key>.gif (3x with the words), <key>_compare.png
Deterministic.
"""
import math
import os
import sys

import numpy as np
from PIL import Image, ImageDraw, ImageFont

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import gen_monument_anim as G  # noqa: E402

N_FRAMES, FRAME_MS, TAU = G.N_FRAMES, G.FRAME_MS, G.TAU
W = H = 0
XX = YY = None


def use_size(w, h):
    """the monument kit works on module-wide picture sizes: point them at this card's"""
    global W, H, XX, YY
    W, H = w, h
    G.ART_W, G.ART_H = w, h
    G.YY, G.XX = np.mgrid[0:h, 0:w].astype(np.float32)
    YY, XX = G.YY, G.XX


def load(path, w, h):
    im = Image.open(path).convert("RGB")
    im = im.resize((w * 4, h * 4), Image.LANCZOS).resize((w, h), Image.BOX)
    return np.asarray(im, dtype=np.float32)


def local_excess(base, s=2.0):
    l = G.lum(base)
    return l - G.ndimage.gaussian_filter(l, s)


def band(x, centre, width):
    d = x - centre
    return np.exp(-(d * d) / (2 * width * width))


# ------------------------------------------------------------------ the card frames (Mobius's), alive
def chevron_pts(card):
    """the gold line between the picture and the text box, as points (pixels), left to right"""
    if card == "objective":
        return [(0, 110), (17, 126), (29, 126), (38, 137), (92, 137), (102, 126), (114, 126), (132, 108)]
    return [(0, 79), (12, 78), (40, 74), (72, 72), (104, 74), (130, 78), (144, 79)]


def above_line(pts, margin=1.0):
    """1 above the polyline (the picture's window), 0 below"""
    xs = [p[0] for p in pts]
    ys = [p[1] for p in pts]
    edge = np.interp(np.arange(W, dtype=np.float32), xs, ys)
    return (YY < edge[None, :] - margin).astype(np.float32)


def frame_life(base, rng, card, tint):
    """light running up the circuit traces of the frame, a glint along the gold line, (objectives) the big numeral
    breathing. Returns frame(img, t) that adds it all."""
    ex = local_excess(base, 2.0)
    if card == "objective":
        region = (((XX < 9) | (XX > 123) | (YY > 189)) & (YY > 106)).astype(np.float32)
        numeral = G.box(47, 146, 86, 191, 0) * np.clip((G.lum(base) - 45) / 50, 0, 1)
    else:
        region = (((XX < 13) | (XX > 130) | (YY > 184)) & (YY > 62)).astype(np.float32)
        numeral = None
    traces = G.soft(region * np.clip(ex / 18.0, 0, 1), 0.4)
    dots = G.stars(base, region, thr=16.0, min_l=60.0, rng=rng)
    line = G.line_mask(chevron_pts(card), 0.6)
    # where along the frame each trace pixel is: up the sides from the bottom, the bottom from the middle out
    along = np.where(YY > H - 12, np.abs(XX - W / 2) * 0.6, (H - YY) + W * 0.3)

    def life(img, t):
        # two pulses of light run up the traces per loop
        ph = (t / N_FRAMES) * (H + 60)
        pulse = band(along, ph - 30, 9) + band(along, (ph + (H + 60) / 2) % (H + 60) - 30, 9)
        G.add(img, traces * pulse, tint, 0.9)
        G.twinkle(img, dots, t, 0.8)
        # a glint along the gold line, once per loop
        gx = (t / N_FRAMES) * (W + 80) - 40
        G.add(img, line * band(XX, gx, 7), (255, 236, 170), 0.85)
        if numeral is not None:  # the big numeral breathes (twice per loop)
            img += (numeral * (G.wave(t, 2) - 0.5) * 0.35)[..., None] * img * 0.5
    return life


# ------------------------------------------------------------------ the motion kit for every card (a short list per card)
# Each card's motion is a list of effects with their spots on the 132 x 200 (relics 144 x 200) pixel card:
#   ("glow", cx, cy, r, colour[, f, amt])            a light that breathes (f times a loop)
#   ("spin", cx, cy, rmin, rmax, spokes[, squash, amt, colour, dir])   light turning round a centre (galaxies, portals, rings)
#   ("ripple", cx, cy, rmax, colour[, squash, n, amt]) rings spreading out from a point
#   ("beam", [(x, y), ...], colour[, n, width, amt]) packets of light running along a line (first point to last)
#   ("glint", [(x, y), ...][, colour, width])        one glint along a line per loop
#   ("scan", (x0, y0, x1, y1), colour[, n, amt])     a scan line moving down a box (holograms, screens, blueprints)
#   ("shimmer", hue, tol[, box, amp, sigma, vx, vy, hot, min_l])  areas of a colour flickering / drifting (fire, nebula, sky)
#   ("lights", hue, tol[, box, min_l, fmax])         small bright spots of a colour that blink or pulse (windows, engines)
#   ("stars", box[, thr, min_l, depth])              twinkling (every card twinkles its picture unless "nostars")
#   ("rise", x0, x1, y_from, y_to, colour[, n, loops, sway, dx])  motes / embers / bubbles drifting (up or down)
#   ("streaks", (x0, y0, x1, y1), (dx, dy), colour[, n, length, loops])  short bolts / meteors / vehicles crossing
#   ("haze", (x0, y0, x1, y1)[, amp])                heat haze / mist ripple
#   ("flash", x, y, frame[, colour, size])           a glint (a star of light) for a few frames
#   ("rain", (x0, y0, x1, y1), colour[, amt])       falling code
ART = None  # the picture's window (set per card)


def gauss(cx, cy, r, sy=None):
    sy = sy or r
    return np.exp(-(((XX - cx) / r) ** 2 + ((YY - cy) / sy) ** 2) / 2.0)


def boxmask(b):
    if b is None:
        return ART
    return G.box(b[0], b[1], b[2], b[3], 1.5) * ART


def build_effects(base, rng, effects, kind):
    """turn the card's list into functions fx(img, t)"""
    out = []
    l = G.lum(base)
    names = [e[0] for e in effects]
    if "nostars" not in names and not any(e[0] == "stars" for e in effects):
        effects = list(effects) + [("stars", None)]
    for e in effects:
        k, a = e[0], e[1:]
        if k == "nostars":
            continue
        if k == "glow":
            cx, cy, r, col = a[:4]
            f = a[4] if len(a) > 4 else 2
            amt = a[5] if len(a) > 5 else 0.5
            m = gauss(cx, cy, r) * ART
            out.append(lambda img, t, m=m, col=col, f=f, amt=amt: G.add(img, m * (0.25 + 0.75 * G.wave(t, f)), col, amt))
        elif k == "spin":
            cx, cy, rmin, rmax, spokes = a[:5]
            squash = a[5] if len(a) > 5 else 1.0
            amt = a[6] if len(a) > 6 else 0.35
            col = a[7] if len(a) > 7 else None
            d = a[8] if len(a) > 8 else 1
            rr = np.sqrt((XX - cx) ** 2 + ((YY - cy) * squash) ** 2)
            ring = np.clip((rr - rmin) / 3.0, 0, 1) * np.clip((rmax - rr) / 4.0, 0, 1) * ART
            ang = np.arctan2((YY - cy) * squash, XX - cx)

            def spin(img, t, ring=ring, ang=ang, spokes=spokes, amt=amt, col=col, d=d):
                c = np.cos(spokes * ang - d * TAU * t / N_FRAMES)
                img *= (1 + ring * c * amt)[..., None]
                if col is not None:
                    G.add(img, ring * np.clip(c, 0, 1) ** 3, col, amt * 0.6)
            out.append(spin)
        elif k == "ripple":
            cx, cy, rmax, col = a[:4]
            squash = a[4] if len(a) > 4 else 1.0
            n = a[5] if len(a) > 5 else 2
            amt = a[6] if len(a) > 6 else 0.5
            rr = np.sqrt((XX - cx) ** 2 + ((YY - cy) * squash) ** 2)

            def ripple(img, t, rr=rr, rmax=rmax, col=col, n=n, amt=amt):
                for i in range(n):
                    s = (t / N_FRAMES + i / n) % 1.0
                    r = 2 + s * rmax
                    G.add(img, band(rr, r, 1.1) * (1 - s) * ART, col, amt)
            out.append(ripple)
        elif k == "beam" or k == "glint":
            pts = a[0]
            col = a[1] if len(a) > 1 else (255, 240, 200)
            if k == "beam":
                n = a[2] if len(a) > 2 else 2
                width = a[3] if len(a) > 3 else 1.0
                amt = a[4] if len(a) > 4 else 0.7
                bw = 4.0
            else:
                n, width, amt, bw = 1, (a[2] if len(a) > 2 else 0.8), 0.9, 5.0
            m = G.line_mask(pts, width) * ART
            m = np.maximum(m, G.soft(m, 1.5) * 0.4)
            p0, p1 = np.array(pts[0], np.float32), np.array(pts[-1], np.float32)
            dv = p1 - p0
            ln = float(np.hypot(*dv)) or 1.0
            s_ = ((XX - p0[0]) * dv[0] + (YY - p0[1]) * dv[1]) / ln

            def beam(img, t, m=m, s_=s_, ln=ln, n=n, col=col, amt=amt, bw=bw):
                span = ln + 30
                for i in range(n):
                    c = ((t / N_FRAMES + i / n) % 1.0) * span - 15
                    G.add(img, m * band(s_, c, bw), col, amt)
            out.append(beam)
        elif k == "scan":
            b, col = a[0], a[1]
            n = a[2] if len(a) > 2 else 1
            amt = a[3] if len(a) > 3 else 0.35
            m = boxmask(b)

            def scan(img, t, b=b, m=m, col=col, n=n, amt=amt):
                y = b[1] + ((t * n) % N_FRAMES) / N_FRAMES * (b[3] - b[1] + 6) - 3
                G.add(img, m * band(YY, y, 1.0), col, amt)
                G.add(img, m * band(YY, y - 2.5, 2.5), col, amt * 0.25)
            out.append(scan)
        elif k == "shimmer":
            hue, tol = a[0], a[1]
            b = a[2] if len(a) > 2 else None
            amp = a[3] if len(a) > 3 else 0.12
            sigma = a[4] if len(a) > 4 else 5.0
            vx = a[5] if len(a) > 5 else 1
            vy = a[6] if len(a) > 6 else 0
            hot = a[7] if len(a) > 7 else None
            min_l = a[8] if len(a) > 8 else 40
            m = G.hue_mask(base, hue, tol=tol, min_l=min_l) * boxmask(b)
            fl = G.Flow(rng, sigma, vx=vx, vy=vy, aniso=(1.4, 1.0))
            out.append(lambda img, t, m=m, fl=fl, amp=amp, hot=hot: G.flicker(img, m, fl(t), amp=amp, hot=hot, hot_amt=0.16, knee=0.7))
        elif k == "lights":
            hue, tol = a[0], a[1]
            b = a[2] if len(a) > 2 else None
            min_l = a[3] if len(a) > 3 else 90
            fmax = a[4] if len(a) > 4 else 4
            m = G.hue_mask(base, hue, tol=tol, min_l=min_l) * boxmask(b) * (local_excess(base, 1.5) > 8)
            bl = G.Blinkers(rng, m, thr=0.3, steady=0.3, blink=0.35, low=0.35, fmax=fmax)
            glow = tuple(min(255, int(c * 0.6 + 100)) for c in hue)
            out.append(lambda img, t, bl=bl, glow=glow: bl.apply(img, t, glow=glow, glow_amt=0.22))
        elif k == "stars":
            b = a[0] if len(a) > 0 else None
            thr = a[1] if len(a) > 1 else 22.0
            min_l = a[2] if len(a) > 2 else 80.0
            depth = a[3] if len(a) > 3 else 0.7
            st = G.stars(base, boxmask(b), thr=thr, min_l=min_l, rng=rng)
            out.append(lambda img, t, st=st, depth=depth: G.twinkle(img, st, t, depth))
        elif k == "rise":
            x0, x1, y0, y1, col = a[:5]
            n = a[5] if len(a) > 5 else 14
            loops = a[6] if len(a) > 6 else (1, 2)
            sway = a[7] if len(a) > 7 else 1.0
            dx = a[8] if len(a) > 8 else (0, 0)
            pr = G.Particles(rng, n, x0, x1, y0, y1, col, loops=loops, dx=dx, sway=sway)
            out.append(lambda img, t, pr=pr: pr.draw(img, t, ART))
        elif k == "streaks":
            b, dv, col = a[0], a[1], a[2]
            n = a[3] if len(a) > 3 else 5
            length = a[4] if len(a) > 4 else 5.0
            loops = a[5] if len(a) > 5 else (1, 2)
            dist = 60.0
            sts = [(rng.uniform(b[0], b[2]), rng.uniform(b[1], b[3]), rng.randint(loops[0], loops[1] + 1), rng.uniform(0, 1)) for _ in range(n)]
            dvn = np.array(dv, np.float32) / (float(np.hypot(*dv)) or 1.0)

            def streaks(img, t, sts=sts, dvn=dvn, col=col, length=length, dist=dist):
                for x0, y0, lp, ph in sts:
                    s = (ph + lp * t / N_FRAMES) % 1.0
                    if s > 0.4:
                        continue
                    q = s / 0.4
                    x, y = x0 + dvn[0] * q * dist, y0 + dvn[1] * q * dist
                    m = G.line_mask([(x, y), (x - dvn[0] * length, y - dvn[1] * length)], 0.45)
                    G.add(img, m * ART, col, 1.1 * math.sin(math.pi * q))
            out.append(streaks)
        elif k == "haze":
            b = a[0]
            amp = a[1] if len(a) > 1 else 0.8
            m = boxmask(b)
            ph = rng.uniform(0, TAU)

            def haze(img, t, m=m, amp=amp, ph=ph):
                dx = amp * np.sin(TAU * (YY[:, 0] / 9.0) + TAU * 2 * t / N_FRAMES + ph)
                img[:] = G.shift_rows(img, m, dx)
            out.append(haze)
        elif k == "flash":
            x, y, fr = a[0], a[1], a[2]
            col = a[3] if len(a) > 3 else (255, 255, 235)
            size = a[4] if len(a) > 4 else 2.5
            m = G.soft(band(XX, x, 0.7) * band(YY, y, size) + band(XX, x, size) * band(YY, y, 0.7), 0.3)

            def flash(img, t, m=m, fr=fr, col=col):
                f = G.flash(t, fr, 4)
                if f:
                    G.add(img, m, col, 1.6 * f)
            out.append(flash)
        elif k == "rain":
            b, col = a[0], a[1]
            amt = a[2] if len(a) > 2 else 0.45
            m = boxmask(b)
            cols = [(x, rng.randint(1, 4), rng.uniform(0, 1), rng.uniform(5, 14)) for x in range(W) if rng.rand() < 0.5]

            def rain(img, t, m=m, cols=cols, col=col, amt=amt):
                r = np.zeros((H, W), np.float32)
                for x, loops, ph, trail in cols:
                    head = ((ph + loops * t / N_FRAMES) % 1.0) * (H * 0.7 + trail) - trail * 0.5
                    d = head - YY[:, x]
                    r[:, x] = np.where(d >= 0, np.exp(-d / trail), 0) + 0.8 * band(YY[:, x], head, 0.8)
                G.add(img, m * r * (0.35 + l / 255.0), col, amt)
            out.append(rain)
        else:
            raise ValueError("unknown effect " + k)
    return out


def spec_card(base, rng, kind, effects):
    global ART
    tint = {"obj1": (255, 150, 40), "obj2": (90, 190, 255), "relic": (220, 255, 60)}[kind]
    life = frame_life(base, rng, "objective" if kind != "relic" else "relic", tint)
    fx = build_effects(base, rng, effects, kind)

    def frame(t):
        img = base.copy()
        for f in fx:
            f(img, t)
        life(img, t)
        return img
    return frame


WARM, GOLD, CYAN, TEAL, BLUE, WHITE, RED, GREEN, PINK, ORANGE, VIOLET = (255, 170, 80), (255, 210, 120), (120, 230, 255), (90, 220, 200), \
    (110, 160, 255), (240, 244, 255), (255, 80, 70), (110, 255, 150), (255, 90, 200), (255, 140, 50), (190, 120, 255)

SPECS = {
    # ---- Stage I
    "corner": [("shimmer", (120, 200, 190), 40, (0, 0, 132, 70), 0.08, 7), ("lights", (255, 170, 90), 45, (0, 40, 132, 135)),
               ("flash", 65, 48, 30), ("streaks", (0, 10, 60, 40), (1, 0.05), (200, 240, 255), 2, 3.0, (1, 1)), ("haze", (0, 95, 132, 135), 0.5)],
    "develop": [("scan", (0, 0, 132, 136), (255, 235, 190), 1, 0.4), ("glint", [(10, 70), (125, 62)], (255, 250, 230)),
                ("stars", None, 30, 140, 0.5)],
    "monument": [("beam", [(0, 25), (66, 45)], (255, 250, 240), 2, 1.6, 0.6), ("beam", [(95, 100), (95, 25)], (230, 240, 255), 1, 0.6, 0.6),
                 ("shimmer", (220, 225, 235), 30, (0, 40, 132, 136), 0.07, 9, 1, 0), ("glow", 95, 25, 6, WHITE, 2, 0.35)],
    "expand_borders": [("scan", (0, 5, 132, 136), CYAN, 2, 0.3), ("shimmer", (90, 180, 255), 45, None, 0.12, 6, 1, 0),
                       ("beam", [(76, 95), (80, 72), (95, 60), (128, 56)], GOLD, 2, 0.7, 0.8), ("glow", 77, 86, 4, PINK, 3, 0.6),
                       ("spin", 66, 55, 5, 60, 2, 1.4, 0.15)],
    "research_outposts": [("glow", 66, 70, 14, WHITE, 2, 0.35), ("lights", (230, 240, 255), 30, (0, 0, 132, 100)),
                          ("haze", (0, 95, 132, 135), 0.5), ("streaks", (80, 10, 132, 30), (-1, 0.2), (220, 235, 255), 1, 4.0, (1, 1))],
    "intimidate": [("scan", (35, 15, 90, 75), CYAN, 2, 0.4), ("shimmer", (150, 200, 255), 40, (30, 10, 95, 80), 0.15, 4, 0, -1),
                   ("glow", 62, 80, 6, GOLD, 2, 0.45), ("lights", (200, 220, 255), 40, (0, 80, 132, 136))],
    "lead": [("rain", (0, 0, 132, 136), (190, 210, 230), 0.25), ("streaks", (20, 60, 70, 100), (-0.45, 1), (255, 200, 140), 4, 3.0, (1, 2)),
             ("lights", (255, 180, 110), 45, (0, 60, 132, 136)), ("haze", (0, 0, 132, 60), 0.4)],
    "trade_routes": [("glow", 40, 105, 18, CYAN, 2, 0.4), ("shimmer", (60, 220, 240), 40, None, 0.14, 5, 0, -1),
                     ("rise", 15, 75, 120, 70, CYAN, 16), ("glow", 115, 45, 10, ORANGE, 3, 0.35)],
    "sway_council": [("beam", [(66, 12), (66, 98)], WHITE, 2, 1.5, 0.5), ("glow", 66, 12, 14, (255, 240, 210), 2, 0.3),
                     ("ripple", 66, 100, 40, (255, 235, 200), 3.0, 2, 0.35), ("lights", (255, 210, 150), 40, (0, 60, 132, 120))],
    "amass_wealth": [("spin", 62, 58, 6, 56, 1, 1.0, 0.28, GOLD), ("glow", 62, 58, 7, GOLD, 2, 0.45), ("rise", 15, 110, 130, 30, (255, 220, 150), 18, (1, 1), 1.5)],
    "build_defenses": [("shimmer", (170, 185, 215), 35, (0, 10, 132, 45), 0.12, 8, 1, 0), ("lights", (150, 200, 255), 40, (0, 40, 132, 136)),
                       ("haze", (0, 25, 132, 60), 0.6), ("streaks", (70, 15, 132, 30), (-1, 0.15), (200, 230, 255), 1, 3.5, (1, 1))],
    "lost_outposts": [("glow", 85, 25, 16, (200, 235, 255), 2, 0.4), ("shimmer", (70, 150, 255), 50, None, 0.12, 6, 0, -1),
                      ("rise", 5, 127, 136, 0, (190, 230, 255), 20, (1, 2), 1.2), ("lights", (150, 210, 255), 40, (30, 40, 120, 136))],
    "engineer_marvel": [("glow", 57, 40, 5, RED, 3, 0.7), ("spin", 52, 48, 8, 62, 1, 1.0, 0.18), ("shimmer", (230, 90, 140), 50, (60, 0, 132, 80), 0.12, 7, 1, 0),
                        ("lights", (220, 230, 255), 40, (90, 30, 132, 100))],
    "deep_space": [("beam", [(40, 136), (132, 10)], (220, 235, 255), 2, 2.5, 0.45), ("lights", (255, 200, 120), 50, (10, 50, 80, 110)),
                   ("stars", None, 18, 70, 0.8)],
    "infrastructure": [("glow", 45, 25, 12, (255, 240, 190), 2, 0.4), ("shimmer", (90, 200, 120), 45, (0, 30, 132, 136), 0.1, 6, 1, 0),
                       ("stars", (0, 70, 132, 136), 14, 90, 0.8), ("rise", 0, 132, 130, 40, (220, 255, 200), 10, (1, 1), 2.0)],
    "make_history": [("scan", (35, 20, 96, 56), (200, 220, 255), 2, 0.35), ("shimmer", (230, 130, 120), 45, (35, 20, 96, 56), 0.15, 4, 1, 0),
                     ("lights", (240, 240, 255), 30, (20, 40, 110, 90)), ("glow", 60, 62, 8, WHITE, 2, 0.25)],
    "outer_rim": [("spin", 75, 75, 4, 60, 2, 2.0, 0.28, (200, 230, 255)), ("ripple", 12, 57, 10, CYAN, 1.0, 1, 0.6),
                  ("ripple", 25, 55, 8, CYAN, 1.0, 1, 0.5), ("ripple", 30, 45, 8, CYAN, 1.0, 1, 0.5), ("stars", None, 18, 70, 0.8)],
    "raise_fleet": [("lights", (255, 150, 70), 40, (20, 40, 120, 110)), ("glint", [(108, 42), (132, 35)], CYAN, 1.0),
                    ("glint", [(42, 136), (48, 100)], (200, 230, 255), 1.0), ("stars", None, 20, 80, 0.8)],
    "push_boundaries": [("spin", 70, 58, 4, 52, 3, 1.3, 0.3, (220, 200, 255)), ("glow", 100, 100, 4, RED, 3, 0.7), ("stars", None, 18, 70, 0.8)],
    # ---- Stage II
    "unify_colonies": [("shimmer", (110, 170, 190), 40, (0, 0, 132, 70), 0.08, 8, 1, 0), ("flash", 118, 50, 22), ("haze", (0, 70, 132, 136), 0.5),
                       ("rise", 0, 132, 136, 80, (255, 210, 160), 10, (1, 1), 2.0, (6, 14))],
    "master_science": [("shimmer", (60, 230, 170), 45, None, 0.15, 4, 0, -1), ("scan", (0, 0, 132, 120), (140, 255, 200), 2, 0.25),
                       ("glow", 22, 50, 8, (140, 255, 200), 3, 0.45), ("beam", [(25, 122), (95, 124)], VIOLET, 1, 0.7, 0.8),
                       ("lights", (100, 255, 200), 40)],
    "revolutionize": [("scan", (0, 0, 132, 136), CYAN, 1, 0.4), ("glow", 70, 72, 4, ORANGE, 3, 0.7),
                      ("glint", [(5, 30), (125, 30)], WHITE, 0.8), ("glint", [(10, 72), (120, 72)], WHITE, 0.8)],
    "golden_age": [("beam", [(0, 25), (90, 45)], (255, 250, 240), 2, 1.8, 0.6), ("shimmer", (230, 200, 160), 40, (0, 40, 132, 136), 0.08, 9, 1, 0),
                   ("glow", 92, 35, 8, (255, 240, 200), 2, 0.3), ("haze", (0, 90, 132, 136), 0.6)],
    "subdue": [("spin", 70, 85, 4, 55, 2, 2.4, 0.25, CYAN), ("scan", (10, 40, 130, 136), CYAN, 2, 0.3), ("lights", (120, 200, 255), 40, (20, 0, 132, 60)),
               ("beam", [(80, 0), (80, 60)], CYAN, 2, 0.6, 0.6)],
    "brain_trust": [("glow", 70, 15, 25, WHITE, 2, 0.25), ("lights", (230, 240, 255), 30, (60, 60, 132, 100)), ("haze", (0, 95, 132, 136), 0.5),
                    ("streaks", (90, 20, 132, 50), (-1, 0.35), WHITE, 1, 4.0, (1, 1))],
    "galvanize": [("lights", (255, 170, 90), 45, None, 80, 4), ("streaks", (50, 0, 132, 60), (-0.45, 1), (255, 220, 160), 8, 3.0, (1, 2)),
                  ("streaks", (40, 0, 120, 60), (-0.45, 1), (160, 210, 255), 4, 3.0, (1, 2))],
    "centralize_trade": [("glow", 60, 125, 22, (255, 220, 150), 2, 0.4), ("ripple", 22, 25, 14, CYAN, 1.0, 2, 0.5), ("glow", 22, 25, 8, CYAN, 3, 0.4),
                         ("rise", 30, 100, 130, 80, (255, 230, 170), 12)],
    "manipulate_law": [("glow", 25, 38, 6, CYAN, 2, 0.6), ("glow", 108, 38, 6, CYAN, 2, 0.6), ("beam", [(66, 0), (66, 100)], (200, 255, 220), 2, 2.0, 0.45),
                       ("ripple", 66, 105, 45, (210, 255, 220), 3.0, 2, 0.35)],
    "vast_reserves": [("glow", 66, 70, 10, WHITE, 2, 0.45), ("ripple", 66, 70, 70, (255, 230, 190), 1.0, 3, 0.25), ("shimmer", (230, 230, 230), 25, (45, 95, 90, 136), 0.12, 4, 0, 1)],
    "massive_cities": [("beam", [(52, 45), (55, 65), (58, 85), (60, 105)], CYAN, 3, 1.2, 0.7), ("stars", (0, 40, 132, 136), 14, 90, 0.8),
                       ("shimmer", (255, 190, 130), 40, (0, 0, 132, 45), 0.08, 9, 1, 0)],
    "ancient_monuments": [("glow", 65, 45, 22, (255, 230, 170), 2, 0.3), ("shimmer", (255, 170, 90), 45, (0, 0, 132, 80), 0.1, 8, 1, 0),
                          ("stars", (60, 75, 132, 136), 14, 100, 0.8), ("lights", (150, 200, 255), 40, (0, 0, 132, 100))],
    "vast_territories": [("glint", [(0, 100), (132, 40)], (220, 240, 255), 1.6), ("lights", (255, 170, 100), 40, (50, 80, 132, 120)),
                         ("stars", None, 18, 70, 0.8), ("streaks", (90, 70, 132, 100), (-1, 0.2), CYAN, 2, 4.0, (1, 1))],
    "protect_border": [("lights", (100, 255, 140), 45, (0, 40, 100, 110)), ("glow", 125, 95, 14, (255, 220, 140), 2, 0.4),
                       ("shimmer", (230, 210, 90), 40, (0, 100, 132, 136), 0.15, 4, 2, 0), ("shimmer", (90, 160, 110), 40, (0, 0, 132, 40), 0.08, 9, 1, 0)],
    "control_borderlands": [("spin", 72, 70, 4, 60, 2, 2.2, 0.25, (200, 230, 255)),
                            ("ripple", 13, 48, 8, CYAN, 1.0, 1, 0.5), ("ripple", 123, 77, 8, CYAN, 1.0, 1, 0.5), ("ripple", 6, 88, 7, CYAN, 1.0, 1, 0.5),
                            ("ripple", 62, 116, 8, CYAN, 1.0, 1, 0.5), ("ripple", 116, 46, 7, CYAN, 1.0, 1, 0.5), ("stars", None, 18, 70, 0.8)],
    "become_legend": [("scan", (103, 52, 126, 76), CYAN, 2, 0.5), ("shimmer", (90, 200, 220), 45, (45, 55, 100, 90), 0.15, 4, 1, 0),
                      ("shimmer", (255, 120, 70), 40, (0, 0, 132, 60), 0.08, 8, 1, 0), ("lights", (120, 220, 255), 40)],
    "conquer": [("glint", [(0, 40), (66, 30), (132, 40)], (210, 245, 255), 1.4), ("lights", (255, 170, 90), 45, (20, 50, 132, 136)),
                ("streaks", (40, 50, 132, 110), (-1, 0.4), (255, 140, 100), 4, 4.0, (1, 2)), ("stars", None, 20, 80, 0.8)],
    "distant_lands": [("glow", 33, 35, 5, WHITE, 2, 0.6), ("glint", [(70, 0), (115, 30), (118, 70)], (230, 240, 255), 1.0),
                      ("lights", (255, 90, 70), 40, (0, 20, 70, 110)), ("stars", None, 20, 80, 0.8)],
    "supremacy": [("glow", 105, 25, 6, ORANGE, 3, 0.7), ("glow", 115, 40, 5, ORANGE, 3, 0.6),
                  ("shimmer", (200, 120, 70), 45, None, 0.14, 5, 0, -1, (255, 200, 120)), ("rise", 60, 132, 136, 10, (255, 170, 80), 16, (1, 2), 1.5, (-8, 0))],
    # ---- relics
    "bookoflatvinia": [("glow", 60, 30, 14, GREEN, 2, 0.4), ("rise", 25, 95, 40, 0, (190, 255, 200), 14), ("glint", [(30, 42), (95, 52)], GOLD, 0.8)],
    "boon_of_the_cerulean_god": [("glow", 75, 45, 12, GREEN, 2, 0.4), ("shimmer", (60, 220, 200), 45, None, 0.14, 5, 0, -1),
                                 ("ripple", 70, 57, 32, (160, 255, 220), 3.0, 2, 0.45)],
    "circletofthevoid": [("glow", 72, 22, 4, CYAN, 3, 0.8), ("flash", 72, 22, 30, CYAN), ("shimmer", (180, 70, 110), 45, None, 0.1, 6, 0, -1)],
    "codex": [("glow", 75, 10, 16, (200, 225, 255), 2, 0.35), ("shimmer", (255, 140, 70), 40, None, 0.12, 5, 1, 0), ("lights", (255, 200, 140), 40)],
    "decrypted_cartoglyph": [("spin", 70, 40, 6, 45, 3, 1.2, 0.25, CYAN), ("stars", None, 14, 70, 0.9), ("shimmer", (70, 220, 210), 45, None, 0.12, 5, 1, 0)],
    "dominusorb": [("glow", 88, 25, 6, (210, 230, 255), 2, 0.6), ("glint", [(12, 62), (125, 15)], GOLD, 0.9), ("stars", None, 18, 70, 0.8)],
    "dynamiscore": [("glow", 55, 42, 8, GREEN, 2, 0.5), ("spin", 55, 42, 8, 15, 2, 1.0, 0.4, (255, 120, 80)), ("shimmer", (100, 255, 140), 45, (40, 28, 70, 56), 0.2, 3, 0, -1)],
    "e6-g0_network": [("spin", 80, 35, 14, 70, 3, 1.0, 0.3, ORANGE), ("glow", 78, 18, 3, RED, 3, 0.8), ("shimmer", (255, 110, 50), 45, None, 0.14, 4, 0, -1, (255, 220, 140))],
    "emelpar": [("glow", 75, 25, 9, GREEN, 2, 0.5), ("glint", [(15, 65), (72, 33)], GOLD, 0.9), ("rise", 55, 95, 45, 0, (180, 255, 190), 10)],
    "emphidia": [("spin", 70, 40, 50, 58, 1, 7.0, 0.6, (150, 170, 255)), ("glow", 75, 0, 18, (220, 230, 255), 2, 0.3), ("lights", (255, 80, 70), 40)],
    "eye_of_vogul": [("spin", 70, 35, 15, 27, 3, 1.0, 0.35, (255, 200, 140)), ("stars", None, 18, 70, 0.8),
                     ("rise", 20, 120, 70, 0, (255, 180, 120), 8, (1, 1), 2.0, (-10, 10))],
    "heartofixth": [("spin", 95, 28, 7, 15, 2, 1.0, 0.45, (200, 170, 255)), ("shimmer", (255, 60, 170), 45, None, 0.15, 5, 1, 0), ("lights", (255, 150, 220), 40)],
    "lightrailordnance": [("glow", 52, 30, 7, ORANGE, 3, 0.5), ("glow", 100, 25, 7, ORANGE, 3, 0.5), ("glow", 98, 47, 6, ORANGE, 3, 0.5),
                          ("shimmer", (80, 230, 230), 45, None, 0.12, 5, 1, 0), ("streaks", (10, 0, 140, 60), (1, 0.3), CYAN, 3, 4.0, (1, 2))],
    "mawofworlds": [("shimmer", (255, 130, 50), 45, (50, 5, 100, 55), 0.2, 3, 0, -1, (255, 230, 150)), ("glow", 65, 30, 8, (255, 210, 120), 3, 0.5),
                    ("beam", [(0, 15), (55, 25)], (190, 210, 255), 2, 1.0, 0.7), ("rise", 50, 100, 55, 0, ORANGE, 10)],
    "metalivoidarmaments": [("beam", [(0, 45), (55, 40)], (255, 230, 200), 2, 1.0, 0.7), ("glow", 85, 27, 4, RED, 4, 0.7), ("glow", 40, 44, 5, WHITE, 3, 0.5),
                            ("shimmer", (255, 150, 80), 45, None, 0.14, 5, 1, 0)],
    "metalivoidshielding": [("spin", 40, 40, 30, 40, 2, 1.0, 0.35, (200, 230, 255)), ("shimmer", (255, 160, 90), 45, None, 0.14, 5, 1, 0),
                            ("rise", 60, 140, 0, 72, (220, 200, 180), 10, (1, 1), 1.0, (10, 20))],
    "nanoforge": [("shimmer", (255, 120, 40), 45, (10, 38, 120, 60), 0.2, 3, 1, 0, (255, 230, 140)), ("glow", 52, 28, 5, ORANGE, 3, 0.6),
                  ("shimmer", (190, 190, 200), 30, (0, 0, 144, 30), 0.1, 9, 1, 0), ("rise", 20, 100, 55, 10, ORANGE, 12)],
    "neuraloop": [("glow", 55, 18, 4, CYAN, 3, 0.7), ("rain", (0, 0, 144, 72), (90, 200, 255), 0.25), ("scan", (40, 0, 100, 72), CYAN, 2, 0.2)],
    "obsidian": [("glint", [(30, 55), (125, 15)], (255, 240, 255), 1.0), ("glow", 88, 32, 10, VIOLET, 2, 0.35), ("stars", None, 18, 70, 0.8)],
    "prophetstears": [("shimmer", (80, 255, 140), 40, (58, 18, 86, 58), 0.2, 3, 0, -1), ("rise", 62, 82, 55, 20, (190, 255, 200), 10, (1, 2), 0.6),
                      ("glow", 70, 38, 10, GREEN, 2, 0.35), ("lights", (80, 150, 255), 40)],
    "quantumcore": [("glow", 85, 20, 5, RED, 3, 0.7), ("spin", 85, 22, 6, 18, 2, 1.0, 0.35), ("shimmer", (60, 200, 190), 45, None, 0.12, 6, 1, 0)],
    "shard": [("glint", [(50, 45), (70, 5), (95, 45)], WHITE, 1.2), ("glow", 70, 25, 12, CYAN, 2, 0.35), ("shimmer", (255, 200, 120), 45, (40, 0, 110, 60), 0.12, 4, 1, 0)],
    "starfall_array": [("spin", 90, 25, 8, 32, 4, 1.0, 0.3, (255, 120, 130)), ("beam", [(0, 10), (144, 42)], (255, 240, 180), 2, 1.5, 0.6), ("stars", None, 14, 70, 0.9)],
    "stellarconverter": [("streaks", (30, 0, 144, 40), (-1, 0.45), (255, 230, 190), 8, 5.0, (1, 2)), ("shimmer", (255, 120, 80), 45, None, 0.12, 6, 1, 0),
                         ("glint", [(40, 10), (60, 3)], WHITE, 0.8)],
    "thetriad": [("glow", 65, 22, 12, GOLD, 2, 0.45), ("shimmer", (60, 220, 200), 45, None, 0.12, 6, 1, 0), ("spin", 65, 25, 5, 25, 3, 1.0, 0.2, GOLD)],
    "thesilverflame": [("spin", 75, 15, 4, 40, 2, 1.3, 0.3, (190, 240, 255)), ("shimmer", (255, 120, 60), 45, (0, 40, 144, 72), 0.18, 4, 0, -1, (255, 230, 160)),
                       ("rise", 40, 110, 72, 20, ORANGE, 12)],
    "throne_of_the_false_emperor": [("shimmer", (120, 170, 255), 40, (45, 0, 95, 55), 0.18, 3, 0, -1), ("rise", 50, 90, 60, 0, (200, 225, 255), 14),
                                    ("glow", 70, 52, 10, (255, 220, 170), 2, 0.4)],
    "titanprototype": [("flash", 75, 25, 34), ("glow", 35, 25, 10, WHITE, 2, 0.3), ("lights", (255, 160, 80), 40), ("stars", None, 18, 70, 0.8)],
    "twilight_mirror": [("glow", 68, 40, 8, (255, 200, 200), 2, 0.6), ("spin", 70, 38, 10, 40, 4, 1.0, 0.3, RED), ("glow", 70, 0, 14, (200, 230, 255), 2, 0.3)],
}


# ------------------------------------------------------------------ the cards
CARDS = {}


def card(key, src, kind, size, palette=56, dither=12.0, title="", text="", **grade_args):
    def deco(fn):
        CARDS[key] = dict(src=src, kind=kind, size=size, fn=fn, palette=palette, dither=dither, grade=grade_args, title=title, text=text)
        return fn
    return deco


@card("diversify", "obj_diversify.jpg", "objective", (132, 200), title="Diversify Research",
      text="Own 2 technologies in each of 2 colors.", sat=1.15, contrast=1.1, shadow=(16, 10, 40), shadow_amt=0.25, lift=6)
def diversify(base, rng):
    """Stage I. A hooded scholar at a glowing screen, the wall behind him a web of teal circuits and code. Moves: code falling
    down the wall (columns of light that light up the circuits as they pass), the screen's glow breathing with a scan line,
    a glint on his glasses, the gold sparks on the desk twinkling; the orange frame's traces carrying light upward."""
    life = frame_life(base, rng, "objective", (255, 150, 40))
    art = above_line(chevron_pts("objective"))
    monk = G.soft(((XX - 89) ** 2 / 31.0 ** 2 + (YY - 98) ** 2 / 50.0 ** 2 < 1).astype(np.float32), 2.0)
    teal = G.hue_mask(base, (40, 150, 150), tol=55)
    wall = art * np.clip((1 - monk) + monk * teal, 0, 1)
    l = G.lum(base)
    # the falling code: about half the columns carry a drop of light, 1-3 times a loop, each its own phase
    cols = []
    for x in range(W):
        if rng.rand() < 0.55:
            cols.append((x, rng.randint(1, 4), rng.uniform(0, 1), rng.uniform(5, 14)))
    screen = G.soft(((XX >= 21) & (XX <= 38) & (YY >= 99) & (YY <= 130) & (XX - 21 > (YY - 99) * 0.18 - 1)).astype(np.float32), 0.8)
    desk = G.box(38, 124, 98, 138, 0)
    sparks = G.stars(base, desk, thr=14.0, min_l=110.0, rng=rng)
    gx, gy = 71, 74  # his glasses

    def frame(t):
        img = base.copy()
        rain = np.zeros((H, W), np.float32)
        for x, loops, ph, trail in cols:
            head = ((ph + loops * t / N_FRAMES) % 1.0) * (130 + trail) - trail * 0.5
            d = head - YY[:, x]
            rain[:, x] = np.where(d >= 0, np.exp(-d / trail), 0) + 0.8 * band(YY[:, x], head, 0.8)
        G.add(img, wall * rain * (0.35 + l / 255.0), (70, 255, 190), 0.55)
        k = G.wave(t, 2)
        img += (screen * (k - 0.5) * 0.35)[..., None] * img
        scan = band(YY, 99 + ((t * 2) % N_FRAMES) / N_FRAMES * 34, 1.2)
        G.add(img, screen * scan, (190, 255, 240), 0.55)
        G.twinkle(img, sparks, t, 0.9)
        f = G.flash(t, 40, 4)
        if f:
            G.add(img, G.soft(band(XX, gx, 0.7) * band(YY, gy, 2.5) + band(XX, gx, 2.5) * band(YY, gy, 0.7), 0.3), (255, 255, 230), 1.6 * f)
        life(img, t)
        return img
    return frame


@card("command_armada", "obj_command_armada.jpg", "objective", (132, 200), title="Command an Armada",
      text="Have 8 or more non-fighter ships in 1 system.", sat=1.12, shadow=(14, 14, 48), shadow_amt=0.3)
def command_armada(base, rng):
    """Stage II. A war fleet crossing a burning sky above a blue world. Moves: the nebula drifting and glowing, engines
    flickering, light running along the planet's rim, bolts streaking between the ships, stars twinkling; the blue frame's
    traces carrying light upward."""
    life = frame_life(base, rng, "objective", (90, 190, 255))
    art = above_line(chevron_pts("objective"))
    warm = G.hue_mask(base, (255, 140, 90), tol=50, min_l=80) * art
    neb = G.Flow(rng, 7.0, vx=1, vy=0, aniso=(1.6, 1.0))
    neb2 = G.Flow(rng, 3.0, vx=-1, vy=1)
    rim = G.hue_mask(base, (80, 200, 255), tol=40, min_l=120) * art * (YY > 80)
    eng_mask = G.hue_mask(base, (60, 170, 255), tol=40, min_l=95) * art * (YY < 96) * (local_excess(base, 1.5) > 10)
    eng = G.Blinkers(rng, eng_mask, thr=0.3, steady=0.25, blink=0.35, low=0.35, fmax=4)
    stars = G.stars(base, art, thr=22.0, min_l=80.0, rng=rng)
    bolts = []
    for _ in range(5):  # (x0, y0) -> direction, loops, phase, colour
        bolts.append((rng.uniform(60, 132), rng.uniform(30, 100), rng.randint(1, 3), rng.uniform(0, 1),
                      (120, 230, 255) if rng.rand() < 0.6 else (255, 110, 90)))

    def frame(t):
        img = base.copy()
        n = neb(t) * 0.7 + neb2(t) * 0.3
        G.flicker(img, warm, n, amp=0.12, hot=(255, 210, 150), hot_amt=0.18, knee=0.6)
        gx = (t / N_FRAMES) * (W + 70) - 35  # light running along the rim, right to left
        G.add(img, rim * band(XX, W - gx, 10), (200, 245, 255), 0.6)
        eng.apply(img, t, glow=(140, 220, 255), glow_amt=0.25)
        G.twinkle(img, stars, t, 0.7)
        for x0, y0, loops, ph, col in bolts:  # short streaks flying down-left
            s = (ph + loops * t / N_FRAMES) % 1.0
            if s > 0.35:
                continue
            k = s / 0.35
            x, y = x0 - k * 70, y0 + k * 26
            m = G.line_mask([(x, y), (x + 5, y - 1.9)], 0.45)
            G.add(img, m * art, col, 1.2 * math.sin(math.pi * k))
        life(img, t)
        return img
    return frame


@card("thalnos", "relic_thalnos.jpg", "relic", (144, 200), title="The Crown of Thalnos",
      text="During each combat round, this card's owner may reroll any number of their dice, applying +1 to the results; "
           "any units that reroll dice but do not produce at least 1 hit are destroyed.", sat=1.1, shadow=(18, 10, 40), shadow_amt=0.3)
def thalnos(base, rng):
    """Relic. A dying red sun bursting in a storm of laser fire. Moves: the sun's corona flaring and turning, the dark disc's
    rim glowing, light racing out along the laser beams, debris flying outward; the green frame's traces and dots alive."""
    life = frame_life(base, rng, "relic", (220, 255, 60))
    art = G.soft((YY < 72).astype(np.float32), 0.6)
    cx, cy, r0 = 72.0, 40.0, 13.5
    rr = G.radius(cx, cy)
    corona = np.clip(1 - np.abs(rr - r0 - 6) / 14, 0, 1) * art
    limb = np.exp(-((rr - r0) ** 2) / (2 * 1.3 ** 2)) * art
    ang = np.arctan2(YY - cy, XX - cx)
    beams = G.hue_mask(base, (255, 120, 60), tol=40, min_l=120) * art * (rr > r0 + 10)
    out_dir = np.sign(XX - cx)
    debris = []
    for _ in range(26):
        debris.append((rng.uniform(0, TAU), rng.randint(1, 3), rng.uniform(0, 1), rng.uniform(0.6, 1.0),
                       (255, 200, 140) if rng.rand() < 0.7 else (255, 120, 200)))

    def frame(t):
        img = base.copy()
        # the corona: spokes of light turning slowly (one turn per 4 loops would not loop: 1 turn per loop / 6 spokes)
        spokes = 0.5 + 0.5 * np.cos(6 * (ang - TAU * t / N_FRAMES / 6))
        flare = 0.75 + 0.25 * G.wave(t, 2)
        img *= (1 + corona * (spokes - 0.5) * 0.3 * flare)[..., None]
        G.add(img, limb, (255, 110, 50), 0.28 * G.wave(t, 3, 1.0))
        # light racing outward along the beams
        d = np.abs(XX - cx)
        ph = (t / N_FRAMES) * 90
        pk = band(d, ph % 90 + 10, 4) + band(d, (ph + 45) % 90 + 10, 4)
        G.add(img, beams * pk, (255, 230, 190), 0.75)
        for a, loops, p, b, col in debris:  # bits flying out from the sun
            s = (p + loops * t / N_FRAMES) % 1.0
            rad = r0 + 4 + s * 70
            x, y = cx + math.cos(a) * rad, cy + math.sin(a) * rad * 0.8
            xi, yi = int(round(x)), int(round(y))
            if 0 <= xi < W and 0 <= yi < 70:
                img[yi, xi] += np.array(col, np.float32) * b * math.sin(math.pi * s) ** 0.7
        life(img, t)
        _ = out_dir
        return img
    return frame


# ------------------------------------------------------------------ the words (review copies only: the game draws them)
FONT_B = "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf"
FONT_CB = "/usr/share/fonts/truetype/dejavu/DejaVuSansCondensed-Bold.ttf"


def fit_lines(draw, text, font_path, width, max_size, min_size, max_lines):
    for size in range(max_size, min_size - 1, -1):
        f = ImageFont.truetype(font_path, size)
        words, lines, cur = text.split(), [], ""
        for w in words:
            t = (cur + " " + w).strip()
            if draw.textlength(t, font=f) <= width:
                cur = t
            else:
                lines.append(cur)
                cur = w
        lines.append(cur)
        if len(lines) <= max_lines:
            return f, lines
    return f, lines


def words(im, kind, title, text, k):
    """lay the card's words on a k x copy, as the game will draw them"""
    d = ImageDraw.Draw(im)
    w, h = im.size
    if kind == "objective":
        f, lines = fit_lines(d, title.upper(), FONT_B, w - 14 * k, int(13 * k), int(8 * k), 2)
        y = 9 * k
        for ln in lines:
            tw = d.textlength(ln, font=f)
            d.text(((w - tw) / 2, y), ln, font=f, fill=(250, 250, 255), stroke_width=max(1, int(k)), stroke_fill=(10, 8, 20))
            y += f.size * 1.15
        # the STATUS PHASE tab on the gold line
        tf = ImageFont.truetype(FONT_B, int(5.6 * k))
        lab = "STATUS PHASE"
        tw = d.textlength(lab, font=tf)
        bx0, bx1, by0, by1 = (w - tw) / 2 - 5 * k, (w + tw) / 2 + 5 * k, 131.5 * k, 141.5 * k
        d.polygon([(bx0, (by0 + by1) / 2), (bx0 + 4 * k, by0), (bx1 - 4 * k, by0), (bx1, (by0 + by1) / 2), (bx1 - 4 * k, by1),
                   (bx0 + 4 * k, by1)], fill=(14, 10, 8), outline=(214, 170, 70))
        d.text(((w - tw) / 2, by0 + 1.6 * k), lab, font=tf, fill=(245, 240, 230))
        f, lines = fit_lines(d, text, FONT_B, 104 * k, int(8.6 * k), int(6 * k), 4)
        lh = f.size * 1.18
        y = 166 * k - lh * len(lines) / 2
        for ln in lines:
            tw = d.textlength(ln, font=f)
            d.text(((w - tw) / 2, y), ln, font=f, fill=(250, 248, 240), stroke_width=max(1, int(k / 2)), stroke_fill=(12, 8, 6))
            y += lh
    else:
        f, lines = fit_lines(d, title.upper(), FONT_B, w - 30 * k, int(9.5 * k), int(6.5 * k), 2)
        y = 84 * k
        for ln in lines:
            ws = ln.split()
            half = max(1, (len(ws) + 1) // 2)
            a, b = " ".join(ws[:half]), " ".join(ws[half:])
            tw = d.textlength(ln, font=f)
            x = (w - tw) / 2
            d.text((x, y), a, font=f, fill=(244, 196, 64))
            if b:
                d.text((x + d.textlength(a + " ", font=f), y), b, font=f, fill=(250, 250, 255))
            y += f.size * 1.15
        f, lines = fit_lines(d, text, FONT_B, 110 * k, int(7.2 * k), int(5.4 * k), 11)
        y += 4 * k
        for ln in lines:
            d.text((17 * k, y), ln, font=f, fill=(236, 236, 240))
            y += f.size * 1.25


# ------------------------------------------------------------------ the game's names and words (for the review copies)
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def game_texts():
    import re
    gd = open(os.path.join(ROOT, "src/engine/gen/gamedata.inc"), encoding="utf-8").read()
    names, stage = {}, {}
    for k, n, st in re.findall(r'^\s*\{"([a-z_0-9]+)", "([^"]+)", ([12]), [12], ObjPhase', gd, re.M):
        names[k], stage[k] = n, int(st)
    rel = gd[gd.index("const RelicDef kRelics"):]
    rel = rel[:rel.index("};")]
    for k, n in re.findall(r'\{"([^"]+)", "([^"]+)", Source', rel):
        names["relic:" + k] = n
    txt = {}
    dc = open(os.path.join(ROOT, "src/engine/data.cpp"), encoding="utf-8").read()
    blk = dc[dc.index("const KeyText kObjText[]"):]
    for k, t in re.findall(r'\{"([a-z_0-9]+)", "((?:[^"\\]|\\.)*)", (?:true|false)\}', blk[:blk.index("};")]):
        txt[k] = t
    ct = open(os.path.join(ROOT, "src/engine/card_text.cpp"), encoding="utf-8").read()
    i = ct.index('{"thalnos"')
    blk = ct[ct.rfind("[]", 0, i):]
    for k, t in re.findall(r'\{"([^"]+)",\s*"((?:[^"\\]|\\.)*)"\}', blk[:blk.index("};")]):
        txt["relic:" + k] = t.replace('\\"', '"')
    return names, stage, txt


_TEXTS = None


def card_info(key, src_dir):
    """key = an objective key, or relic:<key>"""
    global _TEXTS
    if _TEXTS is None:
        _TEXTS = game_texts()
    names, stage, txt = _TEXTS
    relic = key.startswith("relic:")
    k = key[6:] if relic else key
    m = dict(CARDS[k]) if k in CARDS else dict(palette=56, dither=12.0, grade=dict(sat=1.12, contrast=1.06, shadow=(16, 12, 44),
                                                                                  shadow_amt=0.28, lift=4))
    m["src"] = ("relic_" if relic else "obj_") + k + ".jpg"
    m["kind"] = "relic" if relic else "objective"
    m["size"] = (144, 200) if relic else (132, 200)
    m["title"] = names.get(key, k)
    m["text"] = txt.get(key, "")
    if "fn" not in m:
        effects = SPECS.get(k, [])
        kind = "relic" if relic else ("obj1" if stage.get(k, 1) == 1 else "obj2")
        m["fn"] = lambda base, rng, effects=effects, kind=kind: spec_card(base, rng, kind, effects)
    return m


def all_keys(src_dir):
    out = []
    for f in sorted(os.listdir(src_dir)):
        if f.startswith("obj_") and f.endswith(".jpg"):
            out.append(f[4:-4])
    for f in sorted(os.listdir(src_dir)):
        if f.startswith("relic_") and f.endswith(".jpg"):
            out.append("relic:" + f[6:-4])
    return out


# ------------------------------------------------------------------ render
def render(key, src_dir, out, gif=True):
    global ART
    m = card_info(key, src_dir)
    use_size(*m["size"])
    ART = above_line(chevron_pts(m["kind"]))
    rng = np.random.RandomState(sum(map(ord, key)) * 97)
    raw = load(os.path.join(src_dir, m["src"]), W, H)
    base = G.grade(raw, **m["grade"])
    fn = m["fn"](base, rng)
    frames = [np.clip(fn(t), 0, 255) for t in range(N_FRAMES)]
    pal = G.make_palette(frames, m["palette"], seed=sum(map(ord, key)))
    idx = [G.quantize(f, pal, m["dither"]) for f in frames]
    os.makedirs(out, exist_ok=True)
    name = key.replace("relic:", "relic_")
    palb = pal.astype(np.uint8)
    rgb = [palb[i] for i in idx]
    Image.fromarray(np.concatenate(rgb, axis=1), "RGB").save(os.path.join(out, name + "_strip.png"))
    if not gif:
        print(f"{key}: {len(pal)} colours")
        return
    k = int(os.environ.get("CARD_GIF_K", "3"))
    frames_w, plain = [], []
    for fr in rgb:
        im = Image.fromarray(fr, "RGB").resize((W * k, H * k), Image.NEAREST)
        plain.append(im.copy())
        words(im, m["kind"], m["title"], m["text"], k)
        frames_w.append(im.convert("P", palette=Image.Palette.ADAPTIVE, colors=255))
    frames_w[0].save(os.path.join(out, name + ".gif"), save_all=True, append_images=frames_w[1:], duration=FRAME_MS, loop=0, disposal=1)
    plain_p = [p.convert("P", palette=Image.Palette.ADAPTIVE, colors=255) for p in plain]
    plain_p[0].save(os.path.join(out, name + "_art.gif"), save_all=True, append_images=plain_p[1:], duration=FRAME_MS, loop=0, disposal=1)
    src = Image.open(os.path.join(src_dir, m["src"])).convert("RGB").resize((W * k, H * k), Image.LANCZOS)
    src.save(os.path.join(out, name + "_src.jpg"), quality=88)
    print(f"{key}: {len(pal)} colours, {W}x{H}")


def render_back(stage, src_dir, out):
    """Mobius's objective back (stage 1 / 2), the words taken out: one still frame, the same grade / palette / dither"""
    use_size(132, 200)
    raw = load(os.path.join(src_dir, "back_obj%d.jpg" % stage), W, H)
    base = G.grade(raw, sat=1.1, contrast=1.06, shadow=(16, 12, 44), shadow_amt=0.25, lift=2)
    pal = G.make_palette([base], 40, seed=stage * 31)
    idx = G.quantize(base, pal, 12.0)
    Image.fromarray(pal.astype(np.uint8)[idx], "RGB").save(os.path.join(out, "back_%d.png" % stage))
    print("back", stage, len(pal), "colours")


def pack(strip_dir, out_dir):
    """the game's copies: assets/cards/<obj|relic>_<key>.png (paletted, lossless) + back_1 / back_2"""
    os.makedirs(out_dir, exist_ok=True)
    total = 0
    for f in sorted(os.listdir(strip_dir)):
        if not (f.endswith("_strip.png") or f.startswith("back_")):
            continue
        im = Image.open(os.path.join(strip_dir, f)).convert("RGB")
        name = f.replace("_strip.png", ".png")
        if not name.startswith(("relic_", "back_")):
            name = "obj_" + name
        p = im.convert("P", palette=Image.Palette.ADAPTIVE, colors=256, dither=Image.Dither.NONE)
        pic = p if p.convert("RGB").tobytes() == im.tobytes() else im
        path = os.path.join(out_dir, name)
        pic.save(path, optimize=True)
        total += os.path.getsize(path)
    print(len(os.listdir(out_dir)), "cards,", total // 1024, "KB")


if __name__ == "__main__":
    if sys.argv[1] == "--pack":  # gen_card_anim.py --pack STRIPDIR OUTDIR
        pack(sys.argv[2], sys.argv[3])
        sys.exit(0)
    if sys.argv[1] == "--backs":  # gen_card_anim.py --backs SRC_DIR OUTDIR
        render_back(1, sys.argv[2], sys.argv[3])
        render_back(2, sys.argv[2], sys.argv[3])
        sys.exit(0)
    src_dir, out = sys.argv[1], sys.argv[2]
    keys = sys.argv[3].split(",") if len(sys.argv) > 3 and sys.argv[3] else all_keys(src_dir)
    gif = os.environ.get("CARD_GIF", "1") != "0"
    for k in keys:
        render(k, src_dir, out, gif)
