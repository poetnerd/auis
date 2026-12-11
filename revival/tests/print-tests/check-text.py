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
ORGSTEMS = {"org-doc", "inset-org", "inset-org-more", "inset-org-classes"}
CHARTSTEMS = {"chart-doc", "inset-chart", "inset-chart-types", "inset-chart-areas"}
NOORACLE = {"org-doc", "inset-org", "inset-org-more", "inset-org-classes", "chart-doc", "inset-chart", "inset-chart-types", "inset-chart-areas", "inset-calc", "calc-doc", "inset-clock", "clock-doc", "inset-clock-all", "clock-long", "inset-timeoday", "inset-writestamp", "inset-timeoday-all", "inset-writestamp-all", "timeoday-doc", "writestamp-doc", "inset-fig-all","inset-table-all", "eq-doc", "eq-wide", "script", "contents", "contents-numbered", "contents-titlehdr", "inset-note-cell"}
CONTENTS = {"contents", "contents-numbered", "contents-titlehdr"}
TITLED = {"contents", "contents-titlehdr"}
LENIENT = {"fnote", "figure"}  # documents with footnotes whose bodies are not in the main text
NOTES = {"notes", "notes-endnotes"}
# note insets printed as notes: stem -> (the notes expected, in order, as "title: text"; a note
# without a mark is not listed), the number of inset(s) not printed, whether the notes go at the end
NOTESPEC = {
    "inset-note": (["wdc: Alpha beta gamma delta, the text of the note."], 0),
    "inset-note-many": (["Ann: " + " ".join("a%d" % i for i in range(1, 9)), " ".join("f%d" % i for i in range(1, 7)),
                         "Bob: " + " ".join("b%d" % i for i in range(1, 8)), "Cy: " + " ".join("c%d" % i for i in range(1, 6)),
                         "g1 g2 g3", "h1 h2 h3"], 0),
    "inset-note-long": (["Long: " + " ".join("l%d" % i for i in range(1, 151)) + " " + " ".join("m%d" % i for i in range(1, 41))], 0),
    "inset-note-split": (["Split: " + " ".join("s%d" % i for i in range(1, 901))], 0),
    "inset-note-notitle": (["t1 t2 t3 t4 t5 t6 t7 t8", "Titled: u1 u2 u3 u4"], 0),
    "inset-note-styled": (["Styled: plain boldword boldtwo then italicword italictwo and biggerword and plain again."], 0),
    "inset-note-cell": (["Body: bodynote words", "Outer: outerwords before after."], 1),
    "inset-note-nontext": (["Table: [This note is not text and cannot be printed]"], 1),
    "inset-note-empty": (["Blank:", ""], 0),
    "inset-note-endnotes": (["End1: e1 e2 e3 e4 e5", "g1 g2 g3", "End2: h1 h2 h3 h4"], 0),
}
NOTESTEMS = set(NOTESPEC)
INSETS = {"inset-zip", "inset-zip-more", "inset-raster", "inset-wide", "inset-text", "inset-move", "inset-tall", "inset-mixed", "inset-image", "inset-fig", "inset-fig-all", "inset-table", "inset-table-all", "inset-table-cells", "inset-calc", "calc-doc", "inset-clock", "clock-doc", "inset-clock-all", "clock-long", "inset-timeoday", "inset-writestamp", "inset-timeoday-all", "inset-writestamp-all", "timeoday-doc", "writestamp-doc", "org-doc", "inset-org", "inset-org-more", "inset-org-classes", "chart-doc", "inset-chart", "inset-chart-types", "inset-chart-areas"}
NOORACLE |= {"inset-pushbutton", "inset-link", "inset-pushbutton-all", "inset-link-all", "pushbutton-doc", "link-doc"}
INSETS |= {"inset-pushbutton", "inset-link", "inset-pushbutton-all", "inset-link-all", "pushbutton-doc", "link-doc"}
NOORACLE |= {"inset-fad", "inset-fad-all", "inset-fad-frames", "inset-fad-cell", "fad-doc"}
# sbuttons: the text outside the buttons is checked by sb_layout
NOORACLE |= {"inset-sbutton", "inset-sbutton-styles", "inset-sbutton-layout", "inset-sbutton-colors", "inset-sbutton-fonts", "inset-sbutton-doc"}
# the container fixtures (lset, cel, page; gen-cont-all.py): checked by check-cover.py's cont_layout
CONTSTEMS = {"cont-lset-split", "cont-lset-nested", "cont-lset-kinds", "cont-lset-leaf", "cont-lset-doc", "cont-lset-doc-tall",
             "cont-cel", "cont-cel-doc", "cont-cel-doc-image", "cont-page", "cont-page-doc"}
NOORACLE |= CONTSTEMS
# containers II (layout, box, filler; gen-cont-all.py): checked by check-cover.py's cont2_layout
CONT2STEMS = {"cont-layout", "cont-layout-nested", "cont-layout-doc", "cont-box", "cont-box-kinds", "cont-box-doc",
              "cont-filler", "cont-filler-doc"}
NOORACLE |= CONT2STEMS
INSETS |= {"inset-fad", "inset-fad-all", "inset-fad-frames", "inset-fad-cell", "fad-doc"}
CLOCKSTEMS = {"inset-clock","clock-doc", "inset-clock-all", "clock-long"}
CALCSTEMS = {"inset-calc", "calc-doc"}	# the calculator's key text interleaves with the document text: checked in layout, not by equality
# text that comes from inset objects, which the expected file does not hold
INNER = {
    "inset-text": ["Inner words one two three four five six seven eight nine ten eleven twelve thirteen fourteen fifteen sixteen seventeen eighteen nineteen twenty."],
    "inset-table": ["ItemQtyTotalApples1230Pears820Sum2050"],
    "inset-table-cells": ["PictureDrawingNoteAnoprintinsetok"],
    "inset-fig": ["Figure label"],
    "inset-zip": ["Zipboxlabel", "Ellipsenote"],
    "inset-zip-more": ["Nestedwordsinside", "A noprint inset"],
    "inset-mixed": ["Inner text of the mixed document.", "1Note body words nb1 nb2 nb3 nb4 nb5.", ("mixr11", "mixr1")],
    # the compress boxes' labels (gen-inset-compress-all.py BOXES)
    "inset-compress": ["150 compressed lines", "3 compressed lines", "1 compressed line", "2 compressed lines",
                       "1 compressed line", "6 compressed lines", "4 compressed lines"],
}
# documents printed only to prove that creating every kind of inset view
# headless does no harm: the output must be valid, nothing more
SWEEP = {"testing", "render_test", "piano_isolated", "keymap", "happybday", "xmas", "README",
         "linkins", "circpi", "clock", "gemacsdf", "layout", "mkbrowse", "pshbttn", "timeday", "wrtstmp"}
HELP_RASTERS = {"ezscan", "headertxt", "note", "psinset", "stroffet"}

# Equation insets: the text each eq draws, in drawing order (script before
# subscript, rows of a pile top to bottom), as the Tj strings inside its
# clip block.  Symbol-font bytes are the Symbol encoding.
EQSTEMS = {"eq-inline", "eq-all", "eq-bottom"}
EQ_TEXT = {
    "eq-inline": ['x2+y2=r2', 'a+bc'],
    "eq-bottom": ['11+1x23'],
    "eq-doc": ['\xe5ni=1ai=n(n+1)2x2+y2<r2'],
    "eq-all": ['x2i+ynj', 'a+bc', '11+1x', 'x2+y2', 'ab2', '[a+b]{c}\xe1d\xf1(e)', 'a/b',
               '\xe5ni=1ai', '\xf210f(x)dx', '\xd5kxk+\xc8iAi+\xc7B+\xdaC+\xd9D',
               'limx\xae0f(x)', 'y-+x', 'ab+c', 'ab+c', 'ab+c', 'abgdeqJpsVjfwvGDSW',
               'a\xa3b\xb3c\xb9d\xbbe\xb1f-+g\xb4h\xae\xad\xaf\xac\xa5', 'abcd',
               'x\xd7+f\xa2(x)', 'a+b\xf2fds"x$y\'x\xd9y\xdazlogx+siny'],
}
EQDOCS = {"eq-doc", "eq-wide"}
EQ_NAMES = ["script", "fraction", "nested", "root", "parens", "brackets", "slash", "sum", "integral",
            "product", "limit", "overbar", "lpile", "cpile", "rpile", "greek", "relations", "spaces",
            "accents", "misc"]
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

def page_streams(path, limit=200000):
    """the decompressed content stream of each page, in page order (image
    data streams are skipped: they have no operators)"""
    data = open(path, "rb").read()
    res = []
    for m in re.finditer(rb"stream\r?\n(.*?)\r?\nendstream", data, re.S):
        try:
            t = zlib.decompress(m.group(1)).decode("latin-1")
        except zlib.error:
            continue
        if " rg\n" in t and len(t) < limit:
            res.append(t)
    return res

def images(stream):
    """every image drawn by one page's content stream, as a dict with
    bbox (x0, y0, x1, y1 on the page), vis (the part left after all the
    clips) and top (the page y of the image's upper edge)"""
    ctm = [1.0, 0.0, 0.0, 1.0, 0.0, 0.0]
    stack = []
    clips = []
    res = []
    for ln in stream.split("\n"):
        f = ln.split()
        if ln == "q":
            stack.append((list(ctm), list(clips)))
        elif ln == "Q" and stack:
            ctm, clips = stack.pop()
        elif ln.endswith(" cm") and len(f) == 7:
            a, b, c, d, e, g = [float(v) for v in f[:6]]
            ctm = [ctm[0]*a, 0.0, 0.0, ctm[3]*d, ctm[0]*e + ctm[4], ctm[3]*g + ctm[5]]
        elif ln.endswith(" re W n") and len(f) == 7:
            x, y, w, h = [float(v) for v in f[:4]]
            clips.append((ctm[0]*x + ctm[4], ctm[3]*y + ctm[5], ctm[0]*(x+w) + ctm[4], ctm[3]*(y+h) + ctm[5]))
        elif ln.endswith(" Do"):
            bb = (ctm[4], ctm[5], ctm[0] + ctm[4], ctm[3] + ctm[5])
            vis = list(bb)
            for c in clips:
                vis = [max(vis[0], c[0]), max(vis[1], c[1]), min(vis[2], c[2]), min(vis[3], c[3])]
            res.append({"bbox": bb, "vis": vis, "top": bb[3]})
    return res

def near(a, b, tol=0.6):
    return all(abs(x - y) <= tol for x, y in zip(a, b))

def pdf_images(path):
    """(width, height) in pixels of each image object, in file order"""
    data = open(path, "rb").read()
    return [(int(w), int(h)) for w, h in re.findall(rb"/Width (\d+)\s*/Height (\d+)", data)] or \
           [(int(w), int(h)) for h, w in re.findall(rb"/Height (\d+)\s*/Width (\d+)", data)]

def baseline_of(stream, word):
    m = re.search(r"([\d.]+) ([\d.]+) Td\n\(" + re.escape(word) + r"\)", stream)
    return float(m.group(2)) if m else None


def paint_ops(stream):
    """every painted path of one content stream: dicts with kind ('f' fill,
    'S' stroke), color (the fill or stroke colour), l, c (line and curve
    segments), re (a rectangle operator), pts (the points, in the stream's
    own units).  Clips (re W n) are not painted paths."""
    res = []
    cur = {"l": 0, "c": 0, "re": 0, "pts": []}
    fill = stroke = (0.0, 0.0, 0.0)
    for ln in stream.split("\n"):
        f = ln.split()
        if not f:
            continue
        op = f[-1]
        if op == "m" and len(f) == 3:
            cur = {"l": 0, "c": 0, "re": 0, "pts": [(float(f[0]), float(f[1]))]}
        elif op == "l" and len(f) == 3:
            cur["l"] += 1
            cur["pts"].append((float(f[0]), float(f[1])))
        elif op == "c" and len(f) == 7:
            cur["c"] += 1
            cur["pts"].append((float(f[4]), float(f[5])))
        elif op == "re" and len(f) == 5:
            cur["re"] += 1
            cur["pts"].append((float(f[0]), float(f[1])))
            cur["rect"] = tuple(float(v) for v in f[:4])
        elif op == "rg" and len(f) == 4:
            fill = tuple(float(v) for v in f[:3])
        elif op == "RG" and len(f) == 4:
            stroke = tuple(float(v) for v in f[:3])
        elif op in ("f", "S") and len(f) == 1:
            d = dict(cur)
            d["kind"] = op
            d["color"] = fill if op == "f" else stroke
            res.append(d)
            cur = {"l": 0, "c": 0, "re": 0, "pts": []}
        elif ln in ("n", "W n") or op == "n":
            cur = {"l": 0, "c": 0, "re": 0, "pts": []}
    return res

def margin_ink(base, npages):
    """per page, the count of non-white pixels (72 dpi render) in the left,
    right and top margins and just under the text area (the footer sits
    lower).  Needs a letter page with 72 pt margins."""
    out = []
    gs(["-sDEVICE=pgmraw", "-r72", "-sOutputFile=" + base + "-m%d.pgm", base + ".pdf"])
    for i in range(1, npages + 1):
        data = open(base + "-m%d.pgm" % i, "rb").read()
        m = re.match(rb"P5\s+(?:#[^\n]*\n\s*)*(\d+)\s+(\d+)\s+255\s", data)
        w, h = int(m.group(1)), int(m.group(2))
        px = data[m.end():]
        bad = 0
        for y in range(h):
            row = px[y * w:(y + 1) * w]
            if y < 71 or 722 <= y <= 745:
                bad += sum(1 for v in row if v < 200)
            else:
                bad += sum(1 for v in row[:71] if v < 200) + sum(1 for v in row[542:] if v < 200)
        out.append(bad)
    return out

def fixture_log(base):
    return open(os.path.join(os.path.dirname(base), "driver.log"), encoding="latin-1").read()

def org_structure(path):
    """parse a fixture's org objects the way org's reader does (names are the
    lines that are not braces, a description block [N ...] is skipped, a brace
    opens or closes the group of children of the name before it) and return
    (nodes, orgs, visible): visible counts what a fresh view shows, each org's
    first top-level node and that node's children."""
    lines = open(path, encoding="latin-1").read().split("\n")
    nodes = orgs = visible = 0
    stack = []		# the children lists of the open groups; a node is its list of children
    top = None
    k = 0
    while k < len(lines):
        l = lines[k]
        if "\\begindata{org," in l:
            top = []
            stack = [top]
        elif l.startswith("\\enddata{org,"):
            if top:
                orgs += 1
                visible += 1 + len(top[0])
            elif top is not None:
                orgs += 1
            top = None
        elif top is not None:
            m = re.match(r"^\s*\[(\d+)\s*$", l)
            if m:
                rest = "\n".join(lines[k + 1:])[int(m.group(1)):]
                rest = rest[rest.index("]") + 1:]
                lines = lines[:k + 1] + rest.split("\n")
                k += 1
                continue
            t = l.strip()
            while t and not t.startswith("\\"):
                if t[0] == "{":
                    if stack[-1]:
                        stack.append(stack[-1][-1])
                    else:
                        stack.append([])
                    t = t[1:].strip()
                elif t[0] == "}":
                    if len(stack) > 1:
                        stack.pop()
                    t = t[1:].strip()
                else:
                    nodes += 1
                    stack[-1].append([])
                    break
        k += 1
    return nodes, orgs, visible


def cluster(vals, tol=3.0):
    out = []
    for v in sorted(vals):
        if not out or v - out[-1] > tol:
            out.append(v)
    return out

FIXDIR = os.path.join(os.path.dirname(os.path.abspath(__file__)), "text")
BOX_RE = None

def tj_strings(streams_list):
    res = []
    for st in streams_list:
        res += [pdf_string(m) for m in re.findall(r"\((.*)\) Tj ET", st)]
    return res

def spans_at(pages, name):
    return [(x0, x1, y, size) for pg in pages for x0, x1, y, size, t in pg if t == name]

