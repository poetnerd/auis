"""Push buttons and links."""
import os, re
from .core import (HERE, afm_extents, afm_head, check, gs, page_streams, pdf_fonts, pdf_string, register, register_run,
    squeeze, strip_extras, tod_font)


# ---------------------------------------------------------------- pushbutton, link
PBSTEMS = {"inset-pushbutton", "inset-link", "inset-pushbutton-all", "inset-link-all", "pushbutton-doc", "link-doc"}

PB_COLORS = {"black": (0.0, 0.0, 0.0), "white": (1.0, 1.0, 1.0), "red": (1.0, 0.0, 0.0), "yellow": (1.0, 1.0, 0.0),
             "darkgreen": (0.0, 100 / 255.0, 0.0)}

def load_pb_variants():
    import importlib.machinery, importlib.util
    here = HERE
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

register(PBSTEMS, layout=pb_layout, noracle=True, inset=True)
register_run("pb-repeat", pb_repeat)
