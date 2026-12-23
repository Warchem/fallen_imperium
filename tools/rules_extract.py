#!/usr/bin/env python3
# (0.91.49) The Rules Reference: the Living Rules Reference 2.0 (Twilight Imperium Fourth Edition + Prophecy of Kings) read from
# its PDF into plain structured text - docs/rules/lrr20.txt. The PDF is the owner's (the game's rules source, cleared for the
# project); it isn't in the repository. Run: tools/rules_extract.py <lrr.pdf> docs/rules/lrr20.txt
# Output: "@ <num>|<TITLE>" starts a topic; "P <num>|text" a numbered paragraph; "S <letter>|text" a sub-point; "H <num>|TITLE" a
# sub-heading (1.10 COSTS); "R|topics" its related topics; "T|text" text with no number (a topic's opening sentence).
import re
import sys

import pdfplumber

COL = 306  # the page's two columns


def kind(w):
    f, s = w["fontname"].split("+")[-1], w["size"]
    if "Times" in f and abs(s - 9.5) < 0.3:
        return "body"
    if "Times" in f and abs(s - 9.0) < 0.2:
        return "small"  # (picture captions - but also the game round's list of phases, after its "1." labels)
    if "Myriad" in f and abs(s - 6.4) < 0.3:
        return "num"
    if f.startswith("Slider") and abs(s - 13.5) < 0.3:
        return "title"
    if f.startswith("Slider") and abs(s - 9.0) < 0.3:
        return "tnum"
    if f.startswith("Slider") and abs(s - 8.5) < 0.3:
        return "rel" if w["text"] in ("RELATED", "TOPICS:") else "label"  # (step labels: "STEP 1—FIRST AGENDA:", "i. REVEAL")
    if f.startswith("Slider") and abs(s - 5.77) < 0.3:
        return "hnum"
    if f.startswith("Slider") and abs(s - 12.0) < 0.3:
        return "htitle"
    return None


def lines_of(page):
    ws = [w for w in page.extract_words(extra_attrs=["fontname", "size"], keep_blank_chars=False) if kind(w)]
    out = []
    for col in (0, 1):
        cw = [w for w in ws if (w["x0"] < COL) == (col == 0)]
        mid = lambda w: (w["top"] + w["bottom"]) / 2.0  # (a paragraph number's small type sits lower than the line's top)
        cw.sort(key=mid)
        line = []
        for w in cw:
            if line and abs(mid(w) - mid(line[0])) > 4.0:
                out.append(sorted(line, key=lambda q: q["x0"]))
                line = []
            line.append(w)
        if line:
            out.append(sorted(line, key=lambda q: q["x0"]))
    return out


def plain_lines(page):  # every line of a page in reading order, with its kinds (any Slider type, size >= 8)
    ws = [w for w in page.extract_words(extra_attrs=["fontname", "size"])]
    keep = []
    for w in ws:
        f, sz = w["fontname"].split("+")[-1], w["size"]
        if "Times" in f and abs(sz - 9.5) < 0.3:
            w["k"] = "body"
        elif f.startswith("Slider") and sz >= 8 and sz < 20:
            w["k"] = "label" if sz < 10 else "head"
        elif f.startswith("Slider") and sz >= 20:
            w["k"] = "big"
        else:
            continue
        keep.append(w)
    out = []
    for col in (0, 1):
        cw = sorted([w for w in keep if (w["x0"] < COL) == (col == 0)], key=lambda w: (w["top"] + w["bottom"]) / 2)
        line = []
        for w in cw:
            if line and abs((w["top"] + w["bottom"]) / 2 - (line[0]["top"] + line[0]["bottom"]) / 2) > 4.0:
                out.append(sorted(line, key=lambda q: q["x0"]))
                line = []
            line.append(w)
        if line:
            out.append(sorted(line, key=lambda q: q["x0"]))
    return out


def join_into(out, text):
    if out and not out[-1].startswith(("@", "H")):
        k, _, prev = out[-1].partition("|")
        out[-1] = k + "|" + (prev + text if prev.endswith("-") or text.startswith("¶") else (prev + " " + text if prev else text))
    else:
        out.append("T|" + text.lstrip("¶"))


def setup_lines(pdf):
    """Complete Setup (pages 4-5): its steps as paragraphs ("STEP 1—DETERMINE SPEAKER: ...")."""
    out = ["@ 0|COMPLETE SETUP"]
    on = False
    for pn in (3, 4):
        for line in plain_lines(pdf.pages[pn]):
            ks = [w["k"] for w in line]
            texts = [w["text"] for w in line]
            if "big" in ks:
                on = "SETUP" in texts or (on and "REFERENCE" not in texts)
                continue
            if not on:
                continue
            if ks[0] == "label":
                lab = " ".join(t for t, k in zip(texts, ks) if k == "label")
                rest = " ".join(t for t, k in zip(texts, ks) if k == "body")
                if lab.startswith("STEP"):
                    out.append("P " + lab.split("—")[0].replace("STEP", "").strip() + "|" + lab + (" " + rest if rest else ""))
                else:
                    join_into(out, "¶" + lab + (" " + rest if rest else ""))
                continue
            join_into(out, " ".join(texts))
    return [re.sub(r"\s+", " ", l).replace(" ¶", "¶").replace("¶ ", "¶") for l in out]