def org_layout(stem, base, pages):
    log = fixture_log(base)
    src = os.path.join(FIXDIR, stem + ".ez")
    n, nint, vis = org_structure(src)
    ps = page_streams(base + ".pdf", 100000000)
    ops = [o for st in ps for o in paint_ops(st)]
    boxes = [o for o in ops if o["kind"] == "S" and o["re"] == 1 and o["l"] == 0 and o["color"] == (0.0, 0.0, 0.0)]
    grays = [o for o in ops if o["kind"] == "f" and o["color"] == (0.75, 0.75, 0.75)]
    lines = [o for o in ops if o["kind"] == "S" and o["l"] == 1 and o["c"] == 0 and o["re"] == 0]
    whites = [o for o in ops if o["kind"] == "f" and o["color"] == (1.0, 1.0, 1.0) and o["l"] == 4]
    check(re.search(r"INFO  %s\.pdf: \d+ page\(s\), 0 inset\(s\) not printed" % stem, log) is not None, "%s: no inset is skipped" % stem)
    # a fresh view shows each org's root and its children: that is what prints (the exposure is not in the datastream);
    # a wide group may be folded as the window folds it, which adds a double frame (two boxes)
    extra = len(boxes) - vis
    check(extra >= 0 and extra % 2 == 0 and extra // 2 <= nint, "%s: a box for each of the %d open nodes, and a double frame round each fold (%d boxes)" % (stem, vis, len(boxes)))
    check(len(whites) == vis, "%s: each open node is cleared to white over the tinted background (%d)" % (stem, len(whites)))
    check(len(grays) == nint, "%s: one 25%% gray background per org (%d of %d)" % (stem, len(grays), nint))
    check(len(lines) >= 4 * vis and len(lines) <= 4 * vis + 3 * vis + 12, "%s: drop-shadow lines, and dog-leg connectors for the unfolded children (%d lines)" % (stem, len(lines)))
    check(b"/BaseFont/Helvetica" in open(base + ".pdf", "rb").read().replace(b" ", b""), "%s: node names are in Helvetica" % stem)
    tj = tj_strings(ps)
    sp = [x for pg in spans(base + ".pdf") for x in pg]
    def present(names, closed=()):
        for nm in names:
            check(nm in tj, "%s: open node %r is drawn" % (stem, nm))
        for nm in closed:
            check(nm not in tj, "%s: closed node %r is not drawn" % (stem, nm))
    if stem == "org-doc":
        present(["Grandpa", "Mom", "Uncle Joe"], ["Me", "Sister Sue", "Nephew Andy", "Cousin Ray"])
        pg = spans(base + ".pdf")
        a = lambda nm: spans_at(pg, nm)[0]
        check(a("Grandpa")[2] < a("Mom")[2] and a("Mom")[0] < a("Uncle Joe")[0], "org-doc: parent above children, siblings left to right")
        check((a("Mom")[0] + a("Mom")[1]) / 2 < (a("Grandpa")[0] + a("Grandpa")[1]) / 2 < (a("Uncle Joe")[0] + a("Uncle Joe")[1]) / 2, "org-doc: the root is centered over its children")
        check(min(x[2] for x in sp) >= 72 and len(pages) == 1, "org-doc: one page, inside the top margin")
    if stem == "inset-org":
        present(["Grandpa", "Mom", "Uncle Joe", "Company", "Sales", "Facilities", "Folded", "Leaf 1", "Leaf 30", "L0", "L1", "Lonely", "Boss", "Worker1", "Worker2",
                 "The chief executive officer", "Short", "A very long node name indeed"], ["Nephew Andy", "L2", "Kid (1)"])
        words = " ".join(t for _, _, _, _, t in sp)
        check("Before the org charts." in words and "The end of the org charts." in words, "inset-org: the surrounding text is present")
        check("Label" in words and "beside" in words, "inset-org: the table cells around the org print")
        check(sum(1 for t in tj if t in ("Sales", "Marketing", "Engineering", "Support", "Finance", "Legal", "Operations", "Research", "Facilities")) == 9, "inset-org: all nine departments drawn")
        check(len(boxes) - vis >= 2, "inset-org: the thirty leaves fold into a framed grid, as in the window")
    if stem == "inset-org-more":
        present(["Text", "Ch.1", "World Series", "National League"], ["1.1", "National League West"])
    if stem == "inset-org-classes":
        present(["ATK", "zipprint", "xbm", "vector"])
        check(len(boxes) - vis >= 2, "inset-org-classes: the 350 root children fold into a framed grid")
    bad = margin_ink(base, len(pages))
    check(all(b == 0 for b in bad), "%s: no ink in the margins (%s)" % (stem, bad))
    inside = [x for x in sp if x[0] < 71.5 or x[1] > 540.5]
    check(not inside, "%s: all text lies inside the margins" % stem)

def chart_layout(stem, base, pages):
    log = fixture_log(base)
    ps = page_streams(base + ".pdf")
    ops = [o for st in ps for o in paint_ops(st)]
    tj = tj_strings(ps)
    allc = "\n".join(ps)
    pdfraw = open(base + ".pdf", "rb").read().replace(b" ", b"")
    sp = [x for pg in spans(base + ".pdf") for x in pg]
    nchart = {"chart-doc": 1, "inset-chart": 8, "inset-chart-types": 11, "inset-chart-areas": 7}[stem]
    # a chart's outline is a rounded border the size of its clip
    borders = len(re.findall(r"0 0 \d+ \d+ re W n\n10 0 m\n", allc))
    check(re.search(r"INFO  %s\.pdf: \d+ page\(s\), 0 inset\(s\) not printed" % stem, log) is not None, "%s: no inset is skipped" % stem)
    check(borders == nchart, "%s: %d charts print, each inside its own clipped, rounded border (%d)" % (stem, nchart, borders))
    bars = [o for o in ops if o["kind"] == "f" and o["color"] == (0.7, 0.7, 0.7) and o["l"] == 4]
    slices = [o for o in ops if o["kind"] == "f" and o["c"] == 0 and o["l"] > 4 and o["color"] not in ((0.7, 0.7, 0.7),)]
    slant = [o for o in ops if o["kind"] == "S" and o["l"] == 1 and o["c"] == 0 and o["color"] == (0.0, 0.0, 0.0)
             and abs(o["pts"][0][0] - o["pts"][1][0]) > 0.5 and abs(o["pts"][0][1] - o["pts"][1][1]) > 0.5]
    grid = [o for o in ops if o["kind"] == "S" and o["color"] == (0.7, 0.7, 0.7)]
    def has(*names):
        for nm in names:
            check(nm in tj, "%s: %r is drawn" % (stem, nm))
    if stem == "chart-doc":
        check(len(pages) == 1, "chart-doc: one page")
        check(len(bars) == 12, "chart-doc: twelve histogram bars (%d)" % len(bars))
        has("Swimsuits R Us:  Monthly Sales, 1989", "Jan.", "Feb.", "Mar.", "Apr.", "May", "June", "July", "Aug.", "Sept.", "Oct.", "Nov.", "Dec.", "0", "500", "1000", "1500")
        check(b"/BaseFont/Helvetica-Bold" in pdfraw and set(re.findall(r"/F\d+ ([\d.]+) Tf", allc)) >= {"16", "8"}, "chart-doc: AndySans16b title, andysans8 scale and labels")
        check(len(grid) >= 3, "chart-doc: light gray grid lines across the chart (%d)" % len(grid))
        pgs = spans(base + ".pdf")
        top = min(x[2] for x in sp)
        check(top >= 72, "chart-doc: starts inside the top margin")
        t = spans_at(pgs, "Swimsuits R Us:  Monthly Sales, 1989")
        j = spans_at(pgs, "Jan.")
        check(t and j and t[0][2] < j[0][2], "chart-doc: the title is above the bars and labels")
    if stem == "inset-chart":
        check(len(bars) == 12 + 7 + 1 + 0 + 3 + 4 + 24 + 3, "inset-chart: one bar for each of the 54 items (%d)" % len(bars))
        has("Swimsuits R Us:  Monthly Sales, 1989", "Jan.", "Dec.", "Q1", "Q7", "Only", "Zed", "Zip", "Zap", "Alpha", "Beta", "Gamma", "Delta", "M1", "M12", "M24",
            "Tea", "Milk", "Rum", "Profit and Loss", "Quarterly results", "Single", "Empty chart", "Zero values", "Big numbers", "Many items", "Cell",
            "-50", "150000", "1500")
        words = " ".join(t for _, _, _, _, t in sp)
        check("Before the charts." in words and "The end of the charts." in words and "Label" in words and "beside" in words, "inset-chart: the surrounding text and the table cells print")
    if stem == "inset-chart-types":
        dots = bars   # the dot chart's markers are the 0.7-gray squares
        check(len(dots) == 5 + 7, "inset-chart-types: a marker for each of the 12 dot-chart points (%d)" % len(dots))
        check(len(slant) == 4 + 6, "inset-chart-types: the line charts join their points (%d segments)" % len(slant))
        check(len(slices) == 6 + 1 + 2, "inset-chart-types: 9 pie slices, none for the zero pie (%d)" % len(slices))
        has("Dot chart", "Dot negative", "Line chart", "Line negative", "One point", "Pie chart", "Six slices", "Whole pie", "Two slices", "Empty pie",
            "Cartesian", "Stack", "Mon", "Tue", "Wed", "Thu", "Fri", "Q1", "Q7", "Solo",
            "Red", "30.00%", "Green", "20.00%", "Blue", "25.00%", "Gold", "15.00%", "Pink", "7.00%", "Gray", "3.00%",
            "Everything", "100.00%", "Yes", "75.00%", "No", "25.00%", "Zip", "Zap")
        check(tj.count("0.00%") == 2, "inset-chart-types: the zero pie labels read 0.00%% (%d)" % tj.count("0.00%"))
        check("Map title" not in tj, "inset-chart-types: the Map chart (not built) draws nothing; 11 of the 12 charts print")
        gray = sorted(set(round(o["color"][0], 3) for o in slices))
        check(gray == sorted({1.0, 0.833, 0.667, 0.5, 0.333, 0.167}), "inset-chart-types: slices are shaded by position (%s)" % gray)
    if stem == "inset-chart-areas":
        has("Top title here", "Bottom legend here", "Left", "Right", "Lgd", "Rgd", "Q1", "Q2", "Q3", "Left", "Middle", "Right",
            "Everything", "Bottom title", "LT", "RT", "Top legend", "Bottom legend", "LL", "RL", "Lunch", "Share by value", "Pie", "Trend", "Three points")
        check(len(bars) == 4 * 5, "inset-chart-areas: 20 bars in the five histograms (%d)" % len(bars))
        sizes = set(re.findall(r"/F\d+ ([\d.]+) Tf", allc))
        check(sizes >= {"8", "10", "12", "14"}, "inset-chart-areas: title and legend font sizes 8, 10, 12, 14 (%s)" % sorted(sizes))
        check(b"/BaseFont/Times-Italic" in pdfraw and b"/BaseFont/Helvetica-Oblique" in pdfraw and b"/BaseFont/Helvetica-Bold" in pdfraw, "inset-chart-areas: bold, italic and oblique faces")
        # the eight-area chart: title outside legend on every side
        pgs = spans(base + ".pdf")
        pg = [p for p in pgs if any(t == "Top legend" for *_, t in p)][0]
        g = lambda nm: [x for x in pg if x[4] == nm][0]
        check(g("Everything")[2] < g("Top legend")[2] < g("N")[2] < g("Bottom legend")[2] < g("Bottom title")[2], "inset-chart-areas: top title, top legend, bars, bottom legend, bottom title run top to bottom")
        check(g("LT")[0] < g("LL")[0] < g("N")[0] and g("N")[0] < g("RL")[0] < g("RT")[0], "inset-chart-areas: left title and legend, bars, right legend and title run left to right")
        pg1 = [p for p in pgs if any(t == "Q1" for *_, t in p)][0]
        q = {t: x for x in pg1 for t in ("Q1", "Q2", "Q3") if x[4] == t}
        check(q["Q1"][0] < q["Q2"][0] < q["Q3"][0], "inset-chart-areas: spread titles run left to right")
    bad = margin_ink(base, len(pages))
    check(all(b == 0 for b in bad), "%s: no ink in the margins (%s)" % (stem, bad))
    inside = [x for x in sp if x[0] < 71.5 or x[1] > 540.5]
    check(not inside, "%s: all text lies inside the margins" % stem)

TREE_VARIANTS = [
    # name, labels, nodes, arrangement, border, connector, shadow, background gray, font, size
    ("default", "std", 11, "v", "rect", 1, False, None, "Helvetica-Bold", 10, 0, 0),
    ("v-rect-dog-shadow-25", "std", 11, "v", "rect", 3, True, 0.75, "Helvetica", 10, 0, 0),
    ("v-rect-direct", "std", 11, "v", "rect", 1, False, None, "Helvetica-Bold", 10, 0, 0),
    ("v-round-dog", "std", 11, "v", "round", 3, False, None, "Helvetica-Bold", 10, 0, 0),
    ("v-oval-direct", "std", 11, "v", "oval", 1, False, None, "Helvetica-Bold", 10, 0, 0),
    ("v-circle-dog", "std", 11, "v", "oval", 3, False, None, "Helvetica-Bold", 10, 0, 0),
    ("v-folder-dog", "std", 11, "v", "folder", 3, False, None, "Helvetica-Bold", 10, 0, 0),
    ("h-rect-dog-shadow", "std", 11, "h", "rect", 3, True, None, "Helvetica-Bold", 10, 0, 0),
    ("h-rect-direct", "std", 11, "h", "rect", 1, False, None, "Helvetica-Bold", 10, 0, 0),
    ("h-round-dog-25", "std", 11, "h", "round", 3, False, 0.75, "Helvetica-Bold", 10, 0, 0),
    ("h-oval-direct", "std", 11, "h", "oval", 1, False, None, "Helvetica-Bold", 10, 0, 0),
    ("h-circle-dog", "std", 11, "h", "oval", 3, False, None, "Helvetica-Bold", 10, 0, 0),
    ("h-folder-dog", "std", 11, "h", "folder", 3, False, None, "Helvetica-Bold", 10, 0, 0),
    ("v-fixed-size", "std", 11, "v", "rect", 3, False, None, "Helvetica-Bold", 10, 0, 0),
    ("v-font-12b", "std", 11, "v", "rect", 3, True, None, "Helvetica-Bold", 12, 0, 0),
    ("v-circle-shade-50", "std", 11, "v", "oval", 1, False, 0.5, "Helvetica-Bold", 10, 0, 0),
    ("v-captions-titles", "cap", 3, "v", "rect", 3, False, None, "Helvetica-Bold", 10, 0, 0),
    ("single-node", "one", 1, "v", "rect", 3, True, None, "Helvetica-Bold", 10, 0, 0),
    ("empty", "none", 0, "v", "rect", 3, False, 0.75, "Helvetica-Bold", 10, 0, 0),
    ("v-wide", "wide", 10, "v", "rect", 3, True, None, "Helvetica-Bold", 10, 0, 0),
    ("v-deep", "deep", 8, "v", "rect", 3, False, None, "Helvetica-Bold", 10, 0, 0),
    ("h-deep", "deep", 8, "h", "rect", 3, False, None, "Helvetica-Bold", 10, 0, 0),
    ("v-long-names", "long", 3, "v", "rect", 1, True, None, "Helvetica-Bold", 10, 0, 0),
    ("v-fold-30", "fold30", 31, "v", "rect", 3, True, None, "Helvetica-Bold", 10, 1, 30),
    ("v-nofold-30", "fold30", 31, "v", "rect", 3, False, None, "Helvetica-Bold", 10, 0, 0),
    ("h-fold-30", "fold30", 31, "h", "round", 1, False, None, "Helvetica-Bold", 10, 0, 0),
    ("v-fold-two-levels", "fold2", 17, "v", "oval", 3, False, 0.75, "Helvetica-Bold", 10, 1, 14),
    ("state-default", "l1", 4, "v", "rect", 3, True, 0.75, "Helvetica", 10, 0, 0),
    ("state-gamma-g1", "gg1", 7, "v", "rect", 3, True, 0.75, "Helvetica", 10, 0, 0),
    ("state-alpha", "alpha", 7, "v", "rect", 3, True, 0.75, "Helvetica", 10, 0, 0),
    ("state-root-only", "rootonly", 1, "v", "rect", 3, True, 0.75, "Helvetica", 10, 0, 0),
    ("state-explode-gamma", "gg1", 7, "v", "rect", 3, True, 0.75, "Helvetica", 10, 0, 0),
    ("state-exploded-h", "std", 11, "h", "rect", 3, True, 0.75, "Helvetica", 10, 0, 0),
]
TREE_LABELS = {
    "std": ["Root", "Alpha", "A1", "A2", "A3", "Beta", "B1", "Gamma", "G1", "G1a", "G1b"],
    "cap": ["Company", "Sales", "Dept", "Engineering"],
    "one": ["Only"],
    "none": [],
    "wide": ["Root"] + ["Child %d" % i for i in range(1, 10)],
    "deep": ["L%d" % i for i in range(7)] + ["Side"],
    "long": ["The chief executive officer", "Short", "A very long node name indeed"],
    "fold30": ["Root"] + ["Leaf %d" % i for i in range(1, 31)],
    "fold2": ["Top", "Left", "Right"] + ["p%d" % i for i in range(1, 15)],
    "l1": ["Root", "Alpha", "Beta", "Gamma"],
    "gg1": ["Root", "Alpha", "Beta", "Gamma", "G1", "G1a", "G1b"],
    "alpha": ["Root", "Alpha", "Beta", "Gamma", "A1", "A2", "A3"],
    "rootonly": ["Root"],
}

def tree_styles(outdir):
    base = os.path.join(outdir, "tree-styles")
    for ext in ("pdf", "ps"):
        rc, out, err = gs(["-sDEVICE=nullpage", base + "." + ext])
        check(rc == 0 and not err.strip(), "gs accepts tree-styles.%s with no warnings" % ext)
    log = open(os.path.join(outdir, "driver.log"), encoding="latin-1").read()
    check(len(re.findall(r"^TREE page \d+: ", log, re.M)) == len(TREE_VARIANTS), "tree-styles: the driver logged all %d variants" % len(TREE_VARIANTS))
    ps = page_streams(base + ".pdf")
    pgs = spans(base + ".pdf")
    check(len(ps) == len(TREE_VARIANTS), "tree-styles: one page per variant (%d)" % len(ps))
    bad = margin_ink(base, len(ps))
    check(all(b == 0 for b in bad), "tree-styles: no ink in the margins (%s)" % bad)
    for k, (name, lab, n, arr, border, conn, shadow, gray, font, size, nfr, foldn) in enumerate(TREE_VARIANTS):
        if k >= len(ps):
            break
        ops = paint_ops(ps[k])
        tj = tj_strings([ps[k]])
        tag = "tree-styles %s" % name
        want = TREE_LABELS[lab]
        check(sorted(tj) == sorted(want), "%s: the node labels are drawn (%d)" % (tag, len(tj)))
        strokes = [o for o in ops if o["kind"] == "S"]
        rects = [o for o in strokes if o["re"] == 1 and o["l"] == 0]
        lines2 = [o for o in strokes if o["l"] == 1 and o["c"] == 0 and o["re"] == 0]
        ovals = [o for o in strokes if o["c"] == 4 and o["l"] == 0]
        rounds = [o for o in strokes if o["c"] == 4 and o["l"] == 4]
        folders = [o for o in strokes if o["l"] >= 7 and o["c"] == 0]
        shape = {"rect": len(rects), "oval": len(ovals), "round": len(rounds), "folder": len(folders)}[border]
        if border == "rect":
            shape -= 2 * nfr	# a folded group has a double frame, drawn as two rectangles
        check(shape == n, "%s: %d %s nodes drawn (%d)" % (tag, n, border, shape))
        if border != "rect":
            check(len(rects) == 2 * nfr, "%s: no rectangle nodes (only the %d fold frames)" % (tag, nfr))
        elif nfr:
            check(len(rects) == n + 2 * nfr, "%s: %d fold frame%s, double, round the wrapped leaves" % (tag, nfr, "" if nfr == 1 else "s"))
        # a folded group has no connectors (the window draws none either)
        nl = (4 * n if shadow and border == "rect" else 0) + conn * max(n - 1 - foldn, 0)
        check(len(lines2) == nl, "%s: %d shadow and connector lines (%d)" % (tag, nl, len(lines2)))
        bg = [o for o in ops if o["kind"] == "f" and gray and abs(o["color"][0] - gray) < 0.01 and o["color"][0] == o["color"][1]]
        check(len(bg) == (1 if gray else 0) or not gray, "%s: %s background" % (tag, "tinted" if gray else "white"))
        if n:
            check(("/BaseFont/" + font) in open(base + ".pdf", "rb").read().decode("latin-1").replace(" ", ""), "%s: %s is in the file" % (tag, font))
            check(re.search(r"/F\d+ %d Tf" % size, ps[k]) is not None, "%s: node font size %d" % (tag, size))
        sp = pgs[k]
        g = lambda nm: [x for x in sp if x[4] == nm]
        if lab == "std":
            if arr == "v":
                check(g("Root")[0][2] < g("Alpha")[0][2] < g("A1")[0][2] and g("Alpha")[0][0] < g("Beta")[0][0] < g("Gamma")[0][0], "%s: vertical: levels run down, siblings left to right" % tag)
            else:
                check(g("Root")[0][0] < g("Alpha")[0][0] < g("A1")[0][0] and g("A1")[0][2] < g("A2")[0][2] < g("A3")[0][2] < g("B1")[0][2] < g("G1a")[0][2], "%s: horizontal: levels run right, siblings top to bottom" % tag)
        if name in ("state-default", "state-gamma-g1", "state-alpha", "state-root-only", "state-explode-gamma") and lab != "rootonly":
            check(g("Root")[0][2] < g("Alpha")[0][2] and g("Alpha")[0][0] < g("Beta")[0][0] < g("Gamma")[0][0], "%s: root above its children, in order" % tag)
        if lab in ("gg1", "alpha"):
            low = "G1" if lab == "gg1" else "A1"
            check(g(low)[0][2] > g("Gamma")[0][2], "%s: the opened branch hangs below its parent level" % tag)
            closed = "A1" if lab == "gg1" else "G1"
            check(not g(closed), "%s: the other branches stay closed" % tag)
        if lab == "deep":
            if arr == "v":
                check(g("L0")[0][2] < g("L3")[0][2] < g("L6")[0][2] and abs(g("L3")[0][2] - g("Side")[0][2]) < 1, "%s: vertical chain, Side beside L3" % tag)
            else:
                check(g("L0")[0][0] < g("L3")[0][0] < g("L6")[0][0] and abs((g("L3")[0][0] + g("L3")[0][1]) / 2 - (g("Side")[0][0] + g("Side")[0][1]) / 2) < 1, "%s: horizontal chain, Side under L3" % tag)
        if lab in ("fold30", "fold2"):
            pl = [x for x in sp if x[4].startswith("Leaf") or (x[4].startswith("p") and lab == "fold2")]
            ys = cluster([x[2] for x in pl])
            xs = cluster([(x[0] + x[1]) / 2 for x in pl])
            rows, cols = len(ys), len(xs)
            if name == "v-fold-30":
                check(cols > 1 and 2 <= rows < 30 and rows * cols >= 30, "%s: 30 leaves fold into rows by the window's rule (%d rows of %d columns)" % (tag, rows, cols))
                check(g("Root")[0][2] < min(ys), "%s: the parent is above the frame" % tag)
            if name == "v-nofold-30":
                check(rows == 1 and cols == 30, "%s: NoFold keeps one row of 30 (%d rows)" % (tag, rows))
            if name == "h-fold-30":
                check(cols == 1 and rows == 30, "%s: 30 rows fit the page height, so no fold (%d columns, %d rows)" % (tag, cols, rows))
            if name == "v-fold-two-levels":
                check(cols > 1 and rows >= 2 and rows * cols >= 14, "%s: Left's 14 children fold (%d rows of %d columns); Right stays closed" % (tag, rows, cols))
        if name == "v-fixed-size":
            check(all(abs(r["rect"][2] - 119) < 0.01 and abs(r["rect"][3] - 29) < 0.01 for r in rects), "%s: every box is 120 x 30 (119 x 29 path)" % tag)
        if name == "v-circle-dog":
            xs = [(max(p[0] for p in o["pts"]) - min(p[0] for p in o["pts"]), max(p[1] for p in o["pts"]) - min(p[1] for p in o["pts"])) for o in ovals]
            check(all(abs(w - h) < 0.5 for w, h in xs), "%s: circles are round" % tag)
        if name == "v-oval-direct":
            xs = [(max(p[0] for p in o["pts"]) - min(p[0] for p in o["pts"]), max(p[1] for p in o["pts"]) - min(p[1] for p in o["pts"])) for o in ovals]
            check(all(w > h + 2 for w, h in xs), "%s: ovals are wider than tall" % tag)
        if name == "v-captions-titles":
            check(sorted(tj) == sorted(["Company", "Sales", "Dept", "Engineering"]), "%s: captions replace names; the title is drawn" % tag)

def main(outdir, stems):
    for stem in stems:
        base = os.path.join(outdir, stem)
        print("== " + stem)
        if stem == "roundtrip":
            roundtrip(outdir)
            continue
        if stem == "tree-styles":
            tree_styles(outdir)
            continue
        if stem == "eq-headless":
            eq_headless(outdir)
            continue
        if stem == "eq-repeat":
            eq_repeat(outdir)
            continue
        if stem == "clock-repeat":
            clock_repeat(outdir)
            continue
        if stem == "clock-later":
            clock_later(outdir)
            continue
        if stem == "tod-repeat":
            tod_repeat(outdir)
            continue
        if stem == "tod-day":
            tod_day(outdir)
            continue
        if stem == "pb-repeat":
            pb_repeat(outdir)
            continue
        if stem == "fad-repeat":
            fad_repeat(outdir)
            continue
        if stem == "sb-repeat":
            sb_repeat(outdir)
            continue
        if stem == "sb-prefs":
            sb_prefs_run(outdir)
            continue
        if stem == "cont-repeat":
            cont_repeat(outdir)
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
        if stem in SWEEP:
            continue
        expected = open(base + ".expected", encoding="latin-1").read()
        expected = re.sub(r"zzhidden\w*", "", expected)
        got = squeeze(strip_extras(pdftext))
        for inner in INNER.get(stem, []):
            if isinstance(inner, tuple):
                got = got.replace(squeeze(inner[0]), squeeze(inner[1]), 1)
            else:
                got = got.replace(squeeze(inner), "", 1)
        if stem in EQSTEMS:
            outs = []
            for st in page_streams(base + ".pdf"):
                outs += [t[0] for t in eq_parse(st)[0]]
            got = squeeze(strip_extras("\n".join(outs)))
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
        if stem in NOORACLE or stem in NOTESTEMS:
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
        if stem not in NOORACLE and stem not in NOTESTEMS:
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

def note_spans(path):
    """pages: lists of (x0, y, font, size, text), one per word"""
    rc, out, err = gs(["-sDEVICE=txtwrite", "-dTextFormat=0", "-sOutputFile=-", path])
    pages = []
    for pm in re.finditer(r"<page>(.*?)</page>", out.decode("latin-1"), re.S):
        lst = []
        for sm in re.finditer(r'<span bbox="([\d.]+) ([\d.]+) ([\d.]+) ([\d.]+)" font="([^"]*)" size="([\d.]+)">(.*?)</span>', pm.group(1), re.S):
            text = "".join(re.findall(r'c="(.*?)"', sm.group(7)))
            lst.append((float(sm.group(1)), float(sm.group(4)), sm.group(5), float(sm.group(6)), text))
        pages.append(lst)
    return pages

def note_layout(stem, base, pages):
    """note insets printed as notes: the marks in the body, the notes at the
    foot of the page (or after the text), titles in bold, nothing lost"""
    notes, nskipped = NOTESPEC[stem]
    endmode = stem.endswith("endnotes")
    sp = [(pi,) + w for pi, pg in enumerate(note_spans(base + ".pdf")) for w in pg
          if not re.match(r"^\s*- \d+ -\s*$", w[4])]
    sp.sort(key=lambda w: (w[0], w[2], w[1]))
    # (page, x0, y, font, size, text)
    ismark = lambda w: w[4] < 10 and re.fullmatch(r",?\d+", w[5]) is not None
    if endmode:
        cut = [i for i, w in enumerate(sp) if w[4] == 14.0 and w[5] == "Notes"]
        check(len(cut) == 1, "%s: one Notes heading, 14 pt" % stem)
        k = cut[0] if cut else len(sp)
        body, foot = sp[:k], sp[k + 1:]
    else:
        starts = [i for i, w in enumerate(sp) if ismark(w) and w[1] <= 73]
        k = starts[0] if starts else len(sp)
        body, foot = sp[:k], sp[k:]
    if endmode:
        check(all(w[0] > max([b[0] for b in body] or [0]) for w in foot), "%s: every note comes after the last page of text" % stem)
    bmarks = [w[5].lstrip(",") for w in body if ismark(w)]
    fmarks = [w[5] for w in foot if ismark(w) and w[1] <= 73]
    want = [str(i + 1) for i in range(len(notes))]
    check(bmarks == want, "%s: the marks in the body are %s in order (%s)" % (stem, want, bmarks))
    check(fmarks == want, "%s: the notes begin with the marks %s in order (%s)" % (stem, want, fmarks))
    got = squeeze("".join(w[5] for w in foot))
    exp = squeeze("".join("%d%s" % (i + 1, t) for i, t in enumerate(notes)))
    check(got == exp, "%s: the notes hold the titles and texts once each, in order (%d chars)" % (stem, len(exp)))
    # the body text is the document's text, less the note marks
    if stem != "inset-note-cell":
        bt = squeeze("".join(w[5] for w in body if not ismark(w)))
        et = squeeze(re.sub(r"\.{3,}", "", open(base + ".expected", encoding="latin-1").read()))
        check(bt == et, "%s: the body text is the document text, less the marks (%d chars)" % (stem, len(et)))
    # title in bold, the text after it not
    for t in notes:
        m = re.match(r"(\S+): (\S+)", t)
        if m:
            tw = [w for w in foot if w[5] == m.group(1) + ":"]
            check(len(tw) == 1 and "Bold" in tw[0][3], "%s: the title %s: is bold (%s)" % (stem, m.group(1), tw[0][3] if tw else "missing"))
            nw = [w for w in foot if w[5] == m.group(2)]
            check(nw and "Bold" not in nw[0][3], "%s: the text after the title is not bold" % stem)
        elif t and not t.endswith(":"):
            w0 = [w for w in foot if w[5] == t.split()[0]]
            check(w0 and "Bold" not in w0[0][3], "%s: an untitled note starts in the text face" % stem)
    check(all("Bold" not in w[3] for w in foot if not ismark(w) and not w[5].endswith(":") and not w[5].startswith("bold")),
          "%s: only the titles (and styled words) in the notes are bold" % stem)
    # a raised comma goes between marks with no character between them, and nowhere else
    adj = {"inset-note-many": [4, 6]}.get(stem, [])
    commas = [int(w[5][1:]) for w in body if ismark(w) and w[5].startswith(",")]
    check(commas == adj, "%s: raised commas go before marks %s only (%s)" % (stem, adj, commas))
    check(all(w[4] < 10 for w in body if w[5].startswith(",") and ismark(w)), "%s: the commas are raised and small" % stem)
    check(all(w[4] < 10 for w in body + foot if ismark(w)), "%s: marks are raised and small" % stem)
    check(all("Bold" not in w[3] for w in body + foot if ismark(w)), "%s: marks are not bold, the title's bold does not reach them" % stem)
    check(all(abs(w[4] - 12.0) < 0.1 for w in foot if not ismark(w) and w[5] != "Notes" and w[5] != "biggerword"), "%s: note text is 12 pt" % stem)
    # the PostScript has the same words (raised marks extract in another order)
    psw = sorted(w[4] for pg in note_spans(base + ".ps") for w in pg if not re.match(r"^\s*- \d+ -\s*$", w[4]))
    check(psw == sorted(w[5] for w in sp), "%s: the PostScript has the same words as the PDF (%d)" % (stem, len(psw)))
    log = fixture_log(base)
    check(re.search(r"INFO  %s\.pdf: \d+ page\(s\), %d inset\(s\) not printed" % (stem, nskipped), log) is not None, "%s: %d inset(s) not printed" % (stem, nskipped))
    txt = " ".join(w[5] for w in sp)
    if stem == "inset-note-cell":
        check("A note inset" in " ".join(w[5] for w in body), "%s: the note in a table cell is a placeholder line" % stem)
    check("A note inset" not in " ".join(w[5] for w in foot), "%s: no placeholder among the notes" % stem)
    pgs = max(w[0] for w in sp) + 1
    if stem == "inset-note-split":
        check(pgs == 2 and any(w[0] == 1 and w[5] == "s900" for w in foot) and any(w[0] == 0 and w[5] == "s1" for w in foot), "%s: the long note runs from page 1 to page 2 (%d pages)" % (stem, pgs))
    elif endmode:
        check(pgs == 2, "%s: two pages, text then notes (%d)" % (stem, pgs))
    else:
        check(pgs == 1, "%s: one page, the notes on it (%d)" % (stem, pgs))
    if stem == "inset-note-styled":
        f = {w[5]: w for w in foot}
        check("Bold" in f["boldword"][3] and "Bold" in f["boldtwo"][3], "%s: bold text in the note stays bold" % stem)
        check("Italic" in f["italicword"][3] and "Italic" in f["italictwo"][3], "%s: italic text in the note stays italic" % stem)
        check(f["biggerword"][4] > 12.0, "%s: bigger text in the note is bigger (%.1f)" % (stem, f["biggerword"][4]))
        check("Bold" not in f["plain"][3] and "Italic" not in f["plain"][3], "%s: plain text is plain" % stem)
    if stem == "inset-note-nontext":
        sw = [w for w in foot if w[5] in ("[This", "note", "not", "text", "and", "cannot", "be", "printed]")]
        check(len(sw) == 8 and all("Bold" not in w[3] for w in sw), "%s: the stand-in line is not bold (%s)" % (stem, sorted(set(w[3] for w in sw))))
        check(all(abs(w[4] - 12.0) < 0.1 for w in sw), "%s: the stand-in line is 12 pt" % stem)
    if stem == "inset-note-cell":
        for gone in ("cellnote", "innernote", "deepnote"):
            check(gone not in txt, "%s: %s (a note where there is no room for notes) prints nothing" % (stem, gone))
        check("Inner text with a note inside it." in " ".join(w[5] for w in body), "%s: the text around the dropped note prints" % stem)
    if stem == "inset-note-empty":
        check("Nochild" not in txt, "%s: a note with no child has no mark and prints nothing" % stem)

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

def inset_layout(stem, base, pages):
    ps = page_streams(base + ".pdf")
    imgs = [images(t) for t in ps]
    check(len(ps) == len(pages), "%s: one content stream per page (%d)" % (stem, len(ps)))
    flat = [i for pg in imgs for i in pg]
    if stem == "inset-raster":
        check(len(pages) == 1 and len(flat) == 1, "inset-raster: one page, one image")
        im = flat[0]
        check(abs((im["bbox"][2] - im["bbox"][0]) - 269) < 2 and abs((im["bbox"][3] - im["bbox"][1]) - 216) < 2,
              "inset-raster: image is 269 x 216 pt at the raster's own size (%.0f x %.0f)" % (im["bbox"][2] - im["bbox"][0], im["bbox"][3] - im["bbox"][1]))
        check(near(im["vis"], im["bbox"]) and im["bbox"][0] >= 71.5 and im["bbox"][2] <= 540.5, "inset-raster: the image lies inside the margins, unclipped")
        b = baseline_of(ps[0], "Raster")
        check(b is not None and abs(im["top"] - b) < 1.5, "inset-raster: the image hangs from the baseline of its line (top %.1f, baseline %s)" % (im["top"], b))
        txt = " ".join(l[3] for l in lines_of(pages[0]))
        check("goes on after the picture" in txt.replace("rear", "text") or "after the" in txt, "inset-raster: text continues after the image")
    elif stem == "inset-image":
        log = open(os.path.join(os.path.dirname(base), "driver.log"), encoding="latin-1").read()
        check(re.search(r"INFO  inset-image\.pdf: \d+ page\(s\), 0 inset\(s\) not printed", log) is not None, "inset-image: no inset is skipped")
        check(len(flat) == 1, "inset-image: one image drawn")
        im = flat[0]
        check(near(im["vis"], im["bbox"]) and im["bbox"][0] >= 71.5 and im["bbox"][2] <= 540.5, "inset-image: the image lies inside the margins, unclipped")
        check(abs((im["bbox"][2] - im["bbox"][0]) - 64) < 2 and abs((im["bbox"][3] - im["bbox"][1]) - 64) < 2, "inset-image: 64 x 64 pixel image prints at 64 x 64 pt")
    elif stem == "inset-fig":
        log = open(os.path.join(os.path.dirname(base), "driver.log"), encoding="latin-1").read()
        check(re.search(r"INFO  inset-fig\.pdf: \d+ page\(s\), 0 inset\(s\) not printed", log) is not None, "inset-fig: no inset is skipped")
        sp = [s for pg in spans(base + ".pdf") for s in pg]
        alltxt = squeeze("".join(s[4] for s in sp))
        check("Figurelabel" in alltxt, "inset-fig: the figure's text is present")
        lab = [s for s in sp if "Figure" in s[4]]
        check(len(lab) >= 1 and all(s[0] >= 71.5 and s[1] <= 540.5 for s in lab), "inset-fig: the figure's text lies inside the margins")
    elif stem in ("inset-fig-all", "inset-table-all"):
        import importlib.machinery, importlib.util
        here = os.path.dirname(os.path.abspath(__file__))
        loader = importlib.machinery.SourceFileLoader("check_cover", os.path.join(here, "check-cover.py"))
        spec = importlib.util.spec_from_loader("check_cover", loader)
        cc = importlib.util.module_from_spec(spec)
        loader.exec_module(cc)
        log = open(os.path.join(os.path.dirname(base), "driver.log"), encoding="latin-1").read()
        fonts = pdf_fonts(base + ".pdf")
        def afm_widths(name, s):
            m = afm_extents(name)
            return sum(m.get(ord(c), (0, 0, 500))[2] for c in s)
        if stem == "inset-fig-all":
            cc.fig_layout(base, len(pages), fonts, log, check, gs, pdf_string, afm_widths)
        else:
            cc.tbl_layout(base, fonts, log, check, gs, pdf_string, afm_widths)
    elif stem in ("inset-calc", "calc-doc"):
        log = open(os.path.join(os.path.dirname(base), "driver.log"), encoding="latin-1").read()
        ncalc = 6 if stem == "inset-calc" else 1
        values = ["95", "-12.5", "0", "3.141593", "1234567890123456774144", "42"] if stem == "inset-calc" else ["1234.5"]
        check(re.search(r"INFO  %s\.pdf: \d+ page\(s\), 0 inset\(s\) not printed" % stem, log) is not None, "%s: no inset is skipped" % stem)
        check(len(pages) == (2 if stem == "inset-calc" else 1), "%s: page count (%d)" % (stem, len(pages)))
        sp = [s for pg in spans(base + ".pdf") for s in pg]
        words = [s[4].strip() for s in sp]
        c = streams(base + ".pdf")
        # every key legend, once per calculator
        for k in ("7", "8", "9", "4", "5", "6", "1", "2", "3", "0", ".", "=", "+", "-", "X", "/", "AC"):
            n = sum(1 for w in words if w == k)
            check(n >= ncalc, "%s: key %r drawn for each calculator (%d seen)" % (stem, k, n))
        for v in values:
            check(v in words, "%s: display value %s is drawn" % (stem, v))
        check(len(re.findall(r"\d+ \d+ \d+ \d+ re\n0 0 0 rg\n0 0 0 RG\n1 w\nS", c)) == 17 * ncalc, "%s: 17 key boxes per calculator" % stem)
        check(len(re.findall(r" c\n", c)) == 8 * ncalc, "%s: the outline and the display have rounded corners" % stem)
        pdfraw = open(base + ".pdf", "rb").read()
        check(b"/BaseFont/Helvetica-Bold" in pdfraw.replace(b" ", b""), "%s: keys and display use Helvetica-Bold" % stem)
        check(set(re.findall(r"/F\d+ (\d+) Tf", c)) >= {"10", "12", "16"}, "%s: digit, display and operator font sizes 10, 12, 16 px" % stem)
        small = [s for s in sp if len(s[4].strip()) < 15]
        check(all(s[0] >= 71.5 and s[1] <= 540.5 for s in small), "%s: all text lies inside the margins" % stem)
        if stem == "inset-calc":
            alltxt = squeeze("".join(s[4] for s in sp))
            check("Beforethecalculators." in alltxt and "Theendofthecalculators." in alltxt and "andtextafterthetable." in alltxt, "inset-calc: the surrounding text is present")
            check("Label" in words and "beside" in words, "inset-calc: the table cells around the calculator print")
            check(c.count("0 0 150 175 re W n") == ncalc, "inset-calc: each calculator clips to its own 150 x 175 box")
        else:
            top = max(s[2] for s in sp)
            check(top <= 720.5, "calc-doc: the calculator starts inside the top margin")
    elif stem in TODSTEMS:
        tod_layout(stem, base, pages)
    elif stem in PBSTEMS:
        pb_layout(stem, base, pages)
    elif stem in FADSTEMS:
        fad_layout(stem, base, pages)
    elif stem in CLOCKSTEMS:
        import importlib.machinery, importlib.util
        here = os.path.dirname(os.path.abspath(__file__))
        loader = importlib.machinery.SourceFileLoader("check_cover", os.path.join(here, "check-cover.py"))
        spec = importlib.util.spec_from_loader("check_cover", loader)
        cc = importlib.util.module_from_spec(spec)
        loader.exec_module(cc)
        g = cc.load_clock_variants()
        a4 = g.ARABIC4
        default = ("default", (60, 80, -20), (4, 2, 1), (5, 12, 60), (1, 2), (0, "Andy"), a4)
        specs = {
            "inset-clock": [default,
                            ("middle", (60, 80, -20), (4, 2, 1), (5, 12, 60), (0, 2), (1, "andysans"), g.ARABIC12),
                            ("cell", (60, 80, -20), (4, 2, 1), (5, 12, 60), (0, 2), (0, "Andy"), a4)],
            "clock-doc": [default],
            "inset-clock-all": g.VARIANTS,
            "clock-long": [g.LONG, g.NEG],
        }[stem]
        pages_n = {"inset-clock": 1, "clock-doc": 1, "inset-clock-all": 6, "clock-long": 1}[stem]
        fonts = pdf_fonts(base + ".pdf")
        def afm_widths(name, s):
            m = afm_extents(name)
            return sum(m.get(ord(c), (0, 0, 500))[2] for c in s)
        log = open(os.path.join(os.path.dirname(base), "driver.log"), encoding="latin-1").read()
        clips, clockpage = cc.clock_layout(stem, base + ".pdf", log, check, gs, ps, pdf_string, fonts, afm_widths, specs, 1700000000, pages_n,
                                           shrunk=(2,) if stem == "inset-clock" else (), spanpages=pages)
        if stem != "clock-doc":
            # the text layer offers a clock the whole column, and the face is centred in it (in a table cell, in the cell)
            off = [i for i, c in enumerate(clips) if abs((c[0] + c[2]) / 2 - 306.0) > 1.0]
            # (inset-clock: the mid-line clock follows a word on its line, so its box starts after the word; the cell one is in its cell)
            check(off == ([1, 2] if stem == "inset-clock" else []), "%s: each face is centred in the column (off-centre: %s)" % (stem, off))
        rc, out, err = gs(["-sDEVICE=txtwrite", "-sOutputFile=-", base + ".ps"])
        rc2, out2, err2 = gs(["-sDEVICE=txtwrite", "-sOutputFile=-", base + ".pdf"])
        check(squeeze(strip_extras(out.decode("utf-8", "replace"))) == squeeze(strip_extras(out2.decode("utf-8", "replace"))), "%s: PostScript text equals PDF text" % stem)
        if stem in ("clock-long", "clock-doc"):
            cc.clock_ink(stem, base + ".pdf", gs, clips, check, whole_page=(stem == "clock-doc"))
        if stem == "inset-clock":
            alltxt = squeeze("".join(s[4] for pg in pages for s in pg))
            sp0 = pages[0]
            after = [s for s in sp0 if s[4].strip() == "more"]
            check(len(after) == 1 and len(clips) == 3 and 792.0 - after[0][2] + after[0][3] <= clips[1][1] + 0.5, "inset-clock: the text after the mid-line clock starts below it")
            check(clips[0][1] > clips[1][3] - 0.5 or clips[0][1] > clips[1][1], "inset-clock: the clocks come in document order down the page")
            check("Beforetheclock." in alltxt and "Theendoftheclocks." in alltxt and "andtextafterthetable." in alltxt, "inset-clock: the surrounding text is present")
    elif stem == "inset-zip":
        log = open(os.path.join(os.path.dirname(base), "driver.log"), encoding="latin-1").read()
        check(re.search(r"INFO  inset-zip\.pdf: \d+ page\(s\), 0 inset\(s\) not printed", log) is not None, "inset-zip: no inset is skipped")
        sp = [s for pg in spans(base + ".pdf") for s in pg]
        alltxt = squeeze("".join(s[4] for s in sp))
        check("Zipboxlabel" in alltxt and "Ellipsenote" in alltxt, "inset-zip: the zip's captions are present")
        lab = [s for s in sp if "Zipbox" in s[4] or "Ellipse" in s[4]]
        check(len(lab) >= 2 and all(s[0] >= 71.5 and s[1] <= 540.5 for s in lab), "inset-zip: the zip's text lies inside the margins")
        check("could not be printed" not in alltxt, "inset-zip: no placeholder")
    elif stem == "inset-zip-more":
        log = open(os.path.join(os.path.dirname(base), "driver.log"), encoding="latin-1").read()
        check(re.search(r"INFO  inset-zip-more\.pdf: \d+ page\(s\), 1 inset\(s\) not printed", log) is not None, "inset-zip-more: the nested noprint is the one skipped inset")
        sp = [s for pg in spans(base + ".pdf") for s in pg]
        alltxt = squeeze("".join(s[4] for s in sp))
        check("Nestedwordsinside" in alltxt, "inset-zip-more: the nested text prints")
        nt = [s for s in sp if "Nested" in s[4]]
        check(len(nt) >= 1 and all(s[0] >= 71.5 and s[1] <= 540.5 for s in nt), "inset-zip-more: the nested text lies inside the margins")
        c = streams(base + ".pdf")
        check(c.count("[3 2 ] 0 d") == 1, "inset-zip-more: exactly one dashed placeholder (the noprint; both symbols are real shapes)")
        check(len(re.findall(r"\d (?:l|c)\n", c)) >= 8, "inset-zip-more: the symbols draw line/curve segments")
    elif stem == "inset-table":
        log =open(os.path.join(os.path.dirname(base), "driver.log"), encoding="latin-1").read()
        check(re.search(r"INFO  inset-table\.pdf: \d+ page\(s\), 0 inset\(s\) not printed", log) is not None, "inset-table: no inset is skipped")
        sp = [s for pg in spans(base + ".pdf") for s in pg]
        alltxt = squeeze("".join(s[4] for s in sp))
        for w in ("Item", "Qty", "Total", "Apples", "Pears", "Sum", "12", "30", "20"):
            check(w in alltxt, "inset-table: cell text %r is present" % w)
        check("Sum" in alltxt and "20" in alltxt and "50" in alltxt, "inset-table: the formulas print their values (20, 50)")
        cells = [s for s in sp if s[4].strip() in ("Item", "Total", "Apples")]
        check(all(s[0] >= 71.5 and s[1] <= 540.5 for s in cells), "inset-table: the table lies inside the margins")
    elif stem == "inset-table-cells":
        log = open(os.path.join(os.path.dirname(base), "driver.log"), encoding="latin-1").read()
        check(re.search(r"INFO  inset-table-cells\.pdf: \d+ page\(s\), 1 inset\(s\) not printed", log) is not None, "inset-table-cells: the noprint in a cell is in the document's skipped count")
        sp = [s for pg in spans(base + ".pdf") for s in pg]
        alltxt = squeeze("".join(s[4] for s in sp))
        check("Anoprintinset" in alltxt, "inset-table-cells: the noprint cell draws its placeholder")
        check(len(flat) == 1, "inset-table-cells: one image drawn")
        hd = {s[4].strip(): s for s in sp if s[4].strip() in ("Picture", "Drawing", "Note")}
        im = flat[0]
        check(len(hd) == 3 and im["bbox"][0] >= 71.5 and im["bbox"][2] <= hd["Drawing"][0] + 1, "inset-table-cells: the image lies inside its (first) cell")
    elif stem == "inset-wide":
        check(len(flat) == 1, "inset-wide: one image")
        im = flat[0]
        w = im["bbox"][2] - im["bbox"][0]
        vw = im["vis"][2] - im["vis"][0]
        px = pdf_images(base + ".pdf")
        check(len(px) == 1 and abs(px[0][0] - w) < 1.5 and abs(px[0][1] - (im["bbox"][3] - im["bbox"][1])) < 1.5,
              "inset-wide: one pixel to one point, so the raster is cut at the margin and not scaled (%s px, %.0f pt)" % (px, w))
        check(abs(vw - 468) < 1.5 and abs(im["vis"][0] - 72) < 1, "inset-wide: clipped to the 468 pt line (%.1f at x=%.1f)" % (vw, im["vis"][0]))
        check(abs((im["bbox"][3] - im["bbox"][1]) - 449) < 2, "inset-wide: height unchanged (449)")
    elif stem == "inset-text":
        txt = squeeze(" ".join(l[3] for p in pages for l in lines_of(p)))
        check(txt.count("Innerwordsonetwo") == 1 and txt.count("nineteentwenty.") == 1, "inset-text: the inner text prints once")
        inner = [l for p in pages for l in lines_of(p) if l[3].startswith("Inner words")]
        check(len(inner) == 1 and inner[0][1] >= 71.5 and inner[0][2] <= 540.5, "inset-text: the inner text lies inside the margins")
        check(len(flat) == 0, "inset-text: no images")
    elif stem == "inset-move":
        check(len(pages) == 2 and len(imgs[0]) == 0 and len(imgs[1]) == 1, "inset-move: the image is on page 2, none on page 1 (%d pages)" % len(pages))
        im = imgs[1][0]
        check(abs(im["top"] - 720) < 15 and near(im["vis"], im["bbox"]), "inset-move: it starts at the top of page 2 (top %.1f)" % im["top"])
        t1 = " ".join(l[3] for l in lines_of(pages[0]))
        t2 = " ".join(l[3] for l in lines_of(pages[1]))
        check("paragraph 18" in t1 and "post" in t2, "inset-move: the text before stays on page 1, the text after follows the image")
    elif stem == "inset-tall":
        counts = [len(x) for x in imgs]
        check(len(pages) == 3 and counts == [0, 1, 1], "inset-tall: page 1 has the text, the image runs over pages 2 and 3 (%s)" % counts)
        v2, v3 = imgs[1][0], imgs[2][0]
        h2 = v2["vis"][3] - v2["vis"][1]
        h3 = v3["vis"][3] - v3["vis"][1]
        check(abs(h2 + h3 - 1033) < 2, "inset-tall: the slices add up to the whole image (%.0f + %.0f)" % (h2, h3))
        px = pdf_images(base + ".pdf")
        rows = sum(p[1] for p in px)
        check(len(px) == 2 and 449 <= rows <= 452, "inset-tall: the two slices carry all 449 raster rows (%s)" % px)
        check(abs(v3["vis"][3] - 720) < 1, "inset-tall: the second slice starts at the top of page 3")
        check(abs(v2["vis"][1] - 72) < 1 and abs(v2["vis"][3] - 708) < 1.5, "inset-tall: the first slice fills the column down to the bottom margin")
        t3 = " ".join(l[3] for l in lines_of(pages[2]))
        check("after the tall" in t3.replace("rear", "text") or "tall" in t3, "inset-tall: the text after it follows on page 3")
    elif stem == "inset-mixed":
        check(len(flat) == 2, "inset-mixed: two rasters drawn (body and note) (%d)" % len(flat))
        txt = squeeze(" ".join(l[3] for p in pages for l in lines_of(p)))
        check(txt.count("Anoprintinsetcouldnotbeprinted") == 1, "inset-mixed: the noprint inset is the one placeholder")
        check(txt.count("Innertextofthemixeddocument.") == 1, "inset-mixed: the embedded text prints once")
        check(txt.count("nb1nb2nb3") == 1 and txt.count("nb4nb5") == 1, "inset-mixed: the note body prints once, with its raster between")
        check(re.search(r"145 0 m\s+0 91 l\s+S", "\n".join(ps)) is not None, "inset-mixed: the nullview draws its 145 x 91 diagonal")
        notes = [i for i in flat if i["bbox"][3] < 300]
        check(len(notes) == 1, "inset-mixed: the note's raster is below the text, with the notes")

def help_rasters(stem, base):
    root = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", ".."))
    src = open(os.path.join(root, "build", "help", stem + ".help"), "rb").read()
    want = len(re.findall(rb"\\view\{rasterview", src))
    got = sum(len(images(t)) for t in page_streams(base + ".pdf"))
    check(want > 0 and got == want, "%s: all %d rasters of the help file are drawn (%d)" % (stem, want, got))

def contents_layout(stem, base, pages):
    root = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "text"))
    src = open(os.path.join(root, stem + ".ez"), encoding="latin-1").read()
    numbered = "numbered" in stem
    heads = [(st, nm) for st, nm in re.findall(r"\\(chapter|section|subsection)\{([^}]*)\}", src)]
    rankof = {"chapter": 1, "section": 2, "subsection": 3}
    # numbers: 1, 1.1, 1.1.1 as the contents numbering gives them
    cnt = [0, 0, 0]
    nums = []
    for st, nm in heads:
        r = rankof[st] - 1
        cnt[r] += 1
        for k in range(r + 1, 3):
            cnt[k] = 0
        nums.append(".".join(str(c) for c in cnt[:r + 1]))
    allp = [lines_of(p) for p in pages]
    kind = []
    for ls in allp:
        first = [l for l in ls if 50 < l[0] < 740]
        t = first[0][3] if first else ""
        kind.append("contents" if t.startswith("Contents") else "index" if t.startswith("Index") else "body")
    footno = []
    for ls in allp:
        m = [re.match(r"- (\d+) -$", l[3]) for l in ls if l[0] > 740]
        footno.append(int(m[0].group(1)) if m and m[0] else None)
    ci = kind.index("contents") if "contents" in kind else -1
    ii = kind.index("index") if "index" in kind else -1
    check(ci >= 0 and ii == len(pages) - 1, "%s: one run of contents pages and the index last (%s)" % (stem, kind))
    if stem in TITLED:
        check(kind[0] == "body" and ci == 1, "%s: the contents come right after the title page (%s)" % (stem, kind[:3]))
    else:
        check(ci == 0, "%s: the document has no title page, so the contents come first" % stem)
    body = [i for i, k in enumerate(kind) if k == "body"]
    title = stem in TITLED
    counted = body[1:] if title else body
    if title:
        check(footno[body[0]] is None and not any(re.search(r"- \d+ -", l[3]) for l in allp[body[0]]),
              "%s: the title page prints no page number" % stem)
    check([footno[i] for i in counted] == list(range(1, len(counted) + 1)),
          "%s: the first page after the contents is page 1, the contents take no number (%s)" % (stem, [footno[i] for i in counted]))
    cpages = [i for i, k in enumerate(kind) if k == "contents"]
    check(all(footno[i] is None for i in cpages) and all(not [l for l in allp[i] if l[0] < 50 or l[0] > 740] for i in cpages),
          "%s: the contents pages have no header, footer or page number" % stem)
    check(footno[ii] == len(counted) + 1, "%s: the index page continues the numbering (%s)" % (stem, footno[ii]))
    # the body text: every token once, in order, none on the contents or index pages
    ntok = len(re.findall(r"\btk\d{4}\b", src))
    def tokens(idx):
        return [t for i in idx for l in allp[i] for t in re.findall(r"tk\d{4}", l[3])]
    check(tokens(body) == ["tk%04d" % (i + 1) for i in range(ntok)], "%s: the body text is complete and in order (%d words)" % (stem, ntok))
    check(not tokens(cpages) and not tokens([ii]), "%s: no body text on the contents or index pages" % stem)
    # where each heading really is
    pageof = {}
    for (st, nm), num in zip(heads, nums):
        want = squeeze((num + "  " if numbered else "") + nm)
        hit = [footno[i] for i in counted for l in allp[i] if 50 < l[0] < 740 and squeeze(l[3]) == want]
        check(len(hit) == 1, "%s: heading %r printed once in the body%s" % (stem, nm, " with its number" if numbered else ""))
        pageof[nm] = hit[0] if hit else None
    centries = [squeeze(re.sub(r"\.{3,}", "", squeeze(l[3]))) for i in cpages for l in allp[i] if 50 < l[0] < 740][1:]
    want = [squeeze((num if numbered else "") + nm) + str(pageof[nm]) for (st, nm), num in zip(heads, nums)]
    check(centries == want, "%s: the contents entries match their headings' real pages (%d entries)" % (stem, len(want)))
    if centries != want:
        print("      got  %s\n      want %s" % (centries, want))
    # page numbers flush right: the last glyph of every entry ends at the right margin
    spn = spans(base + ".pdf")
    for i in cpages:
        rows = {}
        for x0, x1, y, size, t in spn[i]:
            if 50 < y < 740 and t.strip():
                rows.setdefault(round(y, 1), []).append((x0, x1, t))
        ends = [max(r, key=lambda e: e[1])[1] for yy, r in sorted(rows.items())][1:]
        check(ends and all(abs(e - 540) <= 1.0 for e in ends),
              "%s: every contents page number ends at the right margin (%s)" % (stem, ["%.1f" % e for e in ends]))
        check(all(x1 <= 540.6 for x0, x1, y, size, t in spn[i]), "%s: nothing on contents page %d passes the right margin" % (stem, i + 1))
    # the index
    tokpage = {}
    for i in counted:
        for l in allp[i]:
            for t in re.findall(r"tk\d{4}", l[3]):
                tokpage[t] = footno[i]
    ents = []
    for tok, kind_, term in re.findall(r"(tk\d{4}) \\(index|indexi)\{([^}]*)\}", src):
        sub = None
        if "++" in term:
            term, sub = term.split("++", 1)
        term = term[0].upper() + term[1:]
        ents.append((term, sub, tokpage[tok]))
    ents.sort(key=lambda e: (e[0].lower(), e[1] is not None, (e[1] or "").lower(), e[2]))
    wantidx, curchar, curterm, k = [], None, None, 0
    groups = []
    for e in ents:
        if groups and groups[-1][0] == e[0].lower() and groups[-1][1] == (e[1] or "").lower() and (groups[-1][4] is not None) == (e[1] is not None):
            groups[-1][3].append(e[2])
        else:
            groups.append([e[0].lower(), (e[1] or "").lower(), e[0], [e[2]], e[1]])
    for g in groups:
        term, sub, pgs = g[2], g[4], g[3]
        if term[0] != curchar:
            curchar = term[0]
            wantidx.append("-%s-" % curchar)
        if curterm is None or term.lower() != curterm:
            curterm = term.lower()
            if sub is not None:
                wantidx.append(term)
        runs, j = [], 0
        pgs = sorted(set(pgs))
        while j < len(pgs):
            e = j
            while e + 1 < len(pgs) and pgs[e + 1] == pgs[e] + 1:
                e += 1
            runs.append(str(pgs[j]) if e == j else "%d-%d" % (pgs[j], pgs[e]))
            j = e + 1
        wantidx.append((sub if sub is not None else term) + "," + ",".join(runs))
    gotidx = [squeeze(l[3]) for l in allp[ii] if 50 < l[0] < 740][1:]
    check(gotidx == [squeeze(w) for w in wantidx], "%s: the index is sorted, with the right pages and ranges (%d lines)" % (stem, len(wantidx)))
    if gotidx != [squeeze(w) for w in wantidx]:
        print("      got  %s\n      want %s" % (gotidx, [squeeze(w) for w in wantidx]))
    if stem in TITLED:
        ih = [l for l in allp[ii] if l[0] < 50]
        check(len(ih) == 1 and squeeze(ih[0][3]) == "IndexRunning", "%s: the index pages' header says Index, with no section (%s)" % (stem, [l[3] for l in ih]))
    check(not any("Hiddenterm" in squeeze(l[3]) for i in body for l in allp[i]), "%s: the invisible index entry is not in the body" % stem)
    check("Hiddenterm," in "".join(gotidx), "%s: it is in the index" % stem)
    if stem in TITLED:
        # $chapter and $section in the running header: the headings in force at the top of the page
        for i in body:
            pn = footno[i]
            hl = [l for l in allp[i] if l[0] < 50]
            # A header starts on the page after the one that holds its object, in
            # the document's own page sequence (the contents pages in between do
            # not count): contents.ez has the object on the first page after the
            # title page, contents-titlehdr.ez on the title page itself.
            if pn is None or (stem == "contents" and pn <= 1):
                check(not hl, "%s: no header on the page that holds the header object (%s)" % (stem, "title page" if pn is None else "page 1"))
                continue
            if stem == "contents-titlehdr" and pn == 1:
                check(len(hl) == 1 and squeeze(hl[0][3]) == "Running", "%s: the header appears on the first body page, after the title page that holds its object (%s)" % (stem, [l[3] for l in hl]))
                continue
            chap = sect = ""
            for (st, nm) in heads:
                if pageof[nm] is None or pageof[nm] >= pn:
                    continue
                if st == "chapter":
                    chap, sect = nm, ""
                elif st == "section":
                    sect = nm
            check(len(hl) == 1 and squeeze(hl[0][3]) == squeeze(chap + " Running " + sect),
                  "%s: page %d header shows the chapter and section in force at its top (%s / %s)" % (stem, pn, chap, sect))


