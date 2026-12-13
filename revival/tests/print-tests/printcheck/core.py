import os, re, subprocess, zlib


"""Shared helpers and the registry of the print checkers.

check-text.py (the entry point) imports this package; every family module
registers what it checks here when it is imported.

To add a family (say "widget"):
  1. Create printcheck/widget.py.  Put its layout function there, with the
     signature layout(stem, base, pages): stem is the fixture name, base the
     path of its output without extension, pages the span list from spans().
  2. End the module with register(STEMS, layout=widget_layout, ...).  Options:
       noracle=True  the text of the document is checked by the layout
                     function, not by comparison with the .expected file
       inset=True    check first that there is one content stream per page
       inner={stem: [text, ...]}  text drawn by inset objects, which the
                     .expected file does not hold (removed before comparing)
       got=fn(base)  replaces the text the oracle compares
       lenient=True / sweep=True  see the code below
     Extra runs that have no fixture of their own (repeat, tod-day, ...) are
     registered with register_run("name", fn); fn(outdir) runs when "name"
     is on the command line.
  3. Add "widget" to the import line in printcheck/__init__.py, and the
     fixture stems to the stems list in run-printtexttest.
Shared helpers go here; a helper used by one family stays in its module.
"""
import os, re, subprocess

HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
failures = 0

LAYOUTS = {}     # stem -> layout(stem, base, pages)
INSET_PRE = set()  # stems that first get the one-stream-per-page check
NOORACLE = set()   # stems whose text is not compared with the .expected file
INNER_TEXT = {}  # stem -> text drawn by inset objects (not in .expected)
SWEEP_STEMS = set()  # stems that only have to print validly
LENIENT = set()  # stems whose footnote text may be interleaved
GOT = {}         # stem -> fn(base): the text the oracle compares
RUNS = {}        # run name -> fn(outdir)


def register(stems, layout=None, noracle=False, inset=False, inner=None, lenient=False, sweep=False, got=None):
    for stem in stems:
        if layout is not None:
            assert stem not in LAYOUTS, "two layouts for " + stem
            LAYOUTS[stem] = layout
        if noracle:
            NOORACLE.add(stem)
        if inset:
            INSET_PRE.add(stem)
        if lenient:
            LENIENT.add(stem)
        if sweep:
            SWEEP_STEMS.add(stem)
        if got is not None:
            GOT[stem] = got
    if inner:
        INNER_TEXT.update(inner)


def register_run(name, fn):
    assert name not in RUNS, "two runs named " + name
    RUNS[name] = fn


def check(ok, what):
    global failures
    print(("PASS  " if ok else "FAIL  ") + what)
    if not ok:
        failures += 1



def gs(args):
    p = subprocess.run(["gs", "-q", "-dNOPAUSE", "-dBATCH", "-dSAFER"] + args,
                       capture_output=True)
    return p.returncode, p.stdout, p.stderr

def squeeze(s):
    return re.sub(r"\s+", "", s)

def strip_extras(s):
    s = re.sub(r"^\s*- \d+ -\s*$", "", s, flags=re.M)
    s = re.sub(r"A \S+ inset could not be printed", "", s)
    s = re.sub(r"\.{3,}", "", s)	# tab leaders
    return s

def spans(path):
    """pages: list of lists of (x0, x1, y, size, text)"""
    rc, out, err = gs(["-sDEVICE=txtwrite", "-dTextFormat=0", "-sOutputFile=-", path])
    pages = []
    for pm in re.finditer(r"<page>(.*?)</page>", out.decode("latin-1"), re.S):
        lst = []
        for sm in re.finditer(r'<span bbox="([\d.]+) ([\d.]+) ([\d.]+) ([\d.]+)" font="[^"]*" size="([\d.]+)">(.*?)</span>', pm.group(1), re.S):
            text = "".join(re.findall(r'c="(.*?)"', sm.group(6)))
            lst.append((float(sm.group(1)), float(sm.group(3)), float(sm.group(4)), float(sm.group(5)), text))
        pages.append(lst)
    return pages

