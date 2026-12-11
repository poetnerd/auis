"""Coverage checks for the figure and table insets (imported by check-text.py).

pdf_blocks walks a page's content stream with a full graphics state (scale
and translate only, as printdev emits) and returns one list of records per
top-level q..Q (one per inset drawn by the text layer), all in page
coordinates.  Records are dicts:
  text    s, size, x, y, font, rgb, clip
  fill    rgb, bb (x0, y0, x1, y1), clip
  stroke  rgb, lw, bb, clip, dash, nl, nc, closed, kind ("re" or "path")
clip is the intersection of every clip in force, or None."""
import os, re, subprocess

FIG_COL = {"k": (0.0, 0.0, 0.0), "red": (1.0, 0.0, 0.0), "blue": (0.0, 0.0, 1.0), "green": (0.0, 1.0, 0.0)}


def _inter(a, b):
    if a is None:
        return b
    return (max(a[0], b[0]), max(a[1], b[1]), min(a[2], b[2]), min(a[3], b[3]))


def pdf_blocks(stream, unescape):
    ctm = [1.0, 0.0, 0.0, 1.0, 0.0, 0.0]
    rgb, lw, dash, clip = (0.0, 0.0, 0.0), 1.0, False, None
    stack, blocks, top = [], [], []
    path, kind, nl, nc, closed = [], "path", 0, 0, False
    L = stream.split("\n")
    i = 0

    def pt(x, y):
        return (ctm[0] * x + ctm[4], ctm[3] * y + ctm[5])

    def bbox(p):
        xs = [q[0] for q in p]
        ys = [q[1] for q in p]
        return (min(xs), min(ys), max(xs), max(ys))

    def out(rec):
        (blocks[-1] if stack else top).append(rec)

    while i < len(L):
        ln = L[i]
        f = ln.split()
        if ln == "q":
            if not stack:
                blocks.append([])
            stack.append((list(ctm), rgb, lw, dash, clip))
        elif ln == "Q" and stack:
            ctm, rgb, lw, dash, clip = stack.pop()
        elif ln.endswith(" cm") and len(f) == 7:
            a, b, c, d, e, g = [float(v) for v in f[:6]]
            ctm = [ctm[0] * a, 0.0, 0.0, ctm[3] * d, ctm[0] * e + ctm[4], ctm[3] * g + ctm[5]]
        elif ln.endswith(" re W n") and len(f) == 7:
            x, y, w, h = [float(v) for v in f[:4]]
            p = [pt(x, y), pt(x + w, y + h)]
            clip = _inter(clip, bbox(p))
        elif ln.endswith(" rg") and len(f) == 4:
            rgb = tuple(float(v) for v in f[:3])
        elif ln.endswith(" w") and len(f) == 2:
            lw = float(f[0]) * abs(ctm[0])
        elif ln.endswith(" 0 d"):
            dash = ln != "[] 0 d"
        elif ln.startswith("BT "):
            m = re.match(r"BT /F(\d+) ([\d.]+) Tf (-?[\d.]+) (-?[\d.]+) Td", ln)
            tm = re.match(r"\((.*)\) Tj ET$", L[i + 1])
            i += 1
            x, y = pt(float(m.group(3)), float(m.group(4)))
            out({"k": "text", "s": unescape(tm.group(1)), "size": float(m.group(2)) * abs(ctm[0]), "x": x, "y": y,
                 "font": int(m.group(1)), "rgb": rgb, "clip": clip})
        elif len(f) == 3 and f[2] == "m":
            path, kind, nl, nc, closed = [pt(float(f[0]), float(f[1]))], "path", 0, 0, False
        elif len(f) == 3 and f[2] == "l" and path:
            path.append(pt(float(f[0]), float(f[1])))
            nl += 1
        elif len(f) == 7 and f[6] == "c" and path:
            path += [pt(float(f[0]), float(f[1])), pt(float(f[2]), float(f[3])), pt(float(f[4]), float(f[5]))]
            nc += 1
        elif len(f) == 5 and f[4] == "re":
            x, y, w, h = [float(v) for v in f[:4]]
            path, kind, nl, nc, closed = [pt(x, y), pt(x + w, y + h)], "re", 0, 0, False
        elif ln == "h":
            closed = True
        elif ln in ("f", "S", "B") and path:
            bb = bbox(path)
            if ln in ("f", "B"):
                out({"k": "fill", "rgb": rgb, "bb": bb, "clip": clip})
            if ln in ("S", "B"):
                out({"k": "stroke", "rgb": rgb, "lw": lw, "bb": bb, "clip": clip, "dash": dash, "nl": nl, "nc": nc,
                     "closed": closed, "kind": kind, "pts": list(path)})
            path, kind, nl, nc, closed = [], "path", 0, 0, False
        i += 1
    return blocks, top


def paints(blk):
    return [r for r in blk if r["k"] in ("fill", "stroke")]


def texts(blk):
    return [r for r in blk if r["k"] == "text"]


def fade(shade, col):
    s = (8 - shade) / 8.0
    return tuple(1 - (1 - s) * (1 - c) for c in col)


def ceq(a, b, tol=0.01):
    return all(abs(x - y) <= tol for x, y in zip(a, b))


def dims(bb):
    return (bb[2] - bb[0], bb[3] - bb[1])


def inside(bb, clip, slack=0.6):
    return clip is None or (bb[0] >= clip[0] - slack and bb[1] >= clip[1] - slack and bb[2] <= clip[2] + slack and bb[3] <= clip[3] + slack)


def page_gray(path, gs):
    """(width, height, bytes) of every page at 72 dpi"""
    rc, out, err = gs(["-sDEVICE=pgmraw", "-r72", "-sOutputFile=-", path])
    pages, i = [], 0
    while i < len(out):
        m = re.match(rb"P5\s+(?:#[^\n]*\n\s*)*(\d+)\s+(\d+)\s+255\s", out[i:i + 200])
        if not m:
            break
        w, h = int(m.group(1)), int(m.group(2))
        i += m.end()
        pages.append((w, h, out[i:i + w * h]))
        i += w * h
    return pages


def side_ink(path, gs, left=71, right=541):
    """dark pixels outside the side margins, per page"""
    res = []
    for w, h, data in page_gray(path, gs):
        bad = 0
        for y in range(h):
            row = data[y * w:(y + 1) * w]
            if min(row[:left]) < 128 or min(row[right:]) < 128:
                bad += 1
        res.append(bad)
    return res


# ---------------------------------------------------------------- figure

def fig_specs():
    k = FIG_COL
    sq = (31.25, 31.25)
    S = []   # kind, shade, colour, line width, (w, h) or None, nl, nc, closed
    for sh in range(-1, 9):
        S.append(("rect", sh, "k", 1, sq, 0, 0, True))
    S += [("rect", 8, "red", 1, sq, 0, 0, True), ("rect", 4, "blue", 1, sq, 0, 0, True),
          ("rect", 2, "green", 1, sq, 0, 0, True), ("rect", -1, "red", 3, sq, 0, 0, True)]
    S += [("rect", -1, "k", lw, sq, 0, 0, True) for lw in (0, 1, 3, 8)]
    S += [("rect", 1, "k", 1, sq, 0, 0, True)]
    S += [("rrect", -1, "k", 2, (50.0, 31.25), 0, 0, True)]
    S += [("rrect", -1, "k", 2, (50.0, 31.25), 4, 4, True)] * 2
    S += [("rrect", 2, "k", 2, (50.0, 31.25), 4, 4, True)]
    S += [("ell", -1, "k", 1, (31.25, 31.25), 0, 4, True), ("ell", 4, "k", 1, (62.5, 25.0), 0, 4, True),
          ("ell", -1, "blue", 2, (25.0, 37.5), 0, 4, True)]
    S += [("plin", -1, "k", 0, None, 2, 0, False), ("plin", -1, "k", 1, None, 3, 0, False),
          ("plin", 2, "k", 1, None, 2, 0, True), ("plin", 6, "green", 3, None, 4, 0, True),
          ("plin", -1, "k", 2, None, 3, 0, True)]
    S += [("spli", -1, "k", 1, None, 0, 4, False), ("spli", 3, "k", 1, None, 0, 5, True),
          ("spli", -1, "blue", 4, None, 0, 3, False)]
    return S


def expect_paint(seq, specs, label, check):
    """seq: the fills and strokes of a figure in draw order; specs as in fig_specs"""
    want = []
    for kind, sh, col, lw, dm, nl, nc, closed in specs:
        c = FIG_COL[col]
        if kind in ("rect", "rrect", "ell") or closed:
            if sh != -1:
                want.append(("fill", fade(sh, c), lw, dm, nl, nc, closed, kind))
        want.append(("stroke", c, lw if lw > 0 else 0.5, dm, nl, nc, closed, kind))
    check(len(seq) == len(want), "%s: %d fills and strokes drawn, as many as the objects need (%d)" % (label, len(want), len(seq)))
    bad = []
    for n, (r, w) in enumerate(zip(seq, want)):
        why = None
        if r["k"] != w[0]:
            why = "kind %s != %s" % (r["k"], w[0])
        elif not ceq(r["rgb"], w[1]):
            why = "colour %s != %s" % (r["rgb"], w[1])
        elif w[0] == "stroke" and abs(r["lw"] - w[2]) > 0.01:
            why = "line width %.2f != %.2f" % (r["lw"], w[2])
        elif w[3] is not None and not ceq(dims(r["bb"]), w[3], 0.1):
            why = "size %s != %s" % (dims(r["bb"]), w[3])
        elif w[0] == "stroke" and w[7] in ("plin", "spli", "rrect", "ell") and (r["nl"] != w[4] or r["nc"] != w[5]):
            why = "%d lines %d curves, want %d, %d" % (r["nl"], r["nc"], w[4], w[5])
        elif w[0] == "stroke" and w[7] in ("plin", "spli") and r["closed"] != w[6]:
            why = "closed %s" % r["closed"]
        if why:
            bad.append("#%d %s" % (n, why))
    check(not bad, "%s: every fill and stroke has its shade colour, line colour, line width and shape %s" % (label, bad[:3]))


