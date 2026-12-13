"""HTML mail printed as the messages renderer builds it: the html-synth
fixtures rendered by htmlatk.c into a text in memory and printed
(htmlatktest.test print), so the lset options that exist only in memory
(radius, borderwidth, bordercolor) reach the print code.

Every html-synth fixture only has to print validly.  The rounded-borders
fixture is checked for real: border ink in each box's border colour
along all four edges, corner curves (path c operators) where the radius
is above 0 and none where it is 0, the background inside the rounded
shape and none in the corner cut-outs, and each box's text inside it.
html-repeat checks that a second run gives the same bytes."""
import glob, os, re

from .core import HERE, check, gs, lines_of, page_streams, register, register_run

SYNTH = os.path.join(os.path.dirname(HERE), "html-synth")
HTML_STEMS = sorted("html-" + os.path.basename(p)[:-5] for p in glob.glob(os.path.join(SYNTH, "*.html")))
ROUND = "html-r10-rounded-borders"

DPI = 144	# two pixels a point
PX = DPI / 72.0

# name: (border colour, background, radius, border width, texts inside)
BOXES = {
    "red":    ((204, 0, 0), (255, 238, 204), 8, 2, ["Rounded red border on cream"]),
    "blue":   ((0, 0, 204), None, 16, 4, ["Large radius blue border"]),
    "greenbg": (None, (204, 255, 204), 6, 0, ["Rounded green no border"]),
    "square": ((0, 128, 0), None, 0, 3, ["Square green border"]),
    "grey":   ((85, 85, 85), None, 3, 1, ["Thin grey border small radius"]),
    "outer":  ((128, 0, 128), None, 12, 2, ["Outer rounded cell"]),
    "inner":  ((255, 128, 0), (255, 255, 153), 6, 1, ["Inner rounded cell"]),
    "table":  ((0, 128, 128), None, 10, 2, ["Rounded table, first row", "Rounded table, second row"]),
}


def raster(pdf):
    """the page at DPI as (w, h, rgb bytes)"""
    out = pdf[:-4] + "-round.ppm"
    gs(["-sDEVICE=ppmraw", "-r%d" % DPI, "-sOutputFile=" + out, pdf])
    data = open(out, "rb").read()
    m = re.match(rb"P6\s+(?:#[^\n]*\n\s*)*(\d+)\s+(\d+)\s+255\s", data)
    return int(m.group(1)), int(m.group(2)), data[m.end():]


