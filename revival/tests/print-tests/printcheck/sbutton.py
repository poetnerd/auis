"""Style buttons (sbutton) and compress boxes."""
import os, re
from .core import (HERE, afm_extents, afm_head, check, gs, page_streams, pdf_fonts, register, register_run, spans,
    squeeze, strip_extras, tod_font)
from .pushbutton import pb_boxes, pb_same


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
    here = HERE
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
    for ln in open(os.path.join(HERE, "..", "..", "..", "build", "lib", "afm", bf + ".afm"), encoding="latin-1"):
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

register(SBSTEMS, layout=sb_layout, noracle=True)
register(CPSTEMS, layout=cp_layout, inner={
    # the compress boxes' labels (gen-inset-compress-all.py BOXES)
    "inset-compress": ["150 compressed lines", "3 compressed lines", "1 compressed line", "2 compressed lines",
                       "1 compressed line", "6 compressed lines", "4 compressed lines"],
})
register_run("sb-repeat", sb_repeat)
register_run("sb-prefs", sb_prefs_run)