def lines_of(page):
    """group spans into lines by baseline: (y, x0, x1, text)"""
    by = {}
    for x0, x1, y, size, t in page:
        by.setdefault(round(y, 1), []).append((x0, x1, t))
    res = []
    for y in sorted(by):
        items = sorted(by[y])
        res.append((y, items[0][0], max(i[1] for i in items), " ".join(i[2] for i in items)))
    return res

def inflate(data):
    """a stream's data, decompressed; tolerant of a last byte lost to the
    \r?\n before endstream (a compressed stream may end in a CR)"""
    return zlib.decompressobj().decompress(data)

def streams(path):
    data = open(path, "rb").read()
    out = b""
    for m in re.finditer(rb"stream\r?\n(.*?)\r?\nendstream", data, re.S):
        try:
            out += inflate(m.group(1)) + b"\n"
        except zlib.error:
            pass
    return out.decode("latin-1")

def page_streams(path, limit=200000):
    """the decompressed content stream of each page, in page order (image
    data streams are skipped: they have no operators)"""
    data = open(path, "rb").read()
    res = []
    for m in re.finditer(rb"stream\r?\n(.*?)\r?\nendstream", data, re.S):
        try:
            t = inflate(m.group(1)).decode("latin-1")
        except zlib.error:
            continue
        if " rg\n" in t and len(t) < limit:
            res.append(t)
    return res

def images(stream):
    """every image drawn by one page's content stream, as a dict with
    bbox (x0, y0, x1, y1 on the page), vis (the part left after all the
    clips) and top (the page y of the image's upper edge)"""
    ctm = [1.0, 0.0, 0.0, 1.0, 0.0, 0.0]
    stack = []
    clips = []
    res = []
    for ln in stream.split("\n"):
        f = ln.split()
        if ln == "q":
            stack.append((list(ctm), list(clips)))
        elif ln == "Q" and stack:
            ctm, clips = stack.pop()
        elif ln.endswith(" cm") and len(f) == 7:
            a, b, c, d, e, g = [float(v) for v in f[:6]]
            ctm = [ctm[0]*a, 0.0, 0.0, ctm[3]*d, ctm[0]*e + ctm[4], ctm[3]*g + ctm[5]]
        elif ln.endswith(" re W n") and len(f) == 7:
            x, y, w, h = [float(v) for v in f[:4]]
            clips.append((ctm[0]*x + ctm[4], ctm[3]*y + ctm[5], ctm[0]*(x+w) + ctm[4], ctm[3]*(y+h) + ctm[5]))
        elif ln.endswith(" Do"):
            bb = (ctm[4], ctm[5], ctm[0] + ctm[4], ctm[3] + ctm[5])
            vis = list(bb)
            for c in clips:
                vis = [max(vis[0], c[0]), max(vis[1], c[1]), min(vis[2], c[2]), min(vis[3], c[3])]
            res.append({"bbox": bb, "vis": vis, "top": bb[3]})
    return res

def near(a, b, tol=0.6):
    return all(abs(x - y) <= tol for x, y in zip(a, b))

def pdf_images(path):
    """(width, height) in pixels of each image object, in file order"""
    data = open(path, "rb").read()
    return [(int(w), int(h)) for w, h in re.findall(rb"/Width (\d+)\s*/Height (\d+)", data)] or \
           [(int(w), int(h)) for h, w in re.findall(rb"/Height (\d+)\s*/Width (\d+)", data)]

def baseline_of(stream, word):
    m = re.search(r"([\d.]+) ([\d.]+) Td\n\(" + re.escape(word) + r"\)", stream)
    return float(m.group(2)) if m else None

