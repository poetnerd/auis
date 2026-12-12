"""Equation insets."""
import os, re
from .core import (afm_extents, check, page_streams, pdf_fonts, pdf_string, register, register_run, squeeze,
    strip_extras)


# Equation insets: the text each eq draws, in drawing order (script before
# subscript, rows of a pile top to bottom), as the Tj strings inside its
# clip block.  Symbol-font bytes are the Symbol encoding.
EQSTEMS = {"eq-inline", "eq-all", "eq-bottom"}

EQ_TEXT = {
    "eq-inline": ['x2+y2=r2', 'a+bc'],
    "eq-bottom": ['11+1x23'],
    "eq-doc": ['\xe5ni=1ai=n(n+1)2x2+y2<r2'],
    "eq-all": ['x2i+ynj', 'a+bc', '11+1x', 'x2+y2', 'ab2', '[a+b]{c}\xe1d\xf1(e)', 'a/b',
               '\xe5ni=1ai', '\xf210f(x)dx', '\xd5kxk+\xc8iAi+\xc7B+\xdaC+\xd9D',
               'limx\xae0f(x)', 'y-+x', 'ab+c', 'ab+c', 'ab+c', 'abgdeqJpsVjfwvGDSW',
               'a\xa3b\xb3c\xb9d\xbbe\xb1f-+g\xb4h\xae\xad\xaf\xac\xa5', 'abcd',
               'x\xd7+f\xa2(x)', 'a+b\xf2fds"x$y\'x\xd9y\xdazlogx+siny'],
}

EQDOCS = {"eq-doc", "eq-wide"}

EQ_NAMES = ["script", "fraction", "nested", "root", "parens", "brackets", "slash", "sum", "integral",
            "product", "limit", "overbar", "lpile", "cpile", "rpile", "greek", "relations", "spaces",
            "accents", "misc"]

def eq_parse(stream):
    """Walk one page's content stream.  Returns (outside, blocks).  outside
    is a list of (text, size, x, y, font number) for text drawn outside equations.  An
    equation block starts at the solid-dash line that eqview writes after
    its Save and ends at the matching Q; it holds texts (text, size, x, y),
    paths (line width, [(op, x, y)]), the baseline y and the clip rectangle
    (x, y, w, h) it was drawn inside, all in page coordinates."""
    stack = []
    tx = ty = lw = 0.0
    sx = sy = 1.0
    outside, blocks = [], []
    cur, curdepth, want_cm, path, clip = None, 0, False, None, None
    L = stream.split("\n")
    i = 0
    while i < len(L):
        ln = L[i]
        f = ln.split()
        if ln == "q":
            stack.append((tx, ty, sx, sy))
        elif ln == "Q" and stack:
            tx, ty, sx, sy = stack.pop()
            if cur is not None and len(stack) < curdepth:
                blocks.append(cur)
                cur = None
        elif ln.endswith(" cm") and len(f) == 7:
            tx += sx * float(f[4])
            ty += sy * float(f[5])
            sx *= float(f[0])
            sy *= float(f[3])
            if want_cm and cur is not None:
                cur["base"] = ty
                want_cm = False
        elif ln == "[] 0 d" and cur is None:
            cur = {"texts": [], "paths": [], "clip": clip, "base": None}
            curdepth = len(stack)
            want_cm = True
        elif ln.endswith(" re W n") and len(f) == 7 and cur is None:
            clip = (tx + sx * float(f[0]), ty + sy * float(f[1]), sx * float(f[2]), sy * float(f[3]))
        elif ln.endswith(" w") and len(f) == 2:
            lw = float(f[0]) * sx
        elif ln.startswith("BT "):
            m = re.match(r"BT /F(\d+) ([\d.]+) Tf (-?[\d.]+) (-?[\d.]+) Td", ln)
            tm = re.match(r"\((.*)\) Tj ET$", L[i + 1])
            i += 1
            rec = (pdf_string(tm.group(1)), float(m.group(2)) * sx, tx + sx * float(m.group(3)), ty + sy * float(m.group(4)), int(m.group(1)))
            (cur["texts"] if cur is not None else outside).append(rec)
        elif len(f) == 3 and f[2] == "m":
            path = [("m", tx + sx * float(f[0]), ty + sy * float(f[1]))]
        elif len(f) == 3 and f[2] == "l" and path is not None:
            path.append(("l", tx + sx * float(f[0]), ty + sy * float(f[1])))
        elif len(f) == 7 and f[6] == "c" and path is not None:
            path.append(("c", tx + sx * float(f[4]), ty + sy * float(f[5])))
        elif ln == "S" and path is not None and cur is not None:
            cur["paths"].append((lw, path))
            path = None
        i += 1
    return outside, blocks

