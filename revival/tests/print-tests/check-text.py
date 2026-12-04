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
NOORACLE = {"script"}
LENIENT = {"fnote", "figure"}  # documents with footnotes whose bodies are not in the main text
NOTES = {"notes", "notes-endnotes"}
FURNITURE = {"hdrftr", "title"}  # running headers and footers sit at y = 36 and y = 756  # sub/superscripts sit on other baselines, so extraction reorders them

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
        if stem == "roundtrip":
            roundtrip(outdir)
            continue
        if stem == "notes-open":
            rc, out, err = gs(["-sDEVICE=nullpage", base + ".pdf"])
            check(rc == 0 and not err.strip(), "gs accepts notes-open.pdf with no warnings")
            rc, out, err = gs(["-sDEVICE=txtwrite", "-sOutputFile=-", base + ".pdf"])
            t = squeeze(out.decode("utf-8", "replace"))
            check(t.count("openbodyonetwothree") == 1 and t.count("closedbodyfourfivesix") == 1,
                  "notes-open: both notes print once, the open one included")
            check("openrefandmorewordsafterit." in t, "notes-open: the open note's text is not printed inline")
            continue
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
        if stem in FURNITURE:
            pieces = [t for pg in spans(base + ".pdf") for x0, x1, y, size, t in pg if 40 < y < 750]
            got = squeeze("".join(pieces))
        if stem in NOTES:
            # main text only: no note bodies, marks (smaller than 10 pt), heading or footers
            pieces = []
            for pg in spans(base + ".pdf"):
                for x0, x1, y, size, t in pg:
                    if size < 10 or size > 12.5 or re.match(r"^\s*- \d+ -\s*$", t):
                        continue
                    pieces.append(t)
            got = re.sub(r"n\d+w\d+", "", squeeze("".join(pieces)))
        pdfgot = squeeze(strip_extras(pdftext))
        if stem in NOORACLE:
            got = want = ""
        if stem in LENIENT:
            it = iter(got)
            ok = all(c in it for c in want)
            check(ok, "text oracle: the document text is in the PDF in order, notes interleaved (%d chars of %d)" % (len(want), len(got)))
            check(len(got) - len(want) < 4000, "text oracle: the extra text (notes and marks) is %d chars" % (len(got) - len(want)))
            got = want
        else:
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


def roundtrip(outdir):
    """page numbers survive a write and read; unnumbered breaks are written as before"""
    import importlib.machinery, importlib.util
    here = os.path.dirname(os.path.abspath(__file__))
    loader = importlib.machinery.SourceFileLoader("normalize_ez", os.path.join(here, "normalize-ez"))
    spec = importlib.util.spec_from_loader("normalize_ez", loader)
    norm = importlib.util.module_from_spec(spec)
    loader.exec_module(norm)
    def rd(name):
        return open(os.path.join(outdir, name), encoding="latin-1").read()
    for stem in ("pagenum", "pages"):
        w1, w2 = rd(stem + "-w1.ez"), rd(stem + "-w2.ez")
        check(norm.normalize(w1) == norm.normalize(w2), "roundtrip: %s written, read and written again gives the same document" % stem)
    w1 = rd("pagenum-w1.ez")
    check(len(re.findall(r"\\begindata\{bp,\d+\}\nVersion 2\ny (-?\d+)\n\\enddata\{bp,\d+\}\n", w1)) == 2, "roundtrip: the two numbered breaks keep a Version 2 body")
    check(re.findall(r"Version 2\ny (-?\d+)\n", w1) == ["10", "1"], "roundtrip: the numbers are 10 and 1 (%s)" % re.findall(r"Version 2\ny (-?\d+)\n", w1))
    check(len(re.findall(r"\\begindata\{bp,\d+\}\n\\enddata\{bp,\d+\}\n", w1)) == 2, "roundtrip: the two unnumbered breaks are written with no body")
    golden = open(os.path.join(here, "golden", "pages.written"), encoding="latin-1").read()
    check(norm.normalize(rd("pages-w1.ez")) == golden, "roundtrip: pages.ez is written exactly as before page numbers existed (golden file)")

