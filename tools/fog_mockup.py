#!/usr/bin/env python3
"""Fog of war MOCK-UP (owner 2026-11-25: "how would the fog of war look like?") - not game code.

Mixes the three pictures `ti4 --uitest` writes with TI4_UITEST_ONLY=fogmock (fog_<set>_real / _hidden / _mask .ppm + fog_info.txt)
into one picture per tileset: the unseen systems under a drifting mist (the tiles still show - the map is known, only the other
players' units and command tokens are hidden), a faint edge where your sight ends, and the last fleet you saw there as a faded
ghost with when you saw it.

    python3 tools/fog_mockup.py DIR      -> DIR/fog_mockup_<set>.png, DIR/fog_compare_<set>.png
"""
import sys

import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont

FONT = "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf"
BOLD = "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf"


def noise(w, h, seed):
    """Soft fractal clouds 0..1 (value noise: random grids scaled up smoothly, three sizes)."""
    rng = np.random.default_rng(seed)
    out = np.zeros((h, w), np.float32)
    amp, total = 1.0, 0.0
    for cell in (150, 70, 32):
        gw, gh = w // cell + 3, h // cell + 3
        grid = (rng.random((gh, gw)) * 255).astype(np.uint8)
        layer = Image.fromarray(grid).resize((gw * cell, gh * cell), Image.BICUBIC)
        ox, oy = int(rng.integers(0, cell)), int(rng.integers(0, cell))
        out += amp * np.asarray(layer, np.float32)[oy:oy + h, ox:ox + w] / 255.0
        total += amp
        amp *= 0.55
    out /= total
    return np.clip((out - out.min()) / (out.max() - out.min() + 1e-6), 0, 1)


def blur(a, r):
    im = Image.fromarray((np.clip(a, 0, 1) * 255).astype(np.uint8))
    return np.asarray(im.filter(ImageFilter.GaussianBlur(r)), np.float32) / 255.0


