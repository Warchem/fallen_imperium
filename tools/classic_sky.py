#!/usr/bin/env python3
"""The Classic tileset's skies, second making (0.91.7x; owner 2026-12-24: "remnants of the actual tile on the background, being
smudged and making the classic tilesets look odd ... get rid of these remnants"; GitHub #44).

The first making (classic_paint.clean_sky) looked for what was printed on a tile and blurred it away: names, badges, half-rings
and the red corner marks it did not find stayed as smudges, and where much was printed the sky was a dark blur. Now:
  * what is printed is taken out by where it sits, not by how it looks: the discs, the band of numbers and names beside them
    (AsyncTI4's resourcesLocation says which side), the half-rings round them, a home system's badge at the lower left, the
    wormholes' tokens, an anomaly's six red corner marks (the game draws its own, sharp), the tile's number and its dark edge;
  * the holes are filled with real printed sky: the tile's own colours carried in, with the clouds of an empty system (46-50, 77,
    78; Uncharted Space d117, d118; the Fracture 3, 5) laid over them - no blur;
  * a planet printed big in a cloud (Hope's End) leaves a wide hole: the cloud round it is drawn inwards (squeeze);
  * a tile whose anomaly was half covered by its planet (67, 79, 115, 116) takes the whole anomaly from its twin.

usage: classic_sky.py --sheet OUT.png KEY...     the printed tile | what is taken out | the clean sky
"""
import json
import math
import os
import sys
import zlib

import cv2
import numpy as np
from PIL import Image

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import gen_classic as gc  # noqa: E402

W, H = 345, 299
CX, CY = 172.5, 149.5
VERT = [(0, 149), (86, 0), (259, 0), (345, 149), (259, 299), (86, 299)]
STD_R = 58.0

BASE = ("47", "48", "49", "50", "77", "78")  # (not 46: one white cloud)
UNCHARTED = ("d117", "d118")
FRACTURE = ("fracture3", "fracture5")

# a planet's printed radius where it is not the usual 58
RADIUS = {"18": 118, "112": 118, "65": 100, "66": 104, "97": 104, "98": 104, "99": 104, "100": 104, "51": 68, "118": 62, "55": 102, "fracture4": 98,
          "d100": 104, "d101": 104, "d102": 104, "d103": 104, "d104": 66}
# printed things the rules above don't know: circles (x, y, r) and boxes (x0, y0, x1, y1) in the scan's 345 x 299 pixels
EXTRA = {
    "82b": [(108, 232, 30), (171, 248, 30), (238, 232, 32)], "82a": [(108, 232, 30), (171, 248, 30), (238, 232, 32)],
    "17": [(228, 244, 44)], "51": [(232, 245, 44), (142, 92, 44), (206, 92, 40)],
    "81": [(30, 236, 196, 299)], "118": [(242, 230, 58), (112, 74, 52)],
    "d122": [(134, 208, 62)], "d119": [(135, 208, 66)], 
    "fracture4": [(82, 207, 20), (102, 230, 20)], "05": [(230, 79, 30)], "53": [(259, 108, 26)], "94": [(84, 194, 36)], "101": [(172, 148, 98)], "103": [(172, 148, 94)], "104": [(172, 148, 94)], "13": [(150, 150, 120)],
    "107": [(68, 93, 24)], "d102": [(240, 50, 50)], "d101": [(80, 79, 38), (300, 222, 44)], "60": [(170, 148, 126)], "68": [(136, 128, 98)],
    "113": [(204, 210, 88)], "117": [(208, 190, 46), (208, 250, 40), (210, 130, 27)],
}
# planets the scans' data has no place for
PLACES = {}
# (rings: an ellipse's band - centre, half axes, turn in degrees, thickness)
RINGS = {
    "59": [(172, 143, 130, 36, -16, 26)],
    "60": [(165, 148, 112, 40, -62, 30), (172, 148, 112, 40, 42, 30), (168, 148, 108, 40, -78, 28)],
    "61": [(172, 144, 116, 30, -4, 20)],
    "111": [(140, 92, 98, 30, -14, 26)],
    "96a": [(131, 84, 136, 32, -21, 34)], "96b": [(135, 82, 136, 32, -21, 34)],
    "63": [(172, 146, 121, 50, 6, 26), (172, 146, 98, 38, 6, 22)], "53": [(167, 118, 95, 36, -12, 20)],
    "72": [(201, 200, 118, 32, 8, 20)],
}
# whole skies taken from a twin: (key, "h" mirrored / "v" upside down / "r" turned half round, hue shift)
# the wormholes' letters with no swirl round them
SYMBOL = {"fracture2": [(171, 148, 27)], "fracture6": [(171, 148, 27)], "d123": [(58, 144, 31), (230, 242, 38)]}
DARK = {"d123": (0.03, 0.11, 0.17)}  # (what lies round the sun: not the sun's own light)
FINE = {"17", "94", "fracture2", "fracture6"}  # (a picture of its own in the sky: kept as fine as it was printed)
PLAIN_TOKENS = {"82a", "82b", "d123", "d119"}
# skies that are one coloured cloud: the hole is painted in the cloud's own colours
CLOUD = {"56", "66", "68", "82a", "82b", "d104", "81"}
HOMES_MORE = {"17", "118", "94", "51"}  # (a badge at the lower left, without counting as a home here)
TWIN = {"67": ("41", "h", 0), "79": ("45", "h", 0), "115": ("44", "r", 0), "116": ("114", "r", 0), "92": ("42", "r", 0)}


