#!/usr/bin/env python3
"""The Classic tileset's main menu - DRAFT (owner 2026-12-23 10:29 CST: "make a draft of the main menu page for the classic
tileset when it's chosen under modules ... be creative, make it how you see fit").

"The throne at dawn": the classic tiles' blue nebula sky; Mecatol Rex - painted from the printed tile, as the Classic planets
are - rising huge under the menu, its cities lit on the night side and the dawn line across it, ringed by the cyan half-rings
the printed tiles draw round their planets (turning slowly, the two rings opposite ways); the six side hexes are Classic
tiles with a thin gold edge, their planets turning; the title in TI4 gold. The footer carries the credit for the tile art.

usage: classic_title.py --still OUT.png [T]      (T: seconds into the loop, default 2)
       classic_title.py --clip OUT.mp4 [SECS]
"""
import math
import os
import subprocess
import sys

import cv2
import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import classic_paint as cp  # noqa: E402
import gen_classic as gc  # noqa: E402

TAU = 2 * math.pi
W, H = 1440, 1080
FONT = "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf"
FONTB = "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf"
CACHE = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "build", "classic_title")

# Mecatol Rex: centre and radius on the 1440 x 1080 screen (the top of it under the menu, the rest below the screen)
MX, MY, MR = 720.0, 1720.0, 1100.0
GOLD = (236, 190, 92)
CYAN = np.array([0.45, 0.85, 1.0], np.float32)


def cached(name, make):
    os.makedirs(CACHE, exist_ok=True)
    f = os.path.join(CACHE, name + ".npy")
    if os.path.exists(f):
        return np.load(f)
    a = make()
    np.save(f, a)
    return a