def errata_faq_lines(pdf):
    """Errata and the FAQ (pages 40-44): a heading for each card / group, then its text (Q: and A: as their own lines)."""
    out = []
    for pn in range(39, 44):
        for line in plain_lines(pdf.pages[pn]):
            ks = [w["k"] for w in line]
            texts = [w["text"] for w in line]
            if "big" in ks:
                t = " ".join(texts)
                out.append("@ " + ("E|ERRATA" if t == "ERRATA" else "F|FAQ" if t == "FAQ" else "X|" + t))
                continue
            if ks[0] == "head":
                if not " ".join(texts).isdigit():  # (not the page number)
                    out.append("H|" + " ".join(texts))
                continue
            t = " ".join(texts)
            if t.startswith(("Q:", "A:")):
                out.append(("Q|" if t.startswith("Q:") else "A|") + t[2:].strip())
            else:
                join_into(out, t)
    return [re.sub(r"\s+", " ", l) for l in out]


def main(src, dst):
    pdf = pdfplumber.open(src)
    rec = []  # [kind, num, text]
    for pn in range(6, 37):  # the glossary, pages 7-37
        for line in lines_of(pdf.pages[pn]):
            ks = [kind(w) for w in line]
            texts = [w["text"] for w in line]
            if "title" in ks:  # "2 ACTION CARDS" (+ "(UNIT ABILITY)")
                num = next((t for t, k in zip(texts, ks) if k == "tnum" and t.isdigit()), None)
                title = " ".join(t for t, k in zip(texts, ks) if k in ("title", "tnum") and not t.isdigit())
                if num:
                    rec.append(["@", num, title])
                    continue
            if "hnum" in ks and "htitle" in ks:  # a sub-heading: "1.10 COSTS"
                n = next(t for t, k in zip(texts, ks) if k == "hnum")
                rec.append(["H", n, " ".join(t for t, k in zip(texts, ks) if k == "htitle")])
                continue
            if ks[0] == "rel":
                rest = " ".join(t for t, k in zip(texts, ks) if k == "body")
                rec.append(["R", "", rest])
                continue
            if ks[0] == "num":
                n = texts[0]
                rest = " ".join(t for t, k in zip(texts[1:], ks[1:]) if k in ("body", "label"))
                if re.fullmatch(r"\d+\.\d+", n):
                    rec.append(["P", n, rest])
                elif re.fullmatch(r"[a-z]", n):
                    rec.append(["S", n, rest])
                else:
                    rec.append(["T", "", rest])
                continue
            # a step label starts a line of its own inside the paragraph (¶)
            if ks[0] == "label":
                lab = " ".join(t for t, k in zip(texts, ks) if k == "label")
                rest = " ".join(t for t, k in zip(texts, ks) if k in ("body", "small"))
                body = "¶" + lab + (" " + rest if rest else "")
            else:
                body = " ".join(t for t, k in zip(texts, ks) if k in ("body", "label"))
            if not body:
                continue
            if rec and rec[-1][0] in ("P", "S", "T", "R"):
                prev = rec[-1][2]
                rec[-1][2] = prev + body if prev.endswith("-") or body.startswith("¶") else (prev + " " + body if prev else body)
            elif rec and rec[-1][0] in ("@", "H"):
                rec.append(["T", "", body.lstrip("¶")])
    # sub-headings: a numbered paragraph whose text is a short word in capitals ("1.10 COSTS")
    out = []
    for k, n, t in rec:
        t = re.sub(r"\s+", " ", t).strip().replace(" ¶", "¶").replace("¶ ", "¶")
        if t.startswith("¶"):
            t = t[1:]
        m = re.match(r"^([A-Z][A-Z\-’' ]{2,40}?)(?: (\d+\.\d+) (.*))?$", t) if k == "P" else None
        if m and k == "P" and (m.group(2) or t.isupper()):
            out.append(f"H {n}|{m.group(1).strip()}")
            if m.group(2):
                out.append(f"P {m.group(2)}|{m.group(3)}")
            continue
        if k == "@":
            out.append(f"@ {n}|{t}")
        elif k == "H":
            out.append(f"H {n}|{t}")
        elif k == "R":
            out.append(f"R|{t}")
        elif k == "T":
            if t:
                out.append(f"T|{t}")
        else:
            out.append(f"{k} {n}|{t}")
    out = setup_lines(pdf) + out + errata_faq_lines(pdf)
    with open(dst, "w") as f:
        f.write("\n".join(out) + "\n")
    print("topics:", sum(1 for l in out if l.startswith("@ ")), "lines:", len(out))


if __name__ == "__main__":
    main(sys.argv[1], sys.argv[2])