def paint_ops(stream):
    """every painted path of one content stream: dicts with kind ('f' fill,
    'S' stroke), color (the fill or stroke colour), l, c (line and curve
    segments), re (a rectangle operator), pts (the points, in the stream's
    own units).  Clips (re W n) are not painted paths."""
    res = []
    cur = {"l": 0, "c": 0, "re": 0, "pts": []}
    fill = stroke = (0.0, 0.0, 0.0)
    for ln in stream.split("\n"):
        f = ln.split()
        if not f:
            continue
        op = f[-1]
        if op == "m" and len(f) == 3:
            cur = {"l": 0, "c": 0, "re": 0, "pts": [(float(f[0]), float(f[1]))]}
        elif op == "l" and len(f) == 3:
            cur["l"] += 1
            cur["pts"].append((float(f[0]), float(f[1])))
        elif op == "c" and len(f) == 7:
            cur["c"] += 1
            cur["pts"].append((float(f[4]), float(f[5])))
        elif op == "re" and len(f) == 5:
            cur["re"] += 1
            cur["pts"].append((float(f[0]), float(f[1])))
            cur["rect"] = tuple(float(v) for v in f[:4])
        elif op == "rg" and len(f) == 4:
            fill = tuple(float(v) for v in f[:3])
        elif op == "RG" and len(f) == 4:
            stroke = tuple(float(v) for v in f[:3])
        elif op in ("f", "S") and len(f) == 1:
            d = dict(cur)
            d["kind"] = op
            d["color"] = fill if op == "f" else stroke
            res.append(d)
            cur = {"l": 0, "c": 0, "re": 0, "pts": []}
        elif ln in ("n", "W n") or op == "n":
            cur = {"l": 0, "c": 0, "re": 0, "pts": []}
    return res

def margin_ink(base, npages):
    """per page, the count of non-white pixels (72 dpi render) in the left,
    right and top margins and just under the text area (the footer sits
    lower).  Needs a letter page with 72 pt margins."""
    out = []
    gs(["-sDEVICE=pgmraw", "-r72", "-sOutputFile=" + base + "-m%d.pgm", base + ".pdf"])
    for i in range(1, npages + 1):
        data = open(base + "-m%d.pgm" % i, "rb").read()
        m = re.match(rb"P5\s+(?:#[^\n]*\n\s*)*(\d+)\s+(\d+)\s+255\s", data)
        w, h = int(m.group(1)), int(m.group(2))
        px = data[m.end():]
        bad = 0
        for y in range(h):
            row = px[y * w:(y + 1) * w]
            if y < 71 or 722 <= y <= 745:
                bad += sum(1 for v in row if v < 200)
            else:
                bad += sum(1 for v in row[:71] if v < 200) + sum(1 for v in row[542:] if v < 200)
        out.append(bad)
    return out

def fixture_log(base):
    return open(os.path.join(os.path.dirname(base), "driver.log"), encoding="latin-1").read()

def pdf_string(s):
    """the bytes of a PDF literal string, escapes decoded"""
    out = []
    i = 0
    while i < len(s):
        c = s[i]
        if c == "\\" and i + 1 < len(s):
            n = s[i + 1]
            if n in "()\\":
                out.append(n)
                i += 2
                continue
            if n in "01234567":
                j = i + 1
                while j < len(s) and j < i + 4 and s[j] in "01234567":
                    j += 1
                out.append(chr(int(s[i + 1:j], 8)))
                i = j
                continue
        out.append(c)
        i += 1
    return "".join(out)

_AFM = {}

def afm_extents(name):
    """code -> (lly, ury) in 1/1000 em from the installed AFM file"""
    if name not in _AFM:
        here = HERE
        d = os.environ.get("PRINTFONT_AFMDIR") or os.path.join(here, "..", "..", "..", "build", "lib", "afm")
        m = {}
        for ln in open(os.path.join(d, name + ".afm"), encoding="latin-1"):
            if ln.startswith("C "):
                i = ln.rfind(" B ")
                code = int(ln.split()[1])
                if code >= 0 and i > 0:
                    v = ln[i + 3:].split()
                    wx = re.search(r" WX (\d+)", ln)
                    m[code] = (int(v[1]), int(v[3]), int(wx.group(1)) if wx else 500)
        _AFM[name] = m
    return _AFM[name]

def pdf_fonts(path):
    """font number (as in /F<n>) -> BaseFont name"""
    d = open(path, "rb").read().decode("latin-1")
    objs = dict(re.findall(r"(\d+) 0 obj\s*<<[^>]*BaseFont /([\w-]+)", d))
    return {int(a): objs[b] for a, b in re.findall(r"/F(\d+) (\d+) 0 R", d) if b in objs}