def notes_layout(stem, base, pages):
    """footnote and endnote placement, from the span boxes (y from the top)"""
    endmode = stem.endswith("endnotes")
    c = streams(base + ".pdf")
    where = {}		# token -> page index
    refpage = {}
    order = []
    maxy = 0
    for pi, pg in enumerate(pages):
        for x0, x1, y, size, t in pg:
            if re.match(r"^\s*- \d+ -\s*$", t):
                continue
            maxy = max(maxy, y)
            for m in re.finditer(r"(n\d+w\d+)", re.sub(r"\s+", " ", t)):
                where.setdefault(m.group(1), pi)
                order.append((pi, m.group(1)))
            m = re.search(r"ref(\d)", t)
            if m and size >= 10:
                refpage[int(m.group(1))] = pi
    check(maxy <= 720.5, "%s: all text and notes stay above the 72 pt bottom margin (lowest baseline %.1f)" % (stem, maxy))
    got = [t for _, t in order]
    first = {}
    for tok in got:
        m = re.match(r"n(\d+)w(\d+)", tok)
        first.setdefault(int(m.group(1)), []).append(int(m.group(2)))
    check(sorted(first) == [1, 2, 3, 4, 5], "%s: every note prints (%s)" % (stem, sorted(first)))
    for k, n in ((1, 12), (2, 42), (3, 15), (4, 800), (5, 10)):
        check(first.get(k) == list(range(1, n + 1)), "%s: note %d has its %d words once each, in order" % (stem, k, n))
    pg_of = lambda k, w: where.get("n%dw%d" % (k, w))
    nrules = len(re.findall(r" 1 re\nf", c))
    if not endmode:
        for k in (1, 2, 3, 5):
            check(pg_of(k, 1) == refpage.get(k), "%s: note %d starts on the page of its reference (page %s)" % (stem, k, refpage.get(k, 0) + 1))
        check(pg_of(4, 1) == refpage.get(4), "%s: long note starts on the page of its reference" % stem)
        check(pg_of(4, 800) is not None and pg_of(4, 800) > pg_of(4, 1), "%s: the long note continues on a later page (pages %d to %d)" % (stem, pg_of(4, 1) + 1, pg_of(4, 800) + 1))
        # body text stays above the notes on the page holding the long note's start
        pi = pg_of(4, 1)
        body = [y for x0, x1, y, size, t in pages[pi] if "Paragraph" in t]
        notes = [y for x0, x1, y, size, t in pages[pi] if re.search(r"n4w", t)]
        check(len(body) >= 3 and body and notes and max(body) < min(notes), "%s: the page with the long note keeps %d lines of body text above it" % (stem, len(body)))
        check(nrules >= 4, "%s: a separator rule above the notes (%d thin rules)" % (stem, nrules))
    else:
        lastbody = max(i for i, pg in enumerate(pages) if any("Paragraph" in t for _, _, _, _, t in pg))
        check(all(pg_of(k, 1) > lastbody for k in (1, 2, 3, 4, 5)), "%s: every note comes after the last page of text (page %d)" % (stem, lastbody + 1))
        notes_text = " ".join(t for _, _, _, _, t in pages[lastbody + 1])
        check("Notes" in notes_text, "%s: the first page of notes has a Notes heading" % stem)
        hd = [(size, y) for x0, x1, y, size, t in pages[lastbody + 1] if t.strip() == "Notes"]
        check(len(hd) == 1 and abs(hd[0][0] - 14.0) < 0.1, "%s: the heading is 14 pt" % stem)
        check(all("Notes" not in "".join(t for _, _, _, _, t in pg) for pg in pages[lastbody + 2:]), "%s: the heading appears once" % stem)

