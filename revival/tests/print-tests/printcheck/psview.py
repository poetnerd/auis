"""ps (embedded PostScript) insets: the picture prints, as a form XObject
in the PDF and as an encapsulated program in the PostScript."""
import os, re, zlib
from .core import check, fixture_log, gs, page_streams, paint_ops, register, register_run, spans

# stem -> the pictures, in order: (labels drawn by the program, print size
# in points, where the picture's lower left corner is or None)
PICTURES = {
    "inset-ps": [(["Vector PS figure"], (200, 100), None)],
    "inset-ps-nobbox": [(["No bounding box"], (150, 80), None)],
    "inset-ps-showpage": [(["Before showpage", "After showpage"], (200, 60), None)],
    "inset-ps-image": [(["Image PS figure"], (120, 130), None)],
    "inset-ps-wide": [(["Wide figure scaled to the column"], (468, 65), (72, None))],
    "inset-ps-two": [(["First picture"], (140, 50), None), (["Second picture"], (160, 60), None)],
    "inset-ps-doc": [(["Only a PostScript inset"], (300, 200), (72, 520))],
}
# stem -> (print size, placeholder label, reason added to the print message)
# of the one inset that cannot print
FAILED_LABEL = "PostScript figure not printed: could not render this PostScript"
FAILED_WHY = "1 PostScript inset not printed: Ghostscript could not render its PostScript"
NOGS_LABEL = "PostScript figure not printed: Ghostscript is not installed"
NOGS_WHY = "1 PostScript inset not printed: install Ghostscript (brew install ghostscript) to print it"
PLACEHOLDERS = {"inset-ps-empty": ((200, 80), "A ps inset could not be printed", None),
                "inset-ps-bad": ((180, 70), FAILED_LABEL, FAILED_WHY)}
WITH_IMAGE = {"inset-ps-image"}
PAGE_H = 792


def pdf_forms(path):
    """{"ImN": (bw, bh)} for every form XObject in the file"""
    data = open(path, "rb").read()
    return {"Im" + m.group(1).decode(): (float(m.group(2)), float(m.group(3)))
            for m in re.finditer(rb"(\d+) 0 obj\n<< /Type /XObject /Subtype /Form /BBox \[0 0 ([\d.]+) ([\d.]+)\]", data)}


def content_streams(path):
    """every compressed stream of the file, decompressed: the pages' content
    (a page that only draws a form has no colour operator, so core's
    page_streams would miss it; the forms themselves are not compressed)"""
    data = open(path, "rb").read()
    res = []
    for m in re.finditer(rb"stream\r?\n(.*?)\r?\nendstream", data, re.S):
        try:
            res.append(zlib.decompress(m.group(1)).decode("latin-1"))
        except zlib.error:
            pass
    return res


def drawn_forms(stream, forms):
    """(name, (x0, y0, x1, y1)) for each form the page draws, in page points"""
    ctm = [1.0, 0.0, 0.0, 1.0, 0.0, 0.0]
    stack, res = [], []
    for ln in stream.split("\n"):
        f = ln.split()
        if ln == "q":
            stack.append(list(ctm))
        elif ln == "Q" and stack:
            ctm = stack.pop()
        elif ln.endswith(" cm") and len(f) == 7:
            a, b, c, d, e, g = [float(v) for v in f[:6]]
            ctm = [ctm[0]*a, 0.0, 0.0, ctm[3]*d, ctm[0]*e + ctm[4], ctm[3]*g + ctm[5]]
        elif ln.endswith(" Do") and len(f) == 2 and f[0][1:] in forms:
            bw, bh = forms[f[0][1:]]
            res.append((f[0][1:], (ctm[4], ctm[5], ctm[4] + ctm[0]*bw, ctm[5] + ctm[3]*bh)))
    return res


def raster_count(path):
    data = open(path, "rb").read()
    return len(re.findall(rb"/Subtype ?/Image", data)) + data.count(b"\nBI\n")


def gray_page(base, tag):
    """the first page rendered at 72 dpi: (width, height, pixels)"""
    out = base + "-" + tag + ".pgm"
    gs(["-sDEVICE=pgmraw", "-r72", "-dFirstPage=1", "-dLastPage=1", "-sOutputFile=" + out, base + ".pdf"])
    data = open(out, "rb").read()
    m = re.match(rb"P5\s+(?:#[^\n]*\n\s*)*(\d+)\s+(\d+)\s+255\s", data)
    return int(m.group(1)), int(m.group(2)), data[m.end():]


