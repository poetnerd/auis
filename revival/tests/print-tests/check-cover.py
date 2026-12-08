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
