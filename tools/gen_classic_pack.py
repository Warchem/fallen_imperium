#!/usr/bin/env python3
"""The Classic tileset's art (0.91.65, owner 2026-12-23: "go ahead and implement" - Classic is the main tileset; Matt at
Asmodee / FFG cleared the real tiles "as long as we give his company the proper credit"; the credit is in the game's Credits:
"Classic tileset art (c) Fantasy Flight Games, supplied by Async, redesigned by Warchem").

Painted from the printed tiles (AsyncTI4's scans - gen_classic.py reads them; ASYNC_RES), the way the drafts the owner
approved were (classic_paint.py):
  * a sky for every system: the printed tile with everything that belongs to its planets taken out (the planets, their
    glow, numbers, names, half-rings; a wormhole's token; a home system's badge), painted again at the pack's size - the
    same clouds and colours with fine wisps, the stars sharp; anomalies keep their art (a rift or a supernova turns: its
    middle is a second layer the game turns); 8 starfields (star0-7) from the empty systems and a sky for hyperlanes;
  * a surface map for every planet, painted from the printed planet (classic_paint.paint_planet); Mecatol Rex's cities
    glow on its night side (e_mr); a planet printed big (Mecatol Rex, Hope's End, Primor) is listed "big" - the game draws
    it at Mecatol Rex's size;
  * the alpha and beta wormholes' printed swirls (wh0, wh1), drawn by the game at its wormhole spot;
  * the title screen: its sky (title_sky) and a large map of Mecatol Rex (title_mr, title_mr_e).

Two packs, as Voidfall's: classic-pc.dat (the 4K sizes: skies 1024 x 888, planets 512 x 256) and classic-miyoo.dat
(skies 256 x 222, planets 128 x 64). The format is voidfall.cpp's ("VFD1", a table of contents, the files, index.txt).

usage: gen_classic_pack.py DATA.json OUT_DIR [--only KEY,KEY] [--jobs N]     (DATA.json = `ti4 --dumpdata`)
"""
import io
import json
import math
import multiprocessing as mp
import os
import struct
import sys
import zlib

import cv2
import numpy as np
from PIL import Image

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import classic_paint as cp  # noqa: E402
import gen_classic as gc  # noqa: E402

TAU = 2 * math.pi
BW, BH = 1024, 888    # PC sky (the hex's box)
MBW, MBH = 256, 222   # Miyoo sky
PW, PH = 512, 256     # PC planet map
MPW, MPH = 128, 64    # Miyoo planet map
VS = 512              # a veil (tileable), PC; the Miyoo's is a quarter
FS = 1024             # a turning layer, PC
BIG_PRINTED = 85.0    # printed radius (scan pixels) from which a planet is drawn at Mecatol Rex's size

ASTEROID, NEBULA, SUPERNOVA, RIFT, SCAR = 1, 2, 4, 8, 16


def to_u8(a):
    return (np.clip(a, 0, 1) * 255 + 0.5).astype(np.uint8)


def jpg(a, q=88, w=None, h=None):
    im = Image.fromarray(to_u8(a), "RGB" if a.ndim == 3 else "L")
    if w:
        im = im.resize((w, h), Image.LANCZOS)
    b = io.BytesIO()
    im.save(b, "JPEG", quality=q, optimize=True)
    return b.getvalue()


def png_rgba(a, w=None, h=None):
    im = Image.fromarray(to_u8(a), "RGBA")
    if w:
        im = im.resize((w, h), Image.LANCZOS)
    b = io.BytesIO()
    im.save(b, "PNG")
    return b.getvalue()


def write_pack(path, files):
    toc = bytearray(b"VFD1") + struct.pack("<I", len(files))
    off = 8 + sum(2 + len(n.encode()) + 8 for n, _ in files)
    for n, data in files:
        nb = n.encode()
        toc += struct.pack("<H", len(nb)) + nb + struct.pack("<II", off, len(data))
        off += len(data)
    with open(path, "wb") as f:
        f.write(toc)
        for _, data in files:
            f.write(data)
    print("wrote %s: %d files, %.1f MB" % (path, len(files), off / 1e6), flush=True)


