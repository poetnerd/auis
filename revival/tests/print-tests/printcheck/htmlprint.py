"""HTML mail printed as the messages renderer builds it: the html-synth
fixtures rendered by htmlatk.c into a text in memory and printed
(htmlatktest.test print), so the lset options that exist only in memory
(radius, borderwidth, bordercolor) reach the print code.

Every html-synth fixture only has to print validly.  The rounded-borders
fixture is checked for real: border ink in each box's border colour
along all four edges, corner curves (path c operators) where the radius
is above 0 and none where it is 0, the background inside the rounded
shape and none in the corner cut-outs, and each box's text inside it.
The tables with a pixel width (r11, s02, s10, s12) print with no inset
skipped, their text present and all ink inside the column; r11's 900px
table is scaled to the column and its 300px table is not.  r12's
shrink-to-fit buttons and labels hug their labels at their alignment,
and its stacked rows touch.  r13/r14's gray newsletter frame shows on all
four sides of its white content, r14's sliced across two pages.  r15 and
bookrack.html (a scrubbed newsletter) show the gray of their side-column
frame above and below the content as thick as the screen paints it, and
their side columns, on the first and last page.
html-repeat checks that a second run gives the same bytes."""
import glob, os, re

from .core import HERE, check, gs, lines_of, margin_ink, page_streams, register, register_run, squeeze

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


# Tables with a pixel width, which the renderer wraps in a horizontally
# scrollable inset (lsetscrollview).  On paper they print with no border
# or bar, scaled down whole to the column when wider than it.
COLUMN = (72.0, 540.0)	# the text column of a letter page, in points
WIDE = "html-r11-wide-pixel-tables"
WIDE_CELLS = {
    "pink":   ((255, 204, 204), "Wide table, first column"),
    "green":  ((204, 255, 204), "Wide table, second column"),
    "blue":   ((204, 204, 255), "Wide table, third column"),
    "yellow": ((255, 255, 204), "Narrow table, one column"),
}
# stem: texts of its scrolled tables that must print
SCROLLED = {
    "html-s02-large-heavy-tables-font": ["This Week in Galleries", "Gallery 1", "10 Example Street, Springfield",
                                         "Gallery 370", "379 Example Street, Springfield"],
    "html-s10-no-doctype-border0-alt": ["Dear reader,", "Thank you for contacting us about audio playback",
                                        "Reader Support"],
    "html-s12-colspan-tracking-pixels": ["New post: Plain words", "The committee met on Tuesday",
                                         "Tickets for the autumn series"],
}


def none_skipped(stem, base):
    log = open(os.path.join(os.path.dirname(base), "driver.log"), encoding="latin-1").read()
    for ext in ("pdf", "ps"):
        m = re.search(re.escape(stem + "." + ext) + r": (\d+) page\(s\), (\d+) inset\(s\) not printed", log)
        check(m is not None and m.group(2) == "0", "%s.%s: every inset printed (0 skipped)" % (stem, ext))


def ink_in_column(stem, base, pages):
    bad = margin_ink(base, len(pages))
    check(not any(bad), "%s: no ink outside the text column on any page (%s)" % (stem, bad))
    x1 = max((s[1] for p in pages for s in p), default=0)
    check(x1 <= COLUMN[1] + 0.5, "%s: all text ends inside the column (right edge %.1f)" % (stem, x1))


def scrolled_layout(stem, base, pages):
    none_skipped(stem, base)
    alltext = squeeze("".join(l[3] for p in pages for l in lines_of(p)))
    for t in SCROLLED[stem]:
        check(squeeze(t) in alltext, "%s: table text %r is printed" % (stem, t))
    ink_in_column(stem, base, pages)


def line_with(pages, text):
    """the line holding text and the sizes of its spans"""
    for p in pages:
        for l in lines_of(p):
            if squeeze(text) in squeeze(l[3]):
                return l, [s[3] for s in p if round(s[2], 1) == l[0]]
    return None, []