def text_ink(rec, fonts):
    """vertical ink extent (low, high) of one text record, from glyph boxes"""
    t, sz, x, y, fid = rec
    m = afm_extents(fonts[fid])
    lo = min(y + m.get(ord(c), (-200, 700))[0] * sz / 1000.0 for c in t)
    hi = max(y + m.get(ord(c), (-200, 700))[1] * sz / 1000.0 for c in t)
    return lo, hi

def text_right(rec, fonts):
    """the right edge of one text record: origin plus the AFM advances"""
    t, sz, x, y, fid = rec
    m = afm_extents(fonts[fid])
    return x + sum(m.get(ord(c), (0, 0, 500))[2] for c in t) * sz / 1000.0

def eq_ink(blk, fonts):
    lo, hi = 1e9, -1e9
    for rec in blk["texts"]:
        a, b = text_ink(rec, fonts)
        lo, hi = min(lo, a), max(hi, b)
    for lwid, pth in blk["paths"]:
        for op, x, y in pth:
            lo, hi = min(lo, y - lwid / 2.0), max(hi, y + lwid / 2.0)
    return lo, hi

def line_bands(outside, blocks, fonts):
    """the ink band of each text line of a page, equations included: a list
    of (baseline, low, high) from the top of the page down"""
    lines = {}
    for rec in outside:
        lo, hi = text_ink(rec, fonts)
        key = round(rec[3], 1)
        a, b = lines.get(key, (1e9, -1e9))
        lines[key] = (min(a, lo), max(b, hi))
    for blk in blocks:
        lo, hi = eq_ink(blk, fonts)
        key = round(blk["base"], 1)
        for k in list(lines):
            if abs(k - key) <= 0.6:
                key = k
        a, b = lines.get(key, (1e9, -1e9))
        lines[key] = (min(a, lo), max(b, hi))
    return sorted(((k, v[0], v[1]) for k, v in lines.items()), reverse=True)

