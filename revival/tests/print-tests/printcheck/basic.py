"""Plain text documents: margins, styles, pages, headers and footers, page-number round trip."""
import os, re
from .core import HERE, check, fixture_log, lines_of, page_streams, register, register_run, spans, squeeze, streams


def roundtrip(outdir):
    """page numbers survive a write and read; unnumbered breaks are written as before"""
    import importlib.machinery, importlib.util
    here = HERE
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

FURNITURE = {"hdrftr", "title"}  # running headers and footers sit at y = 36 and y = 756  # sub/superscripts sit on other baselines, so extraction reorders them

def basic_layout(stem, base, pages):
    if stem == "justify-double":
        # every line of a fully justified paragraph but its last reaches the right margin, whether
        # or not the next word was already read when the line filled up
        body = [l for pg in pages for l in lines_of(pg) if 80 < l[0] < 720]
        short = [l for l in body if abs(l[2] - 540) > 2.0]
        check(len(body) > 40, "justify-double: %d body lines" % len(body))
        check(len(short) <= 26, "justify-double: only the 24 last lines and the two headings stop short of the margin (%d did)" % len(short))
    elif stem == "plain":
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
    elif stem in ("skip", "skip-inline"):
        txt = "\n".join(l[3] for p in pages for l in lines_of(p))
        check("A noprint inset could not be printed" in txt, "%s: placeholder names the inset class" % stem)
        c = streams(base + ".pdf")
        check("[3 2 ] 0 d" in c, "%s: placeholder box is dashed" % stem)
        placeholders_inline(stem, base, pages, 1 if stem == "skip" else 2)
    elif stem == "pagenum":
        feet = [lines_of(p)[-1][3] for p in pages if p]
        check(feet == ["- 1 -", "- 2 -", "- 10 -", "- 1 -", "- 2 -"], "pagenum: footers follow the resets (%s)" % feet)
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

def placeholders_inline(stem, base, pages, n):
    """each noprint placeholder is an inline 120 x 40 box (as on the
    screen) on the line of the words around it, inside the column, with
    its message inside it; the skipped count is one per placeholder"""
    log = fixture_log(base)
    check(re.search(r"INFO  %s\.pdf: \d+ page\(s\), %d inset\(s\) not printed" % (re.escape(stem), n), log) is not None,
          "%s: %d inset(s) counted as not printed" % (stem, n))
    boxes = []
    for pg, s in enumerate(page_streams(base + ".pdf")):
        for m in re.finditer(r"\[3 2 \] 0 d\n([\d.]+) ([\d.]+) ([\d.]+) ([\d.]+) re\nS", s):
            x, y, w, h = (float(v) for v in m.groups())
            # the stroke is inset half a point: back to the box, top-down like spans()
            boxes.append((pg, x - 0.5, x + w + 0.5, 792 - (y + h + 0.5), 792 - (y - 0.5)))
    check(len(boxes) == n, "%s: %d dashed placeholder box(es) (%d)" % (stem, n, len(boxes)))
    for pg, x0, x1, top, bot in boxes:
        what = "%s: box at x %.1f-%.1f y %.1f-%.1f" % (stem, x0, x1, top, bot)
        check(abs(x1 - x0 - 120) < 1 and abs(bot - top - 40) < 1, what + " is the screen's 120 x 40")
        check(x0 >= 71.4 and x1 <= 540.6, what + " is inside the column")
        msg = [sp for sp in pages[pg] if "could not be printed" in sp[4] and top <= sp[2] <= bot and x0 - 1 <= sp[0]]
        check(len(msg) == 1 and msg[0][1] <= x1 + 1, what + " holds its message")
        # body words on the box's line: baseline 8 points above the box's bottom
        base_y = bot - 8
        nb = [sp for sp in pages[pg] if abs(sp[3] - 12.0) < 0.1 and abs(sp[2] - base_y) < 1.5
              and (sp[1] <= x0 + 0.5 or sp[0] >= x1 - 0.5)]
        check(any(sp[1] <= x0 + 0.5 for sp in nb) and any(sp[0] >= x1 - 0.5 for sp in nb),
              what + " has words on its baseline before and after it (%d)" % len(nb))


def furniture_got(base):
    pieces = [t for pg in spans(base + ".pdf") for x0, x1, y, size, t in pg if 40 < y < 750]
    return squeeze("".join(pieces))

register(FURNITURE, layout=lambda stem, base, pages: furniture(stem, pages), got=furniture_got)
register(["justify-double", "plain", "pages", "styles", "script", "skip", "skip-inline", "pagenum", "anchors", "fnote", "empty"],
         layout=basic_layout)
register(["script"], noracle=True)
register(["fnote", "figure"], lenient=True)
register_run("roundtrip", roundtrip)