def load(key):
    f = gc.tile_file(key)
    if not f:
        return None, None, (0, 0)
    raw = np.asarray(Image.open(f).convert("RGBA")).astype(np.float32) / 255
    off = (0.0, 0.0)
    h, w = raw.shape[:2]
    if (w, h) != (W, H):  # (Creuss, Mallice, the Crimson Rebellion: the tile with its swirling rim - its hexagon is the middle)
        x0, y0 = (w - W) // 2, (h - H) // 2
        raw = raw[y0:y0 + H, x0:x0 + W]
        off = (-float(x0), -float(y0))
    return raw, f, off


def layout_of(key):
    sysf = os.path.join(gc.RES, "systems", "%s.json" % key)
    out = []
    if key in PLACES:
        return list(PLACES[key])
    if not os.path.exists(sysf):
        return out
    for pk in json.load(open(sysf)).get("planets") or []:
        pf = os.path.join(gc.RES, "planets", "%s.json" % pk)
        if not os.path.exists(pf):
            continue
        p = json.load(open(pf))
        lay = p.get("planetLayout") or {}
        pos = p.get("positionInTile") or lay.get("centerPosition")
        if pos:
            out.append((pk, float(pos["x"]), float(pos["y"]), lay.get("resourcesLocation") or "BottomLeft"))
    return out


def lum(a):
    return a[..., 0] * 0.3 + a[..., 1] * 0.59 + a[..., 2] * 0.11


def hexagon(shrink=0.0):
    m = np.zeros((H, W), np.uint8)
    k = 1 - shrink / 149.5
    pts = np.array([[CX + (x - CX) * k, CY + (y - CY) * k] for x, y in VERT], np.int32)
    cv2.fillPoly(m, [pts], 1)
    return m


def swirl_tokens(raw):
    """the wormholes' printed letters (alpha orange, beta green, gamma pink, delta blue, epsilon red): (x, y, r) of each disc"""
    rgb8 = (np.clip(raw[..., :3], 0, 1) * 255).astype(np.uint8)
    hsv = cv2.cvtColor(rgb8, cv2.COLOR_RGB2HSV).astype(np.float32)
    hue, sat, val = hsv[..., 0] * 2, hsv[..., 1] / 255, hsv[..., 2] / 255
    out = []
    for lo, hi in ((18, 45), (90, 140)):
        col = (sat > 0.6) & (val > 0.5) & (hue > lo) & (hue < hi)
        m = cv2.morphologyEx(col.astype(np.uint8), cv2.MORPH_CLOSE, np.ones((5, 5), np.uint8))
        n, lab, st, cen = cv2.connectedComponentsWithStats(m, 8)
        for k in range(1, n):
            x, y, bw, bh, area = st[k]
            if area > 250 and 0.7 < bw / max(1, bh) < 1.4 and 22 < bw < 60:
                out.append((float(cen[k][0]), float(cen[k][1]), max(bw, bh) * 0.5))
    return out