def wide_layout(stem, base, pages):
    check(len(pages) == 1, "%s: one page" % stem)
    none_skipped(stem, base)
    ink_in_column(stem, base, pages)
    img = raster(base + ".pdf")
    box = {}
    for name, (rgb, text) in WIDE_CELLS.items():
        bb = bbox_of(img, rgb)
        check(bb is not None, "%s: %s cell is on the page" % (stem, name))
        if bb is not None:
            box[name] = tuple(v / PX for v in bb)	# points
    s = (COLUMN[1] - COLUMN[0]) / 900.0
    if all(n in box for n in ("pink", "green", "blue")):
        left, right = box["pink"][0], box["blue"][2]
        check(abs(left - COLUMN[0]) <= 1 and abs(right - COLUMN[1]) <= 1,
              "%s: the 900px table is scaled to the column (%.1f to %.1f)" % (stem, left, right))
        for n in ("pink", "green", "blue"):
            w = box[n][2] - box[n][0]
            # the renderer splits columns by whole percents: 1% of 900px
            check(abs(w - 300 * s) <= 9 * s + 1, "%s: %s cell is 300px scaled (%.1f, want %.1f)" % (stem, n, w, 300 * s))
    if "yellow" in box:
        x0, x1 = box["yellow"][0], box["yellow"][2]
        check(abs(x0 - COLUMN[0]) <= 1 and abs(x1 - x0 - 300) <= 1.5,
              "%s: the 300px table prints at its own width, unscaled (%.1f wide)" % (stem, x1 - x0))
    for name, (rgb, text) in WIDE_CELLS.items():
        if name not in box:
            continue
        x0, y0, x1, y1 = box[name]
        mine = [sp for sp in pages[0] if y0 < sp[2] < y1 and x0 <= sp[0] and sp[1] <= x1 + 0.5]
        check(squeeze("".join(sp[4] for sp in mine)) == squeeze(text),
              "%s: %r is printed inside its cell" % (stem, text))
        want = 12.0 * (s if name != "yellow" else 1.0)
        sizes = [sp[3] for sp in mine]
        check(sizes and all(abs(z - want) < 0.05 for z in sizes),
              "%s: %r is %.2fpt (%s)" % (stem, text, want, sorted(set(sizes))))
    for t in ("Before the wide table.", "Between the tables.", "After the narrow table."):
        l, sizes = line_with(pages, t)
        check(l is not None and sizes and all(abs(z - 12.0) < 0.05 for z in sizes),
              "%s: paragraph %r prints at 12pt" % (stem, t))



# Shrink-to-fit boxes (lset.ch's shrinkwidth): each background hugs its
# label, label width plus 12pt of padding a side, and sits where its
# alignment puts it in the column.  The two stacked rows (toporigin) touch.
SHRINK = "html-r12-shrink-buttons"
# name: (background, label, side); the labels' backgrounds lie inside a 1pt border
SHRINK_BOXES = {
    "go":      ((255, 204, 204), "Go", "left"),
    "track":   ((204, 255, 204), "Track your package", "left"),
    "read":    ((204, 204, 255), "Read the whole newsletter in your browser", "left"),
    "leftlab": ((255, 255, 153), "Left label", "left1"),
    "centre":  ((153, 255, 255), "Centred label, a little longer", "center"),
    "right":   ((255, 153, 255), "Right", "right1"),
}
SHRINK_ROWS = [((255, 204, 153), "First row"), ((153, 204, 255), "Second row")]


def box_pt(img, rgb):
    """the bounding box of a colour, in points (right and bottom edges exclusive)"""
    bb = bbox_of(img, rgb)
    return None if bb is None else (bb[0] / PX, bb[1] / PX, (bb[2] + 1) / PX, (bb[3] + 1) / PX)