# ---------------------------------------------------------------- a system's sky
def fill_corners(rgb, alpha):
    """the scan's transparent corners filled with the colours next to them (the game cuts the hex itself)"""
    a = np.clip(alpha, 0, 1).astype(np.float32)
    if a.min() > 0.99:
        return rgb
    est = np.zeros_like(rgb)
    got = np.zeros(a.shape, np.float32)
    for sig in (4, 12, 36, 100):  # (finest first: where it has enough to go on)
        num = cv2.GaussianBlur(rgb * a[..., None], (0, 0), sig)
        den = cv2.GaussianBlur(a, (0, 0), sig)
        w = np.clip(den * 4, 0, 1) * (1 - got)
        est += num / np.maximum(den, 1e-4)[..., None] * w[..., None]
        got += w
    est /= np.maximum(got, 1e-4)[..., None]
    return np.clip(rgb * a[..., None] + est * (1 - a[..., None]), 0, 1)


CENTRED = {"41", "43", "81"}  # (a rift or a sun in the tile's middle: only there does the turning layer fit its picture)


def sky_stars(rgb, key, anomalies, seed):
    """where the sharp stars go (3x pixels): scattered as in print, none on rocks, a black hole's disc or a bright cloud"""
    rng = np.random.default_rng(seed + 11)
    h, w = rgb.shape[:2]
    L = gc.lum(rgb)
    sat = (rgb.max(-1) - rgb.min(-1)) / np.maximum(rgb.max(-1), 0.02)
    out = []
    for _ in range(46 if anomalies else 74):
        x, y = rng.uniform(6, w - 6), rng.uniform(6, h - 6)
        b = 0.05 + 0.30 * rng.random() ** 4
        l, s = L[int(y), int(x)], sat[int(y), int(x)]
        if l > 0.42 or (anomalies & (RIFT | SCAR) and l < 0.05) or (anomalies & ASTEROID and s < 0.45) or (anomalies & SUPERNOVA and rgb[int(y), int(x), 0] > 0.35):
            continue
        out.append((x * cp.SC, y * cp.SC, b))
    return out


def system_sky(key, info, anomalies, wormholes, seed):
    """the sky at 1035 x 897 (RGB float): the printed one without anything printed on it (classic_sky.py), painted at 3x"""
    import classic_sky as cs
    lof, _ = cs.clean(key, home=bool(info.get("home")), anomaly=anomalies != 0, wormholes=wormholes != 0, pool=cs.pool_of(key))
    lo = (np.clip(lof, 0, 1) * 255).astype(np.uint8)
    sky, _, _ = cp.paint_sky(lo, seed, keep_stars=False)
    cp.add_stars(sky, sky_stars(lof, key, anomalies, seed), seed + 1)
    return sky


def turn_split(sky, frac=0.42, inner=0.0):
    """a rift's or a supernova's middle as a second layer the game turns: (the sky without it, the layer); the layer is added
    back by the game, so together they are the sky"""
    H, W = sky.shape[:2]
    yy, xx = np.mgrid[0:H, 0:W].astype(np.float32)
    d = np.sqrt((xx - W / 2) ** 2 + (yy - H / 2) ** 2) / (W / 2)
    m = np.clip((0.85 - d) / 0.25, 0, 1) * frac
    if inner > 0:
        m *= np.clip((d - inner) / 0.08, 0, 1)
    base = sky * (1 - m[..., None])
    layer = sky * m[..., None]
    # the layer as a square picture centred on the tile, FS across = the tile's width
    sq = np.zeros((W, W, 3), np.float32)
    y0 = (W - H) // 2
    sq[y0:y0 + H] = layer
    return base, sq


def wormhole_sprite(key):
    """the printed swirl and token of the wormhole on tile key, cut out round (RGBA, premultiplied edges soft)"""
    f = gc.tile_file(key)
    if not f:
        return None
    raw = np.asarray(Image.open(f).convert("RGBA")).astype(np.float32) / 255
    planets = gc.planets_of(key)
    img = gc.descreen(raw)
    radii = [gc.planet_radius(img, cx, cy) for (_, _, cx, cy, _) in planets]
    wh = cp.wormhole_token(raw, planets, radii)
    if not wh:
        return None
    x, y, r = wh
    R = int(r * 2.4)
    h, w = raw.shape[:2]
    cut = np.zeros((2 * R + 1, 2 * R + 1, 4), np.float32)
    x0, y0 = int(x) - R, int(y) - R
    ys0, xs0, ys1, xs1 = max(0, y0), max(0, x0), min(h, y0 + 2 * R + 1), min(w, x0 + 2 * R + 1)
    cut[ys0 - y0:ys1 - y0, xs0 - x0:xs1 - x0] = raw[ys0:ys1, xs0:xs1]
    yy, xx = np.mgrid[0:2 * R + 1, 0:2 * R + 1].astype(np.float32)
    dd = np.sqrt((xx - R) ** 2 + (yy - R) ** 2) / R
    cut[..., 3] *= np.clip((1 - dd) * 3, 0, 1)
    big = cv2.resize(cut, (256, 256), interpolation=cv2.INTER_CUBIC)
    bl = cv2.GaussianBlur(big, (0, 0), 1.5)
    big[..., :3] = np.clip(big[..., :3] + (big[..., :3] - bl[..., :3]) * 0.8, 0, 1)
    return np.clip(big, 0, 1)