def printed(key, raw, off, home, anomaly, wormholes):
    """(the mask of everything printed on the sky, the zone round the planets where thin lines run)"""
    m = np.zeros((H, W), np.uint8)
    zone = np.zeros((H, W), np.uint8)
    for (pk, px, py, side) in layout_of(key):
        x, y = px + off[0], py + off[1]
        r = float(RADIUS.get(key, STD_R))
        cv2.circle(m, (int(round(x)), int(round(y))), int(r * (1.13 if anomaly or r > 80 else 1.24)), 1, -1)  # (the disc and its glow)
        cv2.circle(zone, (int(round(x)), int(round(y))), int(max(r * 1.9, r + 62)), 1, -1)
        # the numbers, the name, the trait and the specialty: a band beside the disc, above or below it
        band = np.zeros((H, W), np.uint8)
        cv2.circle(band, (int(round(x)), int(round(y))), int(r + 42), 1, -1)
        up = side.startswith("Top")
        yy = np.arange(H)[:, None]
        half = (yy < y - r * 0.12) if up else (yy > y + r * 0.12)
        m |= (band & half.astype(np.uint8))
        # (the plate runs on to one side, with the trait at its end)
        px0, px1 = (x - 12, x + r + 48) if side.endswith("Left") else (x - r - 48, x + 12)
        py0, py1 = (y - r - 28, y - r * 0.45) if up else (y + r * 0.45, y + r + 28)
        cv2.rectangle(m, (int(px0), int(py0)), (int(px1), int(py1)), 1, -1)
    if home or key in HOMES_MORE:  # the badge at the lower left
        cv2.fillPoly(m, [np.array([[24, 226], [142, 226], [212, 300], [24, 300]], np.int32)], 1)
    if anomaly:  # the red corner marks
        for (vx, vy) in VERT:
            cv2.circle(m, (vx, vy), 40 if 0 < vx < W else 34, 1, -1)
    if wormholes and key not in PLAIN_TOKENS and key not in EXTRA:
        for (x, y, r) in swirl_tokens(raw):
            cv2.circle(m, (int(x), int(y)), int(r * (4.6 if key in ("39", "40") else 3.4)), 1, -1)
    for e in EXTRA.get(key, ()):
        if len(e) == 3:
            cv2.circle(m, (int(e[0]), int(e[1])), int(e[2]), 1, -1)
        else:
            cv2.rectangle(m, (int(e[0]), int(e[1])), (int(e[2]), int(e[3])), 1, -1)
    for (x, y, a, b, turn, th) in RINGS.get(key, ()):
        cv2.ellipse(m, (int(x), int(y)), (int(a), int(b)), turn, 0, 360, 1, int(th))
    cv2.rectangle(m, (0, 136), (26, 164), 1, -1)  # the tile's number at its left corner
    m = cv2.dilate(m, cv2.getStructuringElement(cv2.MORPH_ELLIPSE, (5, 5)))
    return m, zone


_donors = {}


def nostars(a):
    """the sky without its stars (and without lines a pixel or two wide): they are drawn again, sharp, afterwards"""
    a8 = (np.clip(a, 0, 1) * 255).astype(np.uint8)
    return cv2.GaussianBlur(cv2.medianBlur(a8, 7).astype(np.float32) / 255, (0, 0), 0.8)


