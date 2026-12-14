"""Container insets: lset, cel, page, layout, box and filler."""
import os, re
from .blocks import _inter
from .core import HERE, check, fixture_log, gs, pdf_string, register, register_run


CT = 0.75		# tolerance, points

LINE = 14.0		# a 12 point line of text, the layout's line height

BASE = 12.0		# the first baseline of a line below its top


def offered(root):
    """the width an inline container is offered, as on the screen: the rest of
    the line from its left edge to the right margin, in whole points"""
    return int(540.0 - root[0] + 1e-6)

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
                check(root[0] >= 72 - CT and abs(root[2] - (root[0] + offered(root))) <= CT,
                      "%s: it takes the rest of the line, whole points to the right margin (x %.1f-%.1f)" % (label, root[0], root[2]))
                n_, s, exp = cont_check_lset(label, o, blk, root, texts, check)
                if n_["minwidth"] > 468:
                    # a minimum width wider than the column: the lset does not squeeze into the rest of the
                    # caption's line (it would start well right of the margin); it goes on a line of its own,
                    # at the left margin, and is scaled to the column, not to a fifth of it
                    check(abs(root[0] - 72.0) <= CT and (root[2] - root[0]) >= 0.6 * 700.0,
                          "%s: minwidth %d is wider than the column, so it starts a line of its own at the left margin (x %.1f) at least 60%% of its width (%.1f of %.1f points)" % (label, n_["minwidth"], root[0], root[2] - root[0], 0.6 * 700.0))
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
                    w = min(f["desw"], offered(root)) if f["desw"] > 0 else offered(root)
                    if f["desh"] > 0:
                        size = (w, f["desh"])
                    else:
                        ws = set(cont_words(ch))
                        size = (w, LINE * len({round(e[3], 1) for e in texts if e[1] in ws}))
                elif ch["kind"] == "text":
                    ws = set(cont_words(ch))
                    size = (offered(root), LINE * len({round(e[3], 1) for e in texts if e[1] in ws}))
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
                dw, dh = c2_size(o, offered(root), 792, "N")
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

# the container fixtures (lset, cel, page; gen-cont-all.py): checked by cont_layout
CONTSTEMS = {"cont-lset-split", "cont-lset-nested", "cont-lset-kinds", "cont-lset-leaf", "cont-lset-doc", "cont-lset-doc-tall",
             "cont-cel", "cont-cel-doc", "cont-cel-doc-image", "cont-page", "cont-page-doc"}

# containers II (layout, box, filler; gen-cont-all.py): checked by cont2_layout
CONT2STEMS = {"cont-layout", "cont-layout-nested", "cont-layout-doc", "cont-box", "cont-box-kinds", "cont-box-doc",
              "cont-filler", "cont-filler-doc"}

def cont_repeat(outdir):
    for stem in sorted(CONTSTEMS | CONT2STEMS):
        for ext in ("pdf", "ps"):
            a = open(os.path.join(outdir, stem + "." + ext), "rb").read()
            b = open(os.path.join(outdir, "repeat", stem + "." + ext), "rb").read()
            check(a == b, "cont-repeat: %s.%s is byte for byte the same on a second run" % (stem, ext))

def cont_layout_hook(stem, base, pages):
    import importlib.machinery, importlib.util
    here = HERE
    psts, alltext = cont_pages(base + ".pdf")
    cont_layout(stem, base, os.path.join(here, "text", stem + ".ez"), psts, alltext, fixture_log(base), check, gs, pdf_string)

def cont2_layout_hook(stem, base, pages):
    import importlib.machinery, importlib.util
    here = HERE
    psts, alltext = cont_pages(base + ".pdf")
    cont2_layout(stem, base, os.path.join(here, "text", stem + ".ez"), psts, alltext, fixture_log(base), check, gs, pdf_string)

# A stacked lset in a parent box shorter than the lset's own print height
# (a cel of fixed height): it lays itself out in that box, as on the screen.
# Drawn at its own height instead, only its top showed and the parts below
# were clipped away (the piano's control panel under its keyboard).
STACK_WORDS = {
    "cont-lset-stack-cel": ["stkaone", "stkatwo", "stkbone", "stkbtwo"],
    # the piano's control panel: its value views' labels
    "piano_isolated": ["Read", "Rest", "Undo", "Save", "record", "play", "Speed", "Replay", "Clear", "Go", "whole", "half", "eighth"],
}

