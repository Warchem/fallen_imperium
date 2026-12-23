#!/usr/bin/env python3
"""Discordant Stars for the Rules Reference (0.91.51), from the owner's Discordant_Stars_Reference.docx (every faction's
sheet, techs, leaders and components) and Rules_Clarifications.pdf (one page). The originals stay out of git.

    python3 -I tools/rules_extract_ds.py REFERENCE.docx CLARIFICATIONS.pdf docs/rules/ds.txt

Writes "@ DS1|DISCORDANT STARS" (the general clarifications and the credits) and "@ DSn|<Faction>|<game key>" per faction:
H| its sections (Abilities, Home System, Units, Technology, Expansion Cards, ...), C| a card's or unit's name, T| its text,
then "H|Clarifications" with that faction's lines from the clarifications page.
"""
import re
import sys

import docx
import pdfplumber

# the reference's faction names -> (the title we show, the game's faction key)
NAMES = {
    "Shipwrights of Axis": ("Shipwrights of Axis", "axis"), "Bentor Conglomerate": ("Bentor Conglomerate", "bentor"),
    "Celdauri Trade Confederation": ("Celdauri Trade Confederation", "celdauri"), "Cheiran Hordes": ("Cheiran Hordes", "cheiran"),
    "Savages of Cymiae": ("Savages of Cymiae", "cymiae"), "Dih-Mohn Flotilla": ("Dih-Mohn Flotilla", "dihmohn"),
    "Edyn Mandate": ("Edyn Mandate", "edyn"), "Florzen Profiteers": ("Florzen Profiteers", "florzen"),
    "Free Systems Compact": ("Free Systems Compact", "freesystems"), "Ghemina Raiders": ("Ghemina Raiders", "ghemina"),
    "Ghoti Wayfarers": ("Ghoti Wayfarers", "ghoti"), "GLEdge Union": ("Gledge Union", "gledge"),
    "Augurs of Ilyxum": ("Augurs of Ilyxum", "augers"), "Berserkers of Kjalengard": ("Berserkers of Kjalengard", "kjalengard"),
    "Kollecc Society": ("Kollecc Society", "kollecc"), "Monks of Kolume": ("Monks of Kolume", "kolume"),
    "Kortali Tribunal": ("Kortali Tribunal", "kortali"), "Kyro Sodality": ("Kyro Sodality", "kyro"),
    "Lanefir Remnants": ("Lanefir Remnants", "lanefir"), "Li-Zho Dynasty": ("Li-Zho Dynasty", "lizho"),
    "L\u2019tokk Khrask": ("L\u2019Tokk Khrask", "khrask"), "Mirveda Protectorate": ("Mirveda Protectorate", "mirveda"),
    "Glimmer of Mortheus": ("Glimmer of Mortheus", "mortheus"), "Myko-Mentori": ("Myko-Mentori", "mykomentori"),
    "Nivyn Star Kings": ("Nivyn Star Kings", "nivyn"), "Nokar Sellships": ("Nokar Sellships", "nokar"),
    "Olradin League": ("Olradin League", "olradin"), "Zealots of Rhodun": ("Zealots of Rhodun", "zealots"),
    "Roh\u2019Dhna Mechatronics": ("Roh\u2019Dhna Mechatronics", "rohdhna"), "Tnelis Syndicate": ("Tnelis Syndicate", "tnelis"),
    "Vaden Banking Clans": ("Vaden Banking Clans", "vaden"), "Vaylerian Scourge": ("Vaylerian Scourge", "vaylerian"),
    "Veldyr Sovereignty": ("Veldyr Sovereignty", "veldyr"), "Zelian Purifier": ("Zelian Purifier", "zelian"),
}
SECTIONS = {"Abilities": "Abilities", "Abilties": "Abilities", "Home System": "Home System", "Units": "Units",
            "Technology": "Technology", "Expansion Cards": "Leaders, mech and breakthrough", "Starting Units": "Starting Units",
            "Additional Components": "Additional Components"}
COLOURS = {"B": "blue", "G": "green", "Y": "yellow", "R": "red"}


def prereq(m):
    s = m.group(1)
    if not s or any(ch not in COLOURS for ch in s):
        return m.group(0)
    return "(" + ", ".join(f"{s.count(c)} {COLOURS[c]}" if s.count(c) > 1 else COLOURS[c] for c in "BGYR" if c in s) + ")"


def tidy(t):
    t = re.sub(r"\s*\[Priority:\s*\]", "", t)
    t = re.sub(r"\[([BGYR]+)\]", prereq, t)
    return re.sub(r"[ \t]+", " ", t).strip()