def fig_layout(base, pages_n, fonts, log, check, gs, unescape, afm_widths):
    s = open(base + ".pdf", "rb")
    import zlib
    data = s.read()
    s.close()
    streams = []
    for m in re.finditer(rb"stream\r?\n(.*?)\r?\nendstream", data, re.S):
        try:
            t = zlib.decompress(m.group(1)).decode("latin-1")
        except zlib.error:
            continue
        if " rg\n" in t and len(t) < 400000:
            streams.append(t)
    pg = [pdf_blocks(t, unescape) for t in streams]
    check(len(pg) == 4, "inset-fig-all: four pages (%d)" % len(pg))
    if len(pg) != 4:
        return
    check(re.search(r"INFO  inset-fig-all\.pdf: \d+ page\(s\), 2 inset\(s\) not printed", log) is not None,
          "inset-fig-all: the two noprints (one nested in a figure in a figure) are the only insets not printed")
    # 1. shapes
    b = pg[0][0][0]
    expect_paint(paints(b), fig_specs(), "inset-fig-all shapes", check)
    check(all(inside(r["bb"], r["clip"], r.get("lw", 0) / 2.0 + 0.3) for r in paints(b)), "inset-fig-all shapes: every shape lies inside its figure's box")

    # 2. text
    b = pg[0][0][1]
    t = texts(b)
    want = [("Fam0 abc", "Times-Roman", 12), ("Fam1 abc", "Helvetica", 12), ("Fam2 abc", "Courier", 12), ("Fam3 abc", "Symbol", 12),
            ("Style0", "Helvetica", 14), ("Style1", "Helvetica-Bold", 14), ("Style2", "Helvetica-Oblique", 14), ("Style3", "Helvetica-BoldOblique", 14),
            ("Size8", "Times-Roman", 8), ("Size12", "Times-Roman", 12), ("Size18", "Times-Roman", 18), ("Size24", "Times-Roman", 24),
            ("LeftAlign", "Helvetica", 14), ("CenterAlign", "Helvetica", 14), ("RightAlign", "Helvetica", 14),
            ("Multi one", "Times-Roman", 14), ("Multi two", "Times-Roman", 14), ("Multi three", "Times-Roman", 14),
            ("Red words", "Helvetica-Bold", 16), ("Blue words", "Helvetica-Oblique", 16)]
    check([r["s"] for r in t] == [w[0] for w in want], "inset-fig-all text: the 20 text lines are drawn in order (%d)" % len(t))
    got = [(r["s"], fonts[r["font"]], round(r["size"], 2)) for r in t]
    check(got == [(a, b2, float(c)) for a, b2, c in want],
          "inset-fig-all text: families, bold and italic faces and sizes are right %s" % [g for g, w in zip(got, want) if g != (w[0], w[1], float(w[2]))][:3])
    by = {r["s"]: r for r in t}

    def right(r):
        return r["x"] + afm_widths(fonts[r["font"]], r["s"]) * r["size"] / 1000.0
    anchor = by["LeftAlign"]["x"]
    check(abs(by["CenterAlign"]["x"] + (right(by["CenterAlign"]) - by["CenterAlign"]["x"]) / 2 - anchor) < 0.2 and abs(right(by["RightAlign"]) - anchor) < 0.2,
          "inset-fig-all text: left, centre and right alignment share one anchor (%.2f %.2f %.2f)" % (anchor, by["CenterAlign"]["x"] + (right(by["CenterAlign"]) - by["CenterAlign"]["x"]) / 2, right(by["RightAlign"])))
    m3 = [by["Multi one"], by["Multi two"], by["Multi three"]]
    mids = [r["x"] + (right(r) - r["x"]) / 2 for r in m3]
    d1, d2 = m3[0]["y"] - m3[1]["y"], m3[1]["y"] - m3[2]["y"]
    check(max(mids) - min(mids) < 0.2 and abs(d1 - d2) < 0.05 and d1 > 14.0,
          "inset-fig-all text: three centred lines share a centre and are evenly spaced (%.2f, %.2f)" % (d1, d2))
    check(ceq(by["Red words"]["rgb"], (1, 0, 0)) and ceq(by["Blue words"]["rgb"], (0, 0, 1)) and ceq(by["Size8"]["rgb"], (0, 0, 0)),
          "inset-fig-all text: coloured text uses its colour")
    check(all(r["x"] >= 71.5 and right(r) <= 540.5 for r in t), "inset-fig-all text: all text lies inside the margins")

    # 3. groups
    b = pg[1][0][0]
    spec = [("rect", 3, "red", 2, (62.5, 50.0), 0, 0, True), ("ell", 3, "red", 2, (62.5, 50.0), 0, 4, True),
            ("rect", 3, "blue", 2, (62.5, 50.0), 0, 0, True), ("rrect", 6, "red", 2, (62.5, 37.5), 4, 4, True),
            ("rect", -1, "k", 1, (62.5, 50.0), 0, 0, True)]
    expect_paint(paints(b), spec, "inset-fig-all groups (colour, shade, width and corner inherited from the groups)", check)

    # 4. empty
    b = pg[1][0][1]
    check(paints(b) == [] and texts(b) == [], "inset-fig-all empty: an empty figure draws nothing")

    # 5. print scale 0.5
    b = pg[1][0][2]
    ps = paints(b)
    tt = texts(b)
    check(len(ps) == 2 and len(tt) == 1, "inset-fig-all printscale: one rectangle and one text")
    if len(ps) == 2 and len(tt) == 1:
        check(ceq(dims(ps[0]["bb"]), (50.0, 25.0), 0.1),
              "inset-fig-all printscale: the rectangle is half its 100 x 50 pt size (%s)" % (dims(ps[0]["bb"]),))
        check(abs(tt[0]["size"] - 6.0) < 0.05, "inset-fig-all printscale: the 12 pt text is 6 pt (%.2f)" % tt[0]["size"])
        check(abs(tt[0]["x"] - ps[0]["bb"][0]) < 0.1, "inset-fig-all printscale: text and rectangle share their left edge")

    # 6. wider than the page
    b = pg[1][0][3]
    ps = paints(b)
    tt = {r["s"]: r for r in texts(b)}
    if len(ps) == 2 and len(tt) == 2:
        w = dims(ps[0]["bb"])[0]
        sc = w / 775.0
        check(sc < 0.95, "inset-fig-all wide: the 775 pt wide figure is scaled down (%.3f)" % sc)
        check(all(abs(r["size"] - 12.0 * sc) < 0.05 for r in tt.values()), "inset-fig-all wide: text shrinks with the drawing (%.2f pt)" % list(tt.values())[0]["size"])
        rt = tt["WideRightEnd"]
        check(abs((rt["x"] + afm_widths(fonts[rt["font"]], rt["s"]) * rt["size"] / 1000.0) - (ps[0]["bb"][0] + 750.0 * sc)) < 0.2 and abs(tt["WideLeftEnd"]["x"] - (ps[0]["bb"][0] + 12.5 * sc)) < 0.2,
              "inset-fig-all wide: both ends of the text keep their places in the scaled drawing")
        check(ps[0]["bb"][0] >= 71.5 and ps[0]["bb"][2] <= 540.5, "inset-fig-all wide: the scaled drawing lies inside the margins (%.1f to %.1f)" % (ps[0]["bb"][0], ps[0]["bb"][2]))
    else:
        check(False, "inset-fig-all wide: a rectangle and two texts (%d paints, %d texts)" % (len(ps), len(tt)))

    # 7. taller than a page
    def vis(r):
        c = r["clip"]
        return c is not None and c[1] - 0.3 <= r["y"] <= c[3] + 0.3
    top_pg = [n for n, (bl, tp) in enumerate(pg) if any(r["s"] == "TallTopMark" and vis(r) for blk in bl for r in texts(blk))]
    bot_pg = [n for n, (bl, tp) in enumerate(pg) if any(r["s"] == "TallBottomMark" and vis(r) for blk in bl for r in texts(blk))]
    check(top_pg == [2] and bot_pg == [3], "inset-fig-all tall: the figure runs over two pages, the top mark on the first, the bottom mark on the second (%s %s)" % (top_pg, bot_pg))
    if top_pg == [2] and bot_pg == [3]:
        sl = []
        for n in (2, 3):
            for blk in pg[n][0]:
                if any(r["k"] == "stroke" and dims(r["bb"])[1] > 800 for r in blk):
                    sl.append([r for r in blk if r["k"] == "stroke" and dims(r["bb"])[1] > 800][0])
        check(len(sl) == 2, "inset-fig-all tall: the 875 pt rectangle is drawn on both pages")
        if len(sl) == 2:
            h = [r["clip"][3] - r["clip"][1] for r in sl]
            check(abs(sum(h) - 899.5) < 3.0, "inset-fig-all tall: the two slices add up to the figure's height 899.5 (%.1f + %.1f)" % (h[0], h[1]))
            check(all(72 - 0.6 <= r["clip"][1] and r["clip"][3] <= 720 + 0.6 for r in sl), "inset-fig-all tall: each slice stays between the top and bottom margins")
        tm = [r for blk in pg[2][0] for r in texts(blk) if r["s"] == "TallTopMark" and vis(r)][0]
        bm = [r for blk in pg[3][0] for r in texts(blk) if r["s"] == "TallBottomMark" and vis(r)][0]
        check(72 <= tm["y"] <= 720 and 72 <= bm["y"] <= 720, "inset-fig-all tall: both marks sit between the margins (%.1f, %.1f)" % (tm["y"], bm["y"]))

    # 8. insets inside a figure
    b = None
    for blocks, top in pg:
        for blk in blocks:
            if any(r["s"].startswith("Deep") for r in texts(blk)):
                b = blk
    check(b is not None, "inset-fig-all insets: the figure with insets is on a page")
    if b is None:
        return
    joined = " ".join(r["s"].strip() for r in texts(b))
    fam = {r["s"].strip(): fonts[r["font"]] for r in texts(b)}
    check("Inner words in the figure." in joined and fam.get("Inner") == "Times-Roman", "inset-fig-all insets: the text inset prints its text")
    check(fam.get("Deep label") == "Helvetica" and "Deep label" in joined, "inset-fig-all insets: the figure in the figure prints its text")
    check("TblA" in joined and "TblB" in joined, "inset-fig-all insets: the table prints its cells")
    dashed = [r for r in b if r["k"] == "stroke" and r["dash"]]
    check(len(dashed) == 2, "inset-fig-all insets: two dashed placeholders, the noprint and the noprint in the inner figure (%d)" % len(dashed))
    frames = [r for r in b if r["k"] == "stroke" and not r["dash"] and r["kind"] == "re" and abs(r["lw"] - 1.0) < 0.01]
    whites = [r for r in b if r["k"] == "fill" and ceq(r["rgb"], (1, 1, 1))]
    check(len(whites) == 5, "inset-fig-all insets: five white inset backings, four in the outer figure and one in the inner (%d)" % len(whites))
    ok = True
    for r in texts(b):
        x1 = r["x"] + afm_widths(fonts[r["font"]], r["s"]) * r["size"] / 1000.0
        if not any(f["bb"][0] <= r["x"] + 0.01 and x1 <= f["bb"][2] + 0.01 and f["bb"][1] <= r["y"] <= f["bb"][3] for f in frames):
            ok = False
            print("      %r not inside any frame" % r["s"])
    check(ok, "inset-fig-all insets: each inset's text lies inside its frame")
    fills = [r for r in b if r["k"] == "fill" and ceq(r["rgb"], fade(1, FIG_COL["k"]))]
    check(len(fills) == 1, "inset-fig-all insets: the inner figure's own rectangle is filled (%d)" % len(fills))
    ink = side_ink(base + ".pdf", gs)
    check(sum(ink) == 0, "inset-fig-all: no ink outside the side margins on any page (%s)" % ink)


# ----------------------------------------------------------------- table