def stack_check(stem, path):
    psts, alltext = cont_pages(path)
    check(len(psts) == 1, "%s: one page (%d)" % (stem, len(psts)))
    page = (0.0, 0.0, 612.0, 792.0)
    blocks = [b for b in cont_walk(psts[0], pdf_string)
              if any(e[0] == "clip" for e in b) and not re.fullmatch(r"- \d+ -", " ".join(e[1] for e in b if e[0] == "text"))]
    words = STACK_WORDS[stem]
    blk = [b for b in blocks if any(e[0] == "text" and e[1] == words[0] for e in b)]
    check(len(blk) == 1, "%s: one block holds the inset (%d)" % (stem, len(blk)))
    if len(blk) != 1:
        return
    blk = blk[0]
    root = [e for e in blk if e[0] == "clip"][0][1]
    check(_inside((0, root), page), "%s: the inset's box %s is on the page" % (stem, tuple(round(v, 1) for v in root)))
    # every mark that shows (what of it lies inside the clip in force) is inside the box
    out = 0
    for e in blk:
        if e[0] in ("fill", "stroke", "image"):
            bb, clip = (e[2], e[4]) if e[0] != "image" else (e[1], e[2])
            v = _inter(clip, bb)
            if v[2] > v[0] and v[3] > v[1] and not _inside((0, v), root):
                out += 1
        elif e[0] == "text" and c_visible(e) and not (root[0] - CT <= e[2] <= root[2] + CT and root[1] - CT <= e[3] <= root[3] + CT):
            out += 1
    check(out == 0, "%s: every mark that shows lies inside the inset's box (%d outside)" % (stem, out))
    shown = [e for e in blk if e[0] == "text" and c_visible(e)]
    missing = [w for w in words if not any(e[1].strip() == w for e in shown)]
    check(not missing, "%s: the %d labels of every part show, the bottom ones too (missing %s)" % (stem, len(words), missing))
    if stem == "cont-lset-stack-cel":
        ys = [max(e[3] for e in shown if e[1] == w) for w in words if w not in missing]
        check(len(ys) == len(words) and ys[0] > ys[2] and abs(root[3] - root[1] - 100) <= CT,
              "%s: the box is the cel's 100 points and the bottom part is below the top one" % stem)

def stack_layout_hook(stem, base, pages):
    stack_check(stem, base + ".pdf")

# A scroll view inside a container prints its bar as the screen draws it and
# gives its child the rest of the cell; the document's own scroll view does not.
SCROLL_BAR = 20.0	# scroll.c's COLORBARWIDTH
TEXT_BX = 20.0		# textv.c's BX: a text in a scroll view starts this far into it

def _shows(e):
    """the part of a fill, stroke or image that lies inside its clip, or None"""
    bb, clip = (e[2], e[4]) if e[0] != "image" else (e[1], e[2])
    v = _inter(clip, bb)
    return v if v[2] > v[0] and v[3] > v[1] else None

def _bars_left_of(blk, tx, cell):
    """the shown parts of the grey fills left of x tx in the cell's height"""
    return [v for v in (_shows(e) for e in blk if e[0] == "fill" and 0.3 < e[1][0] < 0.95) if v is not None
            and v[2] <= tx + CT and cell[1] - CT <= v[1] and v[3] <= cell[3] + CT]