def furniture(stem, pages):
    """running headers and footers: text at baselines 36 (header) and 756 (footer)"""
    import time
    epoch = int(os.environ.get("SOURCE_DATE_EPOCH", "0")) if os.environ.get("SOURCE_DATE_EPOCH") else None
    date = None
    if epoch is not None:
        tm = time.gmtime(epoch)
        date = "%s %d, %d" % (time.strftime("%B", tm), tm.tm_mday, tm.tm_year)
    def band(page, y):
        return [(x0, x1, t) for x0, x1, yy, size, t in page if abs(yy - y) < 1.0]
    def text(page, y):
        return squeeze("".join(t for _, _, t in sorted(band(page, y))))
    heads = [text(p, 36) for p in pages]
    foots = [text(p, 756) for p in pages]
    if stem == "hdrftr":
        check(len(pages) == 4, "hdrftr: four pages")
        check(heads[0] == "" and foots[0] == "", "hdrftr: page 1 has no header, and no footer or page number (the footer object is on page 2)")
        d = squeeze(date) if date else None
        want_h = ["", "Header2Report" + d, "Header3Report" + d, "Header4SectionB" + d]
        want_f = ["", "2023Page2oftext" + d, "2023Page3oftext" + d, "Cost$5Page4oftext"]
        for i in range(1, 4):
            check(heads[i] == want_h[i], "hdrftr: page %d header is %r (got %r)" % (i + 1, want_h[i], heads[i]))
            check(foots[i] == want_f[i], "hdrftr: page %d footer is %r (got %r)" % (i + 1, want_f[i], foots[i]))
        left = band(pages[1], 36)
        check(abs(min(b[0] for b in left) - 72) < 0.6 and abs(max(b[1] for b in left) - 540) < 1.0, "hdrftr: header runs from the left margin to the right margin")
        sizes = {sz for p in pages for x0, x1, yy, sz, t in p if abs(yy - 36) < 1 or abs(yy - 756) < 1}
        check(sizes == {10.0}, "hdrftr: headers and footers are 10 pt (%s)" % sorted(sizes))
    else:
        check(len(pages) == 4, "title: four pages")
        check(heads[0] == "" and foots[0] == "", "title: the title page has no header, no footer and no page number")
        check(foots[1] == "Page2", "title: page 2 has the footer (%r)" % foots[1])
        check(heads[1] == "", "title: page 2 has no header (a header starts on the page after its object)")
        check(heads[2] == "Runninghead" and foots[2] == "Page3", "title: page 3 has header and footer (%r, %r)" % (heads[2], foots[2]))
        check(heads[3] == "Runninghead" and foots[3] == "Page4", "title: page 4 has header and footer")
        check(not any(re.match(r"^- \d+ -$", f) for f in foots), "title: no default page number anywhere")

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
        check("A eq inset could not be printed" in txt, "skip: placeholder names the inset class")
        ps = [l for p in pages for l in lines_of(p) if "could not be printed" in l[3]]
        check(len(ps) == 1 and ps[0][1] <= 80, "skip: one placeholder line, at the left margin")
        c = streams(base + ".pdf")
        check("[3 2 ] 0 d" in c, "skip: placeholder box is dashed")
    elif stem == "pagenum":
        feet = [lines_of(p)[-1][3] for p in pages if p]
        check(feet == ["- 1 -", "- 2 -", "- 10 -", "- 1 -", "- 2 -"], "pagenum: footers follow the resets (%s)" % feet)
    elif stem in ("hdrftr", "title"):
        furniture(stem, pages)
    elif stem in NOTES:
        notes_layout(stem, base, pages)
    elif stem == "anchors":
        txt = "\n".join(l[3] for p in pages for l in lines_of(p))
        check("could not be printed" not in txt, "anchors: no placeholder for text tags and references")
        check("Before the tag." in txt and "After the anchors." in txt, "anchors: surrounding text prints")
        check(squeeze(txt).count("Awordthenthereferenceandtheendofthesentence.") == 1, "anchors: they take no room and print nothing")
    elif stem == "fnote":
        txt = " ".join(l[3] for p in pages for l in lines_of(p))
        check("This is a footnote." in txt and "You can open and close footnotes as many times as you want." in txt, "fnote: the notes print")
        check("Like this." in txt, "fnote: the third note prints")
        check(len(pages) >= 3, "fnote: several pages (%d)" % len(pages))
    elif stem == "empty":
        check(len(pages) == 1, "empty: one blank page")

if __name__ == "__main__":
    sys.exit(main(sys.argv[1], sys.argv[2:]))