def clarifications(path):
    """{FACTION NAME IN CAPITALS: [paragraphs]} and the credits, from the one-page PDF (two columns)."""
    page = pdfplumber.open(path).pages[0]
    lines = []
    for box in ((0, 0, 306, 792), (306, 0, 612, 792)):
        lines += [l for l in (page.crop(box).extract_text() or "").split("\n") if l.strip()]
    out, cur, credits = {}, None, []
    for l in lines:
        l = l.strip()
        if l == "DISCORDANT STARS":
            continue
        if l.startswith("Special thanks") or credits:
            credits.append(l)
            continue
        if l == l.upper() and re.search(r"[A-Z]{3}", l):
            cur = l
            out[cur] = []
            continue
        paras = out[cur]
        if paras and not re.search(r"[.\u201d\"]$", paras[-1]):
            paras[-1] += " " + l
        elif paras and l[:1].islower():
            paras[-1] += " " + l
        else:
            paras.append(l)
    return out, " ".join(credits)


def main(ref, clar, dst):
    cl, credits = clarifications(clar)
    d = docx.Document(ref)
    out = ["@ DS1|DISCORDANT STARS", "H|General clarifications"]
    out += ["T|" + p for p in cl.get("GENERAL CLARIFICATIONS", [])]
    if credits:
        out += ["H|Credits", "T|Discordant Stars is a fan-made expansion by Tactic Blue and friends. " + credits.replace(" \u2013 Tactic Blue", "")]
    n = 1
    section = None
    on = False
    seen = set()
    for p in d.paragraphs:
        t = p.text.strip()
        if p.style.name == "Heading 4":
            if not t:  # (an empty heading inside the Kjalengard's page)
                continue
            on = t in NAMES
            if on:
                title, key = NAMES[t]
                n += 1
                out.append(f"@ DS{n}|{title}|{key}")
                seen.add(t)
                section = None
                caps = title.upper().replace("GLEDGE", "GLEDGE")
                pending = [v for k, v in cl.items() if k.replace("\u2019", "'") == caps.replace("\u2019", "'")]
                cur_clar = pending[0] if pending else []
            continue
        if not on or not t:
            continue
        if t in SECTIONS:
            section = SECTIONS[t]
            out.append("H|" + section)
            continue
        parts = [tidy(x) for x in t.split("\n") if x.strip()]
        head = parts[0]
        m = re.match(r"(Commodity Value|Promissory Note|Starting Tech):\s*(.*)", head)
        if m and len(parts) == 1:
            label = {"Commodity Value": "Commodity value", "Promissory Note": "Promissory note", "Starting Tech": "Starting technology"}[m.group(1)]
            if label == "Commodity value":
                out.append("H|Commodity value: " + m.group(2))
            else:
                out.append("H|" + label)
                out.append(("C|" if label == "Promissory note" else "T|") + m.group(2))
            section = label
            continue
        named = head.startswith(("Agent:", "Commander:", "Hero:", "Mech:", "Breakthrough:"))
        if len(parts) > 1 and (named or (len(head) < 90 and not head.endswith(":") and
                                         not head.startswith(("ACTION", "When ", "After ", "At ", "Before ", "During ", "[")))):
            out.append("C|" + parts[0])
            out += ["T|" + x for x in parts[1:]]
        elif section == "Abilities" and len(head) < 45 and not head.endswith((".", ":")):
            out.append("C|" + head)
        elif section == "Units" and " - " in parts[0] and len(parts[0]) < 60 and not re.match(r"^[\d-]", parts[0]):
            out.append("C|" + parts[0])
        elif section in ("Home System", "Starting Units", "Additional Components") and len(parts[0]) < 60:
            out.append("T|\u2022 " + parts[0])
        else:
            out += ["T|" + x for x in parts]
        # the faction's clarifications go at the end of its page: written when the next faction starts (below)
        if out and cur_clar is not None:
            pass
    # place each faction's clarifications at the end of its topic
    final = []
    for i, l in enumerate(out):
        final.append(l)
        nxt = out[i + 1] if i + 1 < len(out) else "@ END"
        if nxt.startswith("@ "):
            cur = [x for x in final if x.startswith("@ ")][-1]
            title = cur.split("|")[1]
            key = title.upper().replace("\u2019", "'")
            for k, v in cl.items():
                if k.replace("\u2019", "'") == key and v and not cur.startswith("@ DS1|"):
                    final.append("H|Clarifications")
                    final += ["T|" + x for x in v]
    missing = [k for k in NAMES if k not in seen]
    if missing:
        raise SystemExit("factions not found: " + ", ".join(missing))
    unused = [k for k in cl if k != "GENERAL CLARIFICATIONS" and not any(
        k.replace("\u2019", "'") == v[0].upper().replace("\u2019", "'") for v in NAMES.values())]
    if unused:
        raise SystemExit("clarifications for no faction: " + ", ".join(unused))
    with open(dst, "w", encoding="utf-8") as f:
        f.write("\n".join(final) + "\n")
    print("topics:", n, "lines:", len(final), "->", dst)


if __name__ == "__main__":
    main(sys.argv[1], sys.argv[2], sys.argv[3])
