"""Organization charts, charts and the tree inset styles."""
import os, re
from .core import (HERE, check, fixture_log, gs, margin_ink, page_streams, paint_ops, pdf_string, register,
    register_run, spans)


ORGSTEMS = {"org-doc", "inset-org", "inset-org-more", "inset-org-classes"}

CHARTSTEMS = {"chart-doc", "inset-chart", "inset-chart-types", "inset-chart-areas"}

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

FIXDIR = os.path.join(HERE, "text")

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

register(ORGSTEMS, layout=org_layout, noracle=True)
register(CHARTSTEMS, layout=chart_layout, noracle=True)
register_run("tree-styles", tree_styles)