def donor(key):
    """an empty system's printed sky, whole: its dark edge and number filled, detail only (its broad colours taken out)"""
    if key in _donors:
        return _donors[key]
    raw, _, _ = load(key)
    a = nostars(cv2.GaussianBlur(raw[..., :3], (0, 0), 1.0))
    # (the corners outside its hexagon: itself mirrored in, so the detail runs right to the corners of the picture)
    yy, xx = np.mgrid[0:H, 0:W].astype(np.float32)
    dx, dy = (xx - CX) / 1.2, (yy - CY) / 1.2  # (a little enlarged: its printed edge falls outside)
    # distance to the hexagon along the ray: fold back what lies outside
    ax, ay = np.abs(dx), np.abs(dy)
    s = np.maximum(ay / 124.0, (ax * math.sqrt(3) + ay) / (2 * 124.0))
    f = np.where(s > 1, (2 - np.minimum(s, 1.98)) / np.maximum(s, 1e-3), 1.0).astype(np.float32)
    a = cv2.remap(a, CX + dx * f, CY + dy * f, cv2.INTER_LINEAR)
    low = cv2.GaussianBlur(a, (0, 0), 26)
    _donors[key] = (a, low)
    return _donors[key]


def carry(a, keep):
    """the clean pixels' colours carried into the holes, smoothly"""
    out = np.zeros_like(a)
    got = np.zeros(a.shape[:2], np.float32)
    k = keep.astype(np.float32)
    if keep.sum() > 400:  # (a bright cloud lights its own surroundings, not the far side of a hole)
        L = lum(a)
        cap = float(np.percentile(L[keep == 1], 72))
        a = a * np.minimum(1.0, (cap + 0.35 * np.maximum(L - cap, 0)) / np.maximum(L, 1e-3))[..., None]
    for sig in (9.0, 20.0, 45.0, 90.0):
        den = cv2.GaussianBlur(k, (0, 0), sig)
        num = cv2.GaussianBlur(a * k[..., None], (0, 0), sig)
        w = np.clip((den - 0.06) * 4.0, 0, 1) * (1 - got)
        out += num / np.maximum(den, 1e-4)[..., None] * w[..., None]
        got += w
    num = cv2.GaussianBlur(a * k[..., None], (0, 0), 160)
    den = cv2.GaussianBlur(k, (0, 0), 160)
    out += num / np.maximum(den, 1e-5)[..., None] * (1 - got)[..., None]
    return out


def cloud(key, a, keep, low):
    """a cloud for the hole, in the cloud's own colours: warped noise, each strength given the colour that the printed cloud has
    at that strength (its pixels in order of brightness), leaning on the brightness carried in from the hole's rim"""
    import classic_paint as cp
    seed = zlib.crc32(("cloud" + key).encode()) % 90000
    px = a[keep == 1]
    if key == "66":  # (the red cloud's pixels only, not the blue sky at its corners)
        px = px[px[:, 0] > px[:, 2] * 1.15]
    L = lum(px[None])[0]
    order = px[np.argsort(L)]
    n = len(order)
    q = order[(np.linspace(0.02, 0.985, 256) * (n - 1)).astype(int)]
    q = np.stack([cv2.GaussianBlur(q[:, c:c + 1], (1, 0), 0, sigmaY=9)[:, 0] for c in range(3)], -1)
    dx = (cp.fbm2(H, W, seed + 1, 70, 4) - 0.5) * 60
    dy = (cp.fbm2(H, W, seed + 2, 70, 4) - 0.5) * 60
    f = cp.warp2(cp.fbm2(H, W, seed + 3, 46, 6, 0.6), dx, dy)
    r = 1 - np.abs(cp.warp2(cp.fbm2(H, W, seed + 4, 34, 5, 0.6), dx, dy) * 2 - 1)
    s = f * 0.55 + r * 0.45
    s = (s - s.mean()) / (s.std() + 1e-6)
    rk = np.searchsorted(np.sort(L), lum(low).ravel()).reshape(H, W) / float(n)
    v = np.clip((0.5 if key == "66" else 0.0) + (rk if key != "66" else 0.0) + s * (0.24 if key == "66" else 0.17), 0, 1)
    return q[(v * 255).astype(int)].astype(np.float32)