# ---------------------------------------------------------------- the sky: the classic tiles' nebula, screen-sized
def sky():
    def make():
        # three cleaned tile skies side by side (the printed nebula), at their scan size, then painted 3x as a tile's is
        parts = []
        for tid in ("38", "69", "30", "27"):
            raw = np.asarray(Image.open(gc.tile_file(tid)).convert("RGBA")).astype(np.float32) / 255
            ps = gc.planets_of(tid)
            img = gc.descreen(raw)
            rs = [gc.planet_radius(img, p[2], p[3]) for p in ps]
            lo, _ = cp.clean_sky(raw, ps, rs, None)
            a = raw[..., 3:4]
            parts.append((lo.astype(np.float32) / 255 * a + (1 - a) * np.array([0.04, 0.05, 0.12])).astype(np.float32))
        h, w = 360, 480
        base = np.zeros((h, w, 3), np.float32)
        # a 2 x 2 patchwork, feathered together, then smoothed so no tile edge shows
        for i, p in enumerate(parts):
            p2 = cv2.resize(p, (300, 260), interpolation=cv2.INTER_AREA)
            y0, x0 = (i // 2) * 150 - 20, (i % 2) * 220 - 20
            m = np.zeros((260, 300), np.float32)
            cv2.ellipse(m, (150, 130), (140, 120), 0, 0, 360, 1.0, -1)
            m = cv2.GaussianBlur(m, (0, 0), 25)[..., None]
            ys, xs = max(0, y0), max(0, x0)
            ye, xe = min(h, y0 + 260), min(w, x0 + 300)
            base[ys:ye, xs:xe] = base[ys:ye, xs:xe] * (1 - m[ys - y0:ye - y0, xs - x0:xe - x0]) + p2[ys - y0:ye - y0, xs - x0:xe - x0] * m[ys - y0:ye - y0, xs - x0:xe - x0]
        base = cv2.GaussianBlur(base, (0, 0), 2.0)
        base = np.maximum(base, np.array([0.03, 0.04, 0.10], np.float32))
        lo8 = (np.clip(base, 0, 1) * 255).astype(np.uint8)
        out, veil, stars = cp.paint_sky(lo8, 9100, keep_stars=False)
        out = cv2.resize(out, (W, H), interpolation=cv2.INTER_CUBIC)
        veil = cv2.resize(veil, (W, H), interpolation=cv2.INTER_CUBIC)
        return np.dstack([out, veil[..., None]])
    a = cached("sky", make)
    return a[..., :3].copy(), a[..., 3].copy()


def star_field(seed=31):
    rng = np.random.default_rng(seed)
    n = 260
    return [(rng.uniform(0, W), rng.uniform(0, 760), rng.uniform(0.05, 0.4) ** 1.6 * 1.6) for _ in range(n)]


# ---------------------------------------------------------------- Mecatol Rex, huge
def mecatol_maps():
    def make():
        raw = np.asarray(Image.open(gc.tile_file("18")).convert("RGBA")).astype(np.float32) / 255
        img = gc.descreen(raw)
        cx, cy = gc.planets_of("18")[0][2:4]
        r = gc.planet_radius(img, cx, cy)
        src = gc.descreen(raw, 1.3)
        guide = gc.surface_map(src, cx, cy, r, 77, 2048, 1024, detail=False)
        alb, lights, hgt = cp.paint_planet(guide, 7718, city=True)
        rim = gc.rim_colour(img, cx, cy, r)
        return np.dstack([alb, lights[..., None], hgt[..., None], np.broadcast_to(rim, alb.shape[:2] + (3,))])
    a = cached("mecatol2048", make)
    return a[..., :3], a[..., 3], a[..., 4], a[0, 0, 5:8]


def mecatol_layer(alb, lights, hgt, rim, rot, t):
    """the visible cap of Mecatol Rex: RGB + alpha over the whole screen (only rows the disc reaches are worked)"""
    top = int(max(0, MY - MR - 40))
    yy, xx = np.mgrid[top:H, 0:W].astype(np.float32)
    dx, dy = (xx - MX) / MR, (yy - MY) / MR
    d2 = dx * dx + dy * dy
    d = np.sqrt(d2)
    # tilt the globe back a little so we look at its northern half (the cities sit on the night side, top right)
    tilt = 0.55
    nz = np.sqrt(np.clip(1 - d2, 0, 1))
    y2 = dy * math.cos(tilt) + nz * math.sin(tilt)
    z2 = -dy * math.sin(tilt) + nz * math.cos(tilt)
    lon = np.arctan2(dx, z2) + rot
    la = np.arcsin(np.clip(y2, -1, 1))
    PH_, PW_ = alb.shape[:2]
    mu = (((lon / TAU + 0.5) % 1.0) * PW_).astype(np.float32)
    mv = (np.clip(la / math.pi + 0.5, 0, 0.9999) * PH_).astype(np.float32)
    col = cv2.remap(alb, mu, mv, cv2.INTER_LINEAR, borderMode=cv2.BORDER_WRAP)
    lt = cv2.remap(lights, mu, mv, cv2.INTER_LINEAR, borderMode=cv2.BORDER_WRAP)
    hs = cv2.remap(hgt, mu, mv, cv2.INTER_LINEAR, borderMode=cv2.BORDER_WRAP)
    gx = cv2.Sobel(hs, cv2.CV_32F, 1, 0, ksize=3) / 8.0
    gy = cv2.Sobel(hs, cv2.CV_32F, 0, 1, ksize=3) / 8.0
    # dawn: the light comes from the upper left, low - the terminator crosses the cap
    L = np.array([-0.78, -0.42, 0.46], np.float32)
    L /= np.linalg.norm(L)
    ndl = dx * L[0] + dy * L[1] + nz * L[2]
    soft = np.clip((ndl + 0.12) / 0.34, 0, 1)
    lit = 0.05 + 0.95 * np.clip(ndl, 0, 1) * soft
    lit = lit * np.clip(1 - (gx * L[0] + gy * L[1]) * (PW_ / (TAU * MR)) * 3.0, 0.5, 1.6)
    out = col * lit[..., None]
    # the cities: gold on the night side, a slow shimmer
    night = np.clip(1 - soft * 1.6, 0, 1)
    shimmer = 0.85 + 0.15 * np.sin(t * 2.1 + mu * 0.05 + mv * 0.07)
    out = out + (lt * night * shimmer)[..., None] * np.array([1.0, 0.76, 0.36], np.float32) * 3.2
    # the atmosphere: the printed tile's glow colour, bright along the lit limb
    fres = np.clip(1 - nz, 0, 1) ** 5.0
    out = out + rim[None, None, :] * (fres * (0.15 + 0.8 * np.clip(ndl + 0.35, 0, 1)))[..., None]
    cov = np.clip((1 - d) * MR + 0.5, 0, 1)
    halo = np.clip(1 - (d - 1) * MR / 46.0, 0, 1) * (d > 1) * np.clip(ndl + 0.5, 0.1, 1)
    a = np.maximum(cov, halo * 0.7)
    rgb = out * cov[..., None] + rim[None, None, :] * (halo * 0.7 * (1 - cov))[..., None]
    rgb = np.clip(rgb / np.maximum(a, 1e-4)[..., None], 0, 1)
    full = np.zeros((H, W, 4), np.float32)
    full[top:, :, :3] = rgb
    full[top:, :, 3] = a
    return full


def hud_rings(t):
    """the printed tiles' cyan half-rings, round Mecatol Rex: two thin rings with ticks, turning opposite ways"""
    layer = np.zeros((H, W), np.float32)
    for k, (rr, sp, arcs, w) in enumerate(((MR + 70, 2.0, [(200, 250), (262, 300), (318, 338)], 2), (MR + 120, -1.3, [(214, 236), (244, 296), (304, 330)], 1))):
        a0 = t * sp
        for s, e in arcs:
            cv2.ellipse(layer, (int(MX * 4), int(MY * 4)), (int(rr * 4), int(rr * 4)), 0, s + a0, e + a0, 1.0, w, cv2.LINE_AA, 2)
            for tick in np.arange(s + 3, e - 2, 6.0):  # ticks along the ring
                ang = math.radians(tick + a0)
                p1 = (int((MX + math.cos(ang) * (rr - 9)) * 4), int((MY + math.sin(ang) * (rr - 9)) * 4))
                p2 = (int((MX + math.cos(ang) * (rr + (9 if k == 0 else 5))) * 4), int((MY + math.sin(ang) * (rr + (9 if k == 0 else 5))) * 4))
                cv2.line(layer, p1, p2, 0.7, 1, cv2.LINE_AA, 2)
    glow = cv2.GaussianBlur(layer, (0, 0), 4)
    return np.clip(layer * 0.8 + glow * 0.9, 0, 1)


# ---------------------------------------------------------------- the side hexes: Classic tiles with a gold edge
SIDE = [("01", 150, 440), ("66", 150, 580), ("43", 150, 720), ("25", 1290, 440), ("41", 1290, 580), ("65", 1290, 720)]
HEXW = 150


def hex_mask(w, h):
    m = np.zeros((h, w), np.uint8)
    pts = np.array([[w * 0.25, 0], [w * 0.75, 0], [w - 1, h / 2], [w * 0.75, h - 1], [w * 0.25, h - 1], [0, h / 2]], np.int32)
    cv2.fillPoly(m, [pts], 255, cv2.LINE_AA)
    return m.astype(np.float32) / 255, pts


_tiles = {}


_frames = {}


def side_tile(tid, t):
    if tid not in _tiles:
        _tiles[tid] = cp.Tile(tid)
    tl = _tiles[tid]
    key = (tid, round(t, 4))
    if key not in _frames:
        if len(_frames) > 32:
            _frames.clear()
        _frames[key] = tl.frame(t + 0.01, veil_shift=(9.0, 4.0))
    fr = _frames[key]
    hh = int(HEXW * 299 / 345)
    img = cv2.resize(fr, (HEXW, hh), interpolation=cv2.INTER_AREA)
    m, pts = hex_mask(HEXW, hh)
    # the printed tiles' bevelled edge: a thin gold line inside a darker one
    edge = np.zeros((hh, HEXW), np.float32)
    cv2.polylines(edge, [pts], True, 1.0, 2, cv2.LINE_AA)
    return img, m, edge


# ---------------------------------------------------------------- the menu, the title, the footer (Pillow, as an overlay)
def overlay():
    im = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    dr = ImageDraw.Draw(im)
    # the title in TI4 gold: a darker gold under-layer, a light top edge
    tf = ImageFont.truetype(FONTB, 92)
    title = "FALLEN IMPERIUM"
    tw = dr.textlength(title, font=tf)
    tx, ty = (W - tw) / 2, 62
    shadow = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    ImageDraw.Draw(shadow).text((tx + 4, ty + 6), title, font=tf, fill=(0, 0, 0, 200))
    im.alpha_composite(shadow.filter(ImageFilter.GaussianBlur(6)))
    grad = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    gd = ImageDraw.Draw(grad)
    for y in range(ty, ty + 112):
        k = (y - ty) / 112
        c = (int(255 - 40 * k), int(226 - 70 * k), int(140 - 80 * k), 255)
        gd.line([(0, y), (W, y)], fill=c)
    mask = Image.new("L", (W, H), 0)
    ImageDraw.Draw(mask).text((tx, ty), title, font=tf, fill=255)
    im.paste(grad, (0, 0), mask)
    edge = Image.new("L", (W, H), 0)
    ImageDraw.Draw(edge).text((tx, ty - 2), title, font=tf, fill=110)
    edge = Image.composite(edge, Image.new("L", (W, H), 0), mask)
    # a fine gold rule with the Lazax diamond at each end
    dr.line([(400, 188), (1040, 188)], fill=GOLD + (255,), width=2)
    for x in (392, 1048):
        dr.polygon([(x, 180), (x + 8, 188), (x, 196), (x - 8, 188)], fill=GOLD + (255,))
    sf = ImageFont.truetype(FONT, 38)
    sub = "Fourth Edition \u00b7 Prophecy of Kings"
    dr.text(((W - dr.textlength(sub, font=sf)) / 2, 202), sub, font=sf, fill=(240, 240, 248, 255))
    sf2 = ImageFont.truetype(FONT, 28)
    sub2 = "Classic \u2014 the galaxy as printed"
    dr.text(((W - dr.textlength(sub2, font=sf2)) / 2, 252), sub2, font=sf2, fill=(150, 205, 255, 230))
    # the menu panel: deep navy glass, a gold hairline, corner brackets as on the printed tiles' plates
    px0, py0, px1, py1 = 306, 306, 1134, 942
    panel = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    pd = ImageDraw.Draw(panel)
    pd.rounded_rectangle([px0, py0, px1, py1], 18, fill=(6, 12, 34, 168))
    im.alpha_composite(panel)
    dr.rounded_rectangle([px0, py0, px1, py1], 18, outline=GOLD + (200,), width=2)
    for (x, y, sx, sy) in ((px0 - 8, py0 - 8, 1, 1), (px1 + 8, py0 - 8, -1, 1), (px0 - 8, py1 + 8, 1, -1), (px1 + 8, py1 + 8, -1, -1)):
        dr.line([(x, y), (x + 46 * sx, y)], fill=GOLD + (255,), width=3)
        dr.line([(x, y), (x, y + 46 * sy)], fill=GOLD + (255,), width=3)
    items = [("Campaigns", "Eve of the Fall, Fated Expedition, Trade Wars \u00b7 coming soon"), ("Career", "Leagues against rival commanders who remember you"),
             ("Casual game", "3 to 8 players against the computer"), ("Online game", "Play with friends on their own computers \u00b7 experimental"),
             ("Modules", "Expansions and add-ons in your next game"), ("Tilesets: Classic", "Simplistic \u00b7 Retrowave \u00b7 Voidfall \u00b7 Hatred \u00b7 Artificial \u00b7 Classic"),
             ("Options", "Music and sound volume"), ("Quit", "Back to OnionOS")]
    big = ImageFont.truetype(FONTB, 38)
    small = ImageFont.truetype(FONT, 24)
    y = 330
    sel = 5
    for i, (a, b) in enumerate(items):
        if i == sel:  # the choice: the printed tiles' cyan, a plate with a gold edge
            dr.rounded_rectangle([340, y - 6, 1100, y + 66], 12, fill=(18, 70, 110, 150), outline=(120, 220, 255, 255), width=3)
            dr.polygon([(364, y + 14), (384, y + 26), (364, y + 38)], fill=(120, 220, 255, 255))
        dr.text((402, y - 4), a, font=big, fill=(255, 236, 196, 255) if i == sel else (232, 222, 255, 255))
        dr.text((402, y + 38), b, font=small, fill=(196, 214, 238, 255) if i == sel else (168, 176, 210, 235))
        y += 75
    # the corner places (Credits, Tutorial, Rules) - their pictures are drawn under the overlay
    lf = ImageFont.truetype(FONTB, 32)
    for text, x, yy in (("Credits", 126, 184), ("Tutorial", 1314, 184), ("Rules", 126, 922)):
        dr.text((x - dr.textlength(text, font=lf) / 2, yy), text, font=lf, fill=(226, 222, 248, 255), stroke_width=3, stroke_fill=(6, 10, 28, 230))
    # the footer: the version, and the credit the tile art comes with
    ff = ImageFont.truetype(FONT, 24)
    for k, line in enumerate(("Version 0.91.6x \u00b7 Unofficial Fan Project of Twilight Imperium",
                              "Classic tile art \u00a9 Fantasy Flight Games, used with their permission \u00b7 not affiliated with or endorsed by Asmodee or FFG")):
        f2 = ff if k == 0 else ImageFont.truetype(FONT, 20)
        dr.text(((W - dr.textlength(line, font=f2)) / 2, 956 + k * 30), line, font=f2, fill=(230, 226, 240, 235) if k == 0 else (232, 200, 130, 235))
    # the button bar
    bar = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    ImageDraw.Draw(bar).rectangle([0, 1018, W, H], fill=(10, 14, 30, 225))
    im.alpha_composite(bar)
    bf = ImageFont.truetype(FONTB, 30)
    x = 30
    for key, what in (("A", "Open"), ("\u2191\u2193", "Choose"), ("Y", "Tutorial"), ("X", "Rules"), ("MENU", "Quit")):
        kw = dr.textlength(key, font=bf) + 26
        dr.rounded_rectangle([x, 1030, x + kw, 1070], 20, fill=(70, 80, 120, 255))
        dr.text((x + 13, 1032), key, font=bf, fill=(255, 255, 255, 255))
        dr.text((x + kw + 12, 1032), what, font=ImageFont.truetype(FONT, 30), fill=(220, 224, 240, 255))
        x += kw + 12 + dr.textlength(what, font=ImageFont.truetype(FONT, 30)) + 40
    return np.asarray(im).astype(np.float32) / 255, np.asarray(edge).astype(np.float32) / 255


def corner_icons(t, base):
    """Credits: the gravity rift's black hole, turning; Tutorial: the supernova, breathing; Rules: an open book in gold"""
    rift = side_tile("41", t)[0]
    nova = side_tile("43", t)[0]
    for img, cx, cy, s in ((rift, 126, 110, 150), (nova, 1314, 110, 150)):
        c = img[img.shape[0] // 2 - 48:img.shape[0] // 2 + 48, img.shape[1] // 2 - 48:img.shape[1] // 2 + 48]
        c = cv2.resize(c, (s, s), interpolation=cv2.INTER_CUBIC)
        m = np.zeros((s, s), np.float32)
        cv2.circle(m, (s // 2, s // 2), s // 2 - 4, 1.0, -1, cv2.LINE_AA)
        m = cv2.GaussianBlur(m, (0, 0), 6)[..., None]
        y0, x0 = cy - s // 2, cx - s // 2
        base[y0:y0 + s, x0:x0 + s] = base[y0:y0 + s, x0:x0 + s] * (1 - m) + c * m
    book = np.zeros((H, W), np.float32)
    bx, by = 126, 850
    for sx in (-1, 1):
        pts = np.array([[bx, by + 30], [bx + sx * 58, by + 12], [bx + sx * 58, by - 34], [bx, by - 16]], np.int32)
        cv2.polylines(book, [pts], True, 1.0, 3, cv2.LINE_AA)
        for k in range(3):
            cv2.line(book, (bx + sx * 12, by - 8 + k * 12), (bx + sx * 48, by - 22 + k * 12), 0.6, 2, cv2.LINE_AA)
    g = cv2.GaussianBlur(book, (0, 0), 3)
    base += (np.clip(book + g * 0.8, 0, 1))[..., None] * (np.array(GOLD, np.float32) / 255)
    return base


def frame(t, parts):
    sky_rgb, veil, stars, maps, ov, edge = parts
    out = sky_rgb.copy()
    # the cloud layer drifts
    drift = parts_drift
    M = np.float32([[1, 0, 7.0 * t], [0, 1, 2.5 * t]])
    m1 = cv2.warpAffine(drift, M, (W, H), borderMode=cv2.BORDER_WRAP)
    out = np.clip(out * (1 + ((m1 - 0.5) * veil * 0.5)[..., None]), 0, 1)
    cp.add_stars(out, stars, 5, phase_t=t)
    # Mecatol Rex and its rings (under the side hexes and the corner pictures)
    alb, lights, hgt, rim = maps
    pl = mecatol_layer(alb, lights, hgt, rim, rot=0.4 + t * TAU / 240.0, t=t)
    out = out * (1 - pl[..., 3:4]) + pl[..., :3] * pl[..., 3:4]
    rings = hud_rings(t)
    out = np.clip(out + rings[..., None] * CYAN * 0.75, 0, 1)
    # the side hexes
    for tid, cx, cy in SIDE:
        img, m, e = side_tile(tid, t)
        hh, ww = m.shape
        y0, x0 = int(cy - hh / 2), int(cx - ww / 2)
        reg = out[y0:y0 + hh, x0:x0 + ww]
        reg[:] = reg * (1 - m[..., None]) + img * m[..., None]
        reg[:] = np.clip(reg + e[..., None] * (np.array(GOLD, np.float32) / 255) * 0.9, 0, 1)
    out = corner_icons(t, out)
    # the menu, the title, the footer
    a = ov[..., 3:4]
    out = out * (1 - a) + ov[..., :3] * a
    out = np.clip(out + edge[..., None] * 0.35, 0, 1)
    return out


parts_drift = None


def setup():
    global parts_drift
    sky_rgb, veil = sky()
    stars = star_field()
    maps = mecatol_maps()
    ov, edge = overlay()
    parts_drift = cp.periodic_noise(H, W, 4242)
    return (sky_rgb, veil, stars, maps, ov, edge)


if __name__ == "__main__":
    if len(sys.argv) >= 3 and sys.argv[1] == "--still":
        parts = setup()
        t = float(sys.argv[3]) if len(sys.argv) > 3 else 2.0
        Image.fromarray(cp.to8(frame(t, parts))).save(sys.argv[2])
        print("wrote", sys.argv[2])
    elif len(sys.argv) >= 3 and sys.argv[1] == "--clip":
        parts = setup()
        secs = float(sys.argv[3]) if len(sys.argv) > 3 else 12.0
        fps = 30
        tmp = sys.argv[2] + ".part.mp4"
        p = subprocess.Popen(["ffmpeg", "-y", "-loglevel", "error", "-f", "rawvideo", "-pix_fmt", "rgb24", "-s", "%dx%d" % (W, H), "-r", str(fps), "-i", "-",
                              "-c:v", "libx264", "-crf", "20", "-preset", "veryfast", "-pix_fmt", "yuv420p", tmp], stdin=subprocess.PIPE)
        for f in range(int(secs * fps)):
            p.stdin.write(cp.to8(frame(f / fps, parts)).tobytes())
            if f % 30 == 0:
                print("frame", f, flush=True)
        p.stdin.close()
        if p.wait() == 0:
            os.replace(tmp, sys.argv[2])
            print("wrote", sys.argv[2])
    else:
        print(__doc__)