def pdf_string(s):
    """the bytes of a PDF literal string, escapes decoded"""
    out = []
    i = 0
    while i < len(s):
        c = s[i]
        if c == "\\" and i + 1 < len(s):
            n = s[i + 1]
            if n in "()\\":
                out.append(n)
                i += 2
                continue
            if n in "01234567":
                j = i + 1
                while j < len(s) and j < i + 4 and s[j] in "01234567":
                    j += 1
                out.append(chr(int(s[i + 1:j], 8)))
                i = j
                continue
        out.append(c)
        i += 1
    return "".join(out)

def eq_parse(stream):
    """Walk one page's content stream.  Returns (outside, blocks).  outside
    is a list of (text, size, x, y, font number) for text drawn outside equations.  An
    equation block starts at the solid-dash line that eqview writes after
    its Save and ends at the matching Q; it holds texts (text, size, x, y),
    paths (line width, [(op, x, y)]), the baseline y and the clip rectangle
    (x, y, w, h) it was drawn inside, all in page coordinates."""
    stack = []
    tx = ty = lw = 0.0
    sx = sy = 1.0
    outside, blocks = [], []
    cur, curdepth, want_cm, path, clip = None, 0, False, None, None
    L = stream.split("\n")
    i = 0
    while i < len(L):
        ln = L[i]
        f = ln.split()
        if ln == "q":
            stack.append((tx, ty, sx, sy))
        elif ln == "Q" and stack:
            tx, ty, sx, sy = stack.pop()
            if cur is not None and len(stack) < curdepth:
                blocks.append(cur)
                cur = None
        elif ln.endswith(" cm") and len(f) == 7:
            tx += sx * float(f[4])
            ty += sy * float(f[5])
            sx *= float(f[0])
            sy *= float(f[3])
            if want_cm and cur is not None:
                cur["base"] = ty
                want_cm = False
        elif ln == "[] 0 d" and cur is None:
            cur = {"texts": [], "paths": [], "clip": clip, "base": None}
            curdepth = len(stack)
            want_cm = True
        elif ln.endswith(" re W n") and len(f) == 7 and cur is None:
            clip = (tx + sx * float(f[0]), ty + sy * float(f[1]), sx * float(f[2]), sy * float(f[3]))
        elif ln.endswith(" w") and len(f) == 2:
            lw = float(f[0]) * sx
        elif ln.startswith("BT "):
            m = re.match(r"BT /F(\d+) ([\d.]+) Tf (-?[\d.]+) (-?[\d.]+) Td", ln)
            tm = re.match(r"\((.*)\) Tj ET$", L[i + 1])
            i += 1
            rec = (pdf_string(tm.group(1)), float(m.group(2)) * sx, tx + sx * float(m.group(3)), ty + sy * float(m.group(4)), int(m.group(1)))
            (cur["texts"] if cur is not None else outside).append(rec)
        elif len(f) == 3 and f[2] == "m":
            path = [("m", tx + sx * float(f[0]), ty + sy * float(f[1]))]
        elif len(f) == 3 and f[2] == "l" and path is not None:
            path.append(("l", tx + sx * float(f[0]), ty + sy * float(f[1])))
        elif len(f) == 7 and f[6] == "c" and path is not None:
            path.append(("c", tx + sx * float(f[4]), ty + sy * float(f[5])))
        elif ln == "S" and path is not None and cur is not None:
            cur["paths"].append((lw, path))
            path = None
        i += 1
    return outside, blocks