def argent(a):
    import classic_paint as cp
    dx = (cp.fbm2(H, W, 5101, 80, 4) - 0.5) * 70
    dy = (cp.fbm2(H, W, 5102, 80, 4) - 0.5) * 50
    f = cp.warp2(cp.fbm2(H, W, 5103, 60, 6, 0.6), dx, dy)
    r = 1 - np.abs(cp.warp2(cp.fbm2(H, W, 5104, 40, 5, 0.6), dx, dy) * 2 - 1)
    yy, xx = np.mgrid[0:H, 0:W].astype(np.float32)
    band = np.exp(-(((yy - 158 - (xx - CX) * 0.10) / 58.0) ** 2))
    s = np.clip((f * 0.6 + r * 0.4 - 0.47) * 4.2, 0, 1) * band
    dark, mid, lit = np.array([0.05, 0.10, 0.05]), np.array([0.42, 0.40, 0.10]), np.array([0.92, 0.66, 0.20])
    v = np.clip(r * 1.5 - 0.55, 0, 1)[..., None]
    col = np.where(v < 0.5, dark + (mid - dark) * v * 2, mid + (lit - mid) * (v * 2 - 1))
    return (a * (1 - s[..., None] * 0.62) + col * s[..., None] * 0.62).astype(np.float32)


def turned(a, m, avoid=None):
    """an anomaly's holes from the tile itself, turned round its middle: (the picture, where it is clean) - the turn that fills most"""
    yy, xx = np.mgrid[0:H, 0:W].astype(np.float32)
    dx, dy = xx - CX, yy - CY
    out = np.zeros_like(a)
    got = np.zeros((H, W), np.float32)
    hole = (m > 0).astype(np.float32)
    src_ok = 1 - cv2.dilate((m > 0).astype(np.uint8), np.ones((5, 5), np.uint8)).astype(np.float32)
    if avoid is not None:
        src_ok *= 1 - avoid
    turns = []
    for deg in (30, -30, 60, -60, 90, -90, 120, -120, 150, -150, 180):
        for sc in (1.0, 0.84):
            c, s = math.cos(math.radians(deg)) * sc, math.sin(math.radians(deg)) * sc
            ux, uy = CX + dx * c - dy * s, CY + dx * s + dy * c
            ok = cv2.remap(src_ok, ux, uy, cv2.INTER_LINEAR, borderValue=0)
            turns.append(((ok * hole).sum(), deg, sc, ux, uy, ok))
    left = hole.copy()
    for _ in range(6):
        best = max(turns, key=lambda q: (q[5] * left).sum())
        if (best[5] * left).sum() < 40:
            break
        w = cv2.GaussianBlur(best[5], (0, 0), 3) * best[5]
        w = np.clip(w * 1.6 - 0.5, 0, 1) * (1 - got)
        out += cv2.remap(a, best[3], best[4], cv2.INTER_LINEAR) * w[..., None]
        got += w
        left *= (1 - best[5] > 0.5)
    return out / np.maximum(got, 1e-3)[..., None], got


# a black hole moved so that what the game draws in the tile's middle (a wormhole, a planet, a station) stands beside it, not on it
SHIFT = {"67": (52, 50), "113": (-15, -27), "117": (-14, -26), "d122": (24, -50)}


def shifted(a, key):
    if key not in SHIFT:
        return a
    M = np.array([[1, 0, SHIFT[key][0]], [0, 1, SHIFT[key][1]]], np.float32)
    a = np.ascontiguousarray(a).astype(np.float32)
    b = cv2.warpAffine(a, M, (W, H), flags=cv2.INTER_LINEAR, borderMode=cv2.BORDER_REFLECT)
    # the strip that comes free: an empty system's sky in this one's colours
    ok = cv2.erode(cv2.warpAffine(hexagon(6), M, (W, H), flags=cv2.INTER_NEAREST), np.ones((9, 9), np.uint8))
    w = cv2.GaussianBlur(cv2.erode(ok, np.ones((21, 21), np.uint8)).astype(np.float32), (0, 0), 9)
    w = np.minimum(w, ok)[..., None]
    d, dlow = donor(pool_of(key)[0])
    low = carry(b, ok)
    return np.clip(b * w + np.clip(low + (d - dlow) * 1.2 + np.clip(dlow - dlow.reshape(-1, 3).mean(0), -0.05, 0.06), 0.01, 1) * (1 - w), 0, 1)


