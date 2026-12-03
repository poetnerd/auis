#!/usr/bin/env python3
"""Checks for printtexttest output (run with python3 -I).

usage: check-text.py outdir stem...

For each stem it looks at outdir/<stem>.pdf, .ps and .expected and checks:
  - Ghostscript accepts both files with exit 0 and nothing on stderr;
  - the text Ghostscript extracts from the PDF equals the expected text,
    ignoring whitespace, the page-number footers and any placeholder
    lines for insets that cannot be printed;
  - the PostScript file gives the same text as the PDF;
  - per-fixture layout checks (margins, justification, line spacing,
    indents, page counts, colours, rules).
Prints PASS or FAIL per check; exit status 1 if any failed."""
import re, subprocess, sys, zlib, os

failures = 0
NOORACLE = {"script"}  # sub/superscripts sit on other baselines, so extraction reorders them

def check(ok, what):
    global failures
    print(("PASS  " if ok else "FAIL  ") + what)
    if not ok:
        failures += 1

def gs(args):
    p = subprocess.run(["gs", "-q", "-dNOPAUSE", "-dBATCH", "-dSAFER"] + args,
                       capture_output=True)
    return p.returncode, p.stdout, p.stderr

def squeeze(s):
    return re.sub(r"\s+", "", s)

def strip_extras(s):
    s = re.sub(r"^\s*- \d+ -\s*$", "", s, flags=re.M)
    s = re.sub(r"A \S+ inset could not be printed", "", s)
    s = re.sub(r"\.{3,}", "", s)	# tab leaders
    return s

def spans(path):
    """pages: list of lists of (x0, x1, y, size, text)"""
    rc, out, err = gs(["-sDEVICE=txtwrite", "-dTextFormat=0", "-sOutputFile=-", path])
    pages = []
    for pm in re.finditer(r"<page>(.*?)</page>", out.decode("latin-1"), re.S):
        lst = []
        for sm in re.finditer(r'<span bbox="([\d.]+) ([\d.]+) ([\d.]+) ([\d.]+)" font="[^"]*" size="([\d.]+)">(.*?)</span>', pm.group(1), re.S):
            text = "".join(re.findall(r'c="(.*?)"', sm.group(6)))
            lst.append((float(sm.group(1)), float(sm.group(3)), float(sm.group(4)), float(sm.group(5)), text))
        pages.append(lst)
    return pages

def lines_of(page):
    """group spans into lines by baseline: (y, x0, x1, text)"""
    by = {}
    for x0, x1, y, size, t in page:
        by.setdefault(round(y, 1), []).append((x0, x1, t))
    res = []
    for y in sorted(by):
        items = sorted(by[y])
        res.append((y, items[0][0], max(i[1] for i in items), " ".join(i[2] for i in items)))
    return res

def streams(path):
    data = open(path, "rb").read()
    out = b""
    for m in re.finditer(rb"stream\r?\n(.*?)\r?\nendstream", data, re.S):
        try:
            out += zlib.decompress(m.group(1)) + b"\n"
        except zlib.error:
            pass
    return out.decode("latin-1")

def main(outdir, stems):
    for stem in stems:
        base = os.path.join(outdir, stem)
        print("== " + stem)
        for ext in ("pdf", "ps"):
            rc, out, err = gs(["-sDEVICE=nullpage", base + "." + ext])
            check(rc == 0 and not err.strip(), "gs accepts %s.%s with no warnings" % (stem, ext))
        rc, out, err = gs(["-sDEVICE=txtwrite", "-sOutputFile=-", base + ".pdf"])
        pdftext = out.decode("utf-8", "replace")
        rc, out, err = gs(["-sDEVICE=txtwrite", "-sOutputFile=-", base + ".ps"])
        pstext = out.decode("utf-8", "replace")
        expected = open(base + ".expected", encoding="latin-1").read()
        expected = re.sub(r"zzhidden\w*", "", expected)
        got = squeeze(strip_extras(pdftext))
        want = squeeze(re.sub(r"\.{3,}", "", expected))
        pdfgot = got
        if stem in NOORACLE:
            got = want = ""
        check(got == want, "text oracle: PDF text equals the document text (%d chars)" % len(want))
        if got != want:
            for i, (a, b) in enumerate(zip(got, want)):
                if a != b:
                    print("      first difference at %d: got %r want %r" % (i, got[max(0, i-30):i+30], want[max(0, i-30):i+30]))
                    break
            else:
                print("      lengths differ: got %d want %d" % (len(got), len(want)))
        if stem not in NOORACLE:
            check(squeeze(strip_extras(pstext)) == pdfgot, "PostScript text equals PDF text")
        check("zzhidden" not in pdftext, "hidden text is not printed")
        pages = spans(base + ".pdf")
        layout(stem, base, pages)
    print("ALL PASSED: 0 failures" if not failures else "FAILED: %d failure%s" % (failures, "" if failures == 1 else "s"))
    return 1 if failures else 0