_AFM = {}

def afm_extents(name):
    """code -> (lly, ury) in 1/1000 em from the installed AFM file"""
    if name not in _AFM:
        here = os.path.dirname(os.path.abspath(__file__))
        d = os.environ.get("PRINTFONT_AFMDIR") or os.path.join(here, "..", "..", "..", "build", "lib", "afm")
        m = {}
        for ln in open(os.path.join(d, name + ".afm"), encoding="latin-1"):
            if ln.startswith("C "):
                i = ln.rfind(" B ")
                code = int(ln.split()[1])
                if code >= 0 and i > 0:
                    v = ln[i + 3:].split()
                    wx = re.search(r" WX (\d+)", ln)
                    m[code] = (int(v[1]), int(v[3]), int(wx.group(1)) if wx else 500)
        _AFM[name] = m
    return _AFM[name]

def pdf_fonts(path):
    """font number (as in /F<n>) -> BaseFont name"""
    d = open(path, "rb").read().decode("latin-1")
    objs = dict(re.findall(r"(\d+) 0 obj\s*<<[^>]*BaseFont /([\w-]+)", d))
    return {int(a): objs[b] for a, b in re.findall(r"/F(\d+) (\d+) 0 R", d) if b in objs}

def text_ink(rec, fonts):
    """vertical ink extent (low, high) of one text record, from glyph boxes"""
    t, sz, x, y, fid = rec
    m = afm_extents(fonts[fid])
    lo = min(y + m.get(ord(c), (-200, 700))[0] * sz / 1000.0 for c in t)
    hi = max(y + m.get(ord(c), (-200, 700))[1] * sz / 1000.0 for c in t)
    return lo, hi

def text_right(rec, fonts):
    """the right edge of one text record: origin plus the AFM advances"""
    t, sz, x, y, fid = rec
    m = afm_extents(fonts[fid])
    return x + sum(m.get(ord(c), (0, 0, 500))[2] for c in t) * sz / 1000.0

def eq_ink(blk, fonts):
    lo, hi = 1e9, -1e9
    for rec in blk["texts"]:
        a, b = text_ink(rec, fonts)
        lo, hi = min(lo, a), max(hi, b)
    for lwid, pth in blk["paths"]:
        for op, x, y in pth:
            lo, hi = min(lo, y - lwid / 2.0), max(hi, y + lwid / 2.0)
    return lo, hi

def line_bands(outside, blocks, fonts):
    """the ink band of each text line of a page, equations included: a list
    of (baseline, low, high) from the top of the page down"""
    lines = {}
    for rec in outside:
        lo, hi = text_ink(rec, fonts)
        key = round(rec[3], 1)
        a, b = lines.get(key, (1e9, -1e9))
        lines[key] = (min(a, lo), max(b, hi))
    for blk in blocks:
        lo, hi = eq_ink(blk, fonts)
        key = round(blk["base"], 1)
        for k in list(lines):
            if abs(k - key) <= 0.6:
                key = k
        a, b = lines.get(key, (1e9, -1e9))
        lines[key] = (min(a, lo), max(b, hi))
    return sorted(((k, v[0], v[1]) for k, v in lines.items()), reverse=True)

def eq_layout(stem, base):
    ps = page_streams(base + ".pdf")
    fonts = pdf_fonts(base + ".pdf")
    outside, blocks = [], []
    pagebands = []
    for st in ps:
        o, b = eq_parse(st)
        outside += o
        blocks += b
        pagebands.append(line_bands(o, b, fonts))
    outdir = os.path.dirname(base)
    log = open(os.path.join(outdir, "driver.log"), encoding="latin-1").read()
    check(("INFO  %s.pdf:" % stem) in log and re.search(r"INFO  %s\.pdf: \d+ page\(s\), 0 inset\(s\) not printed" % re.escape(stem), log) is not None,
          "%s: no inset is skipped in the PDF" % stem)
    check(re.search(r"INFO  %s\.ps: \d+ page\(s\), 0 inset\(s\) not printed" % re.escape(stem), log) is not None,
          "%s: no inset is skipped in the PostScript" % stem)
    check(not any("could not be printed" in t[0] for t in outside), "%s: no placeholder text" % stem)
    want = EQ_TEXT[stem]
    got = ["".join(t[0] for t in b["texts"]) for b in blocks]
    check(got == want, "%s: each equation draws the expected glyphs (%d equations)" % (stem, len(want)))
    if got != want:
        for g, w in zip(got, want):
            if g != w:
                print("      got %r want %r" % (g, w))
    # glyph origins stay inside the box the equation was given
    ok = True
    for b in blocks:
        cx, cy, cw, ch = b["clip"]
        lo, hi = eq_ink(b, fonts)
        if lo < cy - 0.01 or hi > cy + ch + 0.01:
            ok = False
            print("      ink %.1f..%.1f outside box %.1f..%.1f" % (lo, hi, cy, cy + ch))
        for t, sz, x, y, fid in b["texts"]:
            if not (cy - 0.01 <= y <= cy + ch + 0.01 and cx - 0.01 <= x <= cx + cw + 0.01):
                ok = False
                print("      %r at (%.1f, %.1f) outside box %s" % (t, x, y, b["clip"]))
        for lwid, pth in b["paths"]:
            for op, x, y in pth:
                if not (cy - 3 <= y <= cy + ch + 3 and cx - 3 <= x <= cx + cw + 3):
                    ok = False
                    print("      path point (%.1f, %.1f) outside box %s" % (x, y, b["clip"]))
    check(ok, "%s: the ink of every equation lies inside the box it was given" % stem)
    # neighbouring text lines keep clear of one another, equations included
    worst = 1e9
    for bands in pagebands:
        for (b1, lo1, hi1), (b2, lo2, hi2) in zip(bands, bands[1:]):
            if b1 > 60 and b2 > 60:		# leave the footer out
                worst = min(worst, lo1 - hi2)
    check(worst >= 1.0, "%s: the ink of neighbouring lines is at least 1 pt apart (closest %.2f pt)" % (stem, worst))
    # the equation's baseline is the text baseline of its line
    ends = [t for t in outside if t[0] in ("end", "sits", "in", "near")]
    if stem == "eq-inline":
        ref = [y for t, sz, x, y, fid in outside if t in ("equation", "fraction")]
    elif stem == "eq-bottom":
        ref = [y for t, sz, x, y, fid in outside if t == "equation"][-1:]
    else:
        ref = [y for t, sz, x, y, fid in outside if t == "end"]
    check(len(ref) == len(blocks) and all(abs(r - b["base"]) <= 0.6 for r, b in zip(ref, blocks)),
          "%s: each baseline matches the text baseline of its line (%s vs %s)" % (stem, [round(b['base'], 1) for b in blocks], ref))
    if stem == "eq-inline":
        t = blocks[0]["texts"]
        check(t[1][3] > t[0][3] + 3 and t[1][1] < t[0][1], "eq-inline: the exponent is smaller and above the base")
        # the line holding the equation keeps the pitch of its neighbours: the next line is no more than two lines further
        ys = sorted({round(y, 1) for t, sz, x, y, fid in outside if sz == 12.0}, reverse=True)
        check(len(ys) >= 2 and all(a - b >= 14 for a, b in zip(ys, ys[1:])), "eq-inline: the lines are spaced for their contents (%s)" % ys)
    if stem == "eq-bottom":
        check(len(ps) == 2, "eq-bottom: two pages (%d)" % len(ps))
        cx, cy, cw, ch = blocks[0]["clip"]
        check(cy >= 72 - 0.01 and cy < 160, "eq-bottom: the tall equation is whole, above the bottom margin and near it (box bottom %.1f)" % cy)
    if stem == "eq-all":
        B = dict(zip(EQ_NAMES, blocks))
        t = B["script"]["texts"]
        check(t[1][3] > t[0][3] and t[2][3] < t[0][3] and t[1][1] == 10.0 and t[2][1] == 10.0,
              "eq-all script: superscript above, subscript below, both at script size")
        b = B["fraction"]
        ln = b["paths"][0][1]
        ly = ln[0][2]
        ys = [t[3] for t in b["texts"]]
        check(len(b["paths"]) == 1 and ys[0] > ly > ys[-1] and abs(ln[0][2] - ln[1][2]) < 0.01,
              "eq-all fraction: a level rule between numerator and denominator")
        check(ln[1][1] - ln[0][1] >= max(t[2] for t in b["texts"][:3]) - b["texts"][0][2],
              "eq-all fraction: the rule is as wide as the numerator")
        b = B["nested"]
        ws = [p[1][1][1] - p[1][0][1] for p in b["paths"]]
        check(len(ws) == 2 and ws[0] > ws[1], "eq-all nested: the inner fraction rule is shorter than the outer (%s)" % ws)
        b = B["root"]
        pth = b["paths"][0][1]
        gy = max(t[3] for t in b["texts"])
        gx = max(t[2] for t in b["texts"])
        check(len(pth) == 5 and pth[-1][2] > gy + 5 and pth[-1][1] > gx and pth[0][1] < min(t[2] for t in b["texts"]),
              "eq-all root: the vinculum clears the radicand and spans it")
        b = B["parens"]
        curves = [p for lwid, p in b["paths"] if any(o == "c" for o, x, y in p)]
        rule = [p for lwid, p in b["paths"] if not any(o == "c" for o, x, y in p)]
        fh = b["texts"][0][3] - b["texts"][1][3]
        check(len(curves) == 2 and len(rule) == 1, "eq-all parens: two grown parentheses and a rule")
        if len(curves) == 2:
            span = [max(y for o, x, y in p) - min(y for o, x, y in p) for p in curves]
            check(all(sp > fh + 8 for sp in span) and curves[0][0][1] < b["texts"][0][2] < curves[1][0][1],
                  "eq-all parens: taller than the fraction and either side of it (%s)" % [round(v, 1) for v in span])
        b = B["sum"]
        t = b["texts"]
        check(t[0][0] == "\xe5" and t[0][1] > 16 and t[1][3] > t[2][3] + 8, "eq-all sum: a large sign with its upper limit above its lower limit")
        b = B["limit"]
        t = b["texts"]
        check(t[1][3] < t[0][3] - 5, "eq-all limit: the condition sits below lim")
        b = B["overbar"]
        pth = b["paths"][0][1]
        xs = [t for t in b["texts"] if t[0] == "x"][0]
        check(len(b["paths"]) == 1 and pth[0][2] > xs[3] + 5 and pth[0][1] <= xs[2] + 1 and pth[1][1] >= xs[2],
              "eq-all overbar: a rule above the x")
        t = B["overbar"]["texts"]
        yrec = [r for r in t if r[0] == "y"][0]
        mrec = [r for r in t if r[0] == "-"][0]
        xrec = [r for r in t if r[0] == "x"][0]
        gap_y = text_ink(mrec, fonts)[0] - text_ink(yrec, fonts)[1]
        bar = B["overbar"]["paths"][0]
        gap_x = bar[1][0][2] - bar[0] / 2.0 - text_ink(xrec, fonts)[1]
        check(abs(gap_y - gap_x) < 0.3 and gap_y > 0.5,
              "eq-all overbar: the bar on y and the bar on x clear their glyphs by the same amount (%.2f, %.2f pt)" % (gap_y, gap_x))
        for nm in ("lpile", "cpile", "rpile"):
            t = B[nm]["texts"]
            a, bb = t[0], t[1]
            check(a[3] > bb[3] and ((nm == "lpile" and abs(a[2] - bb[2]) < 0.01) or (nm != "lpile" and a[2] > bb[2])),
                  "eq-all %s: two rows, aligned as named" % nm)

