#!/usr/bin/env python3
"""The Rules Reference's data for the game (0.91.49).

    python3 tools/gen_rules.py [docs/rules/lrr20.txt docs/rules/rules_short.txt src/app/gen/rules_lrr.inc]

lrr20.txt is the Living Rules Reference 2.0's text (tools/rules_extract.py, from the PDF the owner sent - the PDF itself
stays out of git); rules_short.txt our own "In short" and "In this game" lines and each topic's group. The output is
C++ data: every line of every topic, the topics (number, title, group, in short, note, lines, related topics) - read by
src/app/rules_ref.cpp.
"""
import re
import sys

SRC = sys.argv[1] if len(sys.argv) > 1 else "docs/rules/lrr20.txt"
SHORT = sys.argv[2] if len(sys.argv) > 2 else "docs/rules/rules_short.txt"
DST = sys.argv[3] if len(sys.argv) > 3 else "src/app/gen/rules_lrr.inc"
# (0.91.51) the other books, after the Living Rules Reference: Thunder's Edge, Twilight's Fall, Discordant Stars
BOOKS = ["docs/rules/te.txt", "docs/rules/tf.txt", "docs/rules/ds.txt"]
BLURBS = "src/app/gen/faction_blurbs.inc"  # the faction guide's summaries: the Discordant Stars factions' "In short"

SMALL = {"a", "an", "and", "as", "at", "by", "for", "in", "of", "on", "or", "the", "to"}
UPPER = {"PDS", "II", "X", "Y", "FAQ"}
# related-topic names that aren't a topic's exact title
ALIAS = {
    "objectives": "61", "objective": "61", "strategy cards": "83", "anti-fighter barrage": "10", "bombardment": "15",
    "capacity": "16", "combat": "18", "cost": "26", "move": "57", "planetary shield": "65", "production": "68",
    "space cannon": "77", "sustain damage": "87", "construction": "24", "diplomacy": "32", "imperial": "45",
    "leadership": "52", "politics": "66", "trade": "92", "warfare": "99", "technology (strategy card)": "91",
    "agendas": "7", "agenda cards": "7", "action card": "2", "promissory note": "69", "relic": "73", "relic fragments": "73",
    "wormhole": "101", "frontier token": "38", "command token": "20", "trade good": "93", "unit": "96", "ship": "76",
    "structure": "85", "ground force": "43", "planet": "64", "leader": "51", "mech": "55", "commodity": "21",
    "exhaust": "34", "ready": "71", "custodians": "27", "fighters": "36", "infantry": "46", "space docks": "79",
    "transaction": "94", "deal": "28", "neighbor": "60", "anomaly": "9", "system tile": "88", "agenda": "7",
    "strategy phase": "84", "status phase": "81", "action phase": "3", "agenda phase": "8", "game round": "40",
    "unit upgrade": "97", "technology": "90", "attach": "12", "attachments": "12", "legendary planet": "53",
    "control tokens": "25", "explore": "35", "exploring": "35", "producing units": "67", "produce": "67",
}


def title_case(t):
    if "\u2014" in t:  # "STEPS 1–6—STARTING DRAFT": each side of an em dash on its own
        return "\u2014".join(title_case(x) if i == 0 else title_case(x) for i, x in enumerate(t.split("\u2014")))
    words = []
    for i, w in enumerate(t.split(" ")):
        parts = []
        for part in w.split("-"):
            core = part.strip("()")
            if core in UPPER:
                parts.append(part)
            elif i > 0 and core.lower() in SMALL:
                parts.append(part.lower())
            else:
                lead = part[: len(part) - len(part.lstrip("("))]
                parts.append(lead + core[:1].upper() + core[1:].lower() + part[len(lead) + len(core):])
        words.append("-".join(parts))
    return " ".join(words)


def clean(t):
    t = t.replace("\u2018", "\u2019").replace("\u2013", "\u2014" if " \u2013 " in t else "-")
    t = re.sub(r"\s+([,.;:])", r"\1", t)            # "components ." -> "components."
    t = t.replace("( ", "(").replace(" )", ")")
    t = t.replace("\u2019 s ", "\u2019s ")          # "player’ s"
    t = re.sub(r"(\d) \u2014", "\\1\u2014", t)          # "STEP 2 —CHOOSE"
    return t.strip()


def cstr(s):
    out = []
    for b in s.encode("utf-8"):
        if b == 0x22:
            out.append('\\"')
        elif b == 0x5C:
            out.append("\\\\")
        elif b == 0x0A:
            out.append("\\n")
        elif 32 <= b < 127:
            out.append(chr(b))
        else:
            out.append("\\%03o" % b)  # (three octal digits: a digit after it can't run on)
    return '"' + "".join(out) + '"'


def caps_title(t):
    return title_case(t) if t == t.upper() else t  # (titles already in mixed case stay as they are)


def blurbs():
    out = {}
    for m in re.finditer(r'\{"([a-z0-9]+)", "([A-Z-]+)", "([^"]*)", "((?:[^"\\]|\\.)*)"\}', open(BLURBS, encoding="utf-8").read()):
        out[m.group(1)] = (m.group(2), m.group(3), m.group(4).replace('\\"', '"'))
    return out


def sentences(t, n):
    parts = re.split(r"(?<=[.!?])\s+(?=[A-Z])", t)
    return " ".join(parts[:n])