AVOID = {"113": (137, 88, 104), "117": (137, 88, 100), "d122": (191, 107, 104), "d121": (172, 150, 60)}
NO_TURN = {"d123"}  # (its sun fills the tile: a turned copy would bring a second sun)


def enlarge(a, z):
    """the clean sky a little larger, so that the tile's printed edge (filled) falls outside the hexagon"""
    M = np.array([[z, 0, CX * (1 - z)], [0, z, CY * (1 - z)]], np.float32)
    return np.clip(cv2.warpAffine(a.astype(np.float32), M, (W, H), flags=cv2.INTER_CUBIC, borderMode=cv2.BORDER_REFLECT), 0, 1)


def clean(key, home=False, anomaly=False, wormholes=False, pool=BASE):
    """(the clean printed sky, float RGB 345 x 299 with its corners filled, the mask of what was taken out)"""
    if key in TWIN:
        tw, how, hue = TWIN[key]
        a, m = clean(tw, False, True, False, pool)
        a = a[:, ::-1] if how == "h" else a[::-1] if how == "v" else a[::-1, ::-1]
        m = m[:, ::-1] if how == "h" else m[::-1] if how == "v" else m[::-1, ::-1]
        return shifted(a, key), np.ascontiguousarray(m)
    if key == "58":
        a, m = clean("48", pool=pool)
        a = np.clip(a[:, ::-1] * np.array([0.72, 1.12, 1.05], np.float32), 0, 1)
        return argent(np.ascontiguousarray(a)), np.ones((H, W), np.uint8)
    raw, _, off = load(key)
    a = cv2.GaussianBlur(raw[..., :3], (0, 0), 1.05)
    if anomaly:  # (one that has no red marks in print is cleaned as a plain tile)
        c = raw[2:26, 70:104, :3].reshape(-1, 3)
        anomaly = bool(((c[:, 0] > 0.55) & (c[:, 1] < 0.4) & (c[:, 2] < 0.4)).mean() > 0.04)
    if key in SYMBOL:  # (the Fracture's arrow in the middle of a swirl)
        sm = np.zeros((H, W), np.uint8)
        for (x, y, r) in SYMBOL[key]:
            cv2.circle(sm, (x, y), r, 1, -1)
        a = cv2.inpaint((np.clip(a, 0, 1) * 255).astype(np.uint8), sm, 9, cv2.INPAINT_TELEA).astype(np.float32) / 255
    m, zone = printed(key, raw, off, home, anomaly, wormholes)
    # the half-rings round the planets: lines a pixel or two wide, gone in a median; bright stars go with them (new ones come)
    a8 = (np.clip(a, 0, 1) * 255).astype(np.uint8)
    med = cv2.medianBlur(a8, 13).astype(np.float32) / 255
    if not anomaly and key not in FINE:
        zf = cv2.GaussianBlur(zone.astype(np.float32), (0, 0), 6)[..., None]
        a = nostars(a) * (1 - zf) + med * zf
    edge = hexagon((13 if key[0] == "d" else 9) if anomaly else 17)
    keep = ((m == 0) & (edge == 1) & (raw[..., 3] > 0.9)).astype(np.uint8)
    low = carry(a, keep)
    if key in DARK:
        low = low * 0 + np.array(DARK[key], np.float32)
    rng = np.random.default_rng(zlib.crc32(("fill" + key).encode()))
    d, dlow = donor(pool[int(rng.integers(len(pool)))])
    if rng.random() < 0.5:
        d, dlow = d[:, ::-1], dlow[:, ::-1]
    if rng.random() < 0.5:
        d, dlow = d[::-1], dlow[::-1]
    # its clouds: fine ones whole, broad ones at half strength, as strong as this tile's own
    fine = d - dlow
    broad = np.clip(dlow - dlow.reshape(-1, 3).mean(0), -0.10, 0.14)
    own = a - cv2.GaussianBlur(a, (0, 0), 26)
    sd = float(lum(own)[keep == 1].std()) if keep.sum() > 500 else 0.05
    gain = float(np.clip(sd / max(1e-3, float(lum(fine).std())), 0.85, 1.6))
    tint = low / np.maximum(lum(low), 0.02)[..., None]  # (the clouds in the hole's own colour, mostly)
    det = fine * gain + broad * 0.55
    det = det * 0.45 + lum(det)[..., None] * np.clip(tint, 0, 2.2) * 0.55
    fill = np.clip(low + det, 0.012, 1)
    if key in CLOUD:
        fill = cloud(key, a, keep, low)
    if anomaly and key not in NO_TURN:
        av = None
        if key in AVOID:
            av = np.zeros((H, W), np.float32)
            cv2.circle(av, AVOID[key][:2], AVOID[key][2], 1.0, -1)
        own2, got = turned(a, 1 - keep, av)
        if key not in CLOUD:
            fill = own2 * got[..., None] + fill * (1 - got[..., None])
    soft = cv2.erode(keep, cv2.getStructuringElement(cv2.MORPH_ELLIPSE, (7, 7))).astype(np.float32)
    soft = np.minimum(cv2.GaussianBlur(soft, (0, 0), 4.0), keep.astype(np.float32))[..., None]
    return shifted(enlarge(np.clip(a * soft + fill * (1 - soft), 0, 1), (1.09 if key[0] == "d" else 1.05) if anomaly else 1.12), key), 1 - keep


