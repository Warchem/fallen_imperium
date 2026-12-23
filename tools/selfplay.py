#!/usr/bin/env python3
"""Self-play tuning (0.91.61, the Improvement Plan's step 4): head-to-head tournaments for AI settings.

For each candidate ("knob=value", or several joined by commas) the same games are played twice: once with the candidate in
seats 0, 2, 4 and the current settings in 1, 3, 5, once the other way round (TI4_TUNESEATS + TI4_AITUNE2) - so the map,
the factions and the seats cancel out. Printed and appended to the output file per candidate: the candidate seats' share of
the wins and their average points against the others'.

  tools/selfplay.py --games 60 --seed 9501 --level 3 --jobs 2 --out build/selfplay.tsv lead=0.75 lead=2.25 ...

The binary is build/host/ti4 (make host). Each candidate costs 2 x games games.
"""
import argparse
import os
import re
import subprocess
import sys
import time

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
BIN = os.path.join(ROOT, "build", "host", "ti4")


def run(cand, seats, games, seed, level, players, base):
    env = dict(os.environ)
    env["TI4_SIMLEVEL"] = str(level)
    env["TI4_TUNESEATS"] = seats
    env["TI4_AITUNE2"] = cand
    if base:
        env["TI4_AITUNE"] = base
    else:
        env.pop("TI4_AITUNE", None)
    return subprocess.Popen([BIN, "--simulate", str(games), str(players), str(seed)], stdout=subprocess.PIPE, stderr=subprocess.DEVNULL,
                            env=env, text=True)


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
    ap.add_argument("--level", type=int, default=3)
    ap.add_argument("--players", type=int, default=6)
    ap.add_argument("--jobs", type=int, default=2)
    ap.add_argument("--base", default="", help="TI4_AITUNE for every seat (the baseline)")
    ap.add_argument("--out", default=os.path.join(ROOT, "build", "selfplay.tsv"))
    ap.add_argument("cands", nargs="+")
    a = ap.parse_args()
    queue = []
    for c in a.cands:
        queue.append((c, "024"))
        queue.append((c, "135"))
    running = []
    results = {}
    t0 = time.time()
    while queue or running:
        while queue and len(running) < a.jobs:
            c, seats = queue.pop(0)
            running.append((c, seats, run(c, seats, a.games, a.seed, a.level, a.players, a.base)))
        time.sleep(2)
        for item in list(running):
            c, seats, pr = item
            if pr.poll() is None:
                continue
            running.remove(item)
            wins, vp = parse(pr.stdout.read())
            mine = [int(ch) for ch in seats]
            others = [s for s in range(a.players) if s not in mine]
            r = results.setdefault(c, {"w": 0, "o": 0, "vm": 0.0, "vo": 0.0, "n": 0})
            r["w"] += sum(wins[s] for s in mine)
            r["o"] += sum(wins[s] for s in others)
            r["vm"] += sum(vp[s] for s in mine) / len(mine)
            r["vo"] += sum(vp[s] for s in others) / len(others)
            r["n"] += 1
            if r["n"] == 2:
                share = r["w"] / max(1, r["w"] + r["o"])
                dv = (r["vm"] - r["vo"]) / 2
                line = f"{c}\t{a.seed}\t{2 * a.games}\t{r['w']}\t{r['o']}\t{share:.3f}\t{dv:+.3f}"
                print(f"{c:28s} wins {r['w']:4d} vs {r['o']:4d} share {share:.3f} points {dv:+.3f}  ({time.time() - t0:.0f} s)", flush=True)
                with open(a.out, "a") as f:
                    f.write(line + "\n")


if __name__ == "__main__":
    main()
