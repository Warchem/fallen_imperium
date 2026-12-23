#!/usr/bin/env python3
"""Hand fixes for the Twilight's Fall rulebook's extraction (0.91.51): tools/rules_extract_book.py's raw output -> docs/rules/tf.txt.
    python3 tools/rules_fix/tf_fix.py RAW.txt docs/rules/tf.txt"""
import re
import sys

raw = [l.rstrip("\n") for l in open(sys.argv[1], encoding="utf-8")]
GARBLE = "ThThee CCrrimimssoonn RReebbeelllliioonn "


def body(l):
    return l.split("|", 1)[1]


def junk(l):
    b = body(l).replace("\u2022", "").replace("\u2726", "").strip()
    return b == "" or re.fullmatch(r"[0-9 +\-]+", b) is not None


topics = []
for l in raw:
    l = l.replace(GARBLE, "")
    if l.startswith("@ "):
        topics.append([body(l), []])
        continue
    if l.startswith("H|") and (junk(l) or body(l) == "THE CRIMSON REBELLION"):  # (picture labels)
        continue
    if l.startswith("T|") and junk(l):
        continue
    topics[-1][1].append(l)


def mend(ls):
    out = []
    for l in ls:
        if l.startswith("T|\u2022") and "\u2726" in l:  # two-column lists
            parts = [p.strip() for p in body(l).replace("\u2022", "").split("\u2726") if p.strip()]
            frag = parts and parts[0][:1].islower()
            if not frag:
                out.extend("T|\u2022 " + p for p in parts)
                continue
            l = "T|" + " ".join(parts)
        if l.startswith("T|"):
            b = body(l).lstrip("\u2022 ").strip() if body(l).startswith("\u2022") else body(l)
            prev = out[-1] if out else ""
            if prev.startswith("T|") and b[:1].islower() and not re.search(r"[.:!?\u201d)]$", body(prev)):
                out[-1] = prev + " " + b  # a line the picture broke off
                continue
            if prev.startswith("T|") and not re.search(r"[.:!?\u201d)]$", body(prev)) and not b.startswith(("STEP", "NOTE")) \
                    and not re.match(r"\d\.", b):
                out[-1] = prev + " " + b
                continue
            l = "T|" + (("\u2022 " + b) if body(l).startswith("\u2022") and not b.startswith("STEP") else b)
        out.append(l)
    return out


by = {}
for t, ls in topics:
    by.setdefault(t, []).extend(ls)
first = mend(by["TWILIGHT\u2019S FALL"])
setup_at = next(i for i, l in enumerate(first) if l.startswith("T|To set up a game"))
rules_at = next(i for i, l in enumerate(first) if l.startswith("T|This section describes"))
out = []


def topic(n, title, ls):
    out.append(f"@ TF{n}|{title}")
    out.extend(ls)


topic(1, "TWILIGHT\u2019S FALL", first[:setup_at])
topic(2, "SETUP", first[setup_at:rules_at])
n = 3
for nm in ["SPLICING", "RESOLVING A SPLICE", "PARADIGMS", "SPLICE CARD DISCARDS", "FACTION TECHNOLOGY", "EDICTS",
           "TECHNOLOGY SPECIALTIES", "FACTION ORIGIN", "- + + VEILED HEART VARIANT", "CAPTURE"]:
    ls = [l for l in mend(by[nm]) if l != "T|ECHO OF ASCENSION"]
    topic(n, "VEILED HEART VARIANT" if "VEILED" in nm else nm, ls)
    n += 1
FIX = {
    "T|\u2022 Faction Command and": ["T|\u2022 Faction Command and Control Tokens"],
    "T|\u2022 \u201cStrengthen Bonds\u201d Secret Control Tokens Breakthroughs The following Twilight\u2019s Fall game mode cards are also not "
    "used if playing without the Prophecy of Kings expansion:": [
        "T|\u2022 \u201cStrengthen Bonds\u201d Secret", "T|\u2022 Breakthroughs",
        "T|The following Twilight\u2019s Fall game mode cards are also not used if playing without the Prophecy of Kings expansion:"],
    "T|\u2022 All 3 Mech Unit Upgrades All other components are compatible with this game mode.": [
        "T|\u2022 All 3 Mech Unit Upgrades", "T|All other components are compatible with this game mode."],
    "H|\u2726 ADDITIONAL CHANGES": ["H|ADDITIONAL CHANGES"],
    "T|\u2022 Additions have been made to the following steps. Setup is otherwise resolved normally.": [
        "T|Additions have been made to the following steps. Setup is otherwise resolved normally."],
}
fixed = []
for l in out:
    l = l.replace("are shown on this page.", "are shown in the rulebook.")
    if l.startswith("H|") and l.endswith(":"):
        l = l[:-1]
    fixed.extend(FIX.get(l, [l]))
out = fixed
with open(sys.argv[2], "w", encoding="utf-8") as f:
    f.write("\n".join(out) + "\n")
print("topics:", n - 1, "lines:", len(out))
