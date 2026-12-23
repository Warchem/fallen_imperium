#!/usr/bin/env python3
"""Hand fixes for the Thunder's Edge rulebook's extraction (0.91.51): tools/rules_extract_book.py's raw output -> docs/rules/te.txt.
The rulebook's pictures and two-column lists break some lines; this puts the topics in order and mends them.
    python3 tools/rules_fix/te_fix.py RAW.txt docs/rules/te.txt"""
import re
import sys

raw = [l.rstrip("\n") for l in open(sys.argv[1], encoding="utf-8")]
topics = []  # [title, [lines]]
for l in raw:
    if l.startswith("@ "):
        topics.append([l.split("|", 1)[1], []])
    else:
        topics[-1][1].append(l)
by = {}
for t, ls in topics:
    by.setdefault(t, []).extend(ls)


def junk(l):
    body = l.split("|", 1)[1].replace("\u2022", "").replace("\u2726", "").strip()
    return body == "" or re.fullmatch(r"[0-9 ]+", body) is not None


def clean(ls):
    out = []
    for l in ls:
        if junk(l):
            continue
        # two-column lists: "• 20 Action Cards ✦ 1 Keleres Promissory Note" -> two bullets
        if l.startswith("T|\u2022") and "\u2726" in l:
            for part in l[2:].replace("\u2022", "").split("\u2726"):
                if part.strip():
                    out.append("T|\u2022 " + part.strip())
            continue
        out.append(l)
    return out


def text_of(title):
    return clean(by[title])


out = []


def topic(n, title, lines):
    out.append(f"@ TE{n}|{title}")
    out.extend(lines)


ov = ["T|" + by["OVERVIEW"][0][2:]]
topic(1, "OVERVIEW", ov + ["H|EXPANSION IDENTIFIER"] + text_of("EXPANSION IDENTIFIER") + ["H|TWILIGHT CODICES"] + text_of("TWILIGHT CODICES"))
integ = text_of("EXPANSION INTEGRATION")
cut = next(i for i, l in enumerate(integ) if l.startswith("T|To set up a game"))
integ2 = []
for l in integ[:cut]:
    if l.startswith("H|"):
        continue
    if l == "T|\u2022 1 \u201cCustodia Vigilia\u201d":  # (the diagram's two columns: "Planet Card" ends this one)
        l = "T|\u2022 1 \u201cCustodia Vigilia\u201d Planet Card"
    elif l == "T|\u2022 1 Keleres Faction sheet Planet Card":
        l = "T|\u2022 1 Keleres Faction sheet"
    integ2.append(l)
topic(2, "EXPANSION INTEGRATION", integ2)
topic(3, "SETUP", [l.replace("T|\u2022 STEP", "T|STEP") for l in integ[cut:]])
var = text_of("SETUP VARIATIONS") + ["H|HYPERLANE SETUP"] + text_of("HYPERLANE SETUP")
var = [l.replace("hyperlane tiles , , , , , and .", "the hyperlane tiles shown in the rulebook.") for l in var]
topic(4, "SETUP VARIATIONS", var)
exp = text_of("THUNDER\u2019S EDGE EXPEDITION")
exp2 = []
for l in exp:
    if l == "T|Spend 5 Resources Discard 1 Unscored Secret Objective":
        exp2 += ["T|\u2022 Spend 5 resources", "T|\u2022 Discard 1 unscored secret objective"]
    elif l == "T|Discard 2 Action Cards Exhaust 1 Technology Specialty Planet":
        exp2 += ["T|\u2022 Discard 2 action cards", "T|\u2022 Exhaust 1 technology specialty planet"]
    elif l == "T|Spend 5 Influence Spend 3 Trade Goods":
        exp2 += ["T|\u2022 Spend 5 influence", "T|\u2022 Spend 3 trade goods"]
    else:
        exp2.append(l)
topic(5, "THUNDER\u2019S EDGE EXPEDITION", exp2)
bt = [l.replace("Synergy links two THE colors ICON of technology.", "Synergy links two colors of technology.") for l in text_of("BREAKTHROUGHS AND SYNERGY")]
topic(6, "BREAKTHROUGHS AND SYNERGY", bt)
topic(7, "THE FRACTURE", text_of("THE FRACTURE"))
topic(8, "RELICS", text_of("RELICS"))
topic(9, "LEGENDARY PLANETS", text_of("LEGENDARY PLANETS"))
nu = by["NEUTRAL UNITS"]
first = []
rest = []
for l in nu:
    body = l[2:].replace("\u2022", "").replace("\u2726", "").strip()
    if not rest and (l.startswith("T|Neutral units are") or l.startswith("T|\u2022")):
        first.append(body)
    else:
        rest.append(l)
topic(10, "NEUTRAL UNITS", ["T|" + " ".join(first)] + clean(rest))
names = ["PURGE", "SPACE STATIONS", "ENTROPIC SCAR ANOMALY", "DUAL PLANET TRAITS", "DUAL SPECIALTIES", "COEXIST", "HYPERLANES",
         "GALACTIC EVENTS", "FACTION REFERENCE CARDS", "ALLIANCE REFERENCE CARDS", "DIPLOMACY TOKEN"]
n = 11
for nm in names:
    topic(n, nm, text_of(nm))
    n += 1
al = text_of("ALLIANCE GAME VARIANT")
cut = next(i for i, l in enumerate(al) if l.startswith("T|The Twilight Imperium community"))
cl = next(i for i, l in enumerate(al) if l.startswith("T|This section includes clarifications"))
topic(n, "ALLIANCE GAME VARIANT", [l.replace("T|\u2022 STEP", "T|STEP") for l in al[:cut]])
n += 1
clar = al[cl:] + [l for l in text_of("LIVING RULES REFERENCE") if not l.startswith("T|Find the Living Rules Reference")]
topic(n, "CLARIFICATIONS", clar)
with open(sys.argv[2], "w", encoding="utf-8") as f:
    f.write("\n".join(out) + "\n")
print("topics:", n, "lines:", len(out))