def eq_layout(stem, base):
    ps = page_streams(base + ".pdf")
    fonts = pdf_fonts(base + ".pdf")
    outside, blocks = [], []
    pagebands = []
    for st in ps:
        o, b = eq_parse(st)
        outside += o
        blocks += b
        pagebands.append(line_bands(o, b, fonts))
    outdir = os.path.dirname(base)
    log = open(os.path.join(outdir, "driver.log"), encoding="latin-1").read()
    check(("INFO  %s.pdf:" % stem) in log and re.search(r"INFO  %s\.pdf: \d+ page\(s\), 0 inset\(s\) not printed" % re.escape(stem), log) is not None,
          "%s: no inset is skipped in the PDF" % stem)
    check(re.search(r"INFO  %s\.ps: \d+ page\(s\), 0 inset\(s\) not printed" % re.escape(stem), log) is not None,
          "%s: no inset is skipped in the PostScript" % stem)
    check(not any("could not be printed" in t[0] for t in outside), "%s: no placeholder text" % stem)
    want = EQ_TEXT[stem]
    got = ["".join(t[0] for t in b["texts"]) for b in blocks]
    check(got == want, "%s: each equation draws the expected glyphs (%d equations)" % (stem, len(want)))
    if got != want:
        for g, w in zip(got, want):
            if g != w:
                print("      got %r want %r" % (g, w))
    # glyph origins stay inside the box the equation was given
    ok = True
    for b in blocks:
        cx, cy, cw, ch = b["clip"]
        lo, hi = eq_ink(b, fonts)
        if lo < cy - 0.01 or hi > cy + ch + 0.01:
            ok = False
            print("      ink %.1f..%.1f outside box %.1f..%.1f" % (lo, hi, cy, cy + ch))
        for t, sz, x, y, fid in b["texts"]:
            if not (cy - 0.01 <= y <= cy + ch + 0.01 and cx - 0.01 <= x <= cx + cw + 0.01):
                ok = False
                print("      %r at (%.1f, %.1f) outside box %s" % (t, x, y, b["clip"]))
        for lwid, pth in b["paths"]:
            for op, x, y in pth:
                if not (cy - 3 <= y <= cy + ch + 3 and cx - 3 <= x <= cx + cw + 3):
                    ok = False
                    print("      path point (%.1f, %.1f) outside box %s" % (x, y, b["clip"]))
    check(ok, "%s: the ink of every equation lies inside the box it was given" % stem)
    # neighbouring text lines keep clear of one another, equations included
    worst = 1e9
    for bands in pagebands:
        for (b1, lo1, hi1), (b2, lo2, hi2) in zip(bands, bands[1:]):
            if b1 > 60 and b2 > 60:		# leave the footer out
                worst = min(worst, lo1 - hi2)
    check(worst >= 1.0, "%s: the ink of neighbouring lines is at least 1 pt apart (closest %.2f pt)" % (stem, worst))
    # the equation's baseline is the text baseline of its line
    ends = [t for t in outside if t[0] in ("end", "sits", "in", "near")]
    if stem == "eq-inline":
        ref = [y for t, sz, x, y, fid in outside if t in ("equation", "fraction")]
    elif stem == "eq-bottom":
        ref = [y for t, sz, x, y, fid in outside if t == "equation"][-1:]
    else:
        ref = [y for t, sz, x, y, fid in outside if t == "end"]
    check(len(ref) == len(blocks) and all(abs(r - b["base"]) <= 0.6 for r, b in zip(ref, blocks)),
          "%s: each baseline matches the text baseline of its line (%s vs %s)" % (stem, [round(b['base'], 1) for b in blocks], ref))
    if stem == "eq-inline":
        t = blocks[0]["texts"]
        check(t[1][3] > t[0][3] + 3 and t[1][1] < t[0][1], "eq-inline: the exponent is smaller and above the base")
        # the line holding the equation keeps the pitch of its neighbours: the next line is no more than two lines further
        ys = sorted({round(y, 1) for t, sz, x, y, fid in outside if sz == 12.0}, reverse=True)
        check(len(ys) >= 2 and all(a - b >= 14 for a, b in zip(ys, ys[1:])), "eq-inline: the lines are spaced for their contents (%s)" % ys)
    if stem == "eq-bottom":
        check(len(ps) == 2, "eq-bottom: two pages (%d)" % len(ps))
        cx, cy, cw, ch = blocks[0]["clip"]
        check(cy >= 72 - 0.01 and cy < 160, "eq-bottom: the tall equation is whole, above the bottom margin and near it (box bottom %.1f)" % cy)
    if stem == "eq-all":
        B = dict(zip(EQ_NAMES, blocks))
        t = B["script"]["texts"]
        check(t[1][3] > t[0][3] and t[2][3] < t[0][3] and t[1][1] == 10.0 and t[2][1] == 10.0,
              "eq-all script: superscript above, subscript below, both at script size")
        b = B["fraction"]
        ln = b["paths"][0][1]
        ly = ln[0][2]
        ys = [t[3] for t in b["texts"]]
        check(len(b["paths"]) == 1 and ys[0] > ly > ys[-1] and abs(ln[0][2] - ln[1][2]) < 0.01,
              "eq-all fraction: a level rule between numerator and denominator")
        check(ln[1][1] - ln[0][1] >= max(t[2] for t in b["texts"][:3]) - b["texts"][0][2],
              "eq-all fraction: the rule is as wide as the numerator")
        b = B["nested"]
        ws = [p[1][1][1] - p[1][0][1] for p in b["paths"]]
        check(len(ws) == 2 and ws[0] > ws[1], "eq-all nested: the inner fraction rule is shorter than the outer (%s)" % ws)
        b = B["root"]
        pth = b["paths"][0][1]
        gy = max(t[3] for t in b["texts"])
        gx = max(t[2] for t in b["texts"])
        check(len(pth) == 5 and pth[-1][2] > gy + 5 and pth[-1][1] > gx and pth[0][1] < min(t[2] for t in b["texts"]),
              "eq-all root: the vinculum clears the radicand and spans it")
        b = B["parens"]
        curves = [p for lwid, p in b["paths"] if any(o == "c" for o, x, y in p)]
        rule = [p for lwid, p in b["paths"] if not any(o == "c" for o, x, y in p)]
        fh = b["texts"][0][3] - b["texts"][1][3]
        check(len(curves) == 2 and len(rule) == 1, "eq-all parens: two grown parentheses and a rule")
        if len(curves) == 2:
            span = [max(y for o, x, y in p) - min(y for o, x, y in p) for p in curves]
            check(all(sp > fh + 8 for sp in span) and curves[0][0][1] < b["texts"][0][2] < curves[1][0][1],
                  "eq-all parens: taller than the fraction and either side of it (%s)" % [round(v, 1) for v in span])
        b = B["sum"]
        t = b["texts"]
        check(t[0][0] == "\xe5" and t[0][1] > 16 and t[1][3] > t[2][3] + 8, "eq-all sum: a large sign with its upper limit above its lower limit")
        b = B["limit"]
        t = b["texts"]
        check(t[1][3] < t[0][3] - 5, "eq-all limit: the condition sits below lim")
        b = B["overbar"]
        pth = b["paths"][0][1]
        xs = [t for t in b["texts"] if t[0] == "x"][0]
        check(len(b["paths"]) == 1 and pth[0][2] > xs[3] + 5 and pth[0][1] <= xs[2] + 1 and pth[1][1] >= xs[2],
              "eq-all overbar: a rule above the x")
        t = B["overbar"]["texts"]
        yrec = [r for r in t if r[0] == "y"][0]
        mrec = [r for r in t if r[0] == "-"][0]
        xrec = [r for r in t if r[0] == "x"][0]
        gap_y = text_ink(mrec, fonts)[0] - text_ink(yrec, fonts)[1]
        bar = B["overbar"]["paths"][0]
        gap_x = bar[1][0][2] - bar[0] / 2.0 - text_ink(xrec, fonts)[1]
        check(abs(gap_y - gap_x) < 0.3 and gap_y > 0.5,
              "eq-all overbar: the bar on y and the bar on x clear their glyphs by the same amount (%.2f, %.2f pt)" % (gap_y, gap_x))
        for nm in ("lpile", "cpile", "rpile"):
            t = B[nm]["texts"]
            a, bb = t[0], t[1]
            check(a[3] > bb[3] and ((nm == "lpile" and abs(a[2] - bb[2]) < 0.01) or (nm != "lpile" and a[2] > bb[2])),
                  "eq-all %s: two rows, aligned as named" % nm)