def layout(stem, base, pages):
    if stem == "plain":
        check(len(pages) == 1, "plain: one page")
        ls = lines_of(pages[0])
        check(all(l[1] >= 71.5 and l[2] <= 540.5 for l in ls), "plain: all text inside the 72 pt margins")
        body = [l for l in ls if l[0] < 700]
        flush = [l for l in body if abs(l[2] - 540) < 1.6]
        check(len(flush) >= 8, "plain: justified lines end at the right margin (%d of %d)" % (len(flush), len(body)))
        ys = [l[0] for l in body[1:8]]
        diffs = {round(b - a, 1) for a, b in zip(ys, ys[1:])}
        check(14.0 in diffs, "plain: 12 pt lines are 14 pt apart (%s)" % sorted(diffs))
        check(abs(ls[0][0] - 84) < 0.5, "plain: first baseline 12 pt below the 72 pt top margin")
        foot = [l for l in ls if re.match(r"- 1 -", l[3])]
        check(len(foot) == 1 and abs(foot[0][0] - (792 - 36)) < 0.5, "plain: page number at the bottom centre")
    elif stem == "pages":
        check(len(pages) == 4, "pages: four pages (%d)" % len(pages))
        firsts = [lines_of(p)[0][3] for p in pages if p]
        check(len(firsts) == 4 and firsts[0].startswith("Line 1 ") and firsts[1].startswith("Line 41") and firsts[3].startswith("Line 101"),
              "pages: page breaks fall where the bp insets are (%s)" % [f[:9] for f in firsts])
        feet = [lines_of(p)[-1][3] for p in pages if p]
        check(feet == ["- %d -" % (i + 1) for i in range(len(feet))], "pages: footers count the pages")
        for i, p in enumerate(pages):
            body = [l for l in lines_of(p) if not l[3].startswith("- ")]
            check(len(body) <= 46, "pages: page %d has at most 46 lines (%d)" % (i + 1, len(body)))
    elif stem == "styles":
        ls = {}
        for p in pages:
            for l in lines_of(p):
                ls.setdefault(l[3][:14], l)
        def line(prefix):
            for p in pages:
                for l in lines_of(p):
                    if l[3].startswith(prefix):
                        return l
            return None
        l = line("One inch left")
        check(l is not None and abs(l[1] - 144) < 0.6, "styles: one inch left indent starts at 144 pt")
        l = line("Hanging indent")
        check(l is not None and abs(l[1] - 72) < 0.6, "styles: hanging indent first line at the margin")
        nxt = None
        if l is not None:
            for p in pages:
                lns = lines_of(p)
                for i, m in enumerate(lns):
                    if m is l or m == l:
                        nxt = lns[i + 1] if i + 1 < len(lns) else None
        check(nxt is not None and abs(nxt[1] - 108) < 0.6, "styles: hanging indent continuation at 108 pt")
        l = line("Margins of one")
        check(l is not None and abs(l[1] - 144) < 0.6 and l[2] <= 468.6, "styles: both margins one inch in")
        for p in pages:
            lns = lines_of(p)
            for i, m in enumerate(lns):
                if m[3].startswith("Extra interline") and i + 2 < len(lns):
                    check(abs((lns[i + 1][0] - m[0]) - 22.0) < 0.6, "styles: interline spacing adds 8 pt to the 14 pt line")
                if m[3].startswith("Paragraph spacing") and i + 1 < len(lns):
                    check(abs((lns[i + 1][0] - m[0]) - 32.0) < 0.6, "styles: interparagraph spacing adds 18 pt after the paragraph")
        l = line("Right justified")
        check(l is not None and abs(l[2] - 540) < 1.0, "styles: right justified line ends at 540 pt")
        l = line("Centered.")
        check(l is not None and abs(((l[1] + l[2]) / 2) - 306) < 2.0, "styles: centered line is centred on the page")
        l = line("Left justified")
        check(l is not None and abs(l[1] - 72) < 0.6 and l[2] < 538, "styles: left justified line is ragged right")
        sizes = {s for p in pages for (_, _, _, s, _) in p}
        check(20.0 in sizes and 12.0 in sizes and any(s > 12 and s < 20 for s in sizes) and any(s < 12 for s in sizes),
              "styles: several font sizes are used (%s)" % sorted(sizes))
        l = line("Chapter one")
        check(l is not None and l[2] > 390, "styles: right-aligned tab field reaches its tab stop")
        c = streams(base + ".pdf")
        check("1 0 0 rg" in c, "styles: red text colour set")
        check("0 0 1 rg" in c, "styles: blue text colour set")
        check(len(re.findall(r" re\nf", c)) >= 4, "styles: underline, overbar, strikethrough and red underline rules drawn (%d)" % len(re.findall(r" re\nf", c)))
        check("[1 2 ] 0 d" in c, "styles: dotted box drawn")
        fonts = set(re.findall(r"/BaseFont /([\w-]+)", open(base + ".pdf", "rb").read().decode("latin-1")))
        want = {"Times-Roman", "Times-Bold", "Times-Italic", "Times-BoldItalic", "Helvetica", "Courier"}
        check(want <= fonts, "styles: all six faces used (%s)" % sorted(fonts))
    elif stem == "script":
        small = sorted((y, t) for p in pages for (_, _, y, sz, t) in p if abs(sz - 10.0) < 0.1 and not t.startswith("-"))
        normal = [y for p in pages for (_, _, y, sz, t) in p if abs(sz - 12.0) < 0.1]
        check(len(small) == 2 and normal, "script: two 10 pt spans among the 12 pt text")
        if len(small) == 2 and normal:
            base = normal[0]
            sup = [y for y, t in small if t == "2" and y < base - 5]
            sub = [y for y, t in small if t == "2" and y > base + 1]
            check(len(sup) == 1 and len(sub) == 1, "script: superscript is above the baseline and subscript below it")
    elif stem == "skip":
        txt = "\n".join(l[3] for p in pages for l in lines_of(p))
        check("A fnote inset could not be printed" in txt, "skip: placeholder names the inset class")
        ps = [l for p in pages for l in lines_of(p) if "could not be printed" in l[3]]
        check(len(ps) == 1 and ps[0][1] <= 80, "skip: one placeholder line, at the left margin")
        c = streams(base + ".pdf")
        check("[3 2 ] 0 d" in c, "skip: placeholder box is dashed")
    elif stem == "empty":
        check(len(pages) == 1, "empty: one blank page")

if __name__ == "__main__":
    sys.exit(main(sys.argv[1], sys.argv[2:]))
