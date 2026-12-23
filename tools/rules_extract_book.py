#!/usr/bin/env python3
"""A rulebook's text for the Rules Reference (0.91.51): the Thunder's Edge and Twilight's Fall rulebooks.

    python3 -I tools/rules_extract_book.py BOOK.pdf FIRST LAST PREFIX OUT.txt [SKIP_TOPICS]

Pages FIRST..LAST (1-based). Each big heading (Slider 16-24, not a page number) starts a topic "@ PREFIXn|TITLE"; Slider 12-15
and 10.5-11.5 are sub-headings "H|..."; paragraphs "T|..." (a "✦" bullet starts its own, written "• "); Slider ~9 step labels
start a paragraph too. Two columns, split at x = 306. SKIP_TOPICS: comma-separated titles to leave out (the components list,
boxes that only point elsewhere). Same line format as docs/rules/lrr20.txt, read by tools/gen_rules.py. The PDFs stay out of git.
"""
import re
import sys

import pdfplumber

COL = 306


def kind(w):
    f, s = w["fontname"].split("+")[-1], w["size"]
    t = w["text"]
    if f.startswith("ZapfDingbats"):
        return "bullet"
    if f.startswith("Slider") or f.startswith("Lazaxian"):
        if s >= 25:
            return "h1"
        if s >= 15.5:
            return None if t.isdigit() else "h2"
        if s >= 12:
            return "h3"
        if s >= 10.4:
            return "h4"
        if s >= 8.4:
            return "label"
        return None
    if "Times" in f and 9.4 <= s <= 11.6:
        return "body"
    if f.startswith("MyriadPro-Semibold") and abs(s - 10.0) < 0.2:
        return "body"
    return None


def lines_of(page):
    ws = []
    for w in page.extract_words(extra_attrs=["fontname", "size"], keep_blank_chars=False):
        k = kind(w)
        if k:
            w["k"] = k
            ws.append(w)
    out = []
    for col in (0, 1):
        cw = sorted([w for w in ws if (w["x0"] < COL) == (col == 0)], key=lambda w: ((w["top"] + w["bottom"]) / 2, w["x0"]))
        line = []
        for w in cw:
            mid = (w["top"] + w["bottom"]) / 2
            if line and abs(mid - (line[0]["top"] + line[0]["bottom"]) / 2) > 3.5:
                out.append(sorted(line, key=lambda q: q["x0"]))
                line = []
            line.append(w)
        if line:
            out.append(sorted(line, key=lambda q: q["x0"]))
    return out


def main(src, first, last, prefix, dst, skip=""):
    skip_titles = {s.strip().upper() for s in skip.split(",") if s.strip()}
    pdf = pdfplumber.open(src)
    rec = []  # [kind, text, top, bottom, x0]
    for pn in range(first - 1, last):
        prev_bottom = None
        prev_col = None
        for line in lines_of(pdf.pages[pn]):
            ks = [w["k"] for w in line]
            text = " ".join(w["text"] for w in line)
            top, bottom, x0 = min(w["top"] for w in line), max(w["bottom"] for w in line), line[0]["x0"]
            col = 0 if x0 < COL else 1
            heads = [k for k in ks if k in ("h1", "h2", "h3", "h4")]
            if heads and len(heads) >= len(ks) / 2:
                k = min(heads, key=["h1", "h2", "h3", "h4"].index)
                # a heading over two lines ("THUNDER'S EDGE" / "EXPEDITION")
                if rec and rec[-1][0] == k and prev_col == col and prev_bottom is not None and top - prev_bottom < 6:
                    rec[-1][1] += " " + text
                else:
                    rec.append([k, text])
            elif ks[0] == "bullet":
                rec.append(["T", "\u2022 " + " ".join(w["text"] for w in line[1:])])
            elif ks[0] == "label":
                lab = " ".join(w["text"] for w in line if w["k"] == "label")
                rest = " ".join(w["text"] for w in line if w["k"] == "body")
                rec.append(["T", lab + (" " + rest if rest else "")])
            else:
                gap = top - prev_bottom if prev_bottom is not None and prev_col == col else 99
                if rec and rec[-1][0] == "T" and gap < 5.5:
                    p = rec[-1][1]
                    rec[-1][1] = p + text if p.endswith("-") and not p.endswith(" -") else p + " " + text
                else:
                    rec.append(["T", text])
            prev_bottom, prev_col = bottom, col
    out = []
    n = 0
    section = ""
    skipping = False
    for k, t in rec:
        t = re.sub(r"\s+", " ", t).strip()
        if k == "h1":
            section = t
            continue
        if k == "h2":
            skipping = t.upper() in skip_titles
            if skipping:
                continue
            n += 1
            out.append(f"@ {prefix}{n}|{t}")
            continue
        if skipping:
            continue
        if not out:  # text before the first heading: the section's own topic
            n += 1
            out.append(f"@ {prefix}{n}|{section or 'OVERVIEW'}")
        if k in ("h3", "h4"):
            out.append(f"H|{t}")
        else:
            out.append(f"T|{t}")
    with open(dst, "w", encoding="utf-8") as f:
        f.write("\n".join(out) + "\n")
    print("topics:", n, "lines:", len(out), "->", dst)


if __name__ == "__main__":
    main(sys.argv[1], int(sys.argv[2]), int(sys.argv[3]), sys.argv[4], sys.argv[5], sys.argv[6] if len(sys.argv) > 6 else "")