def pool_of(key):
    return UNCHARTED if key.startswith("d") else FRACTURE if key.startswith("fracture") else BASE


def info_from(data):
    out = {}
    for s in data["systems"]:
        out[s["key"]] = dict(home=any(data["planets"][pi].get("home") for pi in s.get("planets", [])),
                             anomaly=s.get("anomalies", 0) != 0, wormholes=s.get("wormholes", 0) != 0)
    return out


def sheet(out, keys, data):
    from PIL import ImageDraw, ImageFont
    f = ImageFont.truetype("/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf", 14)
    inf = info_from(data)
    w, h = 240, 208
    C = 2 if len(keys) > 1 else 1
    R = (len(keys) + C - 1) // C
    S = Image.new("RGB", (C * (w * 3 + 24), R * (h + 20)), (40, 40, 48))
    d = ImageDraw.Draw(S)
    hexm = Image.fromarray(hexagon(0) * 255).resize((w, h), Image.LANCZOS)
    for i, k in enumerate(keys):
        x, y = (i % C) * (w * 3 + 24), (i // C) * (h + 20)
        d.text((x + 4, y + 1), k, fill=(255, 255, 255), font=f)
        raw, _, _ = load(k)
        if raw is None:
            continue
        q = inf.get(k, dict(home=False, anomaly=False, wormholes=False))
        a, m = clean(k, pool=pool_of(k), **q)
        ims = [raw[..., :3], raw[..., :3] * 0.45 + m[..., None] * np.array([0.5, 0.1, 0.1]), a]
        for j, im in enumerate(ims):
            S.paste(Image.fromarray((np.clip(im, 0, 1) * 255).astype(np.uint8)).resize((w, h), Image.LANCZOS), (x + j * w, y + 20), hexm)
    S.save(out)


if __name__ == "__main__":
    if len(sys.argv) > 3 and sys.argv[1] == "--sheet":
        sheet(sys.argv[2], sys.argv[3:], json.load(open(os.environ.get("DATA_JSON", "/tmp/cl/data.json"))))
    else:
        print(__doc__)