def mockup(d, tag, ghost, scale, ships, fog_rgb, edge_rgb):
    real = np.asarray(Image.open(f"{d}/fog_{tag}_real.ppm").convert("RGB"), np.float32)
    hidden = np.asarray(Image.open(f"{d}/fog_{tag}_hidden.ppm").convert("RGB"), np.float32)
    m0 = np.asarray(Image.open(f"{d}/fog_{tag}_mask.ppm").convert("L"), np.float32) / 255.0
    s0 = np.asarray(Image.open(f"{d}/fog_{tag}_seen.ppm").convert("L"), np.float32) / 255.0
    h, w = m0.shape
    gx, gy, gs = ghost
    m = blur(m0, gs * 0.16)                      # soft edges between seen and unseen
    clouds = noise(w, h, 7)
    # under the fog: darker, greyer, with mist drifting over it
    grey = hidden.mean(axis=2, keepdims=True)
    under = hidden * 0.55 + grey * 0.45
    k = m[..., None]
    fog = np.array(fog_rgb, np.float32)
    out = hidden * (1 - k) + (under * 0.42 + fog * (0.08 + 0.55 * clouds[..., None] ** 1.5)) * k
    # the edge of what you see: a faint line where seen and unseen systems meet (not round the board's rim)
    bm, bs = blur(m0, 3.0 * scale), blur(s0, 3.0 * scale)
    e = np.clip(4 * bm * bs, 0, 1) ** 1.6
    out += np.array(edge_rgb, np.float32) * (e * 0.55)[..., None]
    img = Image.fromarray(np.clip(out, 0, 255).astype(np.uint8))

    # the last fleet seen there: the real units, faded and cold, inside the hex
    draw = ImageDraw.Draw(img, "RGBA")
    if gs > 0:
        r = int(gs * 0.92)
        box = (int(gx - r), int(gy - r), int(gx + r), int(gy + r))
        crop = Image.fromarray(real.astype(np.uint8)).crop(box)
        hid = Image.fromarray(hidden.astype(np.uint8)).crop(box)
        a = np.abs(np.asarray(crop, np.float32) - np.asarray(hid, np.float32)).sum(axis=2)  # where the hidden units were
        a = np.clip(a / 60.0, 0, 1)
        a = blur(a, 1.2) * 0.62
        cold = np.asarray(crop, np.float32).mean(axis=2, keepdims=True) * np.array([0.78, 0.9, 1.15], np.float32)
        ghost_rgb = Image.fromarray(np.clip(cold.repeat(1, axis=2), 0, 255).astype(np.uint8))
        img.paste(ghost_rgb, box[:2], Image.fromarray((a * 255).astype(np.uint8)))
        # a dashed ring and the label
        rr = gs * 0.78
        for i in range(24):
            if i % 2:
                continue
            a0, a1 = i * 15, i * 15 + 11
            draw.arc((gx - rr, gy - rr, gx + rr, gy + rr), a0, a1, fill=(200, 220, 255, 170), width=max(2, int(scale)))
        f = ImageFont.truetype(FONT, int(11 * scale))
        fb = ImageFont.truetype(BOLD, int(11 * scale))
        t1, t2 = "LAST SEEN", f"round 3 \u00b7 {ships} ships"
        w1 = max(draw.textlength(t1, font=fb), draw.textlength(t2, font=f))
        lx, ly = gx - w1 / 2, gy + rr + 4 * scale
        draw.rounded_rectangle((lx - 6 * scale, ly - 2 * scale, lx + w1 + 6 * scale, ly + 28 * scale), radius=5 * scale,
                               fill=(8, 12, 22, 200), outline=(200, 220, 255, 120))
        draw.text((lx + (w1 - draw.textlength(t1, font=fb)) / 2, ly), t1, font=fb, fill=(210, 225, 255, 255))
        draw.text((lx + (w1 - draw.textlength(t2, font=f)) / 2, ly + 13 * scale), t2, font=f, fill=(170, 185, 215, 255))

    # the caption: what the picture shows
    fh = ImageFont.truetype(BOLD, int(17 * scale))
    fs = ImageFont.truetype(FONT, int(10.5 * scale))
    lines = [("Clear", "systems with your units or planets, and every system next to your ships or PDS"),
             ("Fog", "the tiles still show - other players' units and command tokens are hidden"),
             ("Ghost", "the last fleet you saw there, faded, with the round you saw it"),
             ("Edge", "the faint line is where your sight ends")]
    x0, y0 = 10 * scale, 10 * scale
    lw = max(draw.textlength(a + ": " + b, font=fs) for a, b in lines)
    draw.rounded_rectangle((x0, y0, x0 + lw + 24 * scale, y0 + (34 + 15 * len(lines)) * scale), radius=8 * scale,
                           fill=(6, 9, 18, 215), outline=(120, 140, 190, 140))
    draw.text((x0 + 12 * scale, y0 + 8 * scale), "FOG OF WAR · mock-up", font=fh, fill=(240, 244, 255, 255))
    for i, (a, b) in enumerate(lines):
        yy = y0 + (31 + 15 * i) * scale
        draw.text((x0 + 12 * scale, yy), a + ":", font=fs, fill=(150, 200, 255, 255))
        draw.text((x0 + 12 * scale + draw.textlength(a + ": ", font=fs), yy), b, font=fs, fill=(205, 212, 228, 255))
    img.save(f"{d}/fog_mockup_{tag}.png")

    # before / after, side by side (half size)
    a = Image.fromarray(real.astype(np.uint8)).resize((w // 2, h // 2), Image.LANCZOS)
    b2 = img.resize((w // 2, h // 2), Image.LANCZOS)
    both = Image.new("RGB", (w, h // 2 + int(22 * scale)), (6, 8, 14))
    both.paste(a, (0, int(22 * scale)))
    both.paste(b2, (w // 2, int(22 * scale)))
    dd = ImageDraw.Draw(both)
    fl = ImageFont.truetype(BOLD, int(11 * scale))
    dd.text((10 * scale, 5 * scale), "What is really there", font=fl, fill=(230, 235, 245))
    dd.text((w // 2 + 10 * scale, 5 * scale), "What you see (the bottom seat) with fog of war", font=fl, fill=(230, 235, 245))
    both.save(f"{d}/fog_compare_{tag}.png")


def main():
    d = sys.argv[1]
    info = {}
    for line in open(f"{d}/fog_info.txt"):
        p = line.split()
        info[p[0]] = (float(p[2]), float(p[3]), float(p[4])), float(p[6]), int(p[12])
    for tag, fog_rgb, edge_rgb in (("simple", (92, 104, 132), (120, 210, 255)), ("voidfall", (104, 86, 132), (150, 200, 255))):
        if tag in info:
            ghost, scale, ships = info[tag]
            mockup(d, tag, ghost, scale, ships, fog_rgb, edge_rgb)
            print("wrote", f"{d}/fog_mockup_{tag}.png")


if __name__ == "__main__":
    main()