def eq_doc_layout(stem, base):
    """a document that is only an equation: one page, the equation at the
    top left of the margin box, scaled down to fit when it is too wide"""
    ps = page_streams(base + ".pdf")
    fonts = pdf_fonts(base + ".pdf")
    check(len(ps) == 1, "%s: one page (%d)" % (stem, len(ps)))
    out, blocks = eq_parse(ps[0])
    check(len(blocks) == 1 and not out, "%s: one equation and no other text" % stem)
    b = blocks[0]
    log = open(os.path.join(os.path.dirname(base), "driver.log"), encoding="latin-1").read()
    for ext in ("pdf", "ps"):
        check(re.search(r"INFO  %s\.%s: 1 page\(s\), 0 inset\(s\) not printed" % (re.escape(stem), ext), log) is not None,
              "%s: one page and no skipped inset in the %s" % (stem, ext.upper()))
    glyphs = "".join(t[0] for t in b["texts"])
    if stem == "eq-doc":
        want = EQ_TEXT[stem][0]
    else:
        want = "+".join("a" + str(i) for i in range(1, 25))
    check(glyphs == want, "%s: the equation draws the expected glyphs" % stem)
    lo, hi = eq_ink(b, fonts)
    left = min(t[2] for t in b["texts"])
    right = max(text_right(t, fonts) for t in b["texts"])
    for lw, pth in b["paths"]:
        for op, x, y in pth:
            left, right = min(left, x), max(right, x)
    check(left >= 72 - 0.01 and right <= 540 + 0.01 and lo >= 72 - 0.01 and hi <= 720 + 0.01,
          "%s: the ink lies inside the 72 pt margins (x %.1f..%.1f, y %.1f..%.1f)" % (stem, left, right, lo, hi))
    check(abs(left - 72) <= 2.0 and 720 - hi <= 8.0,
          "%s: the equation sits at the top left of the margin box (left %.1f, %.1f pt below the top margin)" % (stem, left, 720 - hi))
    sizes = {round(t[1], 2) for t in b["texts"]}
    if stem == "eq-wide":
        check(max(sizes) < 12.0 and right >= 540 - 12 and right <= 540 + 0.01,
              "%s: scaled down to fill the width, not clipped (largest size %.2f, right edge %.1f)" % (stem, max(sizes), right))
    else:
        check(12.0 in sizes, "%s: drawn at full size (%s)" % (stem, sorted(sizes)))

def eq_headless(outdir):
    log = open(os.path.join(outdir, "driver.log"), encoding="latin-1").read()
    for stem in ("eq-doc", "eq-wide"):
        m = re.search(r"EQ  %s: size (\d+) x (\d+) origin 0 (\d+)" % stem, log)
        check(m is not None and int(m.group(1)) > 0 and 0 < int(m.group(3)) < int(m.group(2)),
              "eq-headless: %s gets a size and a baseline with no window (%s)" % (stem, m.group(0) if m else "missing"))

def eq_repeat(outdir):
    for ext in ("pdf", "ps"):
        a = open(os.path.join(outdir, "eq-all." + ext), "rb").read()
        b = open(os.path.join(outdir, "repeat", "eq-all." + ext), "rb").read()
        check(a == b, "eq-repeat: eq-all.%s is byte for byte the same on a second run" % ext)

def eq_got(base):
    outs = []
    for st in page_streams(base + ".pdf"):
        outs += [t[0] for t in eq_parse(st)[0]]
    return squeeze(strip_extras("\n".join(outs)))

register(EQSTEMS, layout=lambda stem, base, pages: eq_layout(stem, base), got=eq_got)
register(EQDOCS, layout=lambda stem, base, pages: eq_doc_layout(stem, base), noracle=True)
register_run("eq-headless", eq_headless)
register_run("eq-repeat", eq_repeat)
