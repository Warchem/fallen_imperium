#!/usr/bin/env python3
"""ppm_same.py a.ppm b.ppm x0 y0 x1 y1 - exit 0 when the two screenshots match inside the rectangle (0.91.13)."""
import sys

def load(path):
    data = open(path, 'rb').read()
    parts, pos = [], 0
    while len(parts) < 4:  # P6, width, height, maxval (no comments in our files)
        while data[pos:pos + 1].isspace(): pos += 1
        start = pos
        while not data[pos:pos + 1].isspace(): pos += 1
        parts.append(data[start:pos])
    w, h = int(parts[1]), int(parts[2])
    return w, h, data[pos + 1:]

a, b = load(sys.argv[1]), load(sys.argv[2])
x0, y0, x1, y1 = (int(v) for v in sys.argv[3:7])
if a[:2] != b[:2]: sys.exit("different sizes")
w = a[0]
for y in range(y0, y1):
    ra = a[2][(y * w + x0) * 3:(y * w + x1) * 3]
    rb = b[2][(y * w + x0) * 3:(y * w + x1) * 3]
    if ra != rb: sys.exit(f"differ on row {y}")