def bbox_of(img, rgb):
    w, h, px = img
    key = bytes(rgb)
    xs, ys = [], []
    for y in range(h):
        row = px[y * w * 3:(y + 1) * w * 3]
        i = row.find(key)
        while i >= 0:
            if i % 3 == 0:
                xs.append(i // 3)
                ys.append(y)
            i = row.find(key, i + 1)
    if not xs:
        return None
    return min(xs), min(ys), max(xs), max(ys)


def pixel(img, x, y):
    w, h, px = img
    return tuple(px[(y * w + x) * 3:(y * w + x) * 3 + 3])


def fills(stream):
    """every fill and clip path: dicts with op ('f' or 'W n'), color,
    sub (subpaths), c (curves), re (rectangles)"""
    res = []
    cur = {"sub": 0, "c": 0, "re": 0}
    color = (0.0, 0.0, 0.0)
    for ln in stream.split("\n"):
        f = ln.split()
        if not f:
            continue
        op = f[-1]
        if op == "m" and len(f) == 3:
            cur["sub"] += 1
        elif op == "c" and len(f) == 7:
            cur["c"] += 1
        elif op == "re" and len(f) == 5:
            cur["re"] += 1
            cur["sub"] += 1
        elif op == "rg" and len(f) == 4:
            color = tuple(round(float(v) * 255) for v in f[:3])
        elif ln == "f" or ln == "W n":
            d = dict(cur)
            d["op"] = ln
            d["color"] = color
            res.append(d)
            cur = {"sub": 0, "c": 0, "re": 0}
        elif ln.endswith(" re W n") or op in ("S", "n", "B"):
            cur = {"sub": 0, "c": 0, "re": 0}
    return res


def round_layout(stem, base, pages):
    st = page_streams(base + ".pdf")
    check(len(st) == 1 and len(pages) == 1, "%s: one page" % stem)
    ops = fills(st[0])
    for name, (bc, bg, rad, bw, texts) in BOXES.items():
        if bc is not None:
            mine = [o for o in ops if o["op"] == "f" and o["color"] == bc]
            if rad > 0:
                check(any(o["sub"] == 2 and o["c"] == 8 for o in mine),
                      "%s: %s border is one ring of two rounded edges (8 curves)" % (stem, name))
            else:
                check(mine and all(o["c"] == 0 for o in mine),
                      "%s: %s border (radius 0) has no curves" % (stem, name))
        if bg is not None:
            mine = [o for o in ops if o["op"] == "f" and o["color"] == bg]
            check(len(mine) == 1 and mine[0]["sub"] == 1 and mine[0]["c"] == 4,
                  "%s: %s background is one rounded shape (4 curves)" % (stem, name))
    nclip = sum(1 for o in ops if o["op"] == "W n" and o["c"] == 4)
    nround = sum(1 for b in BOXES.values() if b[2] > 0)
    check(nclip == nround, "%s: each rounded box clips its child to its rounded shape (%d of %d)" % (stem, nclip, nround))
    ps = open(base + ".ps", encoding="latin-1").read()
    check("clip newpath" in ps and "curveto" in ps, "%s: the PostScript clips and curves too" % stem)

    img = raster(base + ".pdf")
    lines = lines_of(pages[0])
    boxes = {}
    for name, (bc, bg, rad, bw, texts) in BOXES.items():
        bb = bbox_of(img, bc if bc is not None else bg)
        check(bb is not None, "%s: %s box is on the page" % (stem, name))
        if bb is None:
            continue
        boxes[name] = bb
        x0, y0, x1, y1 = bb
        mx, my = (x0 + x1) // 2, (y0 + y1) // 2
        edge = bc if bc is not None else bg
        check(all(pixel(img, x, y) == edge for x, y in ((mx, y0), (mx, y1), (x0, my), (x1, my))),
              "%s: %s ink along all four edges" % (stem, name))
        if bc is not None:
            n = int(bw * PX)
            check(all(pixel(img, x, y) == bc for x, y in ((mx, y0 + n - 1), (mx, y1 - n + 1), (x0 + n - 1, my), (x1 - n + 1, my))),
                  "%s: %s border is %dpt wide" % (stem, name, bw))
        corners = [(x0, y0), (x1, y0), (x0, y1), (x1, y1)]
        if rad > 0:
            cut = [(x + dx * sx, y + dy * sy) for (x, y), (sx, sy) in zip(corners, ((1, 1), (-1, 1), (1, -1), (-1, -1)))
                   for dx, dy in ((0, 0), (1, 0), (0, 1)) if rad >= 6 or (dx, dy) == (0, 0)]
            bad = [p for p in cut if pixel(img, *p) in (bc, bg)]
            check(not bad, "%s: %s corners are cut out, no border or background ink there (%s)" % (stem, name, bad[:2]))
        else:
            check(all(pixel(img, *p) == bc for p in corners), "%s: %s corners are square" % (stem, name))
        if bg is not None and bc is not None:
            ib = bbox_of(img, bg)
            check(ib is not None and x0 < ib[0] and y0 < ib[1] and ib[2] < x1 and ib[3] < y1,
                  "%s: %s background lies inside its border" % (stem, name))
        for t in texts:
            hit = [l for l in lines if l[3] == t]
            check(len(hit) == 1, "%s: text %r printed once" % (stem, t))
            if len(hit) != 1:
                continue
            y, tx0, tx1, _ = hit[0]
            inset = bw * PX
            ok = (x0 + inset < tx0 * PX and tx1 * PX < x1 - inset and
                  y0 + inset < (y - 9) * PX and (y + 3) * PX < y1 - inset)
            check(ok, "%s: text %r inside the %s box" % (stem, t, name))
    if "outer" in boxes and "inner" in boxes:
        o, i = boxes["outer"], boxes["inner"]
        check(o[0] < i[0] and o[1] < i[1] and i[2] < o[2] and i[3] < o[3], "%s: the inner rounded box is inside the outer one" % stem)


def html_repeat(outdir):
    for stem in HTML_STEMS:
        for ext in ("pdf", "ps"):
            a = open(os.path.join(outdir, stem + "." + ext), "rb").read()
            b = open(os.path.join(outdir, "repeat", stem + "." + ext), "rb").read()
            check(a == b, "html-repeat: %s.%s is byte for byte the same on a second run" % (stem, ext))


register([s for s in HTML_STEMS if s != ROUND], sweep=True)
register([ROUND], layout=round_layout, noracle=True)
register_run("html-repeat", html_repeat)
