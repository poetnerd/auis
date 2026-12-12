"""Footnotes, endnotes and note insets printed as notes."""
import os, re
from .core import check, fixture_log, gs, register, register_run, spans, squeeze, streams


NOTES = {"notes", "notes-endnotes"}

# note insets printed as notes: stem -> (the notes expected, in order, as "title: text"; a note
# without a mark is not listed), the number of inset(s) not printed, whether the notes go at the end
NOTESPEC = {
    "inset-note": (["wdc: Alpha beta gamma delta, the text of the note."], 0),
    "inset-note-many": (["Ann: " + " ".join("a%d" % i for i in range(1, 9)), " ".join("f%d" % i for i in range(1, 7)),
                         "Bob: " + " ".join("b%d" % i for i in range(1, 8)), "Cy: " + " ".join("c%d" % i for i in range(1, 6)),
                         "g1 g2 g3", "h1 h2 h3"], 0),
    "inset-note-long": (["Long: " + " ".join("l%d" % i for i in range(1, 151)) + " " + " ".join("m%d" % i for i in range(1, 41))], 0),
    "inset-note-split": (["Split: " + " ".join("s%d" % i for i in range(1, 901))], 0),
    "inset-note-notitle": (["t1 t2 t3 t4 t5 t6 t7 t8", "Titled: u1 u2 u3 u4"], 0),
    "inset-note-styled": (["Styled: plain boldword boldtwo then italicword italictwo and biggerword and plain again."], 0),
    "inset-note-cell": (["Body: bodynote words", "Outer: outerwords before after."], 1),
    "inset-note-nontext": (["Table: [This note is not text and cannot be printed]"], 1),
    "inset-note-empty": (["Blank:", ""], 0),
    "inset-note-endnotes": (["End1: e1 e2 e3 e4 e5", "g1 g2 g3", "End2: h1 h2 h3 h4"], 0),
}

NOTESTEMS = set(NOTESPEC)

def notes_layout(stem, base, pages):
    """footnote and endnote placement, from the span boxes (y from the top)"""
    endmode = stem.endswith("endnotes")
    c = streams(base + ".pdf")
    where = {}		# token -> page index
    refpage = {}
    order = []
    maxy = 0
    for pi, pg in enumerate(pages):
        for x0, x1, y, size, t in pg:
            if re.match(r"^\s*- \d+ -\s*$", t):
                continue
            maxy = max(maxy, y)
            for m in re.finditer(r"(n\d+w\d+)", re.sub(r"\s+", " ", t)):
                where.setdefault(m.group(1), pi)
                order.append((pi, m.group(1)))
            m = re.search(r"ref(\d)", t)
            if m and size >= 10:
                refpage[int(m.group(1))] = pi
    check(maxy <= 720.5, "%s: all text and notes stay above the 72 pt bottom margin (lowest baseline %.1f)" % (stem, maxy))
    got = [t for _, t in order]
    first = {}
    for tok in got:
        m = re.match(r"n(\d+)w(\d+)", tok)
        first.setdefault(int(m.group(1)), []).append(int(m.group(2)))
    check(sorted(first) == [1, 2, 3, 4, 5], "%s: every note prints (%s)" % (stem, sorted(first)))
    for k, n in ((1, 12), (2, 42), (3, 15), (4, 800), (5, 10)):
        check(first.get(k) == list(range(1, n + 1)), "%s: note %d has its %d words once each, in order" % (stem, k, n))
    pg_of = lambda k, w: where.get("n%dw%d" % (k, w))
    nrules = len(re.findall(r" 1 re\nf", c))
    if not endmode:
        for k in (1, 2, 3, 5):
            check(pg_of(k, 1) == refpage.get(k), "%s: note %d starts on the page of its reference (page %s)" % (stem, k, refpage.get(k, 0) + 1))
        check(pg_of(4, 1) == refpage.get(4), "%s: long note starts on the page of its reference" % stem)
        check(pg_of(4, 800) is not None and pg_of(4, 800) > pg_of(4, 1), "%s: the long note continues on a later page (pages %d to %d)" % (stem, pg_of(4, 1) + 1, pg_of(4, 800) + 1))
        # body text stays above the notes on the page holding the long note's start
        pi = pg_of(4, 1)
        body = [y for x0, x1, y, size, t in pages[pi] if "Paragraph" in t]
        notes = [y for x0, x1, y, size, t in pages[pi] if re.search(r"n4w", t)]
        check(len(body) >= 3 and body and notes and max(body) < min(notes), "%s: the page with the long note keeps %d lines of body text above it" % (stem, len(body)))
        check(nrules >= 4, "%s: a separator rule above the notes (%d thin rules)" % (stem, nrules))
    else:
        lastbody = max(i for i, pg in enumerate(pages) if any("Paragraph" in t for _, _, _, _, t in pg))
        check(all(pg_of(k, 1) > lastbody for k in (1, 2, 3, 4, 5)), "%s: every note comes after the last page of text (page %d)" % (stem, lastbody + 1))
        notes_text = " ".join(t for _, _, _, _, t in pages[lastbody + 1])
        check("Notes" in notes_text, "%s: the first page of notes has a Notes heading" % stem)
        hd = [(size, y) for x0, x1, y, size, t in pages[lastbody + 1] if t.strip() == "Notes"]
        check(len(hd) == 1 and abs(hd[0][0] - 14.0) < 0.1, "%s: the heading is 14 pt" % stem)
        check(all("Notes" not in "".join(t for _, _, _, _, t in pg) for pg in pages[lastbody + 2:]), "%s: the heading appears once" % stem)