def ink(page, box, holes=()):
    """dark pixels in box (x0, y0, x1, y1 in page points, y up), not counting
    any inside the holes"""
    w, h, px = page
    n = 0
    for row in range(max(0, int(PAGE_H - box[3])), min(h, int(PAGE_H - box[1]))):
        y = PAGE_H - row - 0.5
        for col in range(max(0, int(box[0])), min(w, int(box[2]))):
            x = col + 0.5
            if px[row * w + col] < 200 and not any(a[0] <= x <= a[2] and a[1] <= y <= a[3] for a in holes):
                n += 1
    return n


def ps_layout(stem, base, pages):
    pdf, ps = base + ".pdf", base + ".ps"
    want = PICTURES[stem]
    forms = pdf_forms(pdf)
    drawn = [d for t in content_streams(pdf) for d in drawn_forms(t, forms)]
    check(len(forms) == len(want), "%s: %d form XObject(s) in the PDF (%d)" % (stem, len(want), len(forms)))
    check(sorted(n for n, r in drawn) == sorted(forms) and len(drawn) == len(want),
          "%s: each form is drawn once on the page (%s)" % (stem, " ".join(n for n, r in drawn)))
    nras = raster_count(pdf)
    if stem in WITH_IMAGE:
        check(nras == 1, "%s: the program's sampled image is the PDF's one image (%d)" % (stem, nras))
    else:
        check(nras == 0, "%s: no raster image in the PDF: the picture stays vector (%d)" % (stem, nras))
    words = [s for pg in pages[:1] for s in pg]
    textboxes = [(x0 - 1, PAGE_H - y - 3.5, x1 + 1, PAGE_H - y + sz + 1) for (x0, x1, y, sz, t) in words]
    page = gray_page(base, "ps")
    for (labels, size, at), (name, r) in zip(want, drawn):
        w, h = r[2] - r[0], r[3] - r[1]
        check(abs(w - size[0]) < 0.6 and abs(h - size[1]) < 0.6,
              "%s: %s is drawn %.1f x %.1f points (want %d x %d)" % (stem, labels[0], w, h, size[0], size[1]))
        if at is not None:
            check(abs(r[0] - at[0]) < 0.6 and (at[1] is None or abs(r[1] - at[1]) < 0.6),
                  "%s: %s has its lower left corner at %.1f %.1f" % (stem, labels[0], r[0], r[1]))
        for lab in labels:
            hit = [s for s in words if s[4] == lab]
            inside = [s for s in hit if s[0] >= r[0] - 1 and s[1] <= r[2] + 1 and r[1] <= PAGE_H - s[2] <= r[3]]
            check(len(hit) == 1 and len(inside) == 1,
                  "%s: the program's text %r is extractable, inside its picture" % (stem, lab))
        inner = ink(page, (r[0] + 1, r[1] + 1, r[2] - 1, r[3] - 1))
        ring = ink(page, (r[0] - 4, r[1] - 4, r[2] + 4, r[3] + 4), [(r[0] - 1, r[1] - 1, r[2] + 1, r[3] + 1)] + textboxes)
        check(inner > 50 and ring == 0,
              "%s: %s inks its rectangle (%d px) and nothing around it (%d px)" % (stem, labels[0], inner, ring))
    pstext = open(ps, "rb").read().decode("latin-1")
    docs = re.findall(r"/AUISpsState save def [^\n]*\nuserdict begin /showpage \{\} def\n(?:[^\n]*\n){6}"
                      r"%%BeginDocument: ps-inset\n(.*?)%%EndDocument\n[^\n]*\nAUISpsState restore\n", pstext, re.S)
    check(len(docs) == len(want) and pstext.count("%%BeginDocument: ps-inset") == len(want),
          "%s: the PostScript holds %d program(s), each inside save/restore with showpage disabled (%d)"
          % (stem, len(want), len(docs)))
    for (labels, size, at), doc in zip(want, docs):
        for lab in labels:
            check(doc.count("(%s) show" % lab) == 1 and pstext.count("(%s) show" % lab) == 1,
                  "%s: the code drawing %r appears once, inside its save/restore" % (stem, lab))
    for ext in ("pdf", "ps"):
        check(re.search(r"INFO  %s\.%s: 1 page\(s\), 0 inset\(s\) not printed" % (re.escape(stem), ext),
                        fixture_log(base)) is not None and why_line(fixture_log(base), stem, ext) is None,
              "%s.%s: one page, no inset counted as not printed, no reason given" % (stem, ext))


def why_line(logtext, stem, ext):
    m = re.search(r"INFO  %s\.%s: why: (.*)" % (re.escape(stem), ext), logtext)
    return m.group(1) if m else None


