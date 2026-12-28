#!/usr/bin/env python3
# Inner detail for the flagship wireframe (owner 2026-12-24: "complete the wireframe for the flagship"): panel lines
# drawn inside the owner's flagship outline template in the style of the other ship templates, then traced by
# tools/gen_wireframes.py like the rest. Writes docs/owner/wireframes_src/flagship_detail.png.
import sys
import numpy as np
from PIL import Image, ImageDraw
from scipy import ndimage

# usage: flagship_detail.py docs/owner/wireframes_src/flagship.png docs/owner/wireframes_src/flagship_detail.png
src_path, out_path = sys.argv[1], sys.argv[2]
src = np.array(Image.open(src_path).convert('RGBA'))
lum = src[..., 0] * .3 + src[..., 1] * .59 + src[..., 2] * .11
stroke = (src[..., 3] > 100) & (lum > 55)
free = ~ndimage.binary_dilation(stroke, iterations=1)
lab, n = ndimage.label(free)
outside = set(lab[0, :]) | set(lab[-1, :]) | set(lab[:, 0]) | set(lab[:, -1])
interior = np.isin(lab, [i for i in range(1, n + 1) if i not in outside])
h, w = interior.shape
smooth = ndimage.gaussian_filter(interior.astype(float), 3.5) > 0.5
inset = ndimage.binary_erosion(smooth, iterations=9)
edge = inset & ~ndimage.binary_erosion(inset, iterations=2)
det = Image.fromarray((edge * 255).astype(np.uint8))
d = ImageDraw.Draw(det)


def L(pts, wd=2):
    d.line(pts, fill=255, width=wd)


def R(box, wd=2):
    d.rectangle(box, outline=255, width=wd)


# the spine channel along the neck, ribs, and windows between them
L([(266, 93), (548, 93)]); L([(266, 109), (548, 109)])
for k, x in enumerate(range(292, 500, 22)):
    L([(x, 62), (x, 93)]); L([(x, 109), (x, 138)])
    if k % 2 == 0:
        R([x + 6, 98, x + 16, 104], 1)
# the rear hull: three decks of plates, some with vents
L([(88, 62), (262, 62)]); L([(80, 100), (268, 100)]); L([(84, 138), (262, 138)])
for x in (122, 168, 214):
    L([(x, 62), (x, 100)])
for x in (100, 146, 192, 238):
    L([(x, 100), (x, 138)])
for x0 in (128, 220):
    for y in (72, 80, 88):
        L([(x0, y), (x0 + 34, y)], 1)
for x0 in (106, 198):
    R([x0 + 6, 110, x0 + 34, 128], 1)
# angled armour along the lower stern
for x in (84, 112, 140, 168, 196, 224):
    L([(x, 138), (x + 14, 150)], 1)
# the engines at the stern
for y in (70, 88, 106):
    L([(12, y), (58, y)])
L([(58, 64), (58, 114)])
for y in (79, 97):
    L([(22, y), (48, y)], 1)
# the bridge tower
R([148, 16, 204, 40]); L([(158, 26), (194, 26)]); L([(166, 40), (166, 62)]); L([(186, 40), (186, 62)])
L([(140, 40), (148, 32)]); L([(212, 40), (204, 32)])
# turrets with barrels pointing forward
for cx, cy in [(112, 46), (236, 42), (330, 76), (420, 78), (470, 82)]:
    d.ellipse([cx - 6, cy - 6, cx + 6, cy + 6], outline=255, width=2)
    L([(cx + 6, cy), (cx + 22, cy)])
# the hangar bay under the stern
R([104, 150, 244, 166])
for x in range(132, 244, 28):
    L([(x, 150), (x, 166)])
# the hammerhead prow and its long gun
L([(506, 68), (506, 148)]); L([(536, 64), (536, 146)])
L([(506, 82), (536, 82)]); L([(506, 124), (536, 124)])
L([(536, 64), (556, 80)], 1); L([(536, 146), (556, 128)], 1)
L([(536, 101), (612, 101)])
a = (np.array(det) > 0) & ndimage.binary_erosion(interior, iterations=2)
out = src.copy()
out[a] = [235, 235, 235, 255]
Image.fromarray(out).save(out_path)