def tbl_layout(base, fonts, log, check, gs, unescape, afm_widths):
    import zlib
    data = open(base + ".pdf", "rb").read()
    streams = []
    for m in re.finditer(rb"stream\r?\n(.*?)\r?\nendstream", data, re.S):
        try:
            t = zlib.decompress(m.group(1)).decode("latin-1")
        except zlib.error:
            continue
        if " rg\n" in t and len(t) < 400000:
            streams.append(t)
    pg = [pdf_blocks(t, unescape) for t in streams]
    check(len(pg) == 4, "inset-table-all: four pages (%d)" % len(pg))
    if len(pg) != 4:
        return
    check(re.search(r"INFO  inset-table-all\.pdf: \d+ page\(s\), 2 inset\(s\) not printed", log) is not None,
          "inset-table-all: the noprint in a cell and the noprint in a table in a cell are the only insets not printed")
    def block_with(s):
        for n, (blocks, top) in enumerate(pg):
            for blk in blocks:
                if any(r["s"].strip() == s for r in texts(blk)):
                    return blk
        return None

    def right(r):
        return r["x"] + afm_widths(fonts[r["font"]], r["s"]) * r["size"] / 1000.0

    def T(blk, s):
        for r in texts(blk):
            if r["s"].strip() == s:
                return r
        return None

    def mid(r):
        return (r["x"] + right(r)) / 2.0

    def rules(blk):
        h, v = [], []
        for r in blk:
            if r["k"] == "stroke" and not r["dash"] and r["kind"] == "path" and r["nl"] == 1 and r["nc"] == 0:
                x0, y0, x1, y1 = r["bb"]
                if abs(y1 - y0) < 1e-6:
                    h.append((x0, x1 - x0, y0))
                elif abs(x1 - x0) < 1e-6:
                    v.append((x0, y1 - y0, y1))
        return sorted(h), sorted(v)

    # ---- formats
    b = block_with("general F4")
    check(b is not None, "inset-table-all formats: the table is on a page")
    if b is not None:
        lab = T(b, "general F4")
        O = lab["x"] - 4
        check(all(abs(r["size"] - 12.0) < 0.01 and fonts[r["font"]] == "Helvetica" for r in texts(b)), "inset-table-all formats: all text is 12 pt Helvetica")
        # label column left, value column 157..345 from the table's left
        rt = {"3.1416": 345, "2.5": 345, "2.500": 345, "1234.50": 345, "25.6%": 345, "$1234.50": 345, "$1235": 345, "3.14": 345,
              "1234.8": 345, "1234": 345, "9": 345, "inf": 345, "nan": 345, "7": 345, "3.14159": 398, "*": 421}
        ce = {"29 Oct 1995": 251, "Oct 1995": 251, "29 Oct": 251, "SYNTAX!": 251, "ERROR!": 251, "NOVAL!": 251}
        miss, off = [], []
        for s, dx in rt.items():
            r = T(b, s)
            if r is None:
                miss.append(s)
            elif abs(right(r) - (O + dx)) > 0.2:
                off.append((s, round(right(r) - O, 2)))
        for s, dx in ce.items():
            r = T(b, s)
            if r is None:
                miss.append(s)
            elif abs(mid(r) - (O + dx)) > 0.2:
                off.append((s, round(mid(r) - O, 2)))
        check(not miss, "inset-table-all formats: every number, date and error string is printed (missing %s)" % miss)
        check(not off, "inset-table-all formats: numbers are right-justified, dates and errors centred, in their columns %s" % off[:4])
        check(len([r for r in texts(b) if r["s"].strip() in ("SYNTAX!",)]) == 2, "inset-table-all formats: both syntax errors print")
        ys = [T(b, s)["y"] for s in ("general F4", "general trims zeros", "fixed F3", "exponential E2", "percent %1", "currency", "currency 0 places") if T(b, s)]
        d = [a - c for a, c in zip(ys, ys[1:])]
        check(len(d) == 6 and max(d) - min(d) < 0.05 and 14 < d[0] < 20, "inset-table-all formats: rows are evenly spaced (%.2f)" % d[0])
        fl = [r for r in b if r["k"] == "fill"]
        check(len(fl) == 6, "inset-table-all formats: six bars drawn (%d)" % len(fl))
        if len(fl) == 6:
            W = [dims(r["bb"])[0] for r in fl]
            H = [dims(r["bb"])[1] for r in fl]
            hf = H[2]
            check(ceq(W[:3], (94.0, 47.0, 188.0), 0.1) and abs(fl[1]["bb"][2] - (O + 345)) < 0.1 and abs(fl[0]["bb"][0] - (O + 157)) < 0.1,
                  "inset-table-all formats: horizontal bars 0.5, -0.25 and a clamped 3 are half, quarter (from the right) and all of the 188 pt cell (%s)" % W[:3])
            check(ceq(H[3:], (0.75 * hf, 0.5 * hf, hf), 0.1) and all(abs(w - 188.0) < 0.1 for w in W[3:]) and 8 < hf < 20,
                  "inset-table-all formats: vertical bars 0.75, -0.5 and a clamped -3 are 3/4, 1/2 and all the cell height (%s)" % [round(h2, 2) for h2 in H[3:]])
        h, v = rules(b)
        check(len(h) == 3 and all(abs(x[1] - 422.0) < 0.1 for x in h), "inset-table-all formats: three black rules across all 422 pt (%s)" % [round(x[1], 1) for x in h])
        check(len(v) >= 2, "inset-table-all formats: vertical black rules are drawn (%d)" % len(v))

    # ---- justification
    b = block_with("Left")
    if b is not None:
        L = T(b, "Left")
        o = L["x"]
        check(all(abs(T(b, s)["x"] - o) < 0.1 for s in ("Plain", "a")), "inset-table-all justify: plain text and ' are left-justified")
        check(all(abs(mid(T(b, s)) - (o + 152)) < 0.2 for s in ("Center", "Mid", "b")), "inset-table-all justify: ^ text is centred in its column")
        check(all(abs(right(T(b, s)) - (o + 304)) < 0.2 for s in ("Right", "End", "c")), "inset-table-all justify: \" text is right-justified")
    else:
        check(False, "inset-table-all justify: table found")

    # ---- clipping
    b = block_with("Overflowing text is clipped here")
    if b is not None:
        t = [r for r in texts(b)]
        check(len(t) == 2 and all(r["clip"] is not None and abs((r["clip"][2] - r["clip"][0]) - 38.0) < 0.3 for r in t),
              "inset-table-all clip: each long text is clipped to its 38 pt cell interior (%s)" % [None if r["clip"] is None else round(r["clip"][2] - r["clip"][0], 2) for r in t])
        check(all(right(r) - r["x"] > 38.0 for r in t), "inset-table-all clip: the texts are longer than their cells")
        h, v = rules(b)
        gx = max(x[0] + x[1] for x in h) if h else 0
        check(gx > 0, "inset-table-all clip: the table has its rules")
    else:
        check(False, "inset-table-all clip: table found")

    # ---- joined cells
    b = block_with("Tall joined")
    if b is not None:
        tj = T(b, "Tall joined")
        o = tj["x"]
        rh = T(b, "b1")["y"] - T(b, "b2")["y"]
        check(abs(mid(T(b, "Joined across three")) - (o + 137)) < 0.2, "inset-table-all joined: three joined columns centre their text across all three")
        check(abs(mid(T(b, "Block")) - (o + 90.5)) < 0.2 and abs(T(b, "x")["x"] - (o + 186)) < 0.1, "inset-table-all joined: a 2 x 2 block centres across its two columns")
        check(abs(T(b, "b1")["x"] - (o + 93)) < 0.1 and abs(T(b, "c1")["x"] - (o + 186)) < 0.1, "inset-table-all joined: the other columns keep their places")
        check(abs(tj["y"] - T(b, "b1")["y"]) < 0.05 and abs(T(b, "b2")["y"] - T(b, "c2")["y"]) < 0.05 and abs(rh - (T(b, "x")["y"] - T(b, "y")["y"])) < 0.05 and 14 < rh < 20,
              "inset-table-all joined: joined cells hold their text in the top row of the block (row %.2f)" % rh)
        h, v = rules(b)
        check(len(h) + len(v) == 10, "inset-table-all joined: ten rule segments, none through the joined cells (%d)" % (len(h) + len(v)))
        check(sorted(round(x[1]) for x in h) == [93, 186, 279, 279, 279, 279], "inset-table-all joined: horizontal rules skip joined edges (%s)" % [round(x[1]) for x in h])
        check([round(x[1] / rh) for x in sorted(v, key=lambda q: q[1])] == [2, 4, 5, 5], "inset-table-all joined: vertical rules stop at joined edges (%s)" % [round(x[1] / rh, 2) for x in v])
    else:
        check(False, "inset-table-all joined: table found")

    # ---- rule styles
    b = block_with("r1c1")
    if b is not None:
        o = T(b, "r1c1")["x"]
        rh = T(b, "r1c1")["y"] - T(b, "r2c2")["y"]
        h, v = rules(b)
        check(len(h) == 4 and all(abs(x[1] - 73.0) < 0.1 for x in h), "inset-table-all rules: four horizontal black rules of one column each (%s)" % [round(x[1], 1) for x in h])
        check(sorted(round(x[0] - o) for x in h) == [-3, 70, 143, 143] or sorted(round(x[0] - o) for x in h) == [-3, 70, 143, 143], "inset-table-all rules: they sit over the right columns (%s)" % sorted(round(x[0] - o) for x in h))
        check(len(v) == 4 and all(abs(x[1] - rh) < 0.1 for x in v), "inset-table-all rules: four vertical black rules of one row each (%s)" % [round(x[1], 1) for x in v])
        check(sorted(round(x[0] - o) for x in v) == [-3, 70, 143, 216], "inset-table-all rules: they sit on the right column edges (%s)" % sorted(round(x[0] - o) for x in v))
        check(abs(sorted(v, key=lambda q: q[0])[0][2] - sorted(v, key=lambda q: q[0])[2][2]) < 0.05 and abs(sorted(v, key=lambda q: q[0])[1][2] - (sorted(v, key=lambda q: q[0])[0][2] - rh)) < 0.1,
              "inset-table-all rules: left edges of the first row and of the second row are in different rows")
    else:
        check(False, "inset-table-all rules: table found")
    b = block_with("no")
    if b is not None:
        check(len([r for r in b if r["k"] in ("stroke", "fill")]) == 0, "inset-table-all ghost: dotted (ghost) edges are not drawn")
        check(all(T(b, s) is not None for s in ("no", "rules", "at all", "in", "this", "table")), "inset-table-all ghost: the text is drawn")
    else:
        check(False, "inset-table-all ghost: table found")

    # ---- sizes
    b = block_with("narrow")
    if b is not None:
        n0, n1, n2 = T(b, "narrow"), T(b, "tall"), T(b, "after")
        d0, d1 = n0["y"] - n1["y"], n1["y"] - n2["y"]
        check(abs(d1 - 40.0) < 0.1 and 14 < d0 < 20, "inset-table-all sizes: a row height of 40 is kept, the others stay at the font's (%.2f, %.2f)" % (d0, d1))
        check(abs(T(b, "medium width")["x"] - n0["x"] - 53) < 0.1 and abs(T(b, "a wide column holds this")["x"] - n0["x"] - 156) < 0.1,
              "inset-table-all sizes: columns of 50, 100 and 180 pt start where they should")
        h, v = rules(b)
        check(len(h) == 4 and all(abs(x[1] - 339.0) < 0.1 for x in h) and len(v) == 4 and all(abs(x[1] - (2 * d0 + 40.0)) < 0.1 for x in v),
              "inset-table-all sizes: rules span the 339 pt width and the whole height (%s)" % [round(x[1], 1) for x in v])
    else:
        check(False, "inset-table-all sizes: table found")

    # ---- wider than the page
    b = block_with("WideLeftCell")
    if b is not None:
        h, v = rules(b)
        sc = h[0][1] / 609.0 if h else 0
        check(0.5 < sc < 0.95 and len(h) == 2, "inset-table-all wide: the 609 pt table is scaled down (%.3f)" % sc)
        check(all(abs(r["size"] - 12.0 * sc) < 0.05 for r in texts(b)), "inset-table-all wide: text shrinks with the table (%.2f pt)" % texts(b)[0]["size"])
        left = min(x[0] for x in h)
        rgt = max(x[0] + x[1] for x in h)
        check(left >= 71.5 and rgt <= 540.5, "inset-table-all wide: the scaled table lies inside the margins (%.1f to %.1f)" % (left, rgt))
    else:
        check(False, "inset-table-all wide: table found")

    # ---- insets in cells
    b = block_with("FadInset")
    if b is not None:
        t = {r["s"].strip(): r for r in texts(b)}
        joined = " ".join(r["s"].strip() for r in texts(b))
        check("Cell text inset." in joined and fonts[t["Cell"]["font"]] == "Times-Roman", "inset-table-all insets: the text inset prints in its cell")
        check("CellFig" in t and "InnerA" in t, "inset-table-all insets: the figure and the nested table print their text")
        ph = [r for r in texts(b) if r["s"].startswith("A noprint inset")]
        check(len(ph) == 2, "inset-table-all insets: two placeholders name the noprint insets (%d)" % len(ph))
        dashed = [r for r in b if r["k"] == "stroke" and r["dash"]]
        check(len(dashed) == 2, "inset-table-all insets: two dashed placeholder boxes (%d)" % len(dashed))
        fg = [r for r in b if r["k"] == "fill" and ceq(r["rgb"], fade(3, FIG_COL["k"]))]
        check(len(fg) == 1 and ceq(dims(fg[0]["bb"]), (50.0, 25.0), 0.2) and inside(fg[0]["bb"], fg[0]["clip"]),
              "inset-table-all insets: the figure's 50 x 25 pt rectangle lies inside its cell")
        inn = t.get("InnerA")
        check(inn is not None and abs(inn["size"] - 12.0) < 0.05, "inset-table-all insets: the nested table is not scaled")
        check(all(r["clip"] is not None for r in ph) and all(r["clip"][2] - r["clip"][0] < 176 for r in ph),
              "inset-table-all insets: the placeholder texts are clipped to their cells")
    else:
        check(False, "inset-table-all insets: table found")

    # ---- taller than a page
    rows = {}
    for n, (blocks, top) in enumerate(pg):
        for blk in blocks:
            for r in texts(blk):
                m = re.match(r"TallRow(\d\d)", r["s"])
                if m:
                    c = r["clip"]
                    vis = c is not None and c[1] - 0.3 <= r["y"] <= c[3] + 0.3
                    rows.setdefault(int(m.group(1)), []).append((n, vis, r["y"]))
    seen = sorted(rows)
    vis_pages = {}
    for k2, lst in rows.items():
        for n, vis, y in lst:
            if vis:
                vis_pages.setdefault(k2, []).append(n)
    check(seen == list(range(1, 71)), "inset-table-all tall: all 70 rows are on the pages (%d)" % len(seen))
    check(all(len(vis_pages.get(k2, [])) == 1 for k2 in range(1, 71)), "inset-table-all tall: every row is visible on exactly one page %s" % [k2 for k2 in range(1, 71) if len(vis_pages.get(k2, [])) != 1][:5])
    pgs = sorted({vis_pages[k2][0] for k2 in vis_pages})
    check(pgs == [2, 3], "inset-table-all tall: the 70 rows are split over the last two pages (%s)" % pgs)
    ys = [y for k2 in rows for (n, vis, y) in rows[k2] if vis]
    check(all(70 <= y <= 722 for y in ys), "inset-table-all tall: visible rows lie between the top and bottom margins")
    ink = side_ink(base + ".pdf", gs)
    check(sum(ink) == 0, "inset-table-all: no ink outside the side margins on any page (%s)" % ink)


# ---------------------------------------------------------------- clock

import math, time

CLOCK_FONTS = {("andy", 0): "Times-Roman", ("andy", 1): "Times-Bold", ("andy", 2): "Times-Italic",
               ("andysans", 0): "Helvetica", ("andysans", 1): "Helvetica-Bold", ("andysans", 2): "Helvetica-Oblique",
               ("andytype", 0): "Courier", ("andytype", 1): "Courier-Bold", ("andytype", 2): "Courier-Oblique"}


