"""Fad (animation) insets."""
import os, re, zlib
from .core import (HERE, afm_extents, afm_head, check, gs, page_streams, pdf_fonts, pdf_string, register, register_run,
    squeeze, strip_extras, tod_font)
from .pushbutton import pb_same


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

FAD_ROOT = os.path.join(HERE, "..", "..", "..")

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
    here = HERE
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
            # offered the rest of its line, as on the screen (the whole column on a line of its own)
            ew, eh = min(int(540.0 - x0 + 1e-6), fd["desw"]), fd["desh"]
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
        # a drawing of no width of its own, narrowed to the rest of its line, may hold ink past
        # its box that the box clips, as on the screen: it must still lie inside the column
        XW = 468.0 if fd["desw"] >= 20000 and W < 468 and stem != "inset-fad-cell" else W
        for o in bx["ops"]:
            if o[0] == "text":
                am = afm_extents(o[4]) if o[4] else {}
                sz = o[5]
                lo = min([o[2] + am.get(ord(c), (-200, 700))[0] * sz / 1000.0 for c in o[3]] or [o[2]])
                hi = max([o[2] + am.get(ord(c), (-200, 700))[1] * sz / 1000.0 for c in o[3]] or [o[2]])
                right = o[1] + sum(am.get(ord(c), (0, 0, 500))[2] for c in o[3]) * sz / 1000.0
                if lo < -0.01 or hi > H + 0.01 or o[1] < -0.01 or right > XW + 0.01:
                    inside = False
            elif o[0] == "image":
                if o[1] < -0.01 or o[2] < -0.01 or o[1] + o[3] > XW + 0.01 or o[2] + o[4] > H + 0.01:
                    inside = False
            else:
                half = o[1] / 2.0 if o[0] == "stroke" else 0.0
                for p in (o[3] if o[0] == "stroke" else o[1]):
                    nums = p[1:] if p[0] != "re" else (p[1], p[2], p[1] + p[3], p[2] + p[4])
                    for i, v in enumerate(nums):
                        if v - half < -0.01 or v + half > (XW if i % 2 == 0 else H) + 0.01:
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

def fad_repeat(outdir):
    for stem in sorted(FADSTEMS):
        for ext in ("pdf", "ps"):
            a = open(os.path.join(outdir, stem + "." + ext), "rb").read()
            b = open(os.path.join(outdir, "repeat", stem + "." + ext), "rb").read()
            check(a == b, "fad-repeat: %s.%s is byte for byte the same on a second run" % (stem, ext))

register(FADSTEMS, layout=fad_layout, noracle=True, inset=True)
register_run("fad-repeat", fad_repeat)