def afm_head(name):
    """(Ascender, Descender) of an installed AFM file"""
    here = HERE
    d = os.environ.get("PRINTFONT_AFMDIR") or os.path.join(here, "..", "..", "..", "build", "lib", "afm")
    asc = desc = 0
    for ln in open(os.path.join(d, name + ".afm"), encoding="latin-1"):
        if ln.startswith("Ascender "):
            asc = float(ln.split()[1])
        elif ln.startswith("Descender "):
            desc = float(ln.split()[1])
    return asc, desc

def tod_font(font):
    """(BaseFont, size) the print path chooses for a datastream font name"""
    if font == "":
        font = "andysans12"
    m = re.match(r"^([a-z]+?)(\d+)([bif]*)$", font)
    fam, size, st = m.group(1), int(m.group(2)), m.group(3)
    base = "Courier" if "type" in fam else "Helvetica" if "sans" in fam else "Times"
    b, i = "b" in st, "i" in st
    if base == "Times":
        name = "Times-" + ("BoldItalic" if b and i else "Bold" if b else "Italic" if i else "Roman")
    else:
        name = base + ("-BoldOblique" if b and i else "-Bold" if b else "-Oblique" if i else "")
    return name, size



def inset_preamble(stem, base, pages):
    ps = page_streams(base + ".pdf")
    check(len(ps) == len(pages), "%s: one content stream per page (%d)" % (stem, len(ps)))


def layout(stem, base, pages):
    fn = LAYOUTS.get(stem)
    if fn is not None:
        if stem in INSET_PRE:
            inset_preamble(stem, base, pages)
        fn(stem, base, pages)


def run_stem(outdir, stem):
    base = os.path.join(outdir, stem)
    print("== " + stem)
    if stem in RUNS:
        RUNS[stem](outdir)
        return
    for ext in ("pdf", "ps"):
        rc, out, err = gs(["-sDEVICE=nullpage", base + "." + ext])
        check(rc == 0 and not err.strip(), "gs accepts %s.%s with no warnings" % (stem, ext))
    rc, out, err = gs(["-sDEVICE=txtwrite", "-sOutputFile=-", base + ".pdf"])
    pdftext = out.decode("utf-8", "replace")
    rc, out, err = gs(["-sDEVICE=txtwrite", "-sOutputFile=-", base + ".ps"])
    pstext = out.decode("utf-8", "replace")
    if stem in SWEEP_STEMS:
        return
    expected = open(base + ".expected", encoding="latin-1").read()
    expected = re.sub(r"zzhidden\w*", "", expected)
    got = squeeze(strip_extras(pdftext))
    for inner in INNER_TEXT.get(stem, []):
        if isinstance(inner, tuple):
            got = got.replace(squeeze(inner[0]), squeeze(inner[1]), 1)
        else:
            got = got.replace(squeeze(inner), "", 1)
    if stem in GOT:
        got = GOT[stem](base)
    want = squeeze(re.sub(r"\.{3,}", "", expected))
    pdfgot = squeeze(strip_extras(pdftext))
    if stem in NOORACLE:
        got = want = ""
    if stem in LENIENT:
        it = iter(got)
        ok = all(c in it for c in want)
        check(ok, "text oracle: the document text is in the PDF in order, notes interleaved (%d chars of %d)" % (len(want), len(got)))
        check(len(got) - len(want) < 4000, "text oracle: the extra text (notes and marks) is %d chars" % (len(got) - len(want)))
        got = want
    else:
        check(got == want, "text oracle: PDF text equals the document text (%d chars)" % len(want))
    if got != want:
        for i, (a, b) in enumerate(zip(got, want)):
            if a != b:
                print("      first difference at %d: got %r want %r" % (i, got[max(0, i-30):i+30], want[max(0, i-30):i+30]))
                break
        else:
            print("      lengths differ: got %d want %d" % (len(got), len(want)))
    if stem not in NOORACLE:
        check(squeeze(strip_extras(pstext)) == pdfgot, "PostScript text equals PDF text")
    check("zzhidden" not in pdftext, "hidden text is not printed")
    pages = spans(base + ".pdf")
    layout(stem, base, pages)


def main(outdir, stems):
    for stem in stems:
        run_stem(outdir, stem)
    print("ALL PASSED: 0 failures" if not failures else "FAILED: %d failure%s" % (failures, "" if failures == 1 else "s"))
    return 1 if failures else 0