# ---------------------------------------------------------------- planets
TRAIT_GUIDE = {0: ([0.30, 0.45, 0.65], [0.55, 0.62, 0.45]), 1: ([0.55, 0.22, 0.12], [0.85, 0.55, 0.25]),
               2: ([0.25, 0.40, 0.20], [0.60, 0.55, 0.35]), -1: ([0.40, 0.38, 0.36], [0.70, 0.66, 0.60])}


def synthetic_guide(p, seed):
    """a planet with no printed picture (a station, the Ghoti's fleet): its colours from its trait"""
    a, b = TRAIT_GUIDE.get(p.get("trait", -1), TRAIT_GUIDE[-1])
    P = cp.sphere_points(PW, PH)
    n = gc.fbm3(P, seed, 5, 3.0).reshape(PH, PW)
    t = np.clip((n - 0.35) * 2.5, 0, 1)[..., None]
    return np.array(a, np.float32) * (1 - t) + np.array(b, np.float32) * t


def planet_job(args):
    p, tile_key = args
    key = p["key"]
    seed = zlib.crc32(key.encode()) % 100000
    big = False
    rim = np.array([0.45, 0.75, 1.0], np.float32)
    guide = None
    pos = None
    if tile_key:
        for (k, name, cx, cy, kind) in gc.planets_of(tile_key):
            if k == key:
                pos = (cx, cy)
    if tile_key and pos:
        raw = np.asarray(Image.open(gc.tile_file(tile_key)).convert("RGBA")).astype(np.float32) / 255
        if raw.shape[0] != 299 or raw.shape[1] != 345:
            raw = cv2.resize(raw, (345, 299), interpolation=cv2.INTER_AREA)
        img = gc.descreen(raw)
        r = gc.planet_radius(img, pos[0], pos[1])
        big = r >= BIG_PRINTED
        src = gc.descreen(raw, 1.3)
        guide = gc.surface_map(src, pos[0], pos[1], r, seed, PW, PH, detail=False)
        rim = gc.rim_colour(img, pos[0], pos[1], r).astype(np.float32)
    if guide is None:
        guide = synthetic_guide(p, seed)
    city = key in ("mr", "mrte")
    alb, lights, hgt = cp.paint_planet(guide, seed, city=city)
    # (the relief the painted draft lit is baked in: the game lights the map as a smooth sphere)
    gx = cv2.Sobel(hgt, cv2.CV_32F, 1, 0, ksize=3) / 8.0
    gy = cv2.Sobel(hgt, cv2.CV_32F, 0, 1, ksize=3) / 8.0
    relief = np.clip(1 - (gx * -0.55 + gy * -0.5) * (PW / (TAU * 60.0)) * 2.0, 0.7, 1.35)
    alb = np.clip(alb * relief[..., None], 0, 1)
    return key, alb, (lights if city else None), rim, big


