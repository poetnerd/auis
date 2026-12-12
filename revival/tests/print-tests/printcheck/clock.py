"""Clock insets."""
import math, os, re, time
from .blocks import page_gray, pdf_blocks, side_ink, texts
from .core import (HERE, afm_extents, check, gs, page_streams, pdf_fonts, pdf_string, register, register_run, squeeze,
    strip_extras)


CLOCKSTEMS = {"inset-clock","clock-doc", "inset-clock-all", "clock-long"}

def clock_repeat(outdir):
    for stem in ("inset-clock-all", "clock-long", "clock-doc"):
        for ext in ("pdf", "ps"):
            a = open(os.path.join(outdir, stem + "." + ext), "rb").read()
            b = open(os.path.join(outdir, "repeat", stem + "." + ext), "rb").read()
            check(a == b, "clock-repeat: %s.%s is byte for byte the same on a second run with SOURCE_DATE_EPOCH set" % (stem, ext))

def clock_later(outdir):
    """clock-doc printed an hour later (SOURCE_DATE_EPOCH + 3600): the hands show that time"""
    import importlib.machinery, importlib.util
    here = HERE
    path = os.path.join(outdir, "repeat-later", "clock-doc.pdf")
    a = open(os.path.join(outdir, "clock-doc.pdf"), "rb").read()
    b = open(path, "rb").read()
    check(a != b, "clock-later: the PDF changes when the printing time does")
    default = ("default", (60, 80, -20), (4, 2, 1), (5, 12, 60), (1, 2), (0, "Andy"), ["12", "3", "6", "9"])
    fonts = pdf_fonts(path)
    def afm_widths(name, s):
        m = afm_extents(name)
        return sum(m.get(ord(c), (0, 0, 500))[2] for c in s)
    blocks, top = pdf_blocks(page_streams(path)[0], pdf_string)
    check(len(blocks) == 1, "clock-later: one clock")
    clock_block_check("clock-later", blocks[0], default, clock_hands(1700003600), False, check, fonts, afm_widths)

CLOCK_FONTS = {("andy", 0): "Times-Roman", ("andy", 1): "Times-Bold", ("andy", 2): "Times-Italic",
               ("andysans", 0): "Helvetica", ("andysans", 1): "Helvetica-Bold", ("andysans", 2): "Helvetica-Oblique",
               ("andytype", 0): "Courier", ("andytype", 1): "Courier-Bold", ("andytype", 2): "Courier-Oblique"}

def clock_hands(epoch):
    """the hour, minute and second hand positions the clock object gives the screen (TZ=UTC)"""
    t = time.gmtime(epoch)
    return (t.tm_hour % 12 + (t.tm_min // 12) / 5.0, t.tm_min + (t.tm_sec // 12) / 5.0, float(t.tm_sec))

def load_clock_variants():
    import importlib.machinery, importlib.util
    here = HERE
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

def clock_inset_layout(stem, base, pages):
    ps = page_streams(base + ".pdf")
    g = load_clock_variants()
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
    clips, clockpage = clock_layout(stem, base + ".pdf", log, check, gs, ps, pdf_string, fonts, afm_widths, specs, 1700000000, pages_n,
                                       shrunk=(2,) if stem == "inset-clock" else (), spanpages=pages)
    if stem == "inset-clock-all":
        # each clock follows its caption ("name:") on the line: as on the screen it is offered the rest of
        # the line, from the caption and its blank (3 pt in Times 12) to the right margin, and its face is
        # centred in that
        caps = [(x1, y) for p in pages for x0, x1, y, size, t in p if t.endswith(":")]
        off = [i for i, c in enumerate(clips) if i >= len(caps) or abs((c[0] + c[2]) / 2 - (caps[i][0] + 3.0 + 540.0) / 2) > 1.5]
        check(len(caps) == len(clips) and not off, "%s: each face is centred in the rest of its caption's line (off-centre: %s)" % (stem, off))
    elif stem != "clock-doc":
        # the text layer offers a clock the whole column, and the face is centred in it (in a table cell, in the cell)
        off = [i for i, c in enumerate(clips) if abs((c[0] + c[2]) / 2 - 306.0) > 1.0]
        # (inset-clock: the mid-line clock follows a word on its line, so its box starts after the word; the cell one is in its cell)
        check(off == ([1, 2] if stem == "inset-clock" else []), "%s: each face is centred in the column (off-centre: %s)" % (stem, off))
    rc, out, err = gs(["-sDEVICE=txtwrite", "-sOutputFile=-", base + ".ps"])
    rc2, out2, err2 = gs(["-sDEVICE=txtwrite", "-sOutputFile=-", base + ".pdf"])
    check(squeeze(strip_extras(out.decode("utf-8", "replace"))) == squeeze(strip_extras(out2.decode("utf-8", "replace"))), "%s: PostScript text equals PDF text" % stem)
    if stem in ("clock-long", "clock-doc"):
        clock_ink(stem, base + ".pdf", gs, clips, check, whole_page=(stem == "clock-doc"))
    if stem == "inset-clock":
        alltxt = squeeze("".join(s[4] for pg in pages for s in pg))
        sp0 = pages[0]
        after = [s for s in sp0 if s[4].strip() == "more"]
        check(len(after) == 1 and len(clips) == 3 and 792.0 - after[0][2] + after[0][3] <= clips[1][1] + 0.5, "inset-clock: the text after the mid-line clock starts below it")
        check(clips[0][1] > clips[1][3] - 0.5 or clips[0][1] > clips[1][1], "inset-clock: the clocks come in document order down the page")
        check("Beforetheclock." in alltxt and "Theendoftheclocks." in alltxt and "andtextafterthetable." in alltxt, "inset-clock: the surrounding text is present")

register(CLOCKSTEMS, layout=clock_inset_layout, noracle=True, inset=True)
register_run("clock-repeat", clock_repeat)
register_run("clock-later", clock_later)