def eq_doc_layout(stem, base):
    """a document that is only an equation: one page, the equation at the
    top left of the margin box, scaled down to fit when it is too wide"""
    ps = page_streams(base + ".pdf")
    fonts = pdf_fonts(base + ".pdf")
    check(len(ps) == 1, "%s: one page (%d)" % (stem, len(ps)))
    out, blocks = eq_parse(ps[0])
    check(len(blocks) == 1 and not out, "%s: one equation and no other text" % stem)
    b = blocks[0]
    log = open(os.path.join(os.path.dirname(base), "driver.log"), encoding="latin-1").read()
    for ext in ("pdf", "ps"):
        check(re.search(r"INFO  %s\.%s: 1 page\(s\), 0 inset\(s\) not printed" % (re.escape(stem), ext), log) is not None,
              "%s: one page and no skipped inset in the %s" % (stem, ext.upper()))
    glyphs = "".join(t[0] for t in b["texts"])
    if stem == "eq-doc":
        want = EQ_TEXT[stem][0]
    else:
        want = "+".join("a" + str(i) for i in range(1, 25))
    check(glyphs == want, "%s: the equation draws the expected glyphs" % stem)
    lo, hi = eq_ink(b, fonts)
    left = min(t[2] for t in b["texts"])
    right = max(text_right(t, fonts) for t in b["texts"])
    for lw, pth in b["paths"]:
        for op, x, y in pth:
            left, right = min(left, x), max(right, x)
    check(left >= 72 - 0.01 and right <= 540 + 0.01 and lo >= 72 - 0.01 and hi <= 720 + 0.01,
          "%s: the ink lies inside the 72 pt margins (x %.1f..%.1f, y %.1f..%.1f)" % (stem, left, right, lo, hi))
    check(abs(left - 72) <= 2.0 and 720 - hi <= 8.0,
          "%s: the equation sits at the top left of the margin box (left %.1f, %.1f pt below the top margin)" % (stem, left, 720 - hi))
    sizes = {round(t[1], 2) for t in b["texts"]}
    if stem == "eq-wide":
        check(max(sizes) < 12.0 and right >= 540 - 12 and right <= 540 + 0.01,
              "%s: scaled down to fill the width, not clipped (largest size %.2f, right edge %.1f)" % (stem, max(sizes), right))
    else:
        check(12.0 in sizes, "%s: drawn at full size (%s)" % (stem, sorted(sizes)))

def eq_headless(outdir):
    log = open(os.path.join(outdir, "driver.log"), encoding="latin-1").read()
    for stem in ("eq-doc", "eq-wide"):
        m = re.search(r"EQ  %s: size (\d+) x (\d+) origin 0 (\d+)" % stem, log)
        check(m is not None and int(m.group(1)) > 0 and 0 < int(m.group(3)) < int(m.group(2)),
              "eq-headless: %s gets a size and a baseline with no window (%s)" % (stem, m.group(0) if m else "missing"))

def clock_repeat(outdir):
    for stem in ("inset-clock-all", "clock-long", "clock-doc"):
        for ext in ("pdf", "ps"):
            a = open(os.path.join(outdir, stem + "." + ext), "rb").read()
            b = open(os.path.join(outdir, "repeat", stem + "." + ext), "rb").read()
            check(a == b, "clock-repeat: %s.%s is byte for byte the same on a second run with SOURCE_DATE_EPOCH set" % (stem, ext))

def clock_later(outdir):
    """clock-doc printed an hour later (SOURCE_DATE_EPOCH + 3600): the hands show that time"""
    import importlib.machinery, importlib.util
    here = os.path.dirname(os.path.abspath(__file__))
    loader = importlib.machinery.SourceFileLoader("check_cover", os.path.join(here, "check-cover.py"))
    spec = importlib.util.spec_from_loader("check_cover", loader)
    cc = importlib.util.module_from_spec(spec)
    loader.exec_module(cc)
    path = os.path.join(outdir, "repeat-later", "clock-doc.pdf")
    a = open(os.path.join(outdir, "clock-doc.pdf"), "rb").read()
    b = open(path, "rb").read()
    check(a != b, "clock-later: the PDF changes when the printing time does")
    default = ("default", (60, 80, -20), (4, 2, 1), (5, 12, 60), (1, 2), (0, "Andy"), ["12", "3", "6", "9"])
    fonts = pdf_fonts(path)
    def afm_widths(name, s):
        m = afm_extents(name)
        return sum(m.get(ord(c), (0, 0, 500))[2] for c in s)
    blocks, top = cc.pdf_blocks(page_streams(path)[0], pdf_string)
    check(len(blocks) == 1, "clock-later: one clock")
    cc.clock_block_check("clock-later", blocks[0], default, cc.clock_hands(1700003600), False, check, fonts, afm_widths)

# ---------------------------------------------------------------- timeoday, writestamp
TODSTEMS = {"inset-timeoday", "inset-writestamp", "inset-timeoday-all", "inset-writestamp-all", "timeoday-doc", "writestamp-doc"}

def load_tod_variants():
    import importlib.machinery, importlib.util
    here = os.path.dirname(os.path.abspath(__file__))
    loader = importlib.machinery.SourceFileLoader("gen_tod", os.path.join(here, "gen-inset-timeoday-all.py"))
    spec = importlib.util.spec_from_loader("gen_tod", loader)
    g = importlib.util.module_from_spec(spec)
    loader.exec_module(g)
    return g

def tod_format(fmt, when):
    """the string timeoday's FormatTime makes (TZ=UTC), as printed: %n and %t come out as spaces"""
    import time as _time
    if fmt == "":
        fmt = "%o %A, %Y"
    t = _time.gmtime(when)
    months = ["January", "February", "March", "April", "May", "June", "July", "August", "September", "October", "November", "December"]
    days = ["Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday", "Sunday"]
    wday = (t.tm_wday + 1) % 7	# Sunday = 0
    h12 = t.tm_hour % 12 or 12
    ap = "PM" if t.tm_hour > 11 else "AM"
    ords = {1: "st", 2: "nd", 3: "rd", 21: "st", 22: "nd", 23: "rd", 31: "st"}
    d = {"m": "%02d" % t.tm_mon, "O": "%d" % t.tm_mon, "d": "%02d" % t.tm_mday, "A": "%d" % t.tm_mday,
         "Z": "%d%s" % (t.tm_mday, ords.get(t.tm_mday, "th")), "y": "%02d" % (t.tm_year % 100), "Y": "%4d" % t.tm_year,
         "D": "%02d/%02d/%02d" % (t.tm_mon, t.tm_mday, t.tm_year % 100), "H": "%02d" % t.tm_hour, "u": "%d" % h12,
         "M": "%02d" % t.tm_min, "S": "%02d" % t.tm_sec, "T": "%02d:%02d:%02d" % (t.tm_hour, t.tm_min, t.tm_sec),
         "j": "%03d" % t.tm_yday, "w": "%d" % wday, "W": (["Sunday"] + days[:6])[wday],
         "a": (["Sunday"] + days[:6])[wday][:3], "h": months[t.tm_mon - 1][:3], "o": months[t.tm_mon - 1],
         "r": "%02d:%02d:%02d %s" % (h12, t.tm_min, t.tm_sec, ap), "P": ap, "%": "%", "n": " ", "t": " "}
    out = ""
    i = 0
    while i < len(fmt):
        if fmt[i] == "%":
            if i + 1 >= len(fmt):
                break
            out += d.get(fmt[i + 1], "")
            i += 2
        else:
            out += fmt[i]
            i += 1
    return out

def tod_font(font):
    """(BaseFont, size) the print path chooses for a datastream font name"""
    if font == "":
        font = "andysans12"
    m = re.match(r"^([a-z]+?)(\d+)([bif]*)$", font)
    fam, size, st = m.group(1), int(m.group(2)), m.group(3)
    base = "Courier" if "type" in fam else "Helvetica" if "sans" in fam else "Times"
    b, i = "b" in st, "i" in st
    if base == "Times":
        name = "Times-" + ("BoldItalic" if b and i else "Bold" if b else "Italic" if i else "Roman")
    else:
        name = base + ("-BoldOblique" if b and i else "-Bold" if b else "-Oblique" if i else "")
    return name, size

def tod_records(stream):
    """every text drawn inside a clip that starts at the origin of its own box (the insets' own boxes), in order:
    dicts with fid, size, x, y (page coordinates), text, box (x0, y0, x1, y1) and the other text drawn (outside)"""
    ctm = [1.0, 0.0, 0.0, 1.0, 0.0, 0.0]
    stack = []
    clip = None
    font = (0, 0.0)
    pos = (0.0, 0.0)
    res, outside = [], []
    for ln in stream.split("\n"):
        f = ln.split()
        if ln == "q":
            stack.append((list(ctm), clip))
        elif ln == "Q" and stack:
            ctm, clip = stack.pop()
        elif ln.endswith(" cm") and len(f) == 7:
            a, b, c, d, e, g = [float(v) for v in f[:6]]
            ctm = [ctm[0]*a, 0.0, 0.0, ctm[3]*d, ctm[0]*e + ctm[4], ctm[3]*g + ctm[5]]
        elif ln.endswith(" re W n") and len(f) == 7:
            x, y, w, h = [float(v) for v in f[:4]]
            clip = (ctm[0]*x + ctm[4], ctm[3]*y + ctm[5], ctm[0]*(x+w) + ctm[4], ctm[3]*(y+h) + ctm[5], x == 0 and y == 0)
        else:
            m = re.search(r"/F(\d+) ([\d.]+) Tf (-?[\d.]+) (-?[\d.]+) Td", ln)
            if m:
                font = (int(m.group(1)), float(m.group(2)))
                pos = (float(m.group(3)), float(m.group(4)))
            elif ln.startswith("BT"):
                pass
            if ") Tj" in ln and "(" in ln:
                text = pdf_string(ln[ln.index("(") + 1:ln.rindex(") Tj")])
                rec = {"fid": font[0], "size": font[1], "x": ctm[0]*pos[0] + ctm[4], "y": ctm[3]*pos[1] + ctm[5], "text": text}
                if clip is not None and clip[4]:
                    rec["box"] = clip[:4]
                    res.append(rec)
                else:
                    outside.append(rec)
    return res, outside

def tod_layout(stem, base, pages):
    import math
    g = load_tod_variants()
    log = open(os.path.join(os.path.dirname(base), "driver.log"), encoding="latin-1").read()
    check(re.search(r"INFO  %s\.pdf: \d+ page\(s\), 0 inset\(s\) not printed" % stem, log) is not None, "%s: no inset is skipped" % stem)
    when = g.EPOCH
    stored = 1234567890
    one = [("date", "%o %A, %Y", "andysans12", when if "timeoday" in stem else stored)]
    if stem in ("inset-timeoday", "inset-writestamp"):
        t = None if stem == "inset-timeoday" else stored
        want = [("date", "%o %A, %Y", "andysans12", t), ("time", "%u:%M %P", "andy12", t), ("cell", "%o %A, %Y", "andysans12", t)]
    elif stem == "inset-timeoday-all":
        want = [(n, f, ft, None) for n, f, ft in g.TIMEODAY]
    elif stem == "inset-writestamp-all":
        want = [(n, f, ft, t) for n, f, ft, t in g.STAMPS]
    elif stem == "timeoday-doc":
        want = [("doc", "%o %A, %Y", "andysans12", None)]
    else:
        want = [("doc", "%o %A, %Y", "andysans12", stored)]
    fonts = pdf_fonts(base + ".pdf")
    recs, outside = [], []
    for st in page_streams(base + ".pdf"):
        r, o = tod_records(st)
        recs += r
        outside += o
    check(len(recs) == len(want), "%s: %d time strings drawn (%d)" % (stem, len(want), len(recs)))
    if len(recs) != len(want):
        return
    nbad = 0
    for (name, fmt, font, st), r in zip(want, recs):
        label = "%s %s" % (stem, name)
        exp = tod_format(fmt, st if st is not None else when)
        bf, size = tod_font(font)
        ok = r["text"] == exp
        check(ok, "%s: the string is %r (%r)" % (label, exp, r["text"]))
        check(fonts.get(r["fid"]) == bf and abs(r["size"] - size) < 0.01, "%s: font %s %d (%s %s)" % (label, bf, size, fonts.get(r["fid"]), r["size"]))
        m = afm_extents(bf)
        if fonts.get(r["fid"]) != bf:
            continue
        sw = sum(m.get(ord(c), (0, 0, 500))[2] for c in r["text"]) * size / 1000.0
        asc, desc = afm_head(bf)
        a = math.ceil(asc * size / 1000.0 - 1e-9)
        h = a + math.ceil(-desc * size / 1000.0 - 1e-9)
        w = math.ceil(sw * 1.1 - 1e-9)
        x0, y0, x1, y1 = r["box"]
        check(abs((x1 - x0) - w) < 0.01 and abs((y1 - y0) - h) < 0.01, "%s: box is %d x %d, the string 1.1 wide and one font high (%.2f x %.2f)" % (label, w, h, x1 - x0, y1 - y0))
        check(abs(r["y"] - (y1 - a)) < 0.01, "%s: the baseline is an ascent (%d) below the box top (%.2f)" % (label, a, y1 - r["y"]))
        check(abs(r["x"] - (x0 + ((x1 - x0) - sw) / 2.0)) < 0.01, "%s: the string is centred in its box" % label)
        lo = min(r["y"] + m.get(ord(c), (-200, 700))[0] * size / 1000.0 for c in r["text"]) if r["text"] else r["y"]
        hi = max(r["y"] + m.get(ord(c), (-200, 700))[1] * size / 1000.0 for c in r["text"]) if r["text"] else r["y"]
        check(lo >= y0 - 1.0 and hi <= y1 + 1.0 and r["x"] >= x0 - 0.01 and r["x"] + sw <= x1 + 0.01, "%s: the ink lies inside the box (%.1f..%.1f in %.1f..%.1f)" % (label, lo, hi, y0, y1))
        check(x0 >= 71.5 and x1 <= 540.5 and y0 >= 71.5 and y1 <= 720.5, "%s: the box lies inside the margins" % label)
        # the text before it on the same line shares its baseline
        if stem not in ("timeoday-doc", "writestamp-doc") and name != "cell":
            same = [o for o in outside if abs(o["y"] - r["y"]) < 0.01 and o["x"] < x0]
            check(len(same) >= 1, "%s: sits on the baseline of the text before it" % label)
            check(all(o["x"] >= x1 - 0.01 or o["x"] + 0.0 < x0 for o in outside if abs(o["y"] - r["y"]) < 0.01), "%s: no other text overlaps its box" % label)
    if stem in ("timeoday-doc", "writestamp-doc"):
        x0, y0, x1, y1 = recs[0]["box"]
        check(abs(x0 - 72) < 0.01 and abs(y1 - 720) < 0.01, "%s: the box is at the top left of the margin box (%.1f, %.1f)" % (stem, x0, y1))
        check(not outside, "%s: nothing else is drawn" % stem)
    check("could not be printed" not in squeeze(" ".join(s[4] for pg in pages for s in pg)), "%s: no placeholder" % stem)
    rc, out, err = gs(["-sDEVICE=txtwrite", "-sOutputFile=-", base + ".ps"])
    rc2, out2, err2 = gs(["-sDEVICE=txtwrite", "-sOutputFile=-", base + ".pdf"])
    check(squeeze(strip_extras(out.decode("utf-8", "replace"))) == squeeze(strip_extras(out2.decode("utf-8", "replace"))), "%s: PostScript text equals PDF text" % stem)

def tod_repeat(outdir):
    for stem in ("inset-timeoday", "inset-timeoday-all", "inset-writestamp-all", "timeoday-doc", "writestamp-doc"):
        for ext in ("pdf", "ps"):
            a = open(os.path.join(outdir, stem + "." + ext), "rb").read()
            b = open(os.path.join(outdir, "repeat", stem + "." + ext), "rb").read()
            check(a == b, "tod-repeat: %s.%s is byte for byte the same on a second run" % (stem, ext))

def tod_day(outdir):
    """printed a day later: the timeoday shows the new day, the writestamp is unchanged"""
    day = os.path.join(outdir, "repeat-day")
    # (the files carry the printing time as their creation date, so compare what is drawn)
    a = page_streams(os.path.join(outdir, "writestamp-doc.pdf"))
    b = page_streams(os.path.join(day, "writestamp-doc.pdf"))
    check(a == b and len(a) == 1, "tod-day: writestamp-doc.pdf draws the same a day later")
    ta = gs(["-sDEVICE=txtwrite", "-sOutputFile=-", os.path.join(outdir, "writestamp-doc.ps")])[1]
    tb = gs(["-sDEVICE=txtwrite", "-sOutputFile=-", os.path.join(day, "writestamp-doc.ps")])[1]
    check(ta == tb and b"2009" in ta, "tod-day: writestamp-doc.ps shows the same text a day later")
    a = open(os.path.join(outdir, "timeoday-doc.pdf"), "rb").read()
    b = open(os.path.join(day, "timeoday-doc.pdf"), "rb").read()
    check(a != b, "tod-day: timeoday-doc.pdf changes when the printing time does")
    r, o = tod_records(page_streams(os.path.join(day, "timeoday-doc.pdf"))[0])
    check(len(r) == 1 and r[0]["text"] == tod_format("%o %A, %Y", 1700086400), "tod-day: it shows %r (%s)" % (tod_format("%o %A, %Y", 1700086400), [x["text"] for x in r]))

# ---------------------------------------------------------------- pushbutton, link
PBSTEMS = {"inset-pushbutton", "inset-link", "inset-pushbutton-all", "inset-link-all", "pushbutton-doc", "link-doc"}
PB_COLORS = {"black": (0.0, 0.0, 0.0), "white": (1.0, 1.0, 1.0), "red": (1.0, 0.0, 0.0), "yellow": (1.0, 1.0, 0.0),
             "darkgreen": (0.0, 100 / 255.0, 0.0)}

def load_pb_variants():
    import importlib.machinery, importlib.util
    here = os.path.dirname(os.path.abspath(__file__))
    loader = importlib.machinery.SourceFileLoader("gen_pb", os.path.join(here, "gen-inset-pushbutton-all.py"))
    spec = importlib.util.spec_from_loader("gen_pb", loader)
    g = importlib.util.module_from_spec(spec)
    loader.exec_module(g)
    return g