def shrink_layout(stem, base, pages):
    check(len(pages) == 1, "%s: one page" % stem)
    none_skipped(stem, base)
    img = raster(base + ".pdf")
    lines = lines_of(pages[0])
    for name, (rgb, text, side) in SHRINK_BOXES.items():
        b = box_pt(img, rgb)
        hit = [l for l in lines if l[3] == text]
        check(b is not None, "%s: %s box is on the page" % (stem, name))
        check(len(hit) == 1, "%s: label %r printed once, on one line" % (stem, text))
        if b is None or len(hit) != 1:
            continue
        y, tx0, tx1, _ = hit[0]
        x0, y0, x1, y1 = b
        want = tx1 - tx0 + 24
        check(abs((x1 - x0) - want) <= 2,
              "%s: %s background hugs its label (%.1f wide, label %.1f + 24)" % (stem, name, x1 - x0, tx1 - tx0))
        edge = 1.0 if side.endswith("1") else 0.0
        if side.startswith("left"):
            ok, where = abs(x0 - (COLUMN[0] + edge)) <= 1, x0
        elif side.startswith("right"):
            ok, where = abs(x1 - (COLUMN[1] - edge)) <= 1, x1
        else:
            where = (x0 + x1) / 2
            ok = abs(where - (COLUMN[0] + COLUMN[1]) / 2) <= 1
        check(ok, "%s: %s box sits at the %s (%.1f)" % (stem, name, side.rstrip("1"), where))
        check(x0 < tx0 and tx1 < x1 and y0 < y - 9 and y + 2 < y1,
              "%s: label %r is inside its box" % (stem, text))
    rows = [box_pt(img, rgb) for rgb, text in SHRINK_ROWS]
    check(all(r is not None for r in rows), "%s: both stacked rows are on the page" % stem)
    if all(r is not None for r in rows):
        top, bot = rows
        # a row's line puts min(height/2, 8) of it above the baseline, as
        # GetOrigin does on the screen, so the line's 1pt text adds no
        # strip above it and the newline after it takes no line of its own
        check(abs(top[3] - bot[1]) <= 0.5,
              "%s: the stacked rows touch, no strip between them (%.1f, %.1f)" % (stem, top[3], bot[1]))
        for (rgb, text), r in zip(SHRINK_ROWS, rows):
            hit = [l for l in lines if l[3] == text]
            check(len(hit) == 1 and r[1] < hit[0][0] - 9 and hit[0][0] + 2 < r[3],
                  "%s: %r is inside its row" % (stem, text))


# The gray newsletter frame (r13 one page, r14 sliced across pages): gray
# ink on all four sides of the white content, the top band on the first
# page and the bottom band on the last.
FRAMES = ["html-r13-gray-frame", "html-r14-gray-frame-tall"]
GRAY, WHITE = (204, 204, 204), (255, 255, 255)
BAND = 18.0	# points; the fixture's bands are 24px


def page_rasters(pdf, npages):
    out = pdf[:-4] + "-frame-%d.ppm"
    gs(["-sDEVICE=ppmraw", "-r%d" % DPI, "-sOutputFile=" + out, pdf])
    res = []
    for i in range(1, npages + 1):
        data = open(out % i, "rb").read()
        m = re.match(rb"P6\s+(?:#[^\n]*\n\s*)*(\d+)\s+(\d+)\s+255\s", data)
        res.append((int(m.group(1)), int(m.group(2)), data[m.end():]))
    return res


def run_of(img, x, y, dx, dy, rgb):
    """points of colour rgb from (x, y) on in direction (dx, dy)"""
    w, h, px = img
    n = 0
    while 0 <= x < w and 0 <= y < h and pixel(img, x, y) == rgb:
        n += 1
        x += dx
        y += dy
    return n / PX


def frame_layout(stem, base, pages):
    none_skipped(stem, base)
    text = squeeze("".join(l[3] for p in pages for l in lines_of(p)))
    check(squeeze("Item 1.") in text and squeeze("Item %d." % (6 if stem == FRAMES[0] else 40)) in text,
          "%s: the first and last items print" % stem)
    check(len(pages) == (1 if stem == FRAMES[0] else 2), "%s: %d page(s)" % (stem, len(pages)))
    imgs = page_rasters(base + ".pdf", len(pages))
    for n, img in enumerate(imgs):
        bb = bbox_of(img, GRAY)
        check(bb is not None, "%s: page %d has the gray frame" % (stem, n + 1))
        if bb is None:
            continue
        gx0, gy0, gx1, gy1 = bb
        xm, ym = (gx0 + gx1) // 2, (gy0 + gy1) // 2
        left, right = run_of(img, gx0, ym, 1, 0, GRAY), run_of(img, gx1, ym, -1, 0, GRAY)
        check(left >= BAND and right >= BAND and pixel(img, gx0 + int(left * PX) + 2, ym) == WHITE,
              "%s: page %d: gray at the left and right of the white content (%.1f, %.1f pt)" % (stem, n + 1, left, right))
        if n == 0:
            top = run_of(img, xm, gy0, 0, 1, GRAY)
            check(top >= BAND and pixel(img, xm, gy0 + int(top * PX) + 2) == WHITE,
                  "%s: page 1: a gray band above the white content (%.1f pt)" % (stem, top))
        if n == len(imgs) - 1:
            bot = run_of(img, xm, gy1, 0, -1, GRAY)
            check(bot >= BAND and pixel(img, xm, gy1 - int(bot * PX) - 2) == WHITE,
                  "%s: page %d: a gray band below the white content (%.1f pt)" % (stem, n + 1, bot))


