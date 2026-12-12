"""Helpers that read the drawing blocks of a PDF page, shared by the layout checks of several families."""
import re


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