# ---------------------------------------------------------------- the title screen
def title_sky():
    """the title's sky, 1920 x 1080: four printed nebulas (their planets taken out, their corners filled as a system's sky's
    are), their colours matched, blended with weights that always add up to one (no seam, no dark patch between them), then
    painted as a tile's sky is"""
    parts = []
    for tid in ("38", "69", "30", "27"):
        raw = np.asarray(Image.open(gc.tile_file(tid)).convert("RGBA")).astype(np.float32) / 255
        if raw.shape[0] != 299 or raw.shape[1] != 345:
            raw = cv2.resize(raw, (345, 299), interpolation=cv2.INTER_AREA)
        ps = gc.planets_of(tid)
        img = gc.descreen(raw)
        rs = [gc.planet_radius(img, p[2], p[3]) for p in ps]
        lo, _ = cp.clean_sky(raw, ps, rs, None)
        al = cv2.erode((raw[..., 3] > 0.5).astype(np.uint8), cv2.getStructuringElement(cv2.MORPH_ELLIPSE, (23, 23))).astype(np.float32)
        al[136:164, 0:30] = 0
        al = cv2.GaussianBlur(al, (0, 0), 1.0)
        parts.append((fill_corners(lo.astype(np.float32) / 255, al), al))
    # one colour for all: each part's mean and spread per channel moved to the average (measured inside the hex)
    stats = []
    for p, al in parts:
        m = al > 0.5
        stats.append((p[m].mean(0), p[m].std(0) + 1e-4))
    mu = np.mean([s[0] for s in stats], 0)
    sd = np.mean([s[1] for s in stats], 0)
    h, w = 270, 480
    acc = np.zeros((h, w, 3), np.float32)
    wsum = np.zeros((h, w), np.float32)
    yy, xx = np.mgrid[0:299, 0:345].astype(np.float32)
    for i, (p, al) in enumerate(parts):
        q = (p - stats[i][0]) / stats[i][1] * sd + mu
        # its weight: high in the middle of the hex, falling off smoothly well before the filled corners
        d = np.sqrt(((xx - 172.5) / 150.0) ** 2 + ((yy - 149.5) / 130.0) ** 2)
        wt = np.exp(-(d ** 2) * 2.2) * (0.02 + 0.98 * cv2.GaussianBlur(al, (0, 0), 12))
        y0, x0 = (i // 2) * 134 - 82, (i % 2) * 240 - 52  # (centred on the quarters' middles: every spot near one)
        ys, xs, ye, xe = max(0, y0), max(0, x0), min(h, y0 + 299), min(w, x0 + 345)
        acc[ys:ye, xs:xe] += q[ys - y0:ye - y0, xs - x0:xe - x0] * wt[ys - y0:ye - y0, xs - x0:xe - x0, None]
        wsum[ys:ye, xs:xe] += wt[ys - y0:ye - y0, xs - x0:xe - x0]
    base = acc / np.maximum(wsum, 1e-6)[..., None]
    base = np.maximum(cv2.GaussianBlur(base, (0, 0), 1.2), np.array([0.03, 0.04, 0.10], np.float32))
    lo8 = (np.clip(base, 0, 1) * 255).astype(np.uint8)
    out, veil, stars = cp.paint_sky(lo8, 9100, keep_stars=False)
    sky = cv2.resize(out.astype(np.float32) if out.dtype != np.float32 else out, (1920, 1080), interpolation=cv2.INTER_CUBIC)
    if sky.max() > 1.5:
        sky = sky / 255.0
    return np.clip(sky, 0, 1).astype(np.float32)


def title_parts():
    sky1920 = title_sky()
    raw = np.asarray(Image.open(gc.tile_file("18")).convert("RGBA")).astype(np.float32) / 255
    img = gc.descreen(raw)
    cx, cy = gc.planets_of("18")[0][2:4]
    r = gc.planet_radius(img, cx, cy)
    src = gc.descreen(raw, 1.3)
    guide = gc.surface_map(src, cx, cy, r, 77, 2048, 1024, detail=False)
    alb, lights, hgt = cp.paint_planet(guide, 7718, city=True)
    gx = cv2.Sobel(hgt, cv2.CV_32F, 1, 0, ksize=3) / 8.0
    gy = cv2.Sobel(hgt, cv2.CV_32F, 0, 1, ksize=3) / 8.0
    relief = np.clip(1 - (gx * -0.78 + gy * -0.42) * (2048 / (TAU * 600.0)) * 3.0, 0.6, 1.5)
    alb = np.clip(alb * relief[..., None], 0, 1)
    return sky1920, alb, lights, gc.rim_colour(img, cx, cy, r)


def read_pack(path):
    d = open(path, "rb").read()
    n, = struct.unpack_from("<I", d, 4)
    p, out = 8, []
    for _ in range(n):
        k, = struct.unpack_from("<H", d, p)
        name = d[p + 2:p + 2 + k].decode()
        off, size = struct.unpack_from("<II", d, p + 2 + k)
        p += 10 + k
        out.append((name, d[off:off + size]))
    return out


def merge(old_dir, part_dirs, out_dir):
    """--merge OLD OUT PART...: the skies and planets of the parts (made with --only) put into the old packs, everything else as it was"""
    for f in ("classic-pc.dat", "classic-miyoo.dat"):
        files = dict(read_pack(os.path.join(old_dir, f)))
        lines = files.pop("index.txt").decode().splitlines()
        new, sky = {}, {}
        for d in part_dirs:
            for n, b in read_pack(os.path.join(d, f)):
                if n == "index.txt":
                    for ln in b.decode().splitlines():
                        if ln.split()[0] in ("sky", "planet", "style"):
                            sky[tuple(ln.split()[:2])] = ln
                elif not n.startswith("veil"):
                    new[n] = b
        for what, k in sky:
            if what == "sky":  # (its turning middle comes again, if it still has one)
                files.pop("flow_" + k, None)
        files.update(new)
        lines = [sky.pop(tuple(ln.split()[:2]), ln) for ln in lines]
        assert not sky, sky
        write_pack(os.path.join(out_dir, f), list(files.items()) + [("index.txt", ("\n".join(lines) + "\n").encode())])


def main():
    if len(sys.argv) > 4 and sys.argv[1] == "--merge":
        merge(sys.argv[2], sys.argv[4:], sys.argv[3])
        return
    if len(sys.argv) < 3:
        print(__doc__)
        return
    data = json.load(open(sys.argv[1]))
    out = sys.argv[2]
    only = None
    jobs = 2
    for i, a in enumerate(sys.argv):
        if a == "--only":
            only = set(sys.argv[i + 1].split(","))
        if a == "--jobs":
            jobs = int(sys.argv[i + 1])
    pc, mi, index = [], [], []
    index.append("# Classic (0.91.65): skies painted from the printed tiles - tools/gen_classic_pack.py")
    for line in ("look 0", "latticek 0", "edge e2bd6a", "rule e2bd6a", "base 0a1430", "lane 3a9cff 7acfff e8f8ff", "lanedot 9ad8ff",
                 "star ffffff d2e8ff ffe8c8", "ring 7fd8ff", "night 02040e", "tendril 1a3a80 7acfff 3a8cff", "nebtendrils 0",
                 "sunbreath 2", "lattice 4a78c8", "shimmer 7fd8ff"):
        index.append("style " + line)

    def add(name, a, kind="jpg", q=88, mw=None, mh=None):
        h, w = a.shape[:2]
        mw, mh = mw or max(1, w // 4), mh or max(1, h // 4)
        if kind == "jpg":
            pc.append((name, jpg(a, q)))
            mi.append((name, jpg(a, q - 4, mw, mh)))
        else:
            pc.append((name, png_rgba(a)))
            mi.append((name, png_rgba(a, mw, mh)))

    # veils: wrap-round noise for the drifting cloud layer
    for k in range(4):
        v = cp.periodic_noise(VS, VS, 9100 + k, beta=2.4)
        v = np.clip((v - 0.5) * 1.8 + 0.4, 0, 1)
        add("veil%d" % k, v, q=86)
    systems = data["systems"]
    sys_of_planet = {}
    for s in systems:
        for pi in s.get("planets", []):
            sys_of_planet[pi] = s["key"]
    skies = []
    have = set()
    for s in systems:
        key = s["key"]
        if only and key not in only:
            continue
        if not gc.tile_file(key) or s.get("back") == 4:  # (hyperlanes: the game draws the lanes on its own sky)
            continue
        an, wo = s.get("anomalies", 0), s.get("wormholes", 0)
        info = {"home": any(data["planets"][pi].get("home") for pi in s.get("planets", []))}
        seed = 5000 + zlib.crc32(key.encode()) % 50000
        sky = system_sky(key, info, an, wo, seed)
        sky = cv2.resize(sky, (BW, BH), interpolation=cv2.INTER_AREA)
        flow, motion, speed = "veil%d" % (zlib.crc32(key.encode()) % 4), "drift", "1.0"
        if key in CENTRED:
            base, layer = turn_split(sky, 0.45 if an & RIFT else 0.35)
            sky = base
            flow = "flow_" + key
            add(flow, cv2.resize(layer, (FS, FS), interpolation=cv2.INTER_AREA), q=86)
            motion, speed = "turn", ("0.5" if an & RIFT else "0.22")
        elif an & NEBULA:
            speed = "1.5"
        elif an & ASTEROID:
            speed = "0.7"
        add(key, sky, mw=MBW, mh=MBH)
        # (the clouds that drift over a black hole are a dim blue: any brighter and the hole is a brown disc)
        tint = "ff7a5a" if key in CENTRED or an & SUPERNOVA else "1c3458" if an & RIFT else "ff6aa0" if an & NEBULA else "7ab8ff"
        skies.append("sky %s %s %s %s %s %d" % (key, flow, motion, speed, tint, 4 if an else 8))
        have.add(key)
        print("sky", key, "turn" if motion == "turn" else "", flush=True)
    # starfields for the systems with no printed picture, and the hyperlanes' sky: from the empty systems
    for k, key in enumerate(["47", "48", "49", "50", "77", "78", "d117", "47"]):
        if only and "star" not in only:
            break
        f = gc.tile_file(key)
        if not f:
            continue
        sky = system_sky(key, {}, 0, 0, 7000 + k)
        sky = cv2.resize(sky, (BW, BH), interpolation=cv2.INTER_AREA)
        if k == 7:
            sky = np.ascontiguousarray(sky[::-1, ::-1])
        add("star%d" % k, sky, mw=MBW, mh=MBH)
        skies.append("sky star%d veil%d drift 1.0 7ab8ff 10" % (k, k % 4))
        if k == 0:
            add("hyper", sky * 0.8, mw=MBW, mh=MBH)
            skies.append("sky hyper veil1 drift 0.6 7ab8ff 6")
    index += skies
    # wormholes: the alpha's and the beta's printed swirls
    for kind, key in ((0, "39"), (1, "40")):
        if only and "wh" not in only:
            break
        spr = wormhole_sprite(key)
        if spr is not None:
            # (premultiplied, as the game keeps its pictures)
            spr = np.dstack([spr[..., :3] * spr[..., 3:4], spr[..., 3:4]])
            add("wh%d" % kind, spr, kind="png", mw=64, mh=64)
            index.append("wormhole %d wh%d" % (kind, kind))
            print("wormhole", kind, flush=True)
    # planets
    todo = []
    for i, p in enumerate(data["planets"]):
        if only and p["key"] not in only and "planets" not in only:
            continue
        tk = sys_of_planet.get(i)
        todo.append((p, tk if tk and gc.tile_file(tk) else None))
    with mp.Pool(jobs) as pool:
        for key, alb, lights, rim, big in pool.imap(planet_job, todo):
            add("p_" + key, alb, q=90, mw=MPW, mh=MPH)
            he = lights is not None
            if he:
                add("e_" + key, np.clip(lights * 1.4, 0, 1), q=86, mw=MPW, mh=MPH)
            rimh = "%02x%02x%02x" % tuple(int(c * 255) for c in np.clip(rim, 0, 1))
            index.append("planet %s classic 40 0.15 %s %s %s %d 0" % (key, rimh, rimh, "ffc070" if he else "000000", int(he)))
            if big:
                index.append("big %s" % key)
            print("planet", key, "big" if big else "", flush=True)
    # the title screen
    if not only or "title" in only:
        sky1920, alb, lights, rim = title_parts()
        pc.append(("title_sky", jpg(sky1920, 88)))
        mi.append(("title_sky", jpg(cv2.resize(sky1920, (853, 480), interpolation=cv2.INTER_AREA), 86)))
        pc.append(("title_mr", jpg(alb, 90)))
        mi.append(("title_mr", jpg(alb, 86, 1024, 512)))
        pc.append(("title_mr_e", jpg(np.clip(lights * 1.4, 0, 1), 86)))
        mi.append(("title_mr_e", jpg(np.clip(lights * 1.4, 0, 1), 84, 1024, 512)))
        index.append("title rim %02x%02x%02x" % tuple(int(c * 255) for c in np.clip(rim, 0, 1)))
        print("title", flush=True)
    idx = ("\n".join(index) + "\n").encode()
    pc.append(("index.txt", idx))
    mi.append(("index.txt", idx))
    os.makedirs(out, exist_ok=True)
    write_pack(os.path.join(out, "classic-pc.dat"), pc)
    write_pack(os.path.join(out, "classic-miyoo.dat"), mi)


if __name__ == "__main__":
    main()