def main():
    topics = []  # dicts: id, title, lines [(kind, num, text)], related (text)
    lines = []
    for path in [SRC] + BOOKS:
        lines += open(path, encoding="utf-8").read().split("\n")
    for raw in lines:
        raw = raw.rstrip("\n")
        if not raw:
            continue
        head, _, text = raw.partition("|")
        if head.startswith("@ "):
            tid = head[2:]
            title, _, key = text.partition("|")
            topics.append({"id": tid, "title": caps_title(clean(title)), "lines": [], "related": "", "key": key})
            continue
        text = clean(text).replace("\u00b6", "\n")
        t = topics[-1]
        k, _, num = head.partition(" ")
        if k == "R":
            t["related"] = text
        elif k == "T":
            t["lines"].append((0, "", text))
        elif k == "P":
            t["lines"].append((1, "" if t["id"] == "0" else num, text))  # (Complete Setup's steps say their number)
        elif k == "S":
            t["lines"].append((2, num, text))
        elif k == "H":
            t["lines"].append((3, num, caps_title(text)))
        elif k == "C":
            t["lines"].append((6, "", text))  # (0.91.51) a card's or unit's name
        elif k == "Q":
            t["lines"].append((4, "Q", text))
        elif k == "A":
            t["lines"].append((5, "A", text))
        else:
            raise SystemExit("unknown line: " + raw[:60])
    titles = {t["id"]: t["title"] for t in topics}
    short, note, group, update, extra_rel = {}, {}, {}, {}, {}
    for raw in open(SHORT, encoding="utf-8"):
        raw = raw.rstrip("\n")
        if not raw or raw.startswith("#"):
            continue
        a, _, rest = raw.partition("|")
        if a.endswith("+"):
            note[a[:-1]] = rest
        elif a.endswith("!"):
            update[a[:-1]] = rest
        elif a.endswith(">"):
            extra_rel[a[:-1]] = [x.strip() for x in rest.split(",") if x.strip()]
        else:
            g, _, s = rest.partition("|")
            group[a], short[a] = int(g), s
    # the Discordant Stars factions: "In short" from the faction guide, "In this game" its difficulty and style
    bl = blurbs()
    for t in topics:
        if t["key"] and t["id"] not in short:
            if t["key"] not in bl:
                raise SystemExit("no faction guide summary for " + t["key"])
            diff, tags, text = bl[t["key"]]
            group[t["id"]], short[t["id"]] = 11, sentences(text, 2)
            note.setdefault(t["id"], diff.capitalize().replace("-", " ") + " in the faction guide \u00b7 " + tags + ".")
            extra_rel.setdefault(t["id"], ["DS1"])
    missing = [t["id"] for t in topics if t["id"] not in short]
    if missing:
        raise SystemExit("no 'In short' for: " + ", ".join(missing))
    # related topics -> topic indices
    index = {t["id"]: i for i, t in enumerate(topics)}
    by_title = {t["title"].lower(): t["id"] for t in topics}
    unknown = []
    rel_all = []
    for t in topics:
        rel = []
        for name in [n.strip() for n in t["related"].split(",") if n.strip()]:
            key = name.lower().rstrip(".")
            tid = by_title.get(key) or ALIAS.get(key)
            if tid is None:
                for title, i in by_title.items():  # "Space Cannon (Unit Ability)" written "Space Cannon"
                    if title.split(" (")[0] == key:
                        tid = i
                        break
            if tid is None:
                unknown.append(t["id"] + ": " + name)
                continue
            if tid != t["id"] and index[tid] not in rel:
                rel.append(index[tid])
        for tid in extra_rel.get(t["id"], []):
            if tid not in index:
                unknown.append(t["id"] + ": " + tid)
            elif tid != t["id"] and index[tid] not in rel:
                rel.append(index[tid])
        t["rel"] = rel
    if unknown:
        print("unmatched related topics:", unknown)
    # out
    o = ["// Generated by tools/gen_rules.py from docs/rules/lrr20.txt (the Living Rules Reference 2.0) and docs/rules/rules_short.txt",
         "// - don't edit by hand. Text kinds: 0 text, 1 numbered rule, 2 sub-rule (a, b ...), 3 heading, 4 question, 5 answer,",
         "// 6 a card's name. (0.91.51) Also docs/rules/te.txt, tf.txt and ds.txt: Thunder's Edge, Twilight's Fall, Discordant Stars.",
         "static const RuleLine kRuleLines[] = {"]
    first = []
    n = 0
    for t in topics:
        first.append(n)
        for k, num, text in t["lines"]:
            o.append("    {%d, %s, %s}," % (k, cstr(num), cstr(text)))
            n += 1
    o.append("};")
    o.append("static const int16_t kRuleRelated[] = {")
    rel_first = []
    m = 0
    for t in topics:
        rel_first.append(m)
        o.append("    " + "".join("%d, " % r for r in t["rel"]) + "// " + t["id"])
        m += len(t["rel"])
    o.append("    -1};")
    o.append("static const RuleTopic kRuleTopics[] = {")
    for i, t in enumerate(topics):
        o.append("    {%s, %s, %d, %s, %s, %s, %d, %d, %d, %d}," % (
            cstr(t["id"]), cstr(t["title"]), group[t["id"]], cstr(short[t["id"]]),
            cstr(note[t["id"]]) if t["id"] in note else "nullptr", cstr(update[t["id"]]) if t["id"] in update else "nullptr",
            first[i], len(t["lines"]), rel_first[i], len(t["rel"])))
    o.append("};")
    with open(DST, "w", encoding="utf-8") as f:
        f.write("\n".join(o) + "\n")
    print("topics:", len(topics), "lines:", n, "related links:", m, "->", DST)


if __name__ == "__main__":
    main()