def scroll_bar_check(label, blk, cell, texts, exact=True):
    """texts: the child's visible text events; the bar is the ink left of them in the cell;
    exact: cell is the cell's box (not an estimate), so no bar ink may leave it"""
    tx = min(e[2] for e in texts)
    check(cell[0] + SCROLL_BAR <= tx < cell[2] and all(cell[1] - CT <= e[3] <= cell[3] + CT for e in texts),
          "%s: the child's text is placed right of the bar, inside the cell (x %.1f, cell %.1f-%.1f)" % (label, tx, cell[0], cell[2]))
    bar = [v for v in (_shows(e) for e in blk if e[0] in ("fill", "stroke")) if v is not None
           and v[2] <= tx + CT and v[0] >= cell[0] - CT and cell[1] - CT <= v[1] and v[3] <= cell[3] + CT]
    grey = [e for e in blk if e[0] == "fill" and _shows(e) is not None and _shows(e)[2] <= tx and 0.3 < e[1][0] < 0.95]
    check(len(bar) >= 3 and len(grey) >= 1, "%s: the bar is drawn in grey left of the text, inside the cell (%d marks, %d grey)" % (label, len(bar), len(grey)))
    # the bar's own box: a bar wide, most of the cell tall, left of the text by the screen's margin
    box = [v for v in (_shows(e) for e in grey) if v[0] >= tx - TEXT_BX - SCROLL_BAR - 6 and v[2] <= tx - TEXT_BX - 3]
    bw = (max(v[2] for v in box) - min(v[0] for v in box)) if box else 0
    bh = (max(v[3] for v in box) - min(v[1] for v in box)) if box else 0
    check(SCROLL_BAR - 6 <= bw <= SCROLL_BAR + 4 and bh >= 0.6 * (cell[3] - cell[1] - 8),
          "%s: a bar %d points wide runs down the cell left of the text (%.0f x %.0f)" % (label, SCROLL_BAR, bw, bh))
    gap = tx - max((v[2] for v in _bars_left_of(blk, tx, cell)), default=tx)
    check(TEXT_BX - CT <= gap <= TEXT_BX + 6,
          "%s: the text starts the screen's %d point margin right of the bar's grey (%.1f)" % (label, TEXT_BX, gap))
    if not exact:
        return
    out = [v for v in (_shows(e) for e in blk if e[0] in ("fill", "stroke")) if v is not None
           and v[0] < cell[0] + SCROLL_BAR and v[1] >= cell[1] - CT and v[3] <= cell[3] + CT and not _inside((0, v), cell)]
    check(not out, "%s: no bar ink outside the cell (%d)" % (label, len(out)))

def scroll_check(stem, path):
    psts, alltext = cont_pages(path)
    blocks = [b for b in cont_walk(psts[0], pdf_string) if any(e[0] == "clip" for e in b)]
    if stem == "piano_isolated":
        blk = [b for b in blocks if any(e[0] == "text" and e[1].startswith("1,16,") for e in b)]
        check(len(blk) == 1, "%s: one block holds the note list (%d)" % (stem, len(blk)))
        if len(blk) != 1:
            return
        notes = [e for e in blk[0] if e[0] == "text" and e[1].startswith("1,16,") and c_visible(e)]
        # the note list's cell: the innermost clip in force on its text
        cell = notes[0][5]
        scroll_bar_check("%s note list" % stem, blk[0], (cell[0] - SCROLL_BAR - 8, cell[1] - 4, cell[2] + 4, cell[3] + 4), notes, exact=False)
        return
    blk = blocks[0] if blocks else []
    root = [e for e in blk if e[0] == "clip"][0][1]
    # the left cell of the 50% split: lpair gives the right one pct of the width less its seam
    w = int(root[2] - root[0] + 0.5)
    cell = (root[0], root[3] - 100, root[0] + (w - 1) - (50 * (w - 1)) // 100, root[3])
    sc = [e for e in blk if e[0] == "text" and e[1].startswith("sc") and c_visible(e)]
    want = ["sc%d%s" % (i, x) for i in range(6) for x in ("one", "two", "three", "four")]
    check([e[1] for e in sorted(sc, key=lambda e: (-round(e[3], 1), e[2]))] == want,
          "%s: the child shows its first six lines, from its top, and nothing below (%d words)" % (stem, len(sc)))
    if sc:
        scroll_bar_check(stem, blk, cell, sc)
    pl = [e for e in blk if e[0] == "text" and e[1] == "plone" and c_visible(e)]
    check(len(pl) == 1 and pl[0][2] > cell[2], "%s: the plain cell beside it has no bar (its text at %.1f)" % (stem, pl[0][2] if pl else -1))

def scroll_layout_hook(stem, base, pages):
    scroll_check(stem, base + ".pdf")

register(CONTSTEMS, layout=cont_layout_hook, noracle=True)
register(CONT2STEMS, layout=cont2_layout_hook, noracle=True)
register({"cont-lset-stack-cel"}, layout=stack_layout_hook, noracle=True)
register_run("cont-repeat", cont_repeat)
register({"cont-lset-scroll"}, layout=scroll_layout_hook, noracle=True)

def piano_panel(outdir):
    stack_check("piano_isolated", os.path.join(outdir, "piano_isolated.pdf"))
    scroll_check("piano_isolated", os.path.join(outdir, "piano_isolated.pdf"))

register_run("piano-panel", piano_panel)
