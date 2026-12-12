"""Value insets (sliders, buttons, pianos, ...), printed by their own screen
drawing code through a printgraphic.

A value view's print rectangle is recognised in a page's content stream by
what valueview's PrintDevRect and the screen's DrawFromScratch emit first:
a save, a clip to (0, 0, W, H), and the border filled in black over the
same rectangle.  Everything up to the matching restore is that view's ink."""
import os, re
from .core import (HERE, afm_extents, check, gs, page_streams, pdf_fonts, register, register_run, squeeze,
                   strip_extras)

STEMS = {"inset-value", "inset-value-cel", "inset-value-lset"}

_GEN = None

def gen():
    """the fixture generator's tables"""
    global _GEN
    if _GEN is None:
        import importlib.machinery, importlib.util
        loader = importlib.machinery.SourceFileLoader("gen_value", os.path.join(HERE, "gen-inset-value-all.py"))
        spec = importlib.util.spec_from_loader("gen_value", loader)
        g = importlib.util.module_from_spec(spec)
        loader.exec_module(g)
        _GEN = g
    return _GEN


def expected(stem):
    """(sizes of the printed views in order (None: any), words they print, insets skipped)"""
    g = gen()
    if stem == "inset-value":
        n = len([v for v in g.VIEWS if v not in g.OPTOUT])
        return [(75, 75)] * n, [], len(g.OPTOUT)
    if stem == "inset-value-cel":
        printed = [c for c in g.CELS if c[0] not in g.OPTOUT and c[2] is not None]
        return [(c[4], c[5]) for c in printed], [w for c in printed for w in c[3]], g.CEL_SKIPPED
    by = {}
    for c in g.CELS:
        by.setdefault(c[0], c)
    return [None] * len(g.LSET_CELS), [w for v in g.LSET_CELS for w in by[v][3]], 0


SEG_START = re.compile(r"(?m)^q\n0 0 (\d+) (\d+) re W n\n0 0 0 rg\n0 0 0 RG\n0 0 \1 \2 re\nf\n")

def segments(stream):
    """(W, H, text) for each value view drawn in one content stream"""
    res = []
    for m in SEG_START.finditer(stream):
        depth, i = 0, m.start()
        lines = stream[i:].split("\n")
        out = []
        for ln in lines:
            if ln == "q":
                depth += 1
            elif ln == "Q":
                depth -= 1
            out.append(ln)
            if depth == 0:
                break
        res.append((int(m.group(1)), int(m.group(2)), "\n".join(out)))
    return res


TEXT_OP = re.compile(r"/F(\d+) ([\d.]+) Tf ([\d.-]+) ([\d.-]+) Td\n\(((?:\\.|[^\\)])*)\) Tj")

def unescape(s):
    return re.sub(r"\\(.)", r"\1", s)


def value_layout(stem, base, pages):
    sizes, words, skipped = expected(stem)
    log = open(os.path.join(os.path.dirname(base), "driver.log"), encoding="latin-1").read()
    for ext in ("pdf", "ps"):
        check(re.search(r"INFO  %s\.%s: \d+ page\(s\), %d inset\(s\) not printed" % (re.escape(stem), ext, skipped), log)
              is not None, "%s.%s: %d insets skipped, the opted-out views and script-less cels" % (stem, ext, skipped))
    fonts = pdf_fonts(base + ".pdf")
    segs = [s for st in page_streams(base + ".pdf") for s in segments(st)]
    check(len(segs) == len(sizes), "%s: %d value views printed (%d)" % (stem, len(sizes), len(segs)))
    seen = {}
    for k, (W, H, seg) in enumerate(segs):
        if k < len(sizes) and sizes[k] is not None:
            check((W, H) == sizes[k], "%s: view %d is %d x %d (%d x %d)" % (stem, k + 1, sizes[k][0], sizes[k][1], W, H))
        bad = []
        for ln in seg.split("\n"):
            f = ln.split()
            if len(f) == 3 and f[2] in ("m", "l"):
                x, y = float(f[0]), float(f[1])
                if not (-0.6 <= x <= W + 0.6 and -0.6 <= y <= H + 0.6):
                    bad.append(ln)
            elif len(f) == 5 and f[4] == "re":
                x, y, w, h = (float(v) for v in f[:4])
                if not (-0.6 <= x and x + w <= W + 0.6 and -0.6 <= y and y + h <= H + 0.6):
                    bad.append(ln)
        for m in TEXT_OP.finditer(seg):
            x, y, s = float(m.group(3)), float(m.group(4)), unescape(m.group(5))
            size = float(m.group(2))
            name = fonts.get(int(m.group(1)))
            wid = sum(afm_extents(name).get(ord(c), (0, 0, 500))[2] for c in s) * size / 1000.0 if name else 0
            if not (-0.6 <= x and x + wid <= W + 0.6 and 0 <= y <= H):
                bad.append("text %r at %g %g" % (s, x, y))
            seen.setdefault(s, []).append((k, x, y))
        check(not bad, "%s: view %d (%d x %d): every mark inside its rectangle%s" % (stem, k + 1, W, H,
              "" if not bad else ": " + "; ".join(bad[:3])))
    for w in words:
        places = seen.get(w, [])
        one = bool(places) and all(p[0] == places[0][0] and abs(p[1] - places[0][1]) <= 2 and abs(p[2] - places[0][2]) <= 2
                                   for p in places)
        check(one, "%s: %r is printed, in one place (drawn %d time(s))" % (stem, w, len(places)))


def value_got(base):
    """the PDF text without what the value views print (their labels and values)"""
    stem = os.path.basename(base)
    words = expected(stem)[1] + (["3"] if stem == "inset-value" else [])
    rc, out, err = gs(["-sDEVICE=txtwrite", "-sOutputFile=-", base + ".pdf"])
    text = strip_extras(out.decode("utf-8", "replace"))
    if not words:
        return squeeze(text)
    pat = re.compile("^(?:" + "|".join(re.escape(w) for w in sorted(set(words), key=len, reverse=True)) + ")+$")
    return squeeze(" ".join(t for t in text.split() if not pat.match(t)))


def value_repeat(outdir):
    for stem in sorted(STEMS):
        for ext in ("pdf", "ps"):
            a = open(os.path.join(outdir, stem + "." + ext), "rb").read()
            b = open(os.path.join(outdir, "repeat", stem + "." + ext), "rb").read()
            check(a == b, "value-repeat: %s.%s is byte for byte the same on a second run" % (stem, ext))


register(STEMS, layout=value_layout, inset=True, got=value_got)
register_run("value-repeat", value_repeat)
