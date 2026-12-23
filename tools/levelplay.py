#!/usr/bin/env python3
"""Difficulty ladder (0.91.61, the Improvement Plan's step 6): how much stronger each level is than the one below.

For each pair of levels "a-b" the same games are played twice: once with level a in seats 0, 2, 4 and level b in 1, 3, 5
(TI4_SIMLEVELS), once the other way round - so the map, the factions and the seats cancel out. Printed per pair: level b's
share of the wins, and both levels' average points.

  tools/levelplay.py --games 60 --seed 9501 --jobs 2 0-1 1-2 2-3

The binary is build/host/ti4 (make host). Each pair costs 2 x games games. Extra environment (TI4_AITUNE...) passes through.
"""
import argparse
import os
import re
import subprocess
import time

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
BIN = os.path.join(ROOT, "build", "host", "ti4")


def run(levels, games, seed, players):
    env = dict(os.environ)
    env["TI4_SIMLEVELS"] = levels
    return subprocess.Popen([BIN, "--simulate", str(games), str(players), str(seed)], stdout=subprocess.PIPE,
                            stderr=subprocess.DEVNULL, env=env, text=True)


def parse(out):
    wins = [0] * 8
    vp = [0.0] * 8
    m = re.search(r"^wins by seat:(.*)$", out, re.M)
    if m:
        for s, w in re.findall(r"s(\d):(\d+)", m.group(1)):
            wins[int(s)] = int(w)
    m = re.search(r"^points by seat \(average\):(.*)$", out, re.M)
    if m:
        for s, v in re.findall(r"s(\d):([\d.]+)", m.group(1)):
            vp[int(s)] = float(v)
    return wins, vp


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--games", type=int, default=60)
    ap.add_argument("--seed", type=int, default=9501)
    ap.add_argument("--players", type=int, default=6)
    ap.add_argument("--jobs", type=int, default=2)
    ap.add_argument("--out", default=os.path.join(ROOT, "build", "levelplay.tsv"))
    ap.add_argument("pairs", nargs="+")
    a = ap.parse_args()
    n = a.players
    todo = []
    for pair in a.pairs:
        lo, hi = pair.split("-")
        for first in (lo, hi):
            other = hi if first == lo else lo
            todo.append((pair, first, "".join(first if s % 2 == 0 else other for s in range(n))))
    results = {}
    running = []
    t0 = time.time()
    while todo or running:
        while todo and len(running) < a.jobs:
            pair, first, levels = todo.pop(0)
            running.append((pair, levels, run(levels, a.games, a.seed, n)))
        pair, levels, p = running.pop(0)
        out, _ = p.communicate()
        results.setdefault(pair, []).append((levels, out))
        if len(results[pair]) == 2:
            lo, hi = pair.split("-")
            w = {lo: 0, hi: 0}
            v = {lo: 0.0, hi: 0.0}
            seats = {lo: 0, hi: 0}
            for lv, o in results[pair]:
                wins, vp = parse(o)
                for s in range(n):
                    w[lv[s]] += wins[s]
                    v[lv[s]] += vp[s]
                    seats[lv[s]] += 1
            total = w[lo] + w[hi]
            share = w[hi] / total if total else 0.0
            line = "%s\t%d games\t%s wins %.3f\tpoints %s %.2f / %s %.2f" % (
                pair, 2 * a.games, hi, share, lo, v[lo] / max(1, seats[lo]), hi, v[hi] / max(1, seats[hi]))
            print(line, "(%.0f s)" % (time.time() - t0), flush=True)
            with open(a.out, "a") as f:
                f.write(line + "\tseed %d\t%s\n" % (a.seed, os.environ.get("TI4_AITUNE", "")))


if __name__ == "__main__":
    main()