def clock_hands(epoch):
    """the hour, minute and second hand positions the clock object gives the screen (TZ=UTC)"""
    t = time.gmtime(epoch)
    return (t.tm_hour % 12 + (t.tm_min // 12) / 5.0, t.tm_min + (t.tm_sec // 12) / 5.0, float(t.tm_sec))


def load_clock_variants():
    import importlib.machinery, importlib.util
    here = os.path.dirname(os.path.abspath(__file__))
    loader = importlib.machinery.SourceFileLoader("gen_clock", os.path.join(here, "gen-inset-clock-all.py"))
    spec = importlib.util.spec_from_loader("gen_clock", loader)
    g = importlib.util.module_from_spec(spec)
    loader.exec_module(g)
    return g


def _ray(p, c, th):
    """(distance along the ray at angle th from c, distance off the ray) of p; y is up"""
    dx, dy = p[0] - c[0], p[1] - c[1]
    return dx * math.cos(th) + dy * math.sin(th), abs(-dx * math.sin(th) + dy * math.cos(th))


def _radial_want(th, r, R, shape):
    """the two distances from the centre the ends of a hand or tick of length r (percent) have"""
    if r > 0:
        return sorted([0.0, R * r / 100.0])
    d = R if shape == 0 else R / max(abs(math.cos(th)), abs(math.sin(th)))
    return sorted([d - R * (-r) / 100.0, d])


def clock_block_check(label, blk, spec, hms, shrunk, check, fonts, afm_widths):
    """one clock's drawing against its datastream: spec is a VARIANTS-style tuple"""
    name, (hl, ml, sl), (hw, mw, sw), (tl, mj, mn), (shape, bw), (face, fam), labels = spec
    tag = "%s %s" % (label, name)
    # a clock inside a table sits in the table's block: its records are the ones sharing the most common clip box
    clips = {}
    for r in blk:
        if r["clip"] and r["k"] == "stroke":
            clips[tuple(r["clip"])] = clips.get(tuple(r["clip"]), 0) + 1
    clip = max(clips, key=lambda c: clips[c])
    blk = [r for r in blk if r["clip"] is not None and tuple(r["clip"]) == clip]
    S = clip[2] - clip[0]
    check(abs((clip[3] - clip[1]) - S) < 0.1, "%s: the face's clip box is square (%.1f pt)" % (tag, S))
    k = S / 200.0
    if shrunk:
        check(S < 179.0, "%s: scaled down to fit (%.1f pt)" % (tag, S))
    else:
        check(abs(S - 180.0) < 0.1, "%s: natural size, 180 pt" % tag)
    tol = 1.7 * k
    cx, cy = clip[0] + k * 99.5, clip[3] - k * 99.5
    R = 99.0 * k
    # the border
    st = [r for r in blk if r["k"] == "stroke"]
    want = []
    if bw > 0:
        want.append(("border", None, None))
    for n, m_len in ((mn, -1 * tl), (mj, -2 * tl)):
        if m_len != 0:
            for i in range(n):
                want.append(("tick", math.pi / 2 - i / float(n) * 2 * math.pi, m_len, 1.0))
    th_h = (15.0 - hms[0]) / 6.0 * math.pi
    th_m = (75.0 - hms[1]) / 30.0 * math.pi
    th_s = (75.0 - hms[2]) / 30.0 * math.pi
    for th, ln, wd in ((th_h, hl, hw), (th_m, ml, mw), (th_s, sl, sw)):
        if ln != 0:
            want.append(("hand", th, ln, float(max(wd, 1))))
    check(len(st) == len(want), "%s: %d strokes (border, ticks, hands) as the data asks (%d)" % (tag, len(want), len(st)))
    bad = []
    if len(st) == len(want):
        for n, (r, w) in enumerate(zip(st, want)):
            if w[0] == "border":
                left = bw // 2
                size = 199 - bw + (bw % 2)
                bb = (clip[0] + k * (left + 0.5), clip[3] - k * (left + size + 0.5), clip[0] + k * (left + size + 0.5), clip[3] - k * (left + 0.5))
                ok = all(abs(a - b) < tol for a, b in zip(r["bb"], bb)) and abs(r["lw"] - bw * k) < 0.01
                ok = ok and ((r["kind"] == "re" and r["nc"] == 0) if shape == 1 else (r["nc"] == 4))
                if not ok:
                    bad.append("#%d border bb %s want %s lw %.2f kind %s" % (n, [round(v, 1) for v in r["bb"]], [round(v, 1) for v in bb], r["lw"], r["kind"]))
                continue
            kind, th, ln, wd = w
            pts = r["pts"]
            along = []
            off = 0.0
            for p in pts:
                a, o = _ray(p, (cx, cy), th)
                along.append(a)
                off = max(off, o)
            along.sort()
            wantd = _radial_want(th, ln, R, shape)
            ok = len(pts) == 2 and abs(r["lw"] - wd * k) < 0.01 and off <= tol and all(abs(a - b) <= tol for a, b in zip(along, wantd))
            if not ok:
                bad.append("#%d %s lw %.2f (want %.2f) along %s want %s off %.1f" % (n, kind, r["lw"], wd * k, [round(v, 1) for v in along], [round(v, 1) for v in wantd], off))
    check(not bad, "%s: every tick and hand has its width, angle and length %s" % (tag, bad[:2]))
    # the labels
    tx = [r for r in blk if r["k"] == "text"]
    if tl == 0:
        labels = []	# a zero tick length also puts the labels at zero distance: the screen draws none
    check([r["s"] for r in tx] == labels, "%s: labels %s drawn in order (%s)" % (tag, labels[:4], [r["s"] for r in tx][:4]))
    if tx:
        size = tl * 199 // (150 if mj else 75)
        fname = CLOCK_FONTS[(fam.lower(), face)]
        check(all(abs(r["size"] - size * k) < 0.01 for r in tx), "%s: label size %d px = %.2f pt" % (tag, size, size * k))
        check(all(fonts[r["font"]] == fname for r in tx), "%s: label font %s" % (tag, fname))
        n = len(labels)
        bad = []
        for i, r in enumerate(tx):
            th = math.pi / 2 - i / float(n) * 2 * math.pi
            d = 100.0 * k if shape == 0 else 100.0 * k / max(abs(math.cos(th)), abs(math.sin(th)))
            dist = d - 100.0 * k * 3 * tl / 100.0
            ex = clip[0] + k * 100.5 + dist * math.cos(th)
            ey = clip[3] - k * 100.5 + dist * math.sin(th)
            w = afm_widths(fname, r["s"]) * r["size"] / 1000.0
            gx = r["x"] + w / 2.0
            gy = r["y"] + 0.25 * r["size"]
            if abs(gx - ex) > tol + 0.5 or abs(gy - ey) > tol + 0.25 * r["size"]:
                bad.append("%s centre %.1f,%.1f want %.1f,%.1f" % (r["s"], gx, gy, ex, ey))
        check(not bad, "%s: each label is centred where the screen puts it %s" % (tag, bad[:2]))
    return clip


def clock_layout(stem, path, log, check, gs, streams, unescape, fonts, afm_widths, specs, epoch, pages_n, shrunk=(), spanpages=None):
    """streams: the page content streams (footers are dropped here); specs: one VARIANTS-style tuple per clock, in order"""
    hms = clock_hands(epoch)
    check(re.search(r"INFO  %s\.pdf: \d+ page\(s\), 0 inset\(s\) not printed" % re.escape(stem), log) is not None, "%s: no inset is skipped" % stem)
    check(len(streams) == pages_n, "%s: page count (%d)" % (stem, len(streams)))
    clocks = []
    clockpage = []
    for pn, t in enumerate(streams):
        blocks, top = pdf_blocks(t, unescape)
        for b in blocks:
            tx = texts(b)
            if len(b) == 1 and tx and re.match(r"^- \d+ -$", tx[0]["s"]):
                continue
            clocks.append(b)
            clockpage.append(pn)
    check(len(clocks) == len(specs), "%s: %d clocks drawn (%d)" % (stem, len(specs), len(clocks)))
    clips = []
    if len(clocks) == len(specs):
        for i, (b, sp) in enumerate(zip(clocks, specs)):
            clips.append(clock_block_check("%s #%d" % (stem, i + 1), b, sp, hms, i in shrunk, check, fonts, afm_widths))
    check(all(c[0] >= 71.5 and c[2] <= 540.5 and c[1] >= 71.5 and c[3] <= 720.5 for c in clips), "%s: every face lies inside the margins" % stem)
    ink = side_ink(path, gs)
    check(sum(ink) == 0, "%s: no ink outside the side margins on any page (%s)" % (stem, ink))
    if spanpages is not None and len(clips) == len(clockpage):
        # the box the layout gave each clock is the face's box: the document's own text may not touch it
        # (labels are the only text inside), and text that follows a clock comes below or beside it
        labels = set()
        for sp in specs:
            labels.update(sp[6])
        hits = []
        for c, pn in zip(clips, clockpage):
            for x0, x1, y, size, t in spanpages[pn]:
                if t.strip() in labels or re.match(r"^\s*- \d+ -\s*$", t):
                    continue
                ybot = 792.0 - y	# span y is the bottom edge, measured down from the top of the page
                if x1 > c[0] + 0.5 and x0 < c[2] - 0.5 and ybot + size > c[1] + 0.5 and ybot < c[3] - 0.5:
                    hits.append((pn + 1, t.strip()[:20], round(x0), round(y)))
        check(not hits, "%s: no document text overlaps a clock's box %s" % (stem, hits[:3]))
    return clips, clockpage


def clock_ink(stem, path, gs, clips, check, whole_page=False):
    """no ink just outside any face (a 1.5 to 4 pt ring), and for a one-clock page none outside the face at all"""
    """(one-page documents only)"""
    pages = page_gray(path, gs)
    bad = []
    w, h, data = pages[0]
    for c in clips:
        x0, x1 = c[0], c[2]
        y0, y1 = h - c[3], h - c[1]	# raster rows, top down
        for yy in range(int(y0) - 4, int(y1) + 5):
            for xx in range(int(x0) - 4, int(x1) + 5):
                inring = (x0 - 4 <= xx < x0 - 1.5 or x1 + 1.5 < xx <= x1 + 4 or y0 - 4 <= yy < y0 - 1.5 or y1 + 1.5 < yy <= y1 + 4) and not (x0 - 1.5 <= xx <= x1 + 1.5 and y0 - 1.5 <= yy <= y1 + 1.5)
                if inring and 0 <= xx < w and 0 <= yy < h and data[yy * w + xx] < 128:
                    bad.append((xx, yy))
    check(not bad, "%s: nothing is inked in a ring just outside any face, so long hands are clipped (%d dark pixels)" % (stem, len(bad)))
    if whole_page:
        xs = [i % w for i, v in enumerate(data) if v < 128]
        ys = [i // w for i, v in enumerate(data) if v < 128]
        c = clips[0]
        ok = bool(xs) and min(xs) >= c[0] - 1.5 and max(xs) <= c[2] + 1.5 and min(ys) >= h - c[3] - 1.5 and max(ys) <= h - c[1] + 1.5
        check(ok, "%s: all the ink on the page lies inside the face's box" % stem)


# ---------------------------------------------------------------- containers
# lset, cel and page fixtures (gen-cont-all.py).  The checks read the datastream
# themselves, lay each container out the way lpair, lsetview, celview and pagev lay it
# out on the screen (one pixel to a point), and compare with what the PDF drew: the
# rectangle of every node and every leaf's content box (as clips), the divider bars,
# background fills, the words of every text child (once each, in order, at the
# right place, cut off where the box cuts them) and the placeholders.

CT = 0.75		# tolerance, points
LINE = 14.0		# a 12 point line of text, the layout's line height
BASE = 12.0		# the first baseline of a line below its top
LFIELDS = ("type pct nobar vcenter autoheight minwidth noseam valign minheight halign contentwidth padding "
           "padtop padright padbottom padleft fixedheight application did lid rid pdoc").split()
_TOK = re.compile(r"\\begindata\{(\w+),(\d+)\}|\\enddata\{(\w+),(\d+)\}|\\view\{([^}]*)\}")
COLORS = {"yellow": (1.0, 1.0, 0.0)}


class Unknown(Exception):
    """a height the checker cannot know (a child whose size is its own business)"""


def cont_walk(stream, unescape):
    """the top-level q..Q blocks of a page, each a list of events in page coordinates: ("clip", bb, active clip),
    ("fill" or "stroke", rgb, bb, dash, clip), ("text", s, x, y, size, clip), ("image", bb, clip)"""
    ctm = [1.0, 0.0, 0.0, 1.0, 0.0, 0.0]
    rgb, dash, clip = (0.0, 0.0, 0.0), False, None
    stack, blocks, cur, path = [], [], None, []
    L = stream.split("\n")
    i = 0

    def pt(x, y):
        return (ctm[0] * x + ctm[4], ctm[3] * y + ctm[5])

    def bbox(p):
        xs = [q[0] for q in p]
        ys = [q[1] for q in p]
        return (min(xs), min(ys), max(xs), max(ys))

    while i < len(L):
        ln = L[i]
        f = ln.split()
        if ln == "q":
            if not stack:
                cur = []
                blocks.append(cur)
            stack.append((list(ctm), rgb, dash, clip))
        elif ln == "Q" and stack:
            ctm, rgb, dash, clip = stack.pop()
            if not stack:
                cur = None
        elif ln.endswith(" cm") and len(f) == 7:
            a, b, c, d, e, g = [float(v) for v in f[:6]]
            ctm = [ctm[0] * a, 0.0, 0.0, ctm[3] * d, ctm[0] * e + ctm[4], ctm[3] * g + ctm[5]]
        elif ln.endswith(" re W n") and len(f) == 7:
            x, y, w, h = [float(v) for v in f[:4]]
            bb = bbox([pt(x, y), pt(x + w, y + h)])
            clip = _inter(clip, bb)
            if cur is not None:
                cur.append(("clip", bb, clip))
        elif ln.endswith(" rg") and len(f) == 4:
            rgb = tuple(float(v) for v in f[:3])
        elif ln.endswith(" 0 d"):
            dash = ln != "[] 0 d"
        elif len(f) == 5 and f[4] == "re":
            x, y, w, h = [float(v) for v in f[:4]]
            path = [pt(x, y), pt(x + w, y + h)]
        elif len(f) == 3 and f[2] == "m":
            path = [pt(float(f[0]), float(f[1]))]
        elif len(f) == 3 and f[2] == "l" and path:
            path.append(pt(float(f[0]), float(f[1])))
        elif len(f) == 7 and f[6] == "c" and path:
            path += [pt(float(f[0]), float(f[1])), pt(float(f[2]), float(f[3])), pt(float(f[4]), float(f[5]))]
        elif ln in ("f", "S", "B") and path:
            if cur is not None:
                bb = bbox(path)
                if ln in ("f", "B"):
                    cur.append(("fill", rgb, bb, dash, clip))
                if ln in ("S", "B"):
                    cur.append(("stroke", rgb, bb, dash, clip))
            path = []
        elif ln.startswith("BT "):
            m = re.match(r"BT /F(\d+) ([\d.]+) Tf (-?[\d.]+) (-?[\d.]+) Td", ln)
            tm = re.match(r"\((.*)\) Tj ET$", L[i + 1])
            i += 1
            x, y = pt(float(m.group(3)), float(m.group(4)))
            if cur is not None:
                cur.append(("text", unescape(tm.group(1)), x, y, float(m.group(2)) * abs(ctm[0]), clip))
        elif ln.endswith(" Do") and cur is not None:
            cur.append(("image", (ctm[4], ctm[5], ctm[0] + ctm[4], ctm[3] + ctm[5]), clip))
        i += 1
    return blocks


def cont_parse(text):
    root = {"kind": "file", "id": 0, "items": []}
    stack = [root]
    pos = 0
    for m in _TOK.finditer(text):
        if m.start() > pos:
            stack[-1]["items"].append(("text", text[pos:m.start()]))
        pos = m.end()
        if m.group(1):
            o = {"kind": m.group(1), "id": int(m.group(2)), "items": []}
            stack[-1]["items"].append(("obj", o))
            stack.append(o)
        elif m.group(3):
            if len(stack) > 1:
                stack.pop()
        else:
            stack[-1]["items"].append(("view", m.group(5)))
    if pos < len(text):
        stack[-1]["items"].append(("text", text[pos:]))
    return root


def otext(o):
    return "".join(t for k, t in o["items"] if k == "text")


def okids(o):
    return [x for k, x in o["items"] if k == "obj"]


def cont_words(o):
    """the words of a text object, not those of the objects inside it"""
    t = otext(o)
    t = re.sub(r"\\textdsversion\{\d+\}|\\template\{\w+\}", "", t)
    return t.split()


def cont_node(o):
    t = otext(o)
    m = re.search(r"(?m)^(-?\d+(?: -?\d+){21}) *$", t)
    n = dict(zip(LFIELDS, [int(v) for v in m.group(1).split()]))
    mm = re.search(r">OBJ< ?(.*)\n>VIEW< ?(.*)\n>REF< ?(.*)\n>BGC< ?(.*)\n", t)
    n["bg"] = mm.group(4)
    n["viewname"] = mm.group(2)
    kids = {k["id"]: k for k in okids(o)}
    n["obj"] = o
    if n["lid"] and n["rid"]:
        n["a"] = cont_node(kids[n["lid"]])
        n["b"] = cont_node(kids[n["rid"]])
    else:
        n["child"] = kids.get(n["did"])
    return n


def c_cel(o):
    t = otext(o)
    m = re.search(r"(?m)^(-?\d+) (-?\d+) (-?\d+) (-?\d+) (-?\d+) (-?\d+) *$", t)
    f = dict(zip("app did pending desw desh mode".split(), [int(v) for v in m.groups()]))
    kids = {k["id"]: k for k in okids(o)}
    f["child"] = kids.get(f["did"])
    return f


def c_page(o):
    """the labels and children of a page stack and the index of the one shown"""
    kids = okids(o)
    labels = [l for l in re.findall(r"(?m)^(\*?)([A-Za-z ]*)$", otext(o)) if l[1] and l[1] != "view"]
    pages = []
    k = 0
    for star, name in labels:
        pages.append((name, kids[k], star == "*"))
        k += 1
    cur = [i for i, p in enumerate(pages) if p[2]]
    return pages, (cur[0] if cur else 0)


def c_skips(o):
    """the insets an object cannot print when it is printed as a child (text children keep their own)"""
    if o is None:
        return 0
    k = o["kind"]
    if k == "noprint":
        return 1
    if k == "cel":
        f = c_cel(o)
        return 0 if f["mode"] == 1 or f["app"] == 10 else c_skips(f["child"])
    if k == "page":
        pages, cur = c_page(o)
        return sum(c_skips(p[1]) for p in pages)
    if k == "lset":
        return c_node_skips(cont_node(o))
    if k in C2KINDS:
        return c2_skips(o)
    return 0


def c_node_skips(n):
    if "a" in n:
        return c_node_skips(n["a"]) + c_node_skips(n["b"])
    return c_skips(n["child"])


def c_side(n):
    return n["type"] in (1, 11, 13)


def c_sizes(n, total):
    if total <= 0:
        return 0, 0
    t = total - (0 if n["noseam"] else 1)
    if n["type"] in (11, 12):
        c0 = min(n["pct"], t)
        return c0, t - c0
    if n["type"] == 13:
        c1 = min(n["pct"], t)
        return t - c1, c1
    c1 = (n["pct"] * t) // 100
    return t - c1, c1


def c_pads(n):
    return (n["padding"] + n["padleft"], n["padding"] + n["padright"], n["padding"] + n["padtop"], n["padding"] + n["padbottom"])


def c_natw(n, w):
    r = w
    if "a" in n:
        if not c_side(n):
            r = max(c_natw(n["a"], w), c_natw(n["b"], w))
        r = max(r, n["minwidth"])
    return r


def c_leaf_h(n, w, meas):
    pl, pr, pt, pb = c_pads(n)
    ch = n["child"]
    if n["fixedheight"] > 0:
        return n["fixedheight"]
    if ch is None:
        return 256
    if ch["kind"] == "noprint":
        dh = 20
    elif ch["kind"] == "text":
        dh = meas(n)
    elif ch["kind"] == "lset":
        dh = c_h(cont_node(ch), w - pl - pr if w > pl + pr else w, meas)
    elif ch["kind"] in C2KINDS:
        dh = c2_size(ch, w - pl - pr if w > pl + pr else w, 100000, "W")[1]
    else:
        raise Unknown()
    dh += pt + pb
    if n["minheight"] > dh:
        dh = n["minheight"]
    return dh


def c_h(n, w, meas):
    if "a" not in n:
        return c_leaf_h(n, w, meas)
    if c_side(n):
        c0, c1 = c_sizes(n, w)
        h = max(c_h(n["a"], c0, meas), c_h(n["b"], c1, meas))
    else:
        d0, d1 = c_h(n["a"], w, meas), c_h(n["b"], w, meas)
        h = d0 + d1
        p = n["pct"]
        if not n["autoheight"] and n["type"] != 12 and 0 < p < 100:
            # the split must give each child its natural height: the bottom p percent of what is left after the seam
            need = max(-(-100 * d1 // p), -(-100 * d0 // (100 - p))) + (0 if n["noseam"] else 1)
            h = max(h, need)
    return max(h, n["minheight"])


def c_lay(n, W, H, meas, out, ox, oy):
    """appends ("node", x, y, w, h) for every child box, ("bar", ...) for every divider and ("leaf", x, y, w, h, n,
    (content box)) for every leaf, in top-down coordinates from the root's top left"""
    if "a" in n:
        seam = 0 if n["noseam"] else 1
        if c_side(n):
            c0, c1 = c_sizes(n, W)
            r = [[0, 0, c0, H], [c0 + seam, 0, c1, H]]
            if n["vcenter"]:
                for k, ch in enumerate((n["a"], n["b"])):
                    dh = c_h(ch, r[k][2], meas)
                    if 0 < dh < H:
                        r[k][1] = (H - dh) // 2
                        r[k][3] = dh
            bar = (c0, 0, 1, H)
        else:
            c0, c1 = c_sizes(n, H)
            if n["autoheight"]:
                dh = c_h(n["a"], W, meas)
                if dh > 0:
                    dh = min(dh, H)
                    c0, c1 = dh, H - dh
            r = [[0, 0, W, c0], [0, c0 + seam, W, c1]]
            bar = (0, c0, W, 1)
        if not n["nobar"] and not n["noseam"]:
            out.append(("bar", ox + bar[0], oy + bar[1], bar[2], bar[3]))
        for ch, rr in zip((n["a"], n["b"]), r):
            if rr[2] < 1 or rr[3] < 1:
                continue
            out.append(("node", ox + rr[0], oy + rr[1], rr[2], rr[3]))
            c_lay(ch, rr[2], rr[3], meas, out, ox + rr[0], oy + rr[1])
        return
    pl, pr, pt, pb = c_pads(n)
    left = top = 0
    w, h = W, H
    if W > pl + pr:
        left, w = pl, W - pl - pr
    if H > pt + pb:
        top, h = pt, H - pt - pb
    cw = n["contentwidth"]
    if n["halign"] and cw > 0 and cw < w:
        left += (w - cw) // 2 if n["halign"] == 2 else (w - cw if n["halign"] == 3 else 0)
        w = cw
    out.append(("leaf", ox, oy, W, H, n, (ox + left, oy + top, w, h)))


def c_abs(root, s, x, y, w, h):
    """a top-down box of the layout as page coordinates (x0, y0, x1, y1), root being the root's page box"""
    x0 = root[0] + x * s
    ytop = root[3] - y * s
    return (x0, ytop - h * s, x0 + w * s, ytop)


def c_near(a, b, tol=CT):
    return all(abs(p - q) <= tol for p, q in zip(a, b))


def c_color(spec):
    if spec.startswith("#"):
        return tuple(int(spec[i:i + 2], 16) / 255.0 for i in (1, 3, 5))
    return COLORS[spec]


def c_visible(e):
    """a text event whose baseline start lies inside the clip in force"""
    c = e[5]
    return c is not None and c[0] - 0.01 <= e[2] <= c[2] + 0.01 and c[1] - 0.01 <= e[3] <= c[3] + 0.01


def c_text_leaf(label, lf, rect, s, texts, check):
    """the words of a text leaf: once each, in order, starting inside the content box (page coordinates
    rect, layout scaled by s), the first line where the leaf's valign puts it, and only the lines the box's
    bottom edge keeps shown"""
    words = cont_words(lf["child"])
    wset = set(words)
    rec = [e for e in texts if e[1] in wset]
    got = sorted(rec, key=lambda e: (-round(e[3], 1), e[2]))
    drawn = [e[1] for e in got]
    # a text taller than its box draws only the lines that fit whole, so the words drawn are the start of its words
    check(drawn == words[:len(drawn)] and len(drawn) > 0, "%s: its words are drawn once each, in order (%d of %d drawn)" % (label, len(drawn), len(words)))
    if not rec:
        return
    ys = sorted({round(e[3], 1) for e in rec}, reverse=True)
    x0, y0, x1, y1 = rect
    nl = len(ys)
    if len(drawn) < len(words):
        fit = int(((y1 - y0) / s + 1) // LINE)
        check(nl == fit, "%s: the text is longer than its box, which keeps the %d lines that fit whole (%d drawn)" % (label, fit, nl))
    else:
        check(True, "%s: all %d words are drawn" % (label, len(words)))
    # no ink outside the box: every line's baseline and its descent (2 pt) lie inside it
    check(all(e[3] <= y1 + 0.01 and e[3] - 2 * s >= y0 - 0.01 for e in rec), "%s: every line, descenders included, lies inside the box (%.1f to %.1f)" % (label, y0, y1))
    check(all(x0 - 0.1 <= e[2] <= x1 + 0.1 for e in rec), "%s: every word starts inside its box (x %.1f to %.1f)" % (label, x0, x1))
    check(abs(min(e[2] for e in rec) - x0) <= 0.1, "%s: the first word of a line starts at the box's left edge %.1f" % (label, x0))
    h = (y1 - y0) / s
    dh = LINE * nl
    shift = 0
    if lf["valign"] in (2, 3) and dh < h:
        shift = int((h - dh) / 2) if lf["valign"] == 2 else int(h - dh)
    check(abs(ys[0] - (y1 - (shift + BASE) * s)) <= CT, "%s: first baseline %.1f is %.0f below the box top %.1f%s" % (label, ys[0], BASE * s, y1, "" if not shift else ", after %d of valign" % shift))
    # the lines the box keeps: those whose baseline is at or above its bottom edge
    keep = sum(1 for y in ys if y >= y0 - 0.01)
    vis = {round(e[3], 1) for e in rec if c_visible(e)}
    check(len(vis) == keep, "%s: %d of %d lines are inside the box and shown, the rest cut off (%d shown)" % (label, keep, nl, len(vis)))
    return nl


def cont_check_lset(label, o, blk, root, texts, check, meas_extra=None):
    """one lset's block of events against the model; root is the lset box as page coordinates"""
    n = cont_node(o)
    W, H = int(round(root[2] - root[0])), int(round(root[3] - root[1]))
    words_of = {}
    for e in texts:
        words_of.setdefault(e[1], []).append(e)

    def meas(leaf):
        ws = cont_words(leaf["child"])
        ys = {round(e[3], 1) for w in ws for e in words_of.get(w, [])}
        if not ys:
            raise Unknown()
        return int(LINE * len(ys))

    nat = c_natw(n, W)
    s = 1.0
    Wl, Hl = W, H
    if nat > W:
        s = W / float(nat)
        Wl = nat
        Hl = int(H / s) + (1 if abs(H / s - int(H / s)) > 1e-9 else 0)
    exp = []
    try:
        c_lay(n, Wl, Hl, meas, exp, 0, 0)
    except Unknown:
        check(False, "%s: the checker could not size a child" % label)
        return n, s, None
    clips = [e[1] for e in blk if e[0] == "clip"]
    fills = [e for e in blk if e[0] == "fill"]
    ok = True
    missing = []
    for item in exp:
        if item[0] == "node":
            bb = c_abs(root, s, item[1], item[2], item[3], item[4])
            if not any(c_near(bb, c) for c in clips):
                ok = False
                missing.append(("node",) + tuple(round(v, 1) for v in bb))
        elif item[0] == "leaf":
            bb = c_abs(root, s, *item[6])
            if not any(c_near(bb, c) for c in clips):
                ok = False
                missing.append(("content",) + tuple(round(v, 1) for v in bb))
    nn = sum(1 for i in exp if i[0] == "node")
    check(ok, "%s: all %d child boxes and every leaf's content box are where the splits put them%s" % (label, nn + sum(1 for i in exp if i[0] == "leaf"), "" if ok else " (missing %r)" % missing[:3]))
    bars = [i for i in exp if i[0] == "bar"]
    # the dividers of an lset that is the child of a leaf are drawn by that lset itself
    inner = 0
    for item in exp:
        if item[0] == "leaf" and item[5]["child"] is not None and item[5]["child"]["kind"] == "lset":
            inner += c_count_bars(cont_node(item[5]["child"]))
        elif item[0] == "leaf" and item[5]["child"] is not None and item[5]["child"]["kind"] in C2KINDS:
            inner += c2_black_lines(item[5]["child"])
    black = [f for f in fills if f[1] == (0.0, 0.0, 0.0) and min(f[2][2] - f[2][0], f[2][3] - f[2][1]) <= 1.01 * s and max(f[2][2] - f[2][0], f[2][3] - f[2][1]) > 3]
    okb = True
    for b in bars:
        bb = c_abs(root, s, b[1], b[2], b[3], b[4])
        if not any(c_near(bb, f[2]) for f in black):
            okb = False
    check(okb and len(black) == len(bars) + inner, "%s: %d divider bar%s drawn where the splits put %s (%d black lines, %d of them in lsets inside cells)" % (label, len(bars), "" if len(bars) == 1 else "s", "it" if len(bars) == 1 else "them", len(black), inner))
    for item in exp:
        if item[0] != "leaf":
            continue
        lf = item[5]
        if lf["bg"]:
            col = c_color(lf["bg"])
            bb = c_abs(root, s, item[1], item[2], item[3], item[4])
            check(any(c_near(col, f[1], 0.005) and c_near(bb, f[2]) for f in fills), "%s: leaf at %.0f,%.0f is filled %s over its whole box" % (label, item[1], item[2], lf["bg"]))
    return n, s, exp


def cont_leaves(label, s, exp, root, blk, texts, check):
    """what each leaf of a laid-out lset drew: text children by their words, noprint children by their
    placeholder, every other kind by some ink inside the leaf's content box"""
    for item in exp:
        if item[0] != "leaf":
            continue
        lf = item[5]
        ch = lf["child"]
        name = "%s leaf at %.0f,%.0f" % (label, item[1], item[2])
        cb = c_abs(root, s, *item[6])
        if ch is None:
            continue
        if ch["kind"] == "text":
            c_text_leaf(name, lf, cb, s, texts, check)
        elif ch["kind"] == "noprint":
            ph = [e for e in blk if e[0] == "text" and e[1] == "A noprint inset could not be printed"]
            inbox = [e for e in ph if cb[0] - 0.01 <= e[2] <= cb[2] and cb[1] - 0.01 <= e[3] <= cb[3] + 0.01]
            dashed = [e for e in blk if e[0] == "stroke" and e[3] and cb[0] - 1 <= e[2][0] and e[2][2] <= cb[2] + 1 and cb[1] - 1 <= e[2][1] and e[2][3] <= cb[3] + 1]
            check(len(inbox) == 1 and len(dashed) == 1, "%s: the noprint child's labelled dashed placeholder is drawn once in its box (%d labels, %d boxes)" % (name, len(inbox), len(dashed)))
        elif ch["kind"] in ("image", "raster", "table", "zip", "fad", "figure"):
            ink = [e for e in blk if e[0] in ("fill", "stroke", "image", "text") and e[-1] is not None
                   and e[-1][0] >= cb[0] - CT and e[-1][1] >= cb[1] - CT and e[-1][2] <= cb[2] + CT and e[-1][3] <= cb[3] + CT
                   and e[-1][2] > e[-1][0] and e[-1][3] > e[-1][1]]
            check(len(ink) > 0, "%s: its %s is drawn inside the box (%d marks)" % (name, ch["kind"], len(ink)))


def c_unwrap(ch):
    """what a cel or page stack hands on to the printer: the innermost child it prints, or None for nothing"""
    while ch is not None and ch["kind"] in ("cel", "page"):
        if ch["kind"] == "cel":
            f = c_cel(ch)
            if f["mode"] == 1:
                return None
            ch = f["child"]
        else:
            pages, cur = c_page(ch)
            ch = pages[cur][1] if pages else None
    return ch


def cont_child(label, ch, blk, root, texts, check, size=None):
    """a cel's or page stack's child, printed in its box root (page coordinates): by kind, like the leaves of an lset;
    size is the (width, height) the box should have, None where the child decides"""
    W, H = root[2] - root[0], root[3] - root[1]
    if size is not None:
        check(abs(W - size[0]) <= CT and abs(H - size[1]) <= CT, "%s: the box is %.0f x %.0f as the container sizes it (%.2f x %.2f)" % (label, size[0], size[1], W, H))
    k = ch["kind"]
    if k == "text":
        c_text_leaf(label, {"child": ch, "valign": 0}, root, 1.0, texts, check)
    elif k == "noprint":
        ph = [e for e in blk if e[0] == "text" and e[1] == "A noprint inset could not be printed"]
        dashed = [e for e in blk if e[0] == "stroke" and e[3]]
        check(len(ph) == 1 and len(dashed) == 1 and ph[0][2] >= root[0] and ph[0][3] >= root[1] - 0.01, "%s: the labelled dashed placeholder is drawn once in the box (%d labels, %d boxes)" % (label, len(ph), len(dashed)))
    else:
        ink = [e for e in blk if e[0] in ("fill", "stroke", "image", "text") and e[-1] is not None
               and e[-1][0] >= root[0] - CT and e[-1][1] >= root[1] - CT and e[-1][2] <= root[2] + CT and e[-1][3] <= root[3] + CT
               and e[-1][2] > e[-1][0] and e[-1][3] > e[-1][1]]
        check(len(ink) > 0, "%s: its %s is drawn inside the box (%d marks)" % (label, k, len(ink)))
        if k == "image":
            im = [e for e in blk if e[0] == "image"]
            check(len(im) == 1 and c_near(im[0][1], (root[0], root[3] - 64, root[0] + 64, root[3])), "%s: the 64 x 64 image sits at the top left of its box" % label)


def cont_layout(stem, base, fix, psts, alltext, log, check, gs, unescape):
    """check one container fixture: fix is its .ez, psts the content stream of each page of the PDF,
    alltext every stream joined, log the driver's log"""
    tree = cont_parse(open(fix, encoding="latin-1").read())
    top = okids(tree)[0]
    # a page's footer is a q..Q of its own; a container's block always starts with a clip
    def real(b):
        tx = [e[1] for e in b if e[0] == "text"]
        return any(e[0] == "clip" for e in b) and not (tx and all(re.fullmatch(r"- \d+ -", t) for t in tx))
    pageblocks = [[b for b in cont_walk(st, unescape) if real(b)] for st in psts]
    m = re.search(r"INFO  %s\.pdf: (\d+) page\(s\), (\d+) inset\(s\) not printed" % re.escape(stem), log)
    skipped = int(m.group(2)) if m else -1
    if top["kind"] == "text":
        insets = [x for k, x in top["items"] if k == "obj" and x["kind"] in ("lset", "cel", "page")]
        want = sum(c_skips(o) for o in insets)
        check(skipped == want, "%s: %d inset(s) not printed, the noprint children that are on a page (%d)" % (stem, want, skipped))
        blocks = [b for pb in pageblocks for b in pb]
        used = 0
        for n, o in enumerate(insets):
            label = "%s #%d (%s)" % (stem, n + 1, o["kind"])
            if o["kind"] == "lset":
                blk = blocks[used]
                used += 1
                texts = [e for e in blk if e[0] == "text"]
                root = [e for e in blk if e[0] == "clip"][0][1]
                check(abs(root[0] - 72) <= CT and abs(root[2] - 540) <= CT, "%s: it takes the whole 468 pt column" % label)
                n_, s, exp = cont_check_lset(label, o, blk, root, texts, check)
                if exp is not None:
                    cont_leaves(label, s, exp, root, blk, texts, check)
                    # words of children that are not text leaves in an lset child
                    for item in exp:
                        if item[0] == "leaf" and item[5]["child"] is not None and item[5]["child"]["kind"] in ("cel", "page", "lset"):
                            inner = c_unwrap(item[5]["child"]) if item[5]["child"]["kind"] not in ("lset", "page") else None
                            if item[5]["child"]["kind"] == "page":
                                pws = [w for p in c_page(item[5]["child"])[0] if p[1]["kind"] == "text" for w in cont_words(p[1])]
                                got = [e[1] for e in sorted([e for e in texts if e[1] in set(pws)], key=lambda e: (-round(e[3], 1), e[2]))]
                                check(got == pws, "%s leaf at %.0f,%.0f (a page stack): the words of all its pages are drawn once each, in order" % (label, item[1], item[2]))
                            if inner is not None and inner["kind"] == "text":
                                cb = c_abs(root, s, *item[6])
                                c_text_leaf("%s leaf at %.0f,%.0f (a %s)" % (label, item[1], item[2], item[5]["child"]["kind"]), {"child": inner, "valign": 0}, cb, s, texts, check)
                            elif item[5]["child"]["kind"] == "lset":
                                inl = cont_node(item[5]["child"])
                                for lf in c_leaves(inl):
                                    if lf["child"] is not None and lf["child"]["kind"] == "text":
                                        ws = cont_words(lf["child"])
                                        got = [e[1] for e in sorted([e for e in texts if e[1] in set(ws)], key=lambda e: (-round(e[3], 1), e[2]))]
                                        check(got == ws, "%s: the lset inside a cell draws its %d words once each, in order" % (label, len(ws)))
            elif o["kind"] == "page":
                pages, cur = c_page(o)
                blk = blocks[used]
                used += 1
                texts = [e for e in blk if e[0] == "text"]
                root = [e for e in blk if e[0] == "clip"][0][1]
                chs = [c_unwrap(p[1]) for p in pages]
                chs = [c for c in chs if c is not None]
                hs, known, allw = [], True, []
                for c in chs:
                    if c["kind"] == "text":
                        ws = cont_words(c)
                        allw += ws
                        hs.append(LINE * len({round(e[3], 1) for e in texts if e[1] in set(ws)}))
                    elif c["kind"] == "noprint":
                        hs.append(20)
                    elif c["kind"] == "image":
                        hs.append(64)
                    else:
                        known = False
                got = [e[1] for e in sorted([e for e in texts if e[1] in set(allw)], key=lambda e: (-round(e[3], 1), e[2]))]
                check(got == allw, "%s: the words of all %d pages are drawn once each, in order, one page below the next (%d words)" % (label, len(pages), len(allw)))
                if known:
                    check(abs((root[3] - root[1]) - sum(hs)) <= CT, "%s: the box is as tall as its pages together, %d points (%.1f)" % (label, sum(hs), root[3] - root[1]))
                nn = sum(1 for c in chs if c["kind"] == "noprint")
                ph = [e for e in blk if e[0] == "text" and e[1] == "A noprint inset could not be printed"]
                dashed = [e for e in blk if e[0] == "stroke" and e[3]]
                check(len(ph) == nn and len(dashed) == nn, "%s: one labelled placeholder for each of the %d pages that cannot print (%d, %d)" % (label, nn, len(ph), len(dashed)))
                ims = [e for e in blk if e[0] == "image"]
                check(len(ims) == sum(1 for c in chs if c["kind"] == "image"), "%s: an image for each image page (%d)" % (label, len(ims)))
            else:
                ch = c_unwrap(o)
                f = c_cel(o) if o["kind"] == "cel" else None
                if ch is None:
                    if o["kind"] == "cel" and f["mode"] == 1:
                        words = [w for k in okids(o) for w in cont_words(k)] if okids(o) and okids(o)[0]["kind"] == "text" else []
                        check(all(("(%s) Tj" % w) not in alltext for w in words), "%s: an invisible cel prints nothing, not its child's text" % label)
                    continue
                blk = blocks[used]
                used += 1
                texts = [e for e in blk if e[0] == "text"]
                root = [e for e in blk if e[0] == "clip"][0][1]
                size = None
                if f is not None and (f["desw"] > 0 or f["desh"] > 0) and ch["kind"] == "text":
                    w = min(f["desw"], 468) if f["desw"] > 0 else 468
                    if f["desh"] > 0:
                        size = (w, f["desh"])
                    else:
                        ws = set(cont_words(ch))
                        size = (w, LINE * len({round(e[3], 1) for e in texts if e[1] in ws}))
                elif ch["kind"] == "text":
                    ws = set(cont_words(ch))
                    size = (468, LINE * len({round(e[3], 1) for e in texts if e[1] in ws}))
                elif ch["kind"] == "image":
                    size = (64, 64)
                cont_child(label, ch, blk, root, texts, check, size)
                if o["kind"] == "page":
                    pages, cur = c_page(o)
                    for i, (nm, pc, star) in enumerate(pages):
                        if i != cur and pc["kind"] == "text":
                            check(all(("(%s) Tj" % w) not in alltext for w in cont_words(pc)), "%s: the page \"%s\" the screen does not show prints nothing" % (label, nm))
        check(used == len(blocks), "%s: nothing else is drawn by a container (%d of %d blocks used)" % (stem, used, len(blocks)))
    else:
        # a document that is only a container
        k = top["kind"]
        if k == "lset":
            n = cont_node(top)
            blks = [pb[0] for pb in pageblocks]
            texts1 = [e for e in blks[0] if e[0] == "text"]
            words_of = {}
            for e in texts1:
                words_of.setdefault(e[1], []).append(e)

            def meas(leaf):
                ws = cont_words(leaf["child"])
                ys = {round(e[3], 1) for w in ws for e in words_of.get(w, [])}
                if not ys:
                    raise Unknown()
                return int(LINE * len(ys))
            h = c_h(n, 468, meas)
            npages = (h + 647) // 648
            check(len(psts) == npages, "%s: %d page(s) for a box %d points tall (%d)" % (stem, npages, h, len(psts)))
            want = c_node_skips(n)
            check(skipped == want, "%s: %d inset(s) not printed (%d)" % (stem, want, skipped))
            seen = {}
            for pn, blk in enumerate(blks):
                bottom = 72 + 648 - h + pn * 648
                root = (72.0, float(bottom), 540.0, float(bottom + h))
                texts = [e for e in blk if e[0] == "text"]
                label = "%s page %d" % (stem, pn + 1)
                n_, s, exp = cont_check_lset(label, top, blk, root, texts, check)
                if exp is not None:
                    cont_leaves(label, s, exp, root, blk, texts, check) if npages == 1 else None
                for e in texts:
                    if c_visible(e):
                        seen[e[1]] = seen.get(e[1], 0) + 1
            for lf in c_leaves(n):
                if lf["child"] is not None and lf["child"]["kind"] == "text" and npages > 1:
                    ws = cont_words(lf["child"])
                    check(all(seen.get(w, 0) == 1 for w in ws), "%s: every one of the %d words of a text leaf is visible on exactly one page" % (stem, len(ws)))
        elif k == "page":
            pages, cur = c_page(top)
            chs = [c_unwrap(p[1]) for p in pages]
            check(len(psts) == len(chs), "%s: each of the %d pages starts a new sheet (%d sheets)" % (stem, len(chs), len(psts)))
            allw = [w for c in chs if c["kind"] == "text" for w in cont_words(c)]
            got = [t for t in re.findall(r"\((.*)\) Tj ET", alltext) if t in set(allw)]
            check(got == allw, "%s: the %d words of all the text pages are printed once each, in order (%d)" % (stem, len(allw), len(got)))
            nn = sum(1 for c in chs if c["kind"] == "noprint")
            check(skipped == nn, "%s: %d inset(s) not printed, one per page that cannot print (%d)" % (stem, nn, skipped))
            for i, c in enumerate(chs):
                if i >= len(pageblocks):
                    break
                if c["kind"] == "noprint":
                    check(any(e[0] == "text" and e[1] == "A noprint inset could not be printed" for b in pageblocks[i] for e in b), "%s: sheet %d holds the placeholder" % (stem, i + 1))
                elif c["kind"] == "image":
                    im = [e for b in pageblocks[i] for e in b if e[0] == "image"]
                    check(len(im) == 1 and c_near(im[0][1], (72, 656, 136, 720)), "%s: sheet %d has the 64 x 64 image at the top left of the margin box" % (stem, i + 1))
        else:
            ch = c_unwrap(top)
            if k == "page":
                pages, cur = c_page(top)
                for i, (nm, pc, star) in enumerate(pages):
                    if i != cur and pc["kind"] == "text":
                        check(all(("(%s) Tj" % w) not in alltext for w in cont_words(pc)), "%s: the page \"%s\" the screen does not show prints nothing" % (stem, nm))
            if ch["kind"] == "text":
                ws = cont_words(ch)
                got = [pdf for pdf in re.findall(r"\((.*)\) Tj ET", alltext) if pdf in set(ws)]
                check(got == ws, "%s: the %d words of the text it shows are printed once each, in order (%d)" % (stem, len(ws), len(got)))
                check(skipped == 0, "%s: no inset is skipped (%d)" % (stem, skipped))
            elif ch["kind"] == "image":
                blk = pageblocks[0][0]
                im = [e for e in blk if e[0] == "image"]
                check(len(im) == 1 and c_near(im[0][1], (72, 656, 136, 720)), "%s: the 64 x 64 image sits at the top left of the margin box" % stem)
                check(skipped == 0, "%s: no inset is skipped (%d)" % (stem, skipped))
            check(len(psts) == 1, "%s: one page (%d)" % (stem, len(psts)))
    rc, o1, e1 = gs(["-sDEVICE=txtwrite", "-sOutputFile=-", base + ".ps"])
    rc2, o2, e2 = gs(["-sDEVICE=txtwrite", "-sOutputFile=-", base + ".pdf"])
    sq = lambda b: re.sub(r"\s+", "", re.sub(r"A \S+ inset could not be printed", "", b.decode("utf-8", "replace")))
    check(sq(o1) == sq(o2), "%s: PostScript text equals PDF text" % stem)


def c_count_bars(n):
    if "a" not in n:
        return 0
    return (1 if not n["nobar"] and not n["noseam"] else 0) + c_count_bars(n["a"]) + c_count_bars(n["b"])


def c_leaves(n):
    if "a" in n:
        return c_leaves(n["a"]) + c_leaves(n["b"])
    return [n]


def cont_pages(path):
    """the content stream of each page of a PDF, in order, and all of them joined"""
    import zlib
    data = open(path, "rb").read()
    res = []
    for m in re.finditer(rb"stream\r?\n(.*?)\r?\nendstream", data, re.S):
        try:
            # a stream whose last compressed byte is a carriage return loses it to the pattern above
            t = zlib.decompressobj().decompress(m.group(1)).decode("latin-1")
        except zlib.error:
            continue
        if len(t) < 400000 and re.search(r"(?m)^BT |^q$", t):
            res.append(t)
    return res, "\n".join(res)


# ---------------------------------------------------------------- containers II
# layout, box and filler fixtures (gen-cont-all.py).  The checks read the datastream themselves:
# the layout's components and the order layout__Read leaves them in (each new component goes
# behind the others, except in front of one that would hide it), their rectangles as vLeft..vBottom
# give them, the box's one point frame and the child three points inside it, the filler's list of
# insets; then compare with the clips, fills and words the PDF drew, in drawing order.

C2KINDS = ("layout", "box", "filler")
C2_INSETS = ["Ask...", "box", "text", "raster", "table", "zip", "fad", "pshbttn", "clock", "timeoday", "link"]
C2_TEXTS = []		# the text events of the block being checked, for measuring text children
_COMP = re.compile(r"<(-?\d+),(-?\d+),(-?\d+),(-?\d+)(?:,([VF*]+))?>")


def c2_comps(o):
    """a layout's components in the order written: dicts l t w h flags child"""
    comps, pending = [], None
    for k, x in o["items"]:
        if k == "text":
            for m in _COMP.finditer(x):
                c = {"l": int(m.group(1)), "t": int(m.group(2)), "w": int(m.group(3)), "h": int(m.group(4)),
                     "flags": m.group(5), "child": None}
                comps.append(c)
                pending = c if m.group(5) else None
        elif k == "obj" and pending is not None:
            pending["child"] = x
            pending = None
    return comps


def _obscures(b, c):
    R = lambda q: q["l"] + q["w"]
    B = lambda q: q["t"] + q["h"]
    return ((b["l"] <= 0 or (c["l"] > 0 and b["l"] <= c["l"])) and (b["w"] <= 0 or (c["w"] > 0 and R(b) >= R(c)))
            and (b["t"] <= 0 or (c["t"] > 0 and b["t"] <= c["t"])) and (b["h"] <= 0 or (c["h"] > 0 and B(b) >= B(c))))


def c2_order(o):
    """the components front to back as layout__Read leaves them: CreateComponent puts each in front, Demote
    moves it behind every component, or just in front of the first (after the frontmost) that would hide it"""
    lst = []
    for c in c2_comps(o):
        if not lst:
            lst = [c]
            continue
        for i in range(len(lst)):
            nxt = lst[i + 1] if i + 1 < len(lst) else None
            if nxt is None or _obscures(nxt, c):
                lst.insert(i + 1, c)
                break
    return lst


def c2_natural(o):
    w = h = 100
    for c in c2_comps(o):
        if c["w"] > 0:
            w = max(w, c["l"] + c["w"])
        if c["h"] > 0:
            h = max(h, c["t"] + c["h"])
    return w, h


def c2_rect(c, W, H):
    return (max(c["l"], 0), max(c["t"], 0), W if c["w"] <= 0 else c["l"] + c["w"], H if c["h"] <= 0 else c["t"] + c["h"])


def c2_text_lines(o):
    ws = set(cont_words(o))
    ys = {round(e[3], 1) for e in C2_TEXTS if e[1] in ws}
    if not ys:
        raise Unknown()
    return len(ys)


def c2_size(o, width, height, pas):
    """the print size an object asks for, as its DesiredPrintSize computes it; pas is N (no set), W or H"""
    k = o["kind"] if o is not None else "emptyfiller"
    if k == "text":
        return width, int(LINE * c2_text_lines(o))
    if k == "image":
        return 64, 64
    if k == "layout":
        natw, nath = c2_natural(o)
        W = width if (pas == "W" and width > natw) else natw
        if W > width:
            dw, dh = width, -(-nath * width // W)
        else:
            dw, dh = W, nath
        if pas == "H" and height > 0:
            dh = height
        return dw, max(dh, 1)
    if k == "box":
        ch = c2_box_child(o)
        if ch is not None and ch["kind"] == "noprint":
            cw, chh = width - 6, 20
        else:
            cw, chh = c2_size(ch, width - 6, height - 6, pas)
        return max(min(cw + 6, width), 6), chh + 6
    if k in ("filler", "emptyfiller"):
        f = c_cel(o) if o is not None else {"desw": 0, "desh": 0, "child": None, "mode": 0, "app": 0}
        ch = f["child"]
        desw, desh = max(f["desw"], 0), max(f["desh"], 0)
        if ch is not None and ch["kind"] != "noprint" and desw == 0 and desh == 0:
            return c2_size(ch, width, height, pas)
        pw, ph = desw or width, desh or height
        if ch is not None and ch["kind"] != "noprint":
            dw, dh = c2_size(ch, pw, ph, "H" if desh else ("W" if desw else pas))
        elif ch is not None:
            dw, dh = width, 20
        else:
            dw, dh = 100, 100
        if desh:
            dh = desh
        if desw:
            dw = desw
        return min(dw, width), min(dh, height)
    raise Unknown()


def c2_box_child(o):
    kids = okids(o)
    return kids[0] if kids else None


def c2_skips(o):
    if o is None:
        return 0
    k = o["kind"]
    if k == "noprint":
        return 1
    if k == "layout":
        return sum(c2_skips(c["child"]) for c in c2_comps(o))
    if k == "box":
        return c2_skips(c2_box_child(o))
    if k == "filler":
        f = c_cel(o)
        return 0 if f["mode"] == 1 or f["app"] == 10 else c2_skips(f["child"])
    return c_skips(o)


def c2_black_lines(o):
    """the one point black lines an object draws itself: a box's four frame edges"""
    if o is None:
        return 0
    k = o["kind"]
    if k == "box":
        return 4 + c2_black_lines(c2_box_child(o))
    if k == "layout":
        return sum(c2_black_lines(c["child"]) for c in c2_comps(o))
    if k == "filler":
        return c2_black_lines(c_cel(o)["child"])
    return 0


def _find(blk, start, pred):
    for i in range(start, len(blk)):
        if pred(blk[i]):
            return i
    return -1


def _inside(e, r, tol=CT):
    """the event's ink is inside r: the clip in force is, or (a fill or stroke) its own outline is"""
    c = e[-1]
    if c is not None and c[0] >= r[0] - tol and c[1] >= r[1] - tol and c[2] <= r[2] + tol and c[3] <= r[3] + tol:
        return True
    if e[0] in ("fill", "stroke"):
        b = e[2]
        return b[0] >= r[0] - tol and b[1] >= r[1] - tol and b[2] <= r[2] + tol and b[3] <= r[3] + tol
    return False


class C2:
    """one block's checks; cur is the index in the block of the last event matched, which moves forward only"""
    def __init__(self, blk, check):
        self.blk = blk
        self.check = check
        self.texts = [e for e in blk if e[0] == "text"]

    def clip_at(self, start, bb):
        return _find(self.blk, start, lambda e: e[0] == "clip" and c_near(e[1], bb))

    def fill_at(self, start, bb, rgb):
        return _find(self.blk, start, lambda e: e[0] == "fill" and c_near(e[1], rgb, 0.005) and c_near(e[2], bb))

    def obj(self, label, o, bb, s, start):
        """o drawn in its logical box bb (page coordinates, s points to a unit), its events from start on;
        returns the index after which o's events were found"""
        k = o["kind"] if o is not None else "emptyfiller"
        if k == "layout":
            return self.layout(label, o, bb, s, start)
        if k == "box":
            return self.box(label, o, bb, s, start)
        return self.filler(label, o, bb, s, start)

    def child(self, label, ch, rect, s, start, fill):
        """a child printed in rect: a container child fills it when fill (a layout or box parent), else is drawn
        at its print size at the top left; returns the index of its first event"""
        x0, y0, x1, y1 = rect
        w, h = (x1 - x0) / s, (y1 - y0) / s
        k = ch["kind"] if ch is not None else "emptyfiller"
        if k == "text":
            c_text_leaf(label, {"child": ch, "valign": 0}, rect, s, self.texts, self.check)
            return start
        if k == "noprint":
            i = _find(self.blk, start, lambda e: e[0] == "text" and e[1] == "A noprint inset could not be printed")
            j = _find(self.blk, start, lambda e: e[0] == "stroke" and e[3])
            ok = i >= 0 and j >= 0 and x0 - 0.01 <= self.blk[i][2] <= x1 and y0 - 0.01 <= self.blk[i][3] <= y1 + 0.01
            ok = ok and self.blk[j][2][0] >= x0 - 1 and self.blk[j][2][2] <= x1 + 1 and self.blk[j][2][3] <= y1 + 1
            self.check(ok, "%s: the noprint child's labelled dashed placeholder is in its box, at most 20 points tall" % label)
            return start
        if k in C2KINDS or k == "emptyfiller":
            if fill:
                cb = rect
            else:
                dw, dh = c2_size(ch, int(round(w)), int(round(h)), "W")
                cb = (x0, y1 - dh * s, x0 + dw * s, y1)
            return self.obj(label, ch, cb, s, start)
        if k == "image":
            i = _find(self.blk, start, lambda e: e[0] == "image")
            self.check(i >= 0 and c_near(self.blk[i][1], (x0, y1 - 64 * s, x0 + 64 * s, y1)),
                       "%s: the 64 x 64 image sits at the top left of its box" % label)
            return start
        ink = [e for e in self.blk[start:] if e[0] in ("fill", "stroke", "image", "text") and _inside(e, rect)]
        self.check(len(ink) > 0, "%s: its %s is drawn inside its box (%d marks)" % (label, k, len(ink)))
        return start

    def layout(self, label, o, bb, s, start):
        x0, y0, x1, y1 = bb
        logw, logh = int(round((x1 - x0) / s)), int(round((y1 - y0) / s))
        natw, nath = c2_natural(o)
        s2, W, H = s, logw, logh
        if natw > logw:
            s2 = s * logw / float(natw)
            W = natw
            H = -(-logh * natw // logw)
        lb = (x0, y1 - H * s2, x0 + W * s2, y1)
        order = c2_order(o)
        if not order:
            later = [e for e in self.blk[start:] if e[0] != "clip" and _inside(e, bb)]
            self.check(not later, "%s: an empty layout draws nothing in its %d x %d box" % (label, logw, logh))
            return start
        i = self.clip_at(start, lb)
        self.check(i >= 0, "%s: the layout is %d x %d%s, at its box's top left" % (label, W, H, "" if s2 == s else ", scaled by %.3f" % (s2 / s)))
        if i < 0:
            return start
        if s2 != s:
            self.check(abs((x1 - x0) - W * s2) <= CT, "%s: scaled down to fit its %.0f point width exactly" % (label, x1 - x0))
        cur = i + 1
        rects = [c2_rect(c, W, H) for c in order]
        starts = []
        for k in range(len(order) - 1, -1, -1):
            c = order[k]
            l, t, r, b = rects[k]
            if r <= l or b <= t:
                continue
            pr = (x0 + l * s2, y1 - b * s2, x0 + r * s2, y1 - t * s2)
            name = "%s component <%d,%d,%d,%d> %s" % (label, c["l"], c["t"], c["w"], c["h"], c["child"]["kind"] if c["child"] else "(none)")
            behind = any(rr[0] < r and l < rr[2] and rr[1] < b and t < rr[3] and rr[2] > rr[0] and rr[3] > rr[1] for rr in rects[k + 1:])
            first = None
            if c["child"] is None:
                j = self.fill_at(cur, pr, (0.0, 0.0, 0.0))
                self.check(j >= 0, "%s: the empty component is the black rectangle the screen fills" % name)
                if j >= 0:
                    starts.append((j, pr))
                    cur = j + 1
                continue
            if behind:
                j = self.fill_at(cur, pr, (1.0, 1.0, 1.0))
                self.check(j >= 0, "%s: blanked white over what lies behind it, before it is drawn" % name)
                if j >= 0:
                    first = j
                    cur = j + 1
            if c["child"]["kind"] == "noprint":
                # the labelled placeholder: its dashed outline, then its own clip, at the top of the rectangle
                ph = (pr[0], pr[3] - min(b - t, 20) * s2, pr[2], pr[3])
                j = _find(self.blk, cur, lambda e: e[0] == "stroke" and e[3] and _inside(e, ph))
                jc = self.clip_at(j, ph) if j >= 0 else -1
                self.check(jc >= 0, "%s: its placeholder is at the top of its rectangle, %d points tall, back to front" % (name, min(b - t, 20)))
                if jc < 0:
                    continue
                starts.append((first if first is not None else j, pr, j))
                cur = jc + 1
                self.child(name, c["child"], pr, s2, j, True)
                continue
            j = self.clip_at(cur, pr)
            self.check(j >= 0, "%s: drawn in its rectangle %s, back to front" % (name, tuple(round(v, 1) for v in pr)))
            if j < 0:
                continue
            starts.append((first if first is not None else j, pr, j))
            cur = j + 1
            self.child(name, c["child"], pr, s2, j, True)
        # every child's ink lies inside its own rectangle
        for n, st in enumerate(starts):
            if len(st) < 3:
                continue
            end = starts[n + 1][0] if n + 1 < len(starts) else len(self.blk)
            bad = [e for e in self.blk[st[2]:end] if e[0] in ("fill", "stroke", "image", "text", "clip") and not _inside(e, st[1])]
            self.check(not bad, "%s: child %d's ink lies inside its own rectangle (%d marks outside)" % (label, n + 1, len(bad)))
        return cur

    def box(self, label, o, bb, s, start):
        x0, y0, x1, y1 = bb
        frame = [(x0, y1 - s, x1, y1), (x0, y0, x1, y0 + s), (x0, y0, x0 + s, y1), (x1 - s, y0, x1, y1)]
        idx = [self.fill_at(start, f, (0.0, 0.0, 0.0)) for f in frame]
        self.check(all(i >= 0 for i in idx), "%s: the box's one point black frame is on the edges of its %.0f x %.0f box" % (label, (x1 - x0) / s, (y1 - y0) / s))
        cur = max(idx) + 1 if all(i >= 0 for i in idx) else start
        inner = (x0 + 3 * s, y0 + 3 * s, x1 - 3 * s, y1 - 3 * s)
        j = self.clip_at(cur, inner)
        self.check(j >= 0, "%s: the child is printed three points inside the frame" % label)
        if j < 0:
            return cur
        ch = c2_box_child(o)
        # (a placeholder strokes its outline before it clips, so the child's events start at cur)
        self.child(label + " (child)", ch, inner, s, cur, True)
        bad = [e for e in self.blk[j:] if e[0] in ("fill", "stroke", "image", "text") and _inside(e, bb) and not _inside(e, inner)]
        self.check(not bad, "%s: nothing but the frame is drawn between the frame and the child's box (%d marks)" % (label, len(bad)))
        return j + 1

    def filler(self, label, o, bb, s, start):
        x0, y0, x1, y1 = bb
        f = c_cel(o) if o is not None else {"child": None, "mode": 0, "app": 0, "desw": 0, "desh": 0}
        ch = f["child"]
        if ch is not None:
            j = self.clip_at(start, bb)
            self.check(j >= 0, "%s: the filler prints its child as a cel does, in its box" % label)
            if j >= 0:
                self.child(label + " (child)", ch, bb, s, j, False)
            return j + 1 if j >= 0 else start
        j = self.clip_at(start, bb)
        self.check(j >= 0, "%s: the empty filler's list is cut at its %.0f x %.0f box" % (label, (x1 - x0) / s, (y1 - y0) / s))
        if j < 0:
            return start
        H = (y1 - y0) / s
        want = [("Select an inset", 5, 5 + 12)]
        for i, name in enumerate(C2_INSETS):
            top = 10 + (i + 1) * 14
            if top >= H:
                break
            want.append((name, 10, top + 12))
        got = [e for e in self.blk[j:] if e[0] == "text" and e[1] in set(n for n, a, b in want)][:len(want)]
        ok = len(got) == len(want) and all(g[1] == w[0] and abs(g[2] - (x0 + w[1] * s)) <= CT and abs(g[3] - (y1 - w[2] * s)) <= CT
                                           for g, w in zip(got, want))
        self.check(ok, "%s: \"Select an inset\" and the %d inset names whose lines start inside the box, 14 points apart, as the screen lists them" % (label, len(want) - 1))
        shown = [g[1] for g in got if c_visible(g)]
        keep = [w[0] for w in want if y1 - w[2] * s >= y0 - 0.01]
        self.check(shown == keep, "%s: the box's bottom edge cuts the list after %d lines (%d shown)" % (label, len(keep), len(shown)))
        return j + 1


def cont2_layout(stem, base, fix, psts, alltext, log, check, gs, unescape):
    """check one layout/box/filler fixture (see cont_layout for the arguments)"""
    tree = cont_parse(open(fix, encoding="latin-1").read())
    top = okids(tree)[0]

    def real(b):
        tx = [e[1] for e in b if e[0] == "text"]
        return any(e[0] == "clip" for e in b) and not (tx and all(re.fullmatch(r"- \d+ -", t) for t in tx))
    pageblocks = [[b for b in cont_walk(st, unescape) if real(b)] for st in psts]
    m = re.search(r"INFO  %s\.pdf: (\d+) page\(s\), (\d+) inset\(s\) not printed" % re.escape(stem), log)
    skipped = int(m.group(2)) if m else -1
    if top["kind"] == "text":
        insets = [x for k, x in top["items"] if k == "obj"]
        want = sum(c2_skips(o) if o["kind"] in C2KINDS else c_skips(o) for o in insets)
        check(skipped == want, "%s: %d inset(s) not printed, the noprint children (%d)" % (stem, want, skipped))
        blocks = [b for pb in pageblocks for b in pb]
        check(len(blocks) == len(insets), "%s: one block of drawing per container (%d of %d)" % (stem, len(blocks), len(insets)))
        for n, (o, blk) in enumerate(zip(insets, blocks)):
            label = "%s #%d (%s)" % (stem, n + 1, o["kind"])
            C2_TEXTS[:] = [e for e in blk if e[0] == "text"]
            root = [e for e in blk if e[0] == "clip"][0][1]
            c = C2(blk, check)
            if o["kind"] == "lset":
                n_, s, exp = cont_check_lset(label, o, blk, root, c.texts, check)
                if exp is None:
                    continue
                cont_leaves(label, s, exp, root, blk, c.texts, check)
                for item in exp:
                    if item[0] == "leaf" and item[5]["child"] is not None and item[5]["child"]["kind"] in C2KINDS:
                        cb = c_abs(root, s, *item[6])
                        c.child("%s leaf at %.0f,%.0f" % (label, item[1], item[2]), item[5]["child"], cb, s, 0, False)
                continue
            try:
                dw, dh = c2_size(o, 468, 792, "N")
                check(c_near((root[2] - root[0], root[3] - root[1]), (dw, dh)), "%s: the box the text gives it is %d x %d, its print size (%.1f x %.1f)" % (label, dw, dh, root[2] - root[0], root[3] - root[1]))
            except Unknown:
                check(True, "%s: its size is its child's own business" % label)
            c.obj(label, o, root, 1.0, 0)
            for t in c2_texts(o):
                c2_words_once(label, t, c.texts, check)
    else:
        k = top["kind"]
        check(len(psts) == 1, "%s: one page (%d)" % (stem, len(psts)))
        blk = pageblocks[0][0]
        C2_TEXTS[:] = [e for e in blk if e[0] == "text"]
        c = C2(blk, check)
        if k == "filler" and c_cel(top)["child"] is None:
            bb = (72.0, 72.0, 540.0, 720.0)
            label = "%s (only an empty filler)" % stem
            c.filler(label, top, bb, 1.0, 0)
            names = [e[1] for e in c.texts]
            check(names == ["Select an inset"] + C2_INSETS, "%s: the window's whole list, in the margin box" % label)
        else:
            dw, dh = c2_size(top, 468, 648, "N")
            bb = (72.0, 720.0 - dh, 72.0 + dw, 720.0)
            c.obj("%s (only a %s)" % (stem, k), top, bb, 1.0, 0)
            for t in c2_texts(top):
                c2_words_once(stem, t, c.texts, check)
        want = c2_skips(top)
        check(skipped == want, "%s: %d inset(s) not printed (%d)" % (stem, want, skipped))
    rc, o1, e1 = gs(["-sDEVICE=txtwrite", "-sOutputFile=-", base + ".ps"])
    rc2, o2, e2 = gs(["-sDEVICE=txtwrite", "-sOutputFile=-", base + ".pdf"])
    sq = lambda b: re.sub(r"\s+", "", re.sub(r"A \S+ inset could not be printed", "", b.decode("utf-8", "replace")))
    check(sq(o1) == sq(o2), "%s: PostScript text equals PDF text" % stem)


def c2_words_once(label, t, texts, check):
    """a text child's words are drawn once each: all of them, or the first k where its box cuts it off"""
    ws = cont_words(t)
    seq = [e[1] for e in sorted([e for e in texts if e[1] in set(ws)], key=lambda e: (-round(e[3], 1), e[2]))]
    k = len(seq)
    check(k > 0 and seq == ws[:k],
          "%s: the text child %s... draws its words once each, in order, %s (%d of %d)" % (label, ws[0], "all of them" if k == len(ws) else "the first ones, its box cuts the rest", k, len(ws)))


def c2_texts(o):
    """the text objects inside o, at any depth below layouts, boxes, fillers and lsets"""
    out = []
    for k, x in o["items"]:
        if k == "obj":
            if x["kind"] == "text":
                out.append(x)
            elif x["kind"] in C2KINDS or x["kind"] in ("lset", "cel"):
                out += c2_texts(x)
    return out