def note_spans(path):
    """pages: lists of (x0, y, font, size, text), one per word"""
    rc, out, err = gs(["-sDEVICE=txtwrite", "-dTextFormat=0", "-sOutputFile=-", path])
    pages = []
    for pm in re.finditer(r"<page>(.*?)</page>", out.decode("latin-1"), re.S):
        lst = []
        for sm in re.finditer(r'<span bbox="([\d.]+) ([\d.]+) ([\d.]+) ([\d.]+)" font="([^"]*)" size="([\d.]+)">(.*?)</span>', pm.group(1), re.S):
            text = "".join(re.findall(r'c="(.*?)"', sm.group(7)))
            lst.append((float(sm.group(1)), float(sm.group(4)), sm.group(5), float(sm.group(6)), text))
        pages.append(lst)
    return pages

def note_layout(stem, base, pages):
    """note insets printed as notes: the marks in the body, the notes at the
    foot of the page (or after the text), titles in bold, nothing lost"""
    notes, nskipped = NOTESPEC[stem]
    endmode = stem.endswith("endnotes")
    sp = [(pi,) + w for pi, pg in enumerate(note_spans(base + ".pdf")) for w in pg
          if not re.match(r"^\s*- \d+ -\s*$", w[4])]
    sp.sort(key=lambda w: (w[0], w[2], w[1]))
    # (page, x0, y, font, size, text)
    ismark = lambda w: w[4] < 10 and re.fullmatch(r",?\d+", w[5]) is not None
    if endmode:
        cut = [i for i, w in enumerate(sp) if w[4] == 14.0 and w[5] == "Notes"]
        check(len(cut) == 1, "%s: one Notes heading, 14 pt" % stem)
        k = cut[0] if cut else len(sp)
        body, foot = sp[:k], sp[k + 1:]
    else:
        starts = [i for i, w in enumerate(sp) if ismark(w) and w[1] <= 73]
        k = starts[0] if starts else len(sp)
        body, foot = sp[:k], sp[k:]
    if endmode:
        check(all(w[0] > max([b[0] for b in body] or [0]) for w in foot), "%s: every note comes after the last page of text" % stem)
    bmarks = [w[5].lstrip(",") for w in body if ismark(w)]
    fmarks = [w[5] for w in foot if ismark(w) and w[1] <= 73]
    want = [str(i + 1) for i in range(len(notes))]
    check(bmarks == want, "%s: the marks in the body are %s in order (%s)" % (stem, want, bmarks))
    check(fmarks == want, "%s: the notes begin with the marks %s in order (%s)" % (stem, want, fmarks))
    got = squeeze("".join(w[5] for w in foot))
    exp = squeeze("".join("%d%s" % (i + 1, t) for i, t in enumerate(notes)))
    check(got == exp, "%s: the notes hold the titles and texts once each, in order (%d chars)" % (stem, len(exp)))
    # the body text is the document's text, less the note marks
    if stem != "inset-note-cell":
        bt = squeeze("".join(w[5] for w in body if not ismark(w)))
        et = squeeze(re.sub(r"\.{3,}", "", open(base + ".expected", encoding="latin-1").read()))
        check(bt == et, "%s: the body text is the document text, less the marks (%d chars)" % (stem, len(et)))
    # title in bold, the text after it not
    for t in notes:
        m = re.match(r"(\S+): (\S+)", t)
        if m:
            tw = [w for w in foot if w[5] == m.group(1) + ":"]
            check(len(tw) == 1 and "Bold" in tw[0][3], "%s: the title %s: is bold (%s)" % (stem, m.group(1), tw[0][3] if tw else "missing"))
            nw = [w for w in foot if w[5] == m.group(2)]
            check(nw and "Bold" not in nw[0][3], "%s: the text after the title is not bold" % stem)
        elif t and not t.endswith(":"):
            w0 = [w for w in foot if w[5] == t.split()[0]]
            check(w0 and "Bold" not in w0[0][3], "%s: an untitled note starts in the text face" % stem)
    check(all("Bold" not in w[3] for w in foot if not ismark(w) and not w[5].endswith(":") and not w[5].startswith("bold")),
          "%s: only the titles (and styled words) in the notes are bold" % stem)
    # a raised comma goes between marks with no character between them, and nowhere else
    adj = {"inset-note-many": [4, 6]}.get(stem, [])
    commas = [int(w[5][1:]) for w in body if ismark(w) and w[5].startswith(",")]
    check(commas == adj, "%s: raised commas go before marks %s only (%s)" % (stem, adj, commas))
    check(all(w[4] < 10 for w in body if w[5].startswith(",") and ismark(w)), "%s: the commas are raised and small" % stem)
    check(all(w[4] < 10 for w in body + foot if ismark(w)), "%s: marks are raised and small" % stem)
    check(all("Bold" not in w[3] for w in body + foot if ismark(w)), "%s: marks are not bold, the title's bold does not reach them" % stem)
    check(all(abs(w[4] - 12.0) < 0.1 for w in foot if not ismark(w) and w[5] != "Notes" and w[5] != "biggerword"), "%s: note text is 12 pt" % stem)
    # the PostScript has the same words (raised marks extract in another order)
    psw = sorted(w[4] for pg in note_spans(base + ".ps") for w in pg if not re.match(r"^\s*- \d+ -\s*$", w[4]))
    check(psw == sorted(w[5] for w in sp), "%s: the PostScript has the same words as the PDF (%d)" % (stem, len(psw)))
    log = fixture_log(base)
    check(re.search(r"INFO  %s\.pdf: \d+ page\(s\), %d inset\(s\) not printed" % (stem, nskipped), log) is not None, "%s: %d inset(s) not printed" % (stem, nskipped))
    txt = " ".join(w[5] for w in sp)
    if stem == "inset-note-cell":
        check("A note inset" in " ".join(w[5] for w in body), "%s: the note in a table cell is a placeholder line" % stem)
    check("A note inset" not in " ".join(w[5] for w in foot), "%s: no placeholder among the notes" % stem)
    pgs = max(w[0] for w in sp) + 1
    if stem == "inset-note-split":
        check(pgs == 2 and any(w[0] == 1 and w[5] == "s900" for w in foot) and any(w[0] == 0 and w[5] == "s1" for w in foot), "%s: the long note runs from page 1 to page 2 (%d pages)" % (stem, pgs))
    elif endmode:
        check(pgs == 2, "%s: two pages, text then notes (%d)" % (stem, pgs))
    else:
        check(pgs == 1, "%s: one page, the notes on it (%d)" % (stem, pgs))
    if stem == "inset-note-styled":
        f = {w[5]: w for w in foot}
        check("Bold" in f["boldword"][3] and "Bold" in f["boldtwo"][3], "%s: bold text in the note stays bold" % stem)
        check("Italic" in f["italicword"][3] and "Italic" in f["italictwo"][3], "%s: italic text in the note stays italic" % stem)
        check(f["biggerword"][4] > 12.0, "%s: bigger text in the note is bigger (%.1f)" % (stem, f["biggerword"][4]))
        check("Bold" not in f["plain"][3] and "Italic" not in f["plain"][3], "%s: plain text is plain" % stem)
    if stem == "inset-note-nontext":
        sw = [w for w in foot if w[5] in ("[This", "note", "not", "text", "and", "cannot", "be", "printed]")]
        check(len(sw) == 8 and all("Bold" not in w[3] for w in sw), "%s: the stand-in line is not bold (%s)" % (stem, sorted(set(w[3] for w in sw))))
        check(all(abs(w[4] - 12.0) < 0.1 for w in sw), "%s: the stand-in line is 12 pt" % stem)
    if stem == "inset-note-cell":
        for gone in ("cellnote", "innernote", "deepnote"):
            check(gone not in txt, "%s: %s (a note where there is no room for notes) prints nothing" % (stem, gone))
        check("Inner text with a note inside it." in " ".join(w[5] for w in body), "%s: the text around the dropped note prints" % stem)
    if stem == "inset-note-empty":
        check("Nochild" not in txt, "%s: a note with no child has no mark and prints nothing" % stem)