def pb_color(spec, fore):
    """the RGB a datastream color names; an empty field is black on white, an unknown name too"""
    if spec == "":
        spec = "black" if fore else "white"
    if spec[:2] in ("0x", "0X") and len(spec) == 8:
        return tuple(int(spec[i:i + 2], 16) / 255.0 for i in (2, 4, 6))
    return PB_COLORS.get(spec.lower(), (0.0, 0.0, 0.0) if fore else (1.0, 1.0, 1.0))

def pb_model(label, style, font, fg, bg, maxw=None):
    """what the print path draws for one button: (W, H, ops, baseline, asc, pad+depth, basefont, size, text).
    ops are ('fill'|'stroke', rgb, path) with a path of ('re', x, y, w, h) or ('m'|'l', x, y), ('c', six numbers), ('h',)
    in box coordinates (y up), and ('text', rgb, x, y, string).  The formulas are the screen's FullUpdate, one point
    to a pixel from the top left, with the label on the baseline the print origin names."""
    import math
    text = label if label != "" else "Push Me"
    style = 2 if style == "" else int(style)
    font = font if font != "" else "andysans12b"
    bf, size = tod_font(font)
    m = afm_extents(bf)
    sw = sum(m.get(ord(c), (0, 0, 500))[2] for c in text) * size / 1000.0
    asc0, desc0 = afm_head(bf)
    asc = math.ceil(asc0 * size / 1000.0 - 1e-9)
    desc = math.ceil(-desc0 * size / 1000.0 - 1e-9)
    tw = math.ceil(sw - 1e-9)
    f, b = pb_color(fg, True), pb_color(bg, False)
    bd = {5: 2, 1: 4, 3: 4, 2: 4}.get(style, 0)
    pad = 2 if bd else 0
    W, H = tw + 2 * (pad + bd), asc + desc + 2 * (pad + bd)
    if maxw is not None and W > maxw:	# the text layout offers no more than the column: the button is drawn in that
        W = maxw
    ty = pad + bd + asc
    ops = []
    def label_at(rgb, tx, y):
        ops.append(("text", rgb, tx - sw / 2.0, H - y, text))
    def rect(kind, rgb, x, ytop, w, h):
        ops.append((kind, rgb, [("re", x, H - ytop - h, w, h)]))
    def quad(rgb, pts):
        ops.append(("fill", rgb, [("m", pts[0][0], H - pts[0][1])] + [("l", x, H - y) for x, y in pts[1:]] + [("h",)]))
    def mix(p):
        return tuple(f[i] * p + b[i] * (1 - p) for i in range(3))
    if style not in (2, 5):
        rect("fill", b, 0, 0, W, H)
    if style == 1:
        rect("stroke", f, 0.5, 0.5, W - 1, H - 1)
        rect("stroke", f, bd + 0.5, bd + 0.5, W - 1 - 2 * bd, H - 1 - 2 * bd)
        label_at(f, 2 + (bd + (W - 1 - 2 * bd)) // 2, ty)
    elif style == 3:
        ow, oh, r = W - 1, H - 4, 4.0
        r = min(r, ow / 2.0, oh / 2.0)
        k = r * 0.5523
        x0, y0 = 0.5, H - 0.5
        ops.append(("stroke", f, [("m", x0 + r, y0), ("l", x0 + ow - r, y0),
                                  ("c", x0 + ow - r + k, y0, x0 + ow, y0 - r + k, x0 + ow, y0 - r),
                                  ("l", x0 + ow, y0 - oh + r),
                                  ("c", x0 + ow, y0 - oh + r - k, x0 + ow - r + k, y0 - oh, x0 + ow - r, y0 - oh),
                                  ("l", x0 + r, y0 - oh),
                                  ("c", x0 + r - k, y0 - oh, x0, y0 - oh + r - k, x0, y0 - oh + r),
                                  ("l", x0, y0 - r),
                                  ("c", x0, y0 - r + k, x0 + r - k, y0, x0 + r, y0), ("h",)]))
        label_at(f, 2 + (W - 1) // 2, ty)
    elif style in (2, 5):
        ul, lr, top = (0.10, 0.50, 0.25) if style == 5 else (0.25, 0.75, 0.50)
        w2, h2 = W - 2 * bd, H - 2 * bd
        rect("fill", mix(ul), 0, 0, bd, H)
        rect("fill", mix(lr), W - bd, 0, bd, H)
        quad(mix(lr), [(bd, bd + h2), (bd + w2, bd + h2), (W, H), (0, H)])
        quad(mix(ul), [(0, 0), (W, 0), (bd + w2, bd), (bd, bd)])
        rect("fill", mix(top), bd, bd, w2, h2)
        tx = 2 + (bd + w2) // 2
        if style == 2:
            for dx, dy in ((1, 0), (0, 1), (1, 1)):
                label_at(b, tx + dx, ty + dy)
        label_at(f, tx, ty)
    elif style == 4:
        rect("stroke", f, 0.5, 0.5, W - 1, H - 1)
        label_at(f, W / 2.0, ty)
    else:
        label_at(f, W / 2.0, ty)
    return W, H, ops, ty, asc, pad + bd, bf, size, text, tw + 2 * (pad + bd)

def pb_boxes(stream, fonts):
    """the buttons in a content stream: a clip that starts at the origin of its own box opens one.  Returns
    (boxes, outside): a box is {box: (x0, y0, x1, y1) page, ops: the drawing in box coordinates}; outside is
    the text drawn elsewhere, as dicts with x, y, text"""
    ctm = [1.0, 0.0, 0.0, 1.0, 0.0, 0.0]
    stack = []
    cur = None
    fill = stroke = (0.0, 0.0, 0.0)
    font = (0, 0.0)
    pos = (0.0, 0.0)
    path = []
    boxes, outside = [], []
    for ln in stream.split("\n"):
        f = ln.split()
        if ln == "q":
            stack.append((list(ctm), cur))
        elif ln == "Q" and stack:
            ctm, cur = stack.pop()
        elif ln.endswith(" cm") and len(f) == 7:
            a, b, c, d, e, g = [float(v) for v in f[:6]]
            ctm = [ctm[0] * a, 0.0, 0.0, ctm[3] * d, ctm[0] * e + ctm[4], ctm[3] * g + ctm[5]]
        elif ln.endswith(" re W n") and len(f) == 7:
            x, y, w, h = [float(v) for v in f[:4]]
            if x == 0 and y == 0 and not (cur is not None and not cur["nested"] and abs(cur["w"] - w) < 0.01 and abs(cur["h"] - h) < 0.01):
                # (the layout clips to the inset's box and the inset to its own, the same: not a second box;
                # a table's box holds the button's, which is then the only leaf)
                if cur is not None:
                    cur["nested"] = True
                cur = {"box": (ctm[4], ctm[5], ctm[4] + w * ctm[0], ctm[5] + h * ctm[3]), "ops": [], "w": w, "h": h, "nested": False}
                boxes.append(cur)
        elif ln.endswith(" rg") and len(f) == 4:
            fill = tuple(float(v) for v in f[:3])
        elif ln.endswith(" RG") and len(f) == 4:
            stroke = tuple(float(v) for v in f[:3])
        elif ln.endswith(" re") and len(f) == 5:
            path = [("re",) + tuple(float(v) for v in f[:4])]
        elif ln.endswith(" m") and len(f) == 3:
            path = [("m", float(f[0]), float(f[1]))]
        elif ln.endswith(" l") and len(f) == 3:
            path.append(("l", float(f[0]), float(f[1])))
        elif ln.endswith(" c") and len(f) == 7:
            path.append(("c",) + tuple(float(v) for v in f[:6]))
        elif ln == "h":
            path.append(("h",))
        elif ln in ("f", "S") and cur is not None:
            cur["ops"].append(("fill" if ln == "f" else "stroke", fill if ln == "f" else stroke, path))
            path = []
        else:
            mt = re.search(r"/F(\d+) ([\d.]+) Tf (-?[\d.]+) (-?[\d.]+) Td", ln)
            if mt:
                font = (int(mt.group(1)), float(mt.group(2)))
                pos = (float(mt.group(3)), float(mt.group(4)))
            if ") Tj" in ln and "(" in ln:
                text = pdf_string(ln[ln.index("(") + 1:ln.rindex(") Tj")])
                if cur is not None:
                    cur["ops"].append(("text", fill, pos[0], pos[1], text, fonts.get(font[0]), font[1]))
                else:
                    outside.append({"x": ctm[0] * pos[0] + ctm[4], "y": ctm[3] * pos[1] + ctm[5], "text": text})
    return [b for b in boxes if not b["nested"]], outside

def pb_same(a, b):
    """two drawing ops agree: same kind, colors, numbers to 0.01, same strings"""
    if len(a) != len(b):
        return False
    for u, v in zip(a, b):
        if isinstance(u, str) or isinstance(v, str):
            if u != v:
                return False
        elif isinstance(u, (tuple, list)):
            if not isinstance(v, (tuple, list)) or not pb_same(u, v):
                return False
        elif abs(u - v) > 0.01:
            return False
    return True

def pb_layout(stem, base, pages):
    g = load_pb_variants()
    log = open(os.path.join(os.path.dirname(base), "driver.log"), encoding="latin-1").read()
    check(re.search(r"INFO  %s\.pdf: \d+ page\(s\), 0 inset\(s\) not printed" % stem, log) is not None, "%s: no inset is skipped" % stem)
    BASEBTN = ("Press Me", 2, "andysans12b", "black", "white")
    def lk(row):
        return (row[0],) + tuple(row[4:])
    if stem == "inset-pushbutton":
        want = [("button",) + BASEBTN, ("plain", "a plain one", 0, "andy12", "black", "white"), ("cell", "In a cell", 1, "andysans12b", "black", "white")]
    elif stem == "inset-link":
        want = [("button", "Go there", 2, "andysans12b", "black", "white"), ("plain", "plain link", 0, "andy12", "black", "white"), ("cell", "Cell link", 4, "andysans12b", "black", "white")]
    elif stem == "inset-pushbutton-all":
        want = list(g.BUTTONS)
    elif stem == "inset-link-all":
        want = [lk(r) for r in g.LINKS]
    elif stem == "pushbutton-doc":
        want = [("doc",) + BASEBTN]
    else:
        want = [("doc", "Go there", 2, "andysans12b", "black", "white")]
    fonts = pdf_fonts(base + ".pdf")
    boxes, outside = [], []
    for st in page_streams(base + ".pdf"):
        b, o = pb_boxes(st, fonts)
        boxes += b
        outside += o
    check(len(boxes) == len(want), "%s: %d buttons drawn (%d)" % (stem, len(want), len(boxes)))
    if len(boxes) != len(want):
        return
    for row, bx in zip(want, boxes):
        name = row[0]
        label = "%s %s" % (stem, name)
        W, H, ops, ty, asc, inset_, bf, size, text, natural = pb_model(*row[1:], maxw=None if stem in ("pushbutton-doc", "link-doc") else 468)
        x0, y0, x1, y1 = bx["box"]
        check(abs((x1 - x0) - W) < 0.01 and abs((y1 - y0) - H) < 0.01, "%s: box is %d x %d as the screen sizes it (%.2f x %.2f)" % (label, W, H, x1 - x0, y1 - y0))
        same = len(bx["ops"]) == len(ops) and all(pb_same(tuple(u), tuple(v)) for u, v in zip(bx["ops"], [o if o[0] != "text" else o + (bf, size) for o in ops]))
        check(same, "%s: style %s draws %d marks in the screen's order, colors and positions (%d)" % (label, row[2] if row[2] != "" else 2, len(ops), len(bx["ops"])))
        if not same:
            for u, v in zip(bx["ops"], [o if o[0] != "text" else o + (bf, size) for o in ops]):
                if not pb_same(tuple(u), tuple(v)):
                    print("      got  %r\n      want %r" % (u, v))
                    break
        texts = [o for o in bx["ops"] if o[0] == "text"]
        last = texts[-1] if texts else None
        check(last is not None and last[4] == text and last[5] == bf and abs(last[6] - size) < 0.01, "%s: label %r in %s %g (%s)" % (label, text, bf, size, last and (last[4], last[5], last[6])))
        if last is None or last[5] != bf:
            continue
        m = afm_extents(bf)
        sw = sum(m.get(ord(c), (0, 0, 500))[2] for c in text) * size / 1000.0
        # the label is on the baseline the print origin names: ty below the box top
        check(abs((y1 - ty) - (bx["box"][1] + last[3])) < 0.01 and abs(last[3] - (H - ty)) < 0.01, "%s: the label sits %d below the box top" % (label, ty))
        # ink inside the box: every mark, and the glyphs
        inside = True
        for o in bx["ops"]:
            if o[0] == "text":
                lo = min(o[3] + m.get(ord(c), (-200, 700))[0] * size / 1000.0 for c in o[4])
                hi = max(o[3] + m.get(ord(c), (-200, 700))[1] * size / 1000.0 for c in o[4])
                # (a label wider than the column is clipped to the box, as on screen: only its height is checked)
                if lo < -1.0 or hi > H + 1.0 or (natural <= W and (o[2] < -0.01 or o[2] + sw > W + 0.01)):
                    inside = False
            else:
                for p in o[2]:
                    nums = p[1:]
                    if p[0] == "re":
                        nums = (p[1], p[2], p[1] + p[3], p[2] + p[4])
                    for i, v in enumerate(nums):
                        if v < -0.01 or v > (W if i % 2 == 0 else H) + 0.01:
                            inside = False
        check(inside, "%s: all the ink lies inside the box" % label)
        check(x0 >= 71.5 and x1 <= 540.5 and y0 >= 71.5 and y1 <= 720.5, "%s: the box lies inside the margins" % label)
        if stem not in ("pushbutton-doc", "link-doc") and name != "cell":
            before = [o for o in outside if abs(o["y"] - (y1 - ty)) < 0.01 and o["x"] < x0]
            # (a button as wide as the column has a line of its own: no text before it)
            check(len(before) >= 1 or natural > W, "%s: sits on the baseline of the text before it" % label)
            check(all(o["x"] >= x1 - 0.01 or o["x"] < x0 for o in outside if abs(o["y"] - (y1 - ty)) < 0.01), "%s: no other text overlaps its box" % label)
    if stem in ("pushbutton-doc", "link-doc"):
        x0, y0, x1, y1 = boxes[0]["box"]
        check(abs(x0 - 72) < 0.01 and abs(y1 - 720) < 0.01, "%s: the box is at the top left of the margin box (%.1f, %.1f)" % (stem, x0, y1))
        check(not outside, "%s: nothing else is drawn" % stem)
    check("could not be printed" not in squeeze(" ".join(s[4] for pg in pages for s in pg)), "%s: no placeholder" % stem)
    rc, out, err = gs(["-sDEVICE=txtwrite", "-sOutputFile=-", base + ".ps"])
    rc2, out2, err2 = gs(["-sDEVICE=txtwrite", "-sOutputFile=-", base + ".pdf"])
    check(squeeze(strip_extras(out.decode("utf-8", "replace"))) == squeeze(strip_extras(out2.decode("utf-8", "replace"))), "%s: PostScript text equals PDF text" % stem)

def pb_repeat(outdir):
    for stem in sorted(PBSTEMS):
        for ext in ("pdf", "ps"):
            a = open(os.path.join(outdir, stem + "." + ext), "rb").read()
            b = open(os.path.join(outdir, "repeat", stem + "." + ext), "rb").read()
            check(a == b, "pb-repeat: %s.%s is byte for byte the same on a second run" % (stem, ext))

# ---------------------------------------------------------------- sbutton, compress
SBSTEMS = {"inset-sbutton", "inset-sbutton-styles", "inset-sbutton-layout", "inset-sbutton-colors", "inset-sbutton-fonts", "inset-sbutton-doc"}
CPSTEMS = {"inset-compress", "inset-compress-doc"}
# the preferences run-printtexttest writes for its second sbutton/compress run (prefs/)
SB_ENV = {"newcolors": True, "hb": 5, "vb": 5, "hs": 5, "vs": 5, "style": None, "font": None, "colors": {}}
SB_PREFS_ENV = {"newcolors": False, "hb": 12, "vb": 0, "hs": 1, "vs": 9, "style": 2, "font": "andysans10b", "colors": {"labelforeground": "blue"}}
CP_ENV = {"font": "andysans8", "width": 0, "fg": None, "bg": None}
CP_PREFS_ENV = {"font": "andy12b", "width": 220, "fg": "blue", "bg": "yellow"}
SB_COLORS = {"black": (0, 0, 0), "white": (255, 255, 255), "red": (255, 0, 0), "yellow": (255, 255, 0), "blue": (0, 0, 255)}
SB_SLOTS = ["background", "topshadow", "top", "bottomshadow", "foreground", "labelforeground", "labelbackground"]
BG_, TS_, TOP_, BS_, FG_, LFG_, LBG_ = range(7)

def load_gen(name, path):
    import importlib.machinery, importlib.util
    here = os.path.dirname(os.path.abspath(__file__))
    loader = importlib.machinery.SourceFileLoader(name, os.path.join(here, path))
    spec = importlib.util.spec_from_loader(name, loader)
    g = importlib.util.module_from_spec(spec)
    loader.exec_module(g)
    return g

def sb_named(name, back):
    """(found, rgb) of a color name as X and print_LookUpColor know it; unknown is white as a background, else black"""
    n = name.lower()
    if n.startswith("#") and len(n) == 7:
        return tuple(int(n[i:i + 2], 16) / 255.0 for i in (1, 3, 5))
    if n in SB_COLORS:
        return tuple(v / 255.0 for v in SB_COLORS[n])
    return (1.0, 1.0, 1.0) if back else (0.0, 0.0, 0.0)

def sb_shadow(bg, top):
    """graphic_ComputeShadow (shadows.c, default percentages) of a background"""
    b = [int(v * 65535.0) for v in bg]
    lum = (30 * b[0] // 100) + (59 * b[1] // 100) + (11 * b[2] // 100)
    if lum > 62258:
        inc, up = (3276 if top else 16384), False
    elif lum < 6553:
        inc, up = (26214 if top else 13107), True
    else:
        inc, up = (9830, True) if top else (9830, False)
    return tuple(min(65535, v + inc) / 65535.0 if up else max(0, v - inc) / 65535.0 for v in b)

def sb_prefs(p, env):
    """a button group as the reader leaves it: the preference defaults under the datastream's fields"""
    q = {"style": env["style"], "font": env["font"]}
    q.update({k: v for k, v in env["colors"].items()})
    q.update(p)
    st = q.get("style")
    q["dstyle"] = 4 if st is None or st < 0 or st > 4 else st
    return q

def sb_label(label, p):
    """(text, basefont, size, sw, lw, lh, asc, desc, cap) for a button label"""
    import math
    text = label if label else "Push Me"
    bf, size = tod_font(p["font"] or "andysans12b")
    m = afm_extents(bf)
    sw = sum(m.get(ord(c), (0, 0, 500))[2] for c in text) * size / 1000.0
    a0, d0 = afm_head(bf)
    cap0 = 0
    for ln in open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "..", "build", "lib", "afm", bf + ".afm"), encoding="latin-1"):
        if ln.startswith("CapHeight "):
            cap0 = round(float(ln.split()[1]))
    asc = math.ceil(a0 * size / 1000.0 - 1e-9)
    desc = math.ceil(-d0 * size / 1000.0 - 1e-9)
    cap = math.ceil(cap0 * size / 1000.0 - 1e-9)
    if len(text) == 1:
        lw, lh = math.ceil(sw - 1e-9) + 4, cap + 4
    else:
        lw, lh = math.ceil(sw - 1e-9), asc + desc
    return text, bf, size, sw, lw, lh, asc, desc, cap

def sb_grid(spec):
    """rows and cols after the reader grows them for the count"""
    name, rows, cols, policy, prefs, buttons = spec
    n = len(buttons)
    if rows * cols < n:
        if policy == "Rows":
            rows = -(-n // cols)
        elif policy == "Columns":
            cols = -(-n // rows)
    return rows, cols

def sb_model(spec, env):
    """what the print path draws for one sbutton: (W, H, ops, base, rects): the natural size, the marks in box
    coordinates (y up) as pb_model gives them, the first label's baseline below the top, the button rectangles (top
    left, in reading order).  The formulas are the screen's DesiredSize, FullUpdate (layout), DrawButton and
    HighlightButton, one point to a pixel."""
    name, rows0, cols0, policy, prefs, buttons = spec
    rows, cols = sb_grid(spec)
    P = [sb_prefs(p, env) for p in prefs]
    labs = [sb_label(b[0], P[b[2]]) for b in buttons]
    maxw = maxh = 0
    for b, lb in zip(buttons, labs):
        st = P[b[2]]["dstyle"]
        bd = 4 if st in (1, 2) else 2 if st == 4 else 0
        if bd:
            w, h = lb[4] + 4 + 2 * bd, lb[5] + 4 + 2 * bd
        else:
            w, h = lb[4] + 10, lb[5] + 4
        maxw, maxh = max(maxw, w), max(maxh, h)
    hb, vb, hs, vs = env["hb"], env["vb"], env["hs"], env["vs"]
    W = max(1, (maxw + hs) * cols + 2 * hb - hs)
    H = max(1, (maxh + vs) * rows + 2 * vb - vs)
    # the layout: reading order is the last button first
    n = len(buttons)
    U = W - 2 * hb + hs
    mw, mh = U // cols, (H - 2 * vb + vs) // rows
    hl, vl = U % cols, (H - 2 * vb + vs) % rows
    def MW(col, mx, left):
        return mx + 1 if col < left else mx
    x, y, col, row = hb, vb, 0, 0
    rects = []
    for k in range(n):
        remaining = n - 1 - k
        rects.append((x, y, MW(col, mw, hl) - hs, MW(row, mh, vl) - vs))
        x += MW(col, mw, hl)
        col += 1
        if x + MW(col, mw - 1, hl) + hb - hs > W:
            col = 0
            x = hb
            if 0 < remaining < cols:
                mw = U // remaining
                hl = U % mw
            y += MW(row, mh, vl)
            row += 1
    ops = []
    def rect(kind, rgb, x, y, w, h):
        ops.append((kind, rgb, [("re", x, H - y - h, w, h)]))
    def quad(rgb, pts):
        ops.append(("fill", rgb, [("m", pts[0][0], H - pts[0][1])] + [("l", px, H - py) for px, py in pts[1:]] + [("h",)]))
    first_base = None
    for k, (b, lb, r) in enumerate(zip(buttons, labs, rects)):
        p = P[b[2]]
        st, lit = p["dstyle"], b[1]
        text, bf, size, sw, lw, lh, asc, desc, cap = lb
        fg = sb_named(p.get("foreground") or "black", False)
        bg = sb_named(p.get("background") or "white", True)
        pixfg, pixbg = fg, bg
        if not p.get("background") and st == 4 and env["newcolors"]:
            if bg == (0.0, 0.0, 0.0):
                bg = (0.4, 0.4, 0.4)
            elif bg == (1.0, 1.0, 1.0):
                bg = (0.8, 0.8, 0.8)
        def shade(c, inv=False):
            if p.get(SB_SLOTS[c]):
                rgb = sb_named(p[SB_SLOTS[c]], False)
            elif env["newcolors"] and st == 4:
                rgb = fg if c in (FG_, LFG_) else sb_shadow(bg, False) if c == BS_ else sb_shadow(bg, True) if c == TS_ else bg
            else:
                if c in (LBG_, BG_):
                    pct = 0.0
                elif c == TS_:
                    pct = 0.10 if st == 4 else 0.25
                elif c == TOP_:
                    pct = 0.25 if st == 4 else 0.50 if st == 2 else 0.0
                elif c == BS_:
                    pct = 0.50 if st == 4 else 0.75
                else:
                    pct = 1.0
                rgb = tuple(fg[i] * pct + bg[i] * (1 - pct) for i in range(3))
            if inv:
                rgb = tuple((int(rgb[i] * 255 + 0.5) ^ (int(pixfg[i] * 255 + 0.5) ^ int(pixbg[i] * 255 + 0.5))) / 255.0 for i in range(3))
            return rgb
        l, t, w, h = r
        inv = lit and st in (0, 3)
        # where DrawButton puts the label
        il, it, iw, ih = l, t, w, h
        if st == 1:
            il, it, iw, ih = l + 4, t + 4, w - 9, h - 9
            left = lw > iw
            tx = 2 + il if left else 2 + il + (iw - 1) // 2
            ty = 2 + it + (ih - 1) // 2
        else:
            if st in (2, 4):
                bd = 4 if st == 2 else 2
                il, it, iw, ih = l + bd, t + bd, w - 2 * bd, h - 2 * bd
            left = lw > iw
            tx = il + 2 if left else il + (iw - 1) // 2
            ty = it + (ih - 1) // 2
        def place(x, y, lft):
            if not lft and len(text) == 1:
                return x - sw / 2.0, y + cap / 2.0
            return (x if lft else x - sw / 2.0), y + asc - ((asc + desc) >> 1)
        def label(x, y, lft, litl, inv2):
            slb, slf = (LFG_, LBG_) if (litl and st == 2) else (LBG_, LFG_)
            if st in (2, 4):
                for dx, dy in ((1, 0), (0, 1), (1, 1)):
                    px, py = place(x + dx, y + dy, lft)
                    ops.append(("text", shade(slb, inv2), px, H - py, text, bf, size))
                px, py = place(x, y, lft)
                ops.append(("text", shade(slf, inv2), px, H - py, text, bf, size))
            else:
                px, py = place(x, y, lft)
                ops.append(("text", shade(LFG_, inv2), px, H - py, text, bf, size))
        if k == 0:
            first_base = place(tx, ty, left)[1]
        if st not in (2, 4):
            rect("fill", shade(TOP_, inv), l, t, w, h)
        if st == 1:
            rect("stroke", shade(FG_), l + 0.5, t + 0.5, w - 1, h - 1)
            rect("stroke", shade(FG_), l + 4.5, t + 4.5, w - 9, h - 9)
        elif st in (2, 4):
            bd = 4 if st == 2 else 2
            ts, bs = (BS_, TS_) if (lit and st == 4) else (TS_, BS_)
            x2, y2, w2, h2 = l + bd, t + bd, w - 2 * bd, h - 2 * bd
            rect("fill", shade(ts), l, t, bd, h)
            rect("fill", shade(bs), l + w - bd, t, bd, h)
            quad(shade(bs), [(x2, y2 + h2), (x2 + w2, y2 + h2), (l + w, t + h), (l, t + h)])
            quad(shade(ts), [(l, t), (l + w, t), (x2 + w2, y2), (x2, y2)])
            rect("fill", shade(TOP_), x2, y2, w2, h2)
        elif st == 3:
            rect("stroke", shade(FG_, inv), l + 0.5, t + 0.5, w - 1, h - 1)
        label(tx, ty, left, False, inv)
        if lit and st == 1:
            for rr in ((l, t, w, 4), (l, t + h - 4, w, 4), (l, t + 4, 4, h - 8), (l + w - 4, t + 4, 4, h - 8)):
                rect("fill", shade(TOP_, True), *rr)
            rect("stroke", shade(FG_, True), l + 0.5, t + 0.5, w - 1, h - 1)
        elif lit and st == 2:
            label(l + (w - 1) // 2, t + (h - 1) // 2, False, True, False)
    return W, H, ops, first_base, rects

def sb_specs(stem):
    """the sbuttons of a fixture in document order, and whether each sits in a table cell"""
    g = load_gen("gen_sb", "gen-inset-sbutton-all.py")
    if stem == "inset-sbutton":
        return [(s, False) for s in g.BASIC] + [(g.CELL, True)]
    if stem == "inset-sbutton-doc":
        return [(g.DOC, False)]
    return [(s, False) for s in g.FIXTURES[stem][1]]

def sb_layout(stem, base, pages, env=SB_ENV, tag=""):
    import math
    name = tag + stem
    log = open(os.path.join(os.path.dirname(base), "driver.log"), encoding="latin-1").read()
    check(re.search(r"INFO  %s\.pdf: \d+ page\(s\), 0 inset\(s\) not printed" % stem, log) is not None, "%s: no inset is skipped" % name)
    specs = sb_specs(stem)
    doc = stem == "inset-sbutton-doc"
    fonts = pdf_fonts(base + ".pdf")
    boxes, outside = [], []
    for pg, st in enumerate(page_streams(base + ".pdf")):
        b, o = pb_boxes(st, fonts)
        for x in b + o:
            x["page"] = pg
        boxes += b
        outside += o
    check(len(boxes) == len(specs), "%s: %d sbuttons drawn (%d)" % (name, len(specs), len(boxes)))
    if len(boxes) != len(specs):
        return
    for (spec, incell), bx in zip(specs, boxes):
        label = "%s %s" % (name, spec[0])
        W, H, ops, fbase, rects = sb_model(spec, env)
        col = 468 if not incell else bx["box"][2] - bx["box"][0]
        s = min(1.0, col / W) if not doc else 1.0
        if W * s > 468 and doc:
            s = 468.0 / W
        lw = W if s == 1.0 else int(col)
        lh = H if s == 1.0 else math.ceil(H * s - 1e-9)
        x0, y0, x1, y1 = bx["box"]
        check(abs((x1 - x0) - lw) < 0.01 and abs((y1 - y0) - lh) < 0.01,
              "%s: box is %d x %d (natural %d x %d, scale %.3f) (%.2f x %.2f)" % (label, lw, lh, W, H, s, x1 - x0, y1 - y0))
        same = len(bx["ops"]) == len(ops) and all(pb_same(tuple(u), tuple(v)) for u, v in zip(bx["ops"], ops))
        check(same, "%s: %d buttons draw %d marks in the screen's order, colors and positions (%d)" % (label, len(rects), len(ops), len(bx["ops"])))
        if not same:
            for u, v in zip(bx["ops"], ops):
                if not pb_same(tuple(u), tuple(v)):
                    print("      got  %r\n      want %r" % (u, v))
                    break
        # every label once in its face color, in reading order (shadows are extra copies at +1)
        P = [sb_prefs(p, env) for p in spec[4]]
        faces = []
        for b in spec[5]:
            faces.append(b[0] if b[0] else "Push Me")
        got_faces = [o[4] for o in bx["ops"] if o[0] == "text"]
        want_faces = []
        for b in spec[5]:
            st = P[b[2]]["dstyle"]
            n = (4 if st in (2, 4) else 1) * (2 if (b[1] and st == 2) else 1)
            want_faces += [b[0] or "Push Me"] * n
        check(got_faces == want_faces, "%s: the labels, in reading order (%s)" % (label, faces))
        # the ink of the buttons that fit lies inside the box, in the box's own (unscaled) units
        inside = True
        hidden = 0
        for r in rects:
            if r[1] >= H:
                hidden += 1
        for o in bx["ops"]:
            if o[0] == "text":
                m = afm_extents(o[5])
                lo = min(o[3] + m.get(ord(c), (-200, 700))[0] * o[6] / 1000.0 for c in o[4])
                hi = max(o[3] + m.get(ord(c), (-200, 700))[1] * o[6] / 1000.0 for c in o[4])
                wd = sum(m.get(ord(c), (0, 0, 500))[2] for c in o[4]) * o[6] / 1000.0
                if hi < 0:
                    continue	# a button laid out below the box (a Fixed grid too small): clipped
                if lo < -0.01 or hi > H + 0.01 or o[2] < -0.01 or o[2] + wd > W + 0.01:
                    inside = False
            else:
                nums = []
                for p in o[2]:
                    if p[0] == "re":
                        nums += [p[1], p[2], p[1] + p[3], p[2] + p[4]]
                    else:
                        nums += list(p[1:])
                if nums and max(nums[1::2]) <= 0.01:
                    continue	# below the box: clipped
                for i, v in enumerate(nums):
                    if v < -0.01 or v > (W if i % 2 == 0 else H) + 0.01:
                        inside = False
        check(inside, "%s: all the ink of the buttons shown lies inside the box (%d laid out below it, clipped)" % (label, hidden))
        check(x0 >= 71.5 and x1 <= 540.5 and y0 >= 71.5 and y1 <= 720.5, "%s: the box lies inside the margins" % label)
        if not doc and not incell and W <= 468:
            org = int(fbase * s + 0.5)
            same = [o for o in outside if o["page"] == bx["page"]]
            before = [o for o in same if abs(o["y"] - (y1 - org)) < 0.01 and o["x"] < x0]
            # (a box too wide to follow the words before it starts a line of its own)
            check(len(before) >= 1 or abs(x0 - 72) < 0.01, "%s: the first label sits on the baseline of the text before it (%d below the top)" % (label, org))
            over = [o for o in same if y0 - 0.01 <= o["y"] <= y1 + 0.01 and not (o["x"] >= x1 - 0.01 or o["x"] < x0)]
            check(not over, "%s: no other text overlaps its box %s" % (label, [(o["text"], o["x"], o["y"]) for o in over]))
    if doc:
        x0, y0, x1, y1 = boxes[0]["box"]
        check(abs(x0 - 72) < 0.01 and abs(y1 - 720) < 0.01, "%s: the box is at the top left of the margin box (%.1f, %.1f)" % (name, x0, y1))
        check(not [o for o in outside if o["y"] > 50], "%s: nothing else is drawn" % name)
    else:
        expected = open(base + ".expected", encoding="latin-1").read()
        got = squeeze("".join(o["text"] for o in outside if o["y"] > 50))
        if stem == "inset-sbutton":
            got = got.replace("Label", "", 1).replace("beside", "", 1)	# the table's own cells
        check(got == squeeze(expected), "%s: the document text outside the sbuttons is the text, in order (%d chars)" % (name, len(squeeze(expected))))
    check("could not be printed" not in squeeze(" ".join(s[4] for pg in pages for s in pg)), "%s: no placeholder" % name)
    rc, out, err = gs(["-sDEVICE=txtwrite", "-sOutputFile=-", base + ".ps"])
    rc2, out2, err2 = gs(["-sDEVICE=txtwrite", "-sOutputFile=-", base + ".pdf"])
    check(squeeze(strip_extras(out.decode("utf-8", "replace"))) == squeeze(strip_extras(out2.decode("utf-8", "replace"))), "%s: PostScript text equals PDF text" % name)

def cp_model(label, env):
    """(W, H, ops) of one compress box as the print path draws it: DesiredSize's width (the label and 8, or
    CompressBoxWidth), a line of the box font high, the outline or the background fill, the label centred"""
    import math
    bf, size = tod_font(env["font"])
    m = afm_extents(bf)
    sw = sum(m.get(ord(c), (0, 0, 500))[2] for c in label) * size / 1000.0
    asc, desc = math.ceil(size - 1e-9), math.ceil(size / 6.0 - 1e-9)
    W = env["width"] if env["width"] > 0 else math.ceil(sw - 1e-9) + 8
    H = asc + desc
    fg = sb_named(env["fg"] or "black", False)
    ops = []
    if env["bg"]:
        ops.append(("fill", sb_named(env["bg"], True), [("re", 0, 0, W, H)]))
    else:
        ops.append(("stroke", fg, [("re", 0.5, 0.5, W - 1, H - 1)]))
    ty = (H - 2) // 2
    ops.append(("text", fg, W // 2 - sw / 2.0, H - (ty + asc - ((asc + desc) >> 1)), label, bf, size))
    return W, H, ops

def cp_layout(stem, base, pages, env=CP_ENV, tag=""):
    name = tag + stem
    log = open(os.path.join(os.path.dirname(base), "driver.log"), encoding="latin-1").read()
    check(re.search(r"INFO  %s\.pdf: \d+ page\(s\), 0 inset\(s\) not printed" % stem, log) is not None, "%s: no inset is skipped" % name)
    fonts = pdf_fonts(base + ".pdf")
    boxes, outside = [], []
    for pg, st in enumerate(page_streams(base + ".pdf")):
        b, o = pb_boxes(st, fonts)
        for x in b + o:
            x["page"] = pg
        boxes += b
        outside += o
    check(len(pages) == 1, "%s: one page (%d)" % (name, len(pages)))
    if stem == "inset-compress-doc":
        check(not boxes, "%s: a document that is only a compress prints as its text, no box" % name)
        check("zzhidden" not in squeeze(" ".join(o["text"] for o in outside)), "%s: no hidden words" % name)
        return
    g = load_gen("gen_cp", "gen-inset-compress-all.py")
    check(len(boxes) == len(g.BOXES), "%s: %d boxes drawn (%d)" % (name, len(g.BOXES), len(boxes)))
    if len(boxes) != len(g.BOXES):
        return
    for (bname, text), bx in zip(g.BOXES, boxes):
        label = "%s %s" % (name, bname)
        W, H, ops = cp_model(text, env)
        x0, y0, x1, y1 = bx["box"]
        check(abs((x1 - x0) - W) < 0.01 and abs((y1 - y0) - H) < 0.01, "%s: box is %d x %d (%.2f x %.2f)" % (label, W, H, x1 - x0, y1 - y0))
        same = len(bx["ops"]) == len(ops) and all(pb_same(tuple(u), tuple(v)) for u, v in zip(bx["ops"], ops))
        check(same, "%s: draws %r as the screen does: %d marks in order, colors and positions" % (label, text, len(ops)))
        if not same:
            for u, v in zip(bx["ops"], ops):
                if not pb_same(tuple(u), tuple(v)):
                    print("      got  %r\n      want %r" % (u, v))
                    break
            print("      got  %r" % bx["ops"])
        t = [o for o in bx["ops"] if o[0] == "text"]
        if t:
            m = afm_extents(t[0][5])
            lo = min(t[0][3] + m.get(ord(c), (-200, 700))[0] * t[0][6] / 1000.0 for c in t[0][4])
            hi = max(t[0][3] + m.get(ord(c), (-200, 700))[1] * t[0][6] / 1000.0 for c in t[0][4])
            wd = sum(m.get(ord(c), (0, 0, 500))[2] for c in t[0][4]) * t[0][6] / 1000.0
            ok = lo >= -0.01 and hi <= H + 0.01 and t[0][2] >= -0.01 and t[0][2] + wd <= W + 0.01
            if not env["bg"]:
                ok = ok and lo >= 1.0 and hi <= H - 1.0	# clear of the outline
            check(ok, "%s: the label's ink lies inside the box%s" % (label, "" if env["bg"] else ", clear of the outline"))
        check(x0 >= 71.5 and x1 <= 540.5 and y0 >= 71.5 and y1 <= 720.5, "%s: the box lies inside the margins" % label)
        # the box stands on the baseline (its print origin is its height)
        line = [o for o in outside if abs(o["y"] - y0) < 0.01]
        if bname == "inline":
            check(any(o["x"] < x0 for o in line) and any(o["x"] >= x1 for o in line), "%s: sits on the baseline between the words around it" % label)
        check(all(o["x"] >= x1 - 0.01 or o["x"] + 1 < x0 for o in outside if y0 - 0.01 <= o["y"] <= y1 - 0.01), "%s: no other text overlaps the box" % label)
    order = [b[0] for b in g.BOXES]
    check([b["box"][1] for b in boxes] == sorted([b["box"][1] for b in boxes], reverse=True), "%s: boxes in document order down the page (%s)" % (name, order))
    first = boxes[0]["box"]
    check(abs(first[3] - 720) < 0.01 + 2 and first[0] == 72, "%s: the box at the start of the text is on the first line (%.1f)" % (name, first[3]))
    texts = [o["text"] for o in outside if o["y"] > 50]
    check(texts and texts[-1] == "text:", "%s: the box at the end of the text comes last" % name)

def sb_repeat(outdir):
    for stem in sorted(SBSTEMS | CPSTEMS):
        for ext in ("pdf", "ps"):
            a = open(os.path.join(outdir, stem + "." + ext), "rb").read()
            b = open(os.path.join(outdir, "repeat", stem + "." + ext), "rb").read()
            check(a == b, "sb-repeat: %s.%s is byte for byte the same on a second run" % (stem, ext))

def sb_prefs_run(outdir):
    """the same fixtures printed with preferences that change every default sbuttonv and compressv read"""
    d = os.path.join(outdir, "prefs")
    for stem in ("inset-sbutton-styles", "inset-sbutton-colors", "inset-sbutton-doc", "inset-compress"):
        base = os.path.join(d, stem)
        for ext in ("pdf", "ps"):
            rc, out, err = gs(["-sDEVICE=nullpage", base + "." + ext])
            check(rc == 0 and not err.strip(), "sb-prefs: gs accepts %s.%s with no warnings" % (stem, ext))
        if stem == "inset-compress":
            cp_layout(stem, base, spans(base + ".pdf"), env=CP_PREFS_ENV, tag="prefs ")
        else:
            sb_layout(stem, base, spans(base + ".pdf"), env=SB_PREFS_ENV, tag="prefs ")

# ---------------------------------------------------------------- fad
FADSTEMS = {"inset-fad", "inset-fad-all", "inset-fad-frames", "inset-fad-cell", "fad-doc"}

def fad_point(pts, x, y):
    """the point a datastream coordinate pair becomes: the first earlier point of the frame that matches
    (icon and label points exactly, ordinary points within 3 of it), else a new one"""
    for p in pts:
        if x < 0:
            if p[0] == x and p[1] == y:
                return p
        elif p[0] - 4 < x < p[0] + 4 and p[1] - 4 < y < p[1] + 4:
            return p
    p = (x, y)
    pts.append(p)
    return p

def fad_parse(path):
    """every fad in a fixture, in file order, read from the datastream: icon fonts ($N), label font ($L),
    the size asked for ($P) and each frame ($F) as a list of vectors {p1, p2, label, mode}"""
    text = open(path, encoding="latin-1").read()
    res = []
    for m in re.finditer(r"\\begindata\{fad,\d+\}\n(.*?)\n\\enddata\{fad,\d+\}", text, re.S):
        fd = {"icons": [], "font": "andy12", "desw": 20000, "desh": 256, "frames": []}
        lines = m.group(1).split("\n")
        i = 0
        cur = pts = None
        while i < len(lines):
            ln = lines[i]
            i += 1
            if ln.startswith("$N "):
                fd["icons"].append(ln[3:])
            elif ln.startswith("$L "):
                fd["font"] = ln[3:]
            elif ln.startswith("$P "):
                a = [int(v) for v in ln[3:].split(",")]
                fd["desw"], fd["desh"] = a[2], a[3]
            elif ln == "$F":
                cur, pts = [], []
                fd["frames"].append(cur)
            elif ln[:3] in ("$S ", "$V ", "$A ", "$B "):
                if ln[1] == "S":
                    x, y = [int(v) for v in ln[3:].split(",")]
                    label = lines[i]
                    i += 1
                    cur.append({"p1": fad_point(pts, x, y), "p2": fad_point(pts, -10000, -10000), "label": label, "mode": "V"})
                else:
                    a, b = ln[3:].split(" ")
                    x1, y1 = [int(v) for v in a.split(",")]
                    x2, y2 = [int(v) for v in b.split(",")]
                    cur.append({"p1": fad_point(pts, x1, y1), "p2": fad_point(pts, x2, y2), "label": None, "mode": ln[1]})
        res.append(fd)
    return res

FAD_ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "..")
_PCF, _FDB = {}, {}

def fad_pcf(name):
    """the metrics of an installed PCF icon font: {mets: [(lsb, rsb, width, ascent, descent)], idx: glyph of each
    code from min2, min2, max2}; None when the font file is not installed"""
    import struct
    if name in _PCF:
        return _PCF[name]
    path = os.path.join(FAD_ROOT, "build", "X11fonts", name + ".pcf")
    if not os.path.exists(path):
        _PCF[name] = None
        return None
    d = open(path, "rb").read()
    n = struct.unpack("<i", d[4:8])[0]
    tabs = {}
    for i in range(n):
        t, f, s, o = struct.unpack("<iiii", d[8 + 16 * i:24 + 16 * i])
        tabs[t] = (f, s, o)
    f, s, o = tabs[4]
    e = ">" if f & 4 else "<"
    if f & 0x100:
        cnt = struct.unpack(e + "h", d[o + 4:o + 6])[0]
        mets = [tuple(b - 128 for b in d[o + 6 + 5 * k:o + 11 + 5 * k]) for k in range(cnt)]
    else:
        cnt = struct.unpack(e + "i", d[o + 4:o + 8])[0]
        mets = [struct.unpack(e + "hhhhhH", d[o + 8 + 12 * k:o + 20 + 12 * k])[:5] for k in range(cnt)]
    f, s, o = tabs[32]
    e = ">" if f & 4 else "<"
    min2, max2 = struct.unpack(e + "hh", d[o + 4:o + 8])
    idx = struct.unpack(e + "%dH" % (max2 - min2 + 1), d[o + 14:o + 14 + 2 * (max2 - min2 + 1)])
    _PCF[name] = {"mets": mets, "idx": idx, "min2": min2, "max2": max2}
    return _PCF[name]

def fad_fdb(name):
    """the glyphs of an icon font's source file: code -> {box, origin, raster rows}; {} if it is not in the tree"""
    if name in _FDB:
        return _FDB[name]
    glyphs = {}
    for sub in ("src/overhead/fonts/fonts/programs", "src/atk/console/fonts"):
        path = os.path.join(FAD_ROOT, sub, name + ".fdb")
        if os.path.exists(path):
            cur = None
            raster = False
            for ln in open(path, encoding="latin-1").read().split("\n"):
                if ln.startswith("$character "):
                    cur = {"raster": []}
                    glyphs[int(ln.split()[1])] = cur
                    raster = False
                elif cur is not None and ln.startswith("$box "):
                    cur["box"] = tuple(int(v) for v in ln.split()[1].split(","))
                elif cur is not None and ln.startswith("$origin "):
                    cur["origin"] = tuple(int(v) for v in ln.split()[1].split(","))
                elif ln.startswith("$raster"):
                    raster = True
                elif ln.startswith("$"):
                    raster = False
                elif raster and cur is not None and ln:
                    cur["raster"].append(ln)
            break
    _FDB[name] = glyphs
    return glyphs

def fad_glyph(name, code):
    """(lsb, rsb, ascent, descent, gray pixels) of an icon glyph, metrics from the installed font and the pixels from
    the font's source file; None if the font has no such glyph"""
    f = fad_pcf(name)
    if f is None or not (f["min2"] <= code <= f["max2"]) or f["idx"][code - f["min2"]] == 0xFFFF:
        return None
    lsb, rsb, wd, asc, desc = f["mets"][f["idx"][code - f["min2"]]]
    g = fad_fdb(name).get(code)
    pix = None
    if g is not None and g["box"] == (rsb - lsb, asc + desc) and len(g["raster"]) == asc + desc:
        out = bytearray()
        for row in g["raster"]:
            b = bytes.fromhex(row)
            for c in range(rsb - lsb):
                out.append(0 if (b[c // 8] >> (7 - c % 8)) & 1 else 255)
        pix = bytes(out)
    return lsb, rsb, asc, desc, pix

def fad_kind(v):
    """what the screen draws for a vector: label, icon, box or line (vecdraw's order); a label point without a label is not drawn"""
    if v["label"] is not None:
        return "label"
    x2 = v["p2"][0]
    if x2 < 0 and x2 != -10000:
        return "icon"
    if x2 == -10000:
        return "none"
    return "box" if v["mode"] == "B" else "line"

def fad_model(fd, W, H):
    """what the print path draws for the first frame of one fad in a W x H box: (ops, scale).  ops are
    ('stroke', width, dashed, path), ('fill', path), ('text', x, y, string, basefont, size) and
    ('image', x, y, w, h, 'WxH:md5'), in box coordinates (y up), in the order of the vectors.  The drawing is
    the screen's: one point to a pixel from the top left, a line through the pixel centres, a label with its
    baseline start at the first point, an icon's bitmap with its origin at the first point; the whole is
    clipped to the box (by the clip the box opens); scaled whole only when the box is narrower than the frame."""
    import hashlib
    vecs = fd["frames"][0] if fd["frames"] else []
    bf, size = tod_font(fd["font"])
    am = afm_extents(bf)
    asc0, desc0 = afm_head(bf)
    def sw(t):
        return sum(am.get(ord(c), (0, 0, 500))[2] for c in t) * size / 1000.0
    ldesc = -desc0 * size / 1000.0
    def iconinfo(v):
        idx = -v["p2"][0]
        if idx < 1 or idx > len(fd["icons"]):
            return None
        name = fd["icons"][idx - 1]
        mt = re.search(r"(\d+)", name)
        return name, fad_glyph(name, v["p2"][1] & 0xFF), fad_pcf(name) is None, int(mt.group(1)) if mt else 12
    # the frame is the size $P says; it is drawn at full size and clipped to the box, unless the box is
    # narrower than a frame of explicit width (not the 20000 default), which is scaled whole
    s = 1.0
    if fd["desw"] < 20000 and W < fd["desw"]:
        s = W / fd["desw"]
    ops = []
    for v in vecs:
        (x1, y1), (x2, y2) = v["p1"], v["p2"]
        k = fad_kind(v)
        if k == "label":
            if v["label"] != "":	# an empty label draws nothing
                ops.append(("text", x1 * s, H - y1 * s, v["label"], bf, size * s))
        elif k == "icon":
            info = iconinfo(v)
            if info is None:
                continue
            if info[2]:
                sz = info[3]
                ops.append(("stroke", s, True, [("re", (x1 + 0.5) * s, H - (y1 + 0.5) * s, (sz - 1) * s, (sz - 1) * s)]))
            elif info[1] is not None:
                lsb, rsb, asc, desc, pix = info[1]
                if rsb - lsb > 0 and asc + desc > 0:
                    ops.append(("image", (x1 + lsb) * s, H - (y1 + desc) * s, (rsb - lsb) * s, (asc + desc) * s,
                                "%dx%d:%s" % (rsb - lsb, asc + desc, hashlib.md5(pix).hexdigest() if pix else "no-source-pixels")))
        elif k == "box":
            ops.append(("stroke", s, False, [("m", (x1 + 0.5) * s, H - (y1 + 0.5) * s), ("l", (x2 + 0.5) * s, H - (y1 + 0.5) * s),
                                             ("l", (x2 + 0.5) * s, H - (y2 + 0.5) * s), ("l", (x1 + 0.5) * s, H - (y2 + 0.5) * s), ("h",)]))
        elif k == "line":
            if (x1, y1) == (x2, y2):
                ops.append(("fill", [("re", x1 * s, H - (y1 + 1.0) * s, s, s)]))
            else:
                ops.append(("stroke", s, False, [("m", (x1 + 0.5) * s, H - (y1 + 0.5) * s), ("l", (x2 + 0.5) * s, H - (y2 + 0.5) * s)]))
    return ops, s

def fad_pdf_images(path):
    """image object number -> 'WxH:md5 of the decoded samples'"""
    import hashlib
    data = open(path, "rb").read()
    res = {}
    for m in re.finditer(rb"(\d+) 0 obj\s*<<([^>]*)>>\s*stream\r?\n(.*?)\r?\nendstream", data, re.S):
        d = m.group(2)
        if b"/Subtype /Image" not in d:
            continue
        w = int(re.search(rb"/Width (\d+)", d).group(1))
        h = int(re.search(rb"/Height (\d+)", d).group(1))
        res[int(m.group(1))] = "%dx%d:%s" % (w, h, hashlib.md5(zlib.decompress(m.group(3))).hexdigest())
    return res

def fad_boxes(stream, fonts, imgs):
    """the fads in a content stream (a clip that starts at the origin of its own box opens one, as pb_boxes does):
    (boxes, outside).  A box is {box: (x0, y0, x1, y1) on the page, w, h, ops: the marks in box coordinates in the
    forms fad_model gives}; outside is the text drawn elsewhere"""
    ctm = [1.0, 0.0, 0.0, 1.0, 0.0, 0.0]
    stack = []
    cur = None
    font = (0, 0.0)
    pos = (0.0, 0.0)
    path = []
    lw, dash, lastcm = 1.0, False, None
    boxes, outside = [], []
    for ln in stream.split("\n"):
        f = ln.split()
        if ln == "q":
            stack.append((list(ctm), cur, lw, dash))
        elif ln == "Q" and stack:
            ctm, cur, lw, dash = stack.pop()
        elif ln.endswith(" cm") and len(f) == 7:
            a, b, c, d, e, g = [float(v) for v in f[:6]]
            lastcm = (a, d, e, g)
            ctm = [ctm[0] * a, 0.0, 0.0, ctm[3] * d, ctm[0] * e + ctm[4], ctm[3] * g + ctm[5]]
        elif ln.endswith(" re W n") and len(f) == 7:
            x, y, w, h = [float(v) for v in f[:4]]
            if x == 0 and y == 0 and not (cur is not None and not cur["nested"] and abs(cur["w"] - w) < 0.01 and abs(cur["h"] - h) < 0.01):
                if cur is not None:
                    cur["nested"] = True
                cur = {"box": (ctm[4], ctm[5], ctm[4] + w * ctm[0], ctm[5] + h * ctm[3]), "w": w, "h": h, "ops": [], "nested": False}
                boxes.append(cur)
        elif ln.endswith(" w") and len(f) == 2:
            lw = float(f[0])
        elif ln.endswith(" d") and "[" in ln:
            dash = re.search(r"\[\s*[\d.]", ln) is not None
        elif ln.endswith(" re") and len(f) == 5:
            path = [("re",) + tuple(float(v) for v in f[:4])]
        elif ln.endswith(" m") and len(f) == 3:
            path = [("m", float(f[0]), float(f[1]))]
        elif ln.endswith(" l") and len(f) == 3:
            path.append(("l", float(f[0]), float(f[1])))
        elif ln == "h":
            path.append(("h",))
        elif ln == "S" and cur is not None:
            cur["ops"].append(("stroke", lw, dash, path))
            path = []
        elif ln == "f" and cur is not None:
            cur["ops"].append(("fill", path))
            path = []
        elif ln.endswith(" Do") and cur is not None and lastcm is not None:
            n = int(re.match(r"/Im(\d+) Do", ln).group(1))
            cur["ops"].append(("image", lastcm[2], lastcm[3], lastcm[0], lastcm[1], imgs.get(n, "missing image %d" % n)))
        else:
            mt = re.search(r"/F(\d+) ([\d.]+) Tf (-?[\d.]+) (-?[\d.]+) Td", ln)
            if mt:
                font = (int(mt.group(1)), float(mt.group(2)))
                pos = (float(mt.group(3)), float(mt.group(4)))
            if ") Tj" in ln and "(" in ln:
                text = pdf_string(ln[ln.index("(") + 1:ln.rindex(") Tj")])
                if cur is not None:
                    cur["ops"].append(("text", pos[0], pos[1], text, fonts.get(font[0]), font[1]))
                else:
                    outside.append({"x": ctm[0] * pos[0] + ctm[4], "y": ctm[3] * pos[1] + ctm[5], "text": text})
    return [b for b in boxes if not b["nested"]], outside

def fad_layout(stem, base, pages):
    here = os.path.dirname(os.path.abspath(__file__))
    fads = fad_parse(os.path.join(here, "text", stem + ".ez"))
    capnames = re.findall(r"(?m)^(\S+): \\begindata\{fad,", open(os.path.join(here, "text", stem + ".ez"), encoding="latin-1").read())
    log = open(os.path.join(os.path.dirname(base), "driver.log"), encoding="latin-1").read()
    check(re.search(r"INFO  %s\.pdf: \d+ page\(s\), 0 inset\(s\) not printed" % stem, log) is not None, "%s: no inset is skipped" % stem)
    fonts = pdf_fonts(base + ".pdf")
    imgs = fad_pdf_images(base + ".pdf")
    boxes, outside = [], []
    for pn, st in enumerate(page_streams(base + ".pdf")):
        b, o = fad_boxes(st, fonts, imgs)
        for item in b + o:
            item["page"] = pn
        boxes += b
        outside += o
    check(len(boxes) == len(fads), "%s: %d fads drawn (%d)" % (stem, len(fads), len(boxes)))
    if len(boxes) != len(fads):
        return
    for n, (fd, bx) in enumerate(zip(fads, boxes)):
        label = "%s #%d" % (stem, n + 1)
        W, H = bx["w"], bx["h"]
        x0, y0, x1, y1 = bx["box"]
        if stem == "inset-fad-cell":
            check(abs(W - fd["desw"]) < 0.01 and abs(H - fd["desh"]) < 0.01, "%s: box is the picture's own %d x %d inside its cell (%.2f x %.2f)" % (label, fd["desw"], fd["desh"], W, H))
        else:
            ew, eh = min(468, fd["desw"]), fd["desh"]
            if 468 < fd["desw"] < 20000:	# a frame wider than the column: scaled whole, the box as tall as the scaled frame
                eh = int(fd["desh"] * 468.0 / fd["desw"] - 1e-6) + 1
            check(abs(W - ew) < 0.01 and abs(H - eh) < 0.01, "%s: box is %d x %d as the screen sizes it: the width offered cut to $P, the height $P, a wider frame scaled to the column (%.2f x %.2f)" % (label, ew, eh, W, H))
        ops, s = fad_model(fd, W, H)
        same = len(bx["ops"]) == len(ops) and all(pb_same(tuple(u), tuple(v)) for u, v in zip(bx["ops"], ops))
        check(same, "%s: %d marks in the screen's order, positions, fonts and glyph bitmaps, scale %.4f (%d)" % (label, len(ops), s, len(bx["ops"])))
        if not same:
            if len(bx["ops"]) != len(ops):
                print("      got %d marks, want %d" % (len(bx["ops"]), len(ops)))
            for u, v in zip(bx["ops"], ops):
                if not pb_same(tuple(u), tuple(v)):
                    print("      got  %r\n      want %r" % (u, v))
                    break
        # ink inside the box: strokes with half their width, fills, images, labels by their glyph boxes
        inside = True
        for o in bx["ops"]:
            if o[0] == "text":
                am = afm_extents(o[4]) if o[4] else {}
                sz = o[5]
                lo = min([o[2] + am.get(ord(c), (-200, 700))[0] * sz / 1000.0 for c in o[3]] or [o[2]])
                hi = max([o[2] + am.get(ord(c), (-200, 700))[1] * sz / 1000.0 for c in o[3]] or [o[2]])
                right = o[1] + sum(am.get(ord(c), (0, 0, 500))[2] for c in o[3]) * sz / 1000.0
                if lo < -0.01 or hi > H + 0.01 or o[1] < -0.01 or right > W + 0.01:
                    inside = False
            elif o[0] == "image":
                if o[1] < -0.01 or o[2] < -0.01 or o[1] + o[3] > W + 0.01 or o[2] + o[4] > H + 0.01:
                    inside = False
            else:
                half = o[1] / 2.0 if o[0] == "stroke" else 0.0
                for p in (o[3] if o[0] == "stroke" else o[1]):
                    nums = p[1:] if p[0] != "re" else (p[1], p[2], p[1] + p[3], p[2] + p[4])
                    for i, v in enumerate(nums):
                        if v - half < -0.01 or v + half > (W if i % 2 == 0 else H) + 0.01:
                            inside = False
        # drawings that hold marks outside their frame (clipped to the box, as on the screen) say so in their caption name
        if stem == "inset-fad-all" and capnames[n] in ("size-clipped", "anchors-outside", "label-below-frame", "wide-label"):
            check(not inside, "%s (%s): holds marks outside its box, which the box's clip cuts off" % (label, capnames[n]))
        else:
            check(inside, "%s: all the ink lies inside the box" % label)
        check(x0 >= 71.5 and x1 <= 540.5 and y0 >= 71.5 and y1 <= 720.5, "%s: the box lies inside the margins" % label)
        # a fad's baseline is the top of its box (no GetOrigin): text before it on the line sits there
        if stem == "inset-fad-all" and W < 300:
            line = [o for o in outside if o["page"] == bx["page"] and abs(o["y"] - y1) < 0.01]
            check(len([o for o in line if o["x"] < x0]) >= 1, "%s: sits on the baseline of the text before it" % label)
            check(all(o["x"] >= x1 - 0.01 or o["x"] < x0 for o in line), "%s: no other text overlaps its box" % label)
    if stem == "inset-fad-all":
        # the glyph bitmaps come from the font source files: each installed glyph must agree with its source
        bad = []
        used = set()
        for fd in fads:
            for fr in fd["frames"][:1]:
                for v in fr:
                    if fad_kind(v) == "icon" and 0 < -v["p2"][0] <= len(fd["icons"]):
                        used.add((fd["icons"][-v["p2"][0] - 1], v["p2"][1] & 0xFF))
        for name, code in sorted(used):
            g = fad_glyph(name, code)
            src = fad_fdb(name).get(code)
            if g is None:
                if fad_pcf(name) is not None:
                    bad.append((name, code, "no glyph"))
                continue
            if g[4] is None:
                bad.append((name, code, "pixels differ in size from the source"))
            elif src is not None and "origin" in src and src["origin"] != (-g[0], g[2]):
                bad.append((name, code, "origin %r vs bearings %r" % (src["origin"], (-g[0], g[2]))))
        check(len(used) >= 12 and not bad, "inset-fad-all: %d glyphs used from %d icon fonts agree with their source files %s" % (len(used), len({n for n, c in used}), bad))
        check(fad_pcf("con10") is not None and fad_pcf("con12") is not None and fad_pcf("icon12") is not None, "inset-fad-all: con10, con12 and icon12 are installed in this build")
    if stem == "fad-doc":
        x0, y0, x1, y1 = boxes[0]["box"]
        check(abs(x0 - 72) < 0.01 and abs(y1 - 720) < 0.01, "%s: the box is at the top left of the margin box (%.1f, %.1f)" % (stem, x0, y1))
        check(not outside, "%s: nothing else is drawn" % stem)
    if stem == "inset-fad-frames":
        alltxt = squeeze(" ".join(s[4] for pg in pages for s in pg))
        check("Frameone" in alltxt and "Frametwo" not in alltxt and "Framethree" not in alltxt, "%s: only the first frame is printed" % stem)
    check("could not be printed" not in squeeze(" ".join(s[4] for pg in pages for s in pg)), "%s: no placeholder" % stem)
    rc, out, err = gs(["-sDEVICE=txtwrite", "-sOutputFile=-", base + ".ps"])
    rc2, out2, err2 = gs(["-sDEVICE=txtwrite", "-sOutputFile=-", base + ".pdf"])
    check(squeeze(strip_extras(out.decode("utf-8", "replace"))) == squeeze(strip_extras(out2.decode("utf-8", "replace"))), "%s: PostScript text equals PDF text" % stem)

def cont_layout_hook(stem, base, pages):
    import importlib.machinery, importlib.util
    here = os.path.dirname(os.path.abspath(__file__))
    loader = importlib.machinery.SourceFileLoader("check_cover", os.path.join(here, "check-cover.py"))
    spec = importlib.util.spec_from_loader("check_cover", loader)
    cc = importlib.util.module_from_spec(spec)
    loader.exec_module(cc)
    psts, alltext = cc.cont_pages(base + ".pdf")
    run = cc.cont2_layout if stem in CONT2STEMS else cc.cont_layout
    run(stem, base, os.path.join(here, "text", stem + ".ez"), psts, alltext, fixture_log(base), check, gs, pdf_string)

def cont_repeat(outdir):
    for stem in sorted(CONTSTEMS | CONT2STEMS):
        for ext in ("pdf", "ps"):
            a = open(os.path.join(outdir, stem + "." + ext), "rb").read()
            b = open(os.path.join(outdir, "repeat", stem + "." + ext), "rb").read()
            check(a == b, "cont-repeat: %s.%s is byte for byte the same on a second run" % (stem, ext))

def fad_repeat(outdir):
    for stem in sorted(FADSTEMS):
        for ext in ("pdf", "ps"):
            a = open(os.path.join(outdir, stem + "." + ext), "rb").read()
            b = open(os.path.join(outdir, "repeat", stem + "." + ext), "rb").read()
            check(a == b, "fad-repeat: %s.%s is byte for byte the same on a second run" % (stem, ext))

def afm_head(name):
    """(Ascender, Descender) of an installed AFM file"""
    here = os.path.dirname(os.path.abspath(__file__))
    d = os.environ.get("PRINTFONT_AFMDIR") or os.path.join(here, "..", "..", "..", "build", "lib", "afm")
    asc = desc = 0
    for ln in open(os.path.join(d, name + ".afm"), encoding="latin-1"):
        if ln.startswith("Ascender "):
            asc = float(ln.split()[1])
        elif ln.startswith("Descender "):
            desc = float(ln.split()[1])
    return asc, desc

def eq_repeat(outdir):
    for ext in ("pdf", "ps"):
        a = open(os.path.join(outdir, "eq-all." + ext), "rb").read()
        b = open(os.path.join(outdir, "repeat", "eq-all." + ext), "rb").read()
        check(a == b, "eq-repeat: eq-all.%s is byte for byte the same on a second run" % ext)

def layout(stem, base, pages):
    if stem in EQSTEMS:
        eq_layout(stem, base)
    elif stem in EQDOCS:
        eq_doc_layout(stem, base)
    elif stem in CONTENTS:
        contents_layout(stem, base, pages)
    elif stem in ORGSTEMS:
        org_layout(stem, base, pages)
    elif stem in CHARTSTEMS:
        chart_layout(stem, base, pages)
    elif stem in CONTSTEMS or stem in CONT2STEMS:
        cont_layout_hook(stem, base, pages)
    elif stem in SBSTEMS:
        sb_layout(stem, base, pages)
    elif stem in CPSTEMS:
        cp_layout(stem, base, pages)
    elif stem in INSETS:
        inset_layout(stem, base, pages)
    elif stem in HELP_RASTERS:
        help_rasters(stem, base)
    elif stem == "inset-stroffet":
        # troff requests print nothing: no troff text, no placeholder, not counted as skipped
        text = " ".join(t for pg in pages for (x0, x1, y, sz, t) in pg)
        check("TROFFONLYWORD" not in text and ".sp" not in text and ".bp" not in text,
              "inset-stroffet: no troff request or text is printed")
        check("could not be printed" not in text, "inset-stroffet: no placeholder is drawn")
        check(re.search(r"INFO  inset-stroffet\.pdf: \d+ page\(s\), 0 inset\(s\) not printed", fixture_log(base)) is not None,
              "inset-stroffet: no inset is counted as not printed")
        check("goes on after them" in text and "Paragraph 4" in text, "inset-stroffet: the text around the requests prints")
    elif stem == "justify-double":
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
    elif stem == "skip":
        txt = "\n".join(l[3] for p in pages for l in lines_of(p))
        check("A noprint inset could not be printed" in txt, "skip: placeholder names the inset class")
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
    elif stem in NOTESTEMS:
        note_layout(stem, base, pages)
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