# The side-column frame (r15, and bookrack.html, the scrubbed newsletter
# it comes from): a fixed-width row of thin colored columns around the
# content, with no spacer rows.  The screen's tableau keeps room for a
# scrollbar and a border (32px) that a fitting table never shows, and the
# row's cells stretch into it, the content cell centered: 16px of gray
# above and below it.  (The screen's text view adds 2px more above and
# below its lines in every cell, which paper leaves out everywhere.)
# Each is stem: (gray, content, inner side column, side column widths in
# px, row width in px, the texts that must print).
SIDEFRAMES = {
    "html-r15-side-column-frame": ((204, 204, 204), (255, 248, 224), (102, 102, 102), (2, 12), 468,
                                   ["Item 1.", "Item 4."]),
    "html-bookrack": ((201, 203, 203), (248, 251, 245), (120, 125, 125), (4, 10), 670,
                      ["What to read next", "visit our archive page"]),
}
SIDEBAND_PX = 16


def side_frame_layout(stem, base, pages):
    gray, content, inner, (innerw, grayw), roww, texts = SIDEFRAMES[stem]
    none_skipped(stem, base)
    text = squeeze("".join(l[3] for p in pages for l in lines_of(p))).lower()
    for t in texts:
        check(squeeze(t).lower() in text, "%s: %r prints" % (stem, t))
    scale = min(1.0, 468.0 / roww)
    band = SIDEBAND_PX * scale
    imgs = page_rasters(base + ".pdf", len(pages))
    for n in sorted({0, len(imgs) - 1}):
        img = imgs[n]
        bb = bbox_of(img, content)
        check(bb is not None, "%s: page %d has the content" % (stem, n + 1))
        if bb is None:
            continue
        x0, y0, x1, y1 = bb
        ym = (y0 + y1) // 2
        for side, x, dx in (("left", x0 - 1, -1), ("right", x1 + 1, 1)):
            c = run_of(img, x, ym, dx, 0, inner)
            g = run_of(img, x + dx * int(round(c * PX)), ym, dx, 0, gray)
            check(c >= innerw * scale - 1.5 and g >= grayw * scale - 1.5,
                  "%s: page %d: the side columns at the %s of the content (%.1f pt, then %.1f pt of gray)"
                  % (stem, n + 1, side, c, g))
        ends = []
        if n == 0:
            ends.append(("above", y0 - 1, -1))
        if n == len(imgs) - 1:
            ends.append(("below", y1 + 1, 1))
        for where, y, dy in ends:
            runs = [run_of(img, x, y, 0, dy, gray) for x in range(x0, x1 + 1, 4)]
            check(min(runs) >= band - 1.0 and max(runs) <= band + 1.0,
                  "%s: page %d: gray %s the content across its width, %.1f pt as on the screen (%.1f-%.1f pt)"
                  % (stem, n + 1, where, band, min(runs), max(runs)))


def html_repeat(outdir):
    for stem in HTML_STEMS + ["html-bookrack"]:
        for ext in ("pdf", "ps"):
            a = open(os.path.join(outdir, stem + "." + ext), "rb").read()
            b = open(os.path.join(outdir, "repeat", stem + "." + ext), "rb").read()
            check(a == b, "html-repeat: %s.%s is byte for byte the same on a second run" % (stem, ext))


register([s for s in HTML_STEMS if s not in (ROUND, WIDE, SHRINK) and s not in SCROLLED and s not in FRAMES
          and s not in SIDEFRAMES], sweep=True)
register(FRAMES, layout=frame_layout, noracle=True)
register(list(SIDEFRAMES), layout=side_frame_layout, noracle=True)
register([ROUND], layout=round_layout, noracle=True)
register([WIDE], layout=wide_layout, noracle=True)
register([SHRINK], layout=shrink_layout, noracle=True)
register(list(SCROLLED), layout=scrolled_layout, noracle=True)
register_run("html-repeat", html_repeat)