def notes_got(base):
    """main text only: no note bodies, marks (smaller than 10 pt), heading or footers"""
    pieces = []
    for pg in spans(base + ".pdf"):
        for x0, x1, y, size, t in pg:
            if size < 10 or size > 12.5 or re.match(r"^\s*- \d+ -\s*$", t):
                continue
            pieces.append(t)
    return re.sub(r"n\d+w\d+", "", squeeze("".join(pieces)))

def notes_open(outdir):
    base = os.path.join(outdir, "notes-open")
    rc, out, err = gs(["-sDEVICE=nullpage", base + ".pdf"])
    check(rc == 0 and not err.strip(), "gs accepts notes-open.pdf with no warnings")
    rc, out, err = gs(["-sDEVICE=txtwrite", "-sOutputFile=-", base + ".pdf"])
    t = squeeze(out.decode("utf-8", "replace"))
    check(t.count("openbodyonetwothree") == 1 and t.count("closedbodyfourfivesix") == 1,
          "notes-open: both notes print once, the open one included")
    check("openrefandmorewordsafterit." in t, "notes-open: the open note's text is not printed inline")

register(NOTES, layout=notes_layout, got=notes_got)
register(NOTESTEMS, layout=note_layout, noracle=True)
register_run("notes-open", notes_open)