def placeholder_check(stem, base, pages, size, logtext, where, label, why):
    """label: the placeholder's text; why: what the message line adds for
    the PDF job (None: nothing)"""
    pdf, ps = base + ".pdf", base + ".ps"
    text = re.sub(r"\s+", "", "".join(t for pg in pages for (x0, x1, y, sz, t) in pg))
    check(text.count(re.sub(r"\s+", "", label)) == 1, "%s%s: the placeholder reads %r" % (stem, where, label))
    got = why_line(logtext, stem, "pdf")
    check(got == why, "%s%s: the print message gives the reason %r (%r)" % (stem, where, why, got))
    check(len(pdf_forms(pdf)) == 0 and raster_count(pdf) == 0, "%s%s: nothing of the program is in the PDF" % (stem, where))
    boxes = [o for t in page_streams(pdf) for o in paint_ops(t)
             if o["kind"] == "S" and "rect" in o and abs(o["rect"][2] - (size[0] - 1)) < 0.01 and abs(o["rect"][3] - (size[1] - 1)) < 0.01]
    check(len(boxes) == 1, "%s%s: the placeholder box is the print size, %d x %d" % (stem, where, size[0], size[1]))
    check(re.search(r"INFO  %s\.pdf: 1 page\(s\), 1 inset\(s\) not printed" % re.escape(stem), logtext) is not None,
          "%s%s: the PDF counts 1 inset not printed" % (stem, where))


def ps_placeholder_layout(stem, base, pages):
    size, label, why = PLACEHOLDERS[stem]
    placeholder_check(stem, base, pages, size, fixture_log(base), "", label, why)
    pstext = open(base + ".ps", "rb").read().decode("latin-1")
    check("%%BeginDocument: ps-inset" not in pstext and "notanoperatorxyz" not in pstext,
          "%s: no program is copied into the PostScript" % stem)
    check(re.search(r"INFO  %s\.ps: 1 page\(s\), 1 inset\(s\) not printed" % re.escape(stem), fixture_log(base)) is not None
          and why_line(fixture_log(base), stem, "ps") == why,
          "%s: the PostScript counts 1 inset not printed, for the same reason" % stem)


def ps_repeat(outdir):
    for stem in sorted(PICTURES) + sorted(PLACEHOLDERS):
        for ext in ("pdf", "ps"):
            a = open(os.path.join(outdir, stem + "." + ext), "rb").read()
            b = open(os.path.join(outdir, "repeat", stem + "." + ext), "rb").read()
            check(a == b, "ps-repeat: %s.%s is byte for byte the same on a second run" % (stem, ext))


def ps_nogs(outdir):
    """inset-ps and inset-ps-doc printed with no gs on the PATH: the PDF gets
    placeholders, the PostScript the program, unchecked"""
    d = os.path.join(outdir, "nogs")
    logtext = open(os.path.join(d, "driver.log"), encoding="latin-1").read()
    for stem in ("inset-ps", "inset-ps-doc"):
        base = os.path.join(d, stem)
        rc, out, err = gs(["-sDEVICE=nullpage", base + ".pdf"])
        check(rc == 0 and not err.strip(), "ps-nogs: gs accepts %s.pdf" % stem)
        placeholder_check(stem, base, spans(base + ".pdf"), PICTURES[stem][0][1], logtext, " (no gs)",
                          NOGS_LABEL, NOGS_WHY)
        pstext = open(base + ".ps", "rb").read().decode("latin-1")
        check(pstext.count("%%BeginDocument: ps-inset") == 1
              and re.search(r"INFO  %s\.ps: 1 page\(s\), 0 inset\(s\) not printed" % re.escape(stem), logtext) is not None
              and why_line(logtext, stem, "ps") is None,
              "ps-nogs: %s.ps still carries the program, not counted as skipped" % stem)


register(set(PICTURES) - {"inset-ps-doc"}, layout=ps_layout, inset=True,
         inner={stem: [lab for labels, size, at in pics for lab in labels] for stem, pics in PICTURES.items()
                if stem != "inset-ps-doc"})
# a page with only the picture has no colour operator, which the
# one-stream-per-page check counts by
register(["inset-ps-doc"], layout=ps_layout, inner={"inset-ps-doc": ["Only a PostScript inset"]})
register(PLACEHOLDERS, layout=ps_placeholder_layout, inset=True,
         inner={stem: [label] for stem, (size, label, why) in PLACEHOLDERS.items() if not label.startswith("A ps inset")})
register_run("ps-repeat", ps_repeat)
register_run("ps-nogs", ps_nogs)
