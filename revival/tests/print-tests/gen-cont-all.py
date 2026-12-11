#!/usr/bin/env python3
"""Writes the container fixtures in text/ (cont-*.ez): lset splits of every
kind (side by side and stacked, percentage and fixed, with and without the
divider bar and the seam, vcenter, autoheight, minwidth, minheight), nested
lsets, lset leaves with every option (background, padding, alignment, fixed
height, empty cell), children of every kind that prints and one that does
not, cels, page stacks, and documents that are only a container.  Run it
from anywhere; the fixtures are checked in, this is how they were made.
check-text.py reads the datastreams itself."""
import os
import re

here = os.path.dirname(os.path.abspath(__file__))
TEXT = os.path.join(here, "text")


class Doc:
    """hands out the object ids of one document, which must not repeat"""
    def __init__(self, base):
        self.n = base

    def id(self):
        self.n += 1
        return self.n


# ---- the children ----------------------------------------------------------
# a child is (stream, id, dataobject class, view class); the stream ends in a newline

def text(doc, body):
    i = doc.id()
    return ("\\begindata{text,%d}\n\\textdsversion{12}\n%s\n\\enddata{text,%d}\n" % (i, body, i), i, "text", "textview")


def noprint(doc):
    i = doc.id()
    return ("\\begindata{noprint,%d}\n\\enddata{noprint,%d}\n" % (i, i), i, "noprint", "noprintview")


def block(path, kind, first, last):
    lines = open(os.path.join(TEXT, path), encoding="latin-1").read().split("\n")
    a = next(k for k, l in enumerate(lines) if "\\begindata{%s," % kind in l)
    b = next(k for k, l in enumerate(lines) if l.startswith("\\enddata{%s," % kind) and k > a)
    lines[a] = lines[a][lines[a].index("\\begindata{%s," % kind):]
    return "\n".join(lines[a:b + 1]) + "\n"


def retag(s, kind, old, new):
    s = s.replace("\\begindata{%s,%d}" % (kind, old), "\\begindata{%s,%d}" % (kind, new))
    s = s.replace("\\enddata{%s,%d}" % (kind, old), "\\enddata{%s,%d}" % (kind, new))
    return s


def image(doc):
    i = doc.id()
    s = retag(block("inset-table-cells.ez", "image", 0, 0), "image", 9510, i)
    return (s, i, "image", "imagev")


def raster(doc):
    i = doc.id()
    s = retag(block("inset-raster.ez", "raster", 0, 0), "raster", 9100, i)
    s = s.replace("bits 9100 ", "bits %d " % i)
    return (s, i, "raster", "rasterview")


def table(doc, rows=(("Item", "Qty"), ("Apples", "12"))):
    i = doc.id()
    s = "\\begindata{table,%d}\n\\cols 70 50\n-\t-\t\n" % i
    for r in rows:
        s += "| '" + "\t| '".join(r) + "\t| \n"
    s += "-\t-\t\n\\enddata{table,%d}\n" % i
    return (s, i, "table", "spread")


def zipdraw(doc):
    i = doc.id()
    s = retag(block("inset-zip.ez", "zip", 0, 0), "zip", 9700, i)
    return (s, i, "zip", "zipview")


def fad(doc):
    i = doc.id()
    s = ("\\begindata{fad,%d}\n$N icon12\n$C 10\n$T 30\n$L andy12\n$P 0,0,160,60\n$F\n$S 8,20\nfad label\n"
         "$B 8,28 100,52\n$V 120,30 150,50\n$$\n\\enddata{fad,%d}\n" % (i, i))
    return (s, i, "fad", "fadview")


def figure(doc):
    base = doc.id()
    for _ in range(8):
        doc.id()
    s = block("inset-fig.ez", "figure", 0, 0)
    for k in range(8, -1, -1):
        for kind in ("figure", "figogrp", "figorect", "figorrec", "figoell", "figoplin", "figospli", "figotext"):
            s = s.replace("{%s,%d}" % (kind, 9400 + k), "{%s,%d}" % (kind, base + k))
    return (s, base, "figure", "figview")


def cel(doc, child, app=0, desw=0, desh=0, mode=0, ref=""):
    """a cel holding the child"""
    i = doc.id()
    s = "\\begindata{cel,%d}\n\\V 2\n%s" % (i, child[0])
    s += "%d %d 0 %d %d %d \n>OBJ< %s\n>VIEW< %s\n>REF< %s\n" % (app, child[1], desw, desh, mode, child[2], child[3], ref)
    s += "\\enddata{cel,%d}\n" % i
    return (s, i, "cel", "celview")


def page(doc, pages, current):
    """a page stack: pages are (label, child), current the index shown"""
    i = doc.id()
    s = "\\begindata{page,%d}\n" % i
    for k, (label, ch) in enumerate(pages):
        s += ("*" if k == current else "") + label + "\n" + ch[0] + "\\view{%s}\n" % ch[3]
    s += "\\enddata{page,%d}\n" % i
    return (s, i, "page", "pagev")


# ---- lsets -----------------------------------------------------------------
TYPES = {"H": 1, "V": 2, "HFL": 11, "VFT": 12, "HFR": 13}


def fields(**k):
    f = dict(type=0, pct=0, nobar=0, vcenter=0, autoheight=0, minwidth=0, noseam=0, valign=0, minheight=0,
             halign=0, contentwidth=0, padding=0, padtop=0, padright=0, padbottom=0, padleft=0, fixedheight=0,
             application=0, did=0, lid=0, rid=0, pdoc=0)
    f.update(k)
    order = ("type pct nobar vcenter autoheight minwidth noseam valign minheight halign contentwidth padding "
             "padtop padright padbottom padleft fixedheight application did lid rid pdoc").split()
    return " ".join(str(f[n]) for n in order)


def leaf(doc, child, bg="", empty=False, **k):
    """an lset leaf: its child and the leaf's own options; returns (stream, id)"""
    i = doc.id()
    if empty:
        s = "\\begindata{lset,%d}\n\\V 9\n%s\n>OBJ< \n>VIEW< \n>REF< \n>BGC< %s\n\\enddata{lset,%d}\n" % (i, fields(**k), bg, i)
    else:
        s = "\\begindata{lset,%d}\n\\V 9\n%s%s\n>OBJ< %s\n>VIEW< %s\n>REF< \n>BGC< %s\n\\enddata{lset,%d}\n" % (
            i, child[0], fields(did=child[1], **k), child[2], child[3], bg, i)
    return (s, i, "lset", "lsetview")


def split(doc, kind, pct, a, b, **k):
    i = doc.id()
    s = "\\begindata{lset,%d}\n\\V 9\n%s%s%s\n>OBJ< \n>VIEW< \n>REF< \n>BGC< \n\\enddata{lset,%d}\n" % (
        i, a[0], b[0], fields(type=TYPES[kind], pct=pct, lid=a[1], rid=b[1], **k), i)
    return (s, i, "lset", "lsetview")


def inline(doc, obj):
    return obj[0] + "\\view{%s,%d,%d,0,0}" % (obj[3], obj[1], doc.id())


def head(tid, title):
    return "\\begindata{text,%d}\n\\textdsversion{12}\n\\template{default}\n%s\n\n" % (tid, title)


def write(name, s):
    open(os.path.join(TEXT, name), "w", encoding="latin-1").write(s)


WORDS = ("one two three four five six seven eight nine ten eleven twelve thirteen fourteen fifteen sixteen "
         "seventeen eighteen nineteen twenty").split()


def words(tag, n):
    return " ".join("%s%s" % (tag, WORDS[k % len(WORDS)]) for k in range(n))


def T(d, tag, n):
    return leaf(d, text(d, words(tag, n)))


# ---- fixture: every split --------------------------------------------------
def split_doc():
    d = Doc(100)
    out = head(100, "Container fixtures: every kind of lset split.")
    cases = []

    def case(name, obj):
        cases.append(name + ":\n" + inline(d, obj) + "\n\n")

    case("h50 side by side, half and half, bar and seam",
         split(d, "H", 50, T(d, "ha", 12), T(d, "hb", 12)))
    case("h30 the right child gets 30 percent",
         split(d, "H", 30, T(d, "hc", 10), T(d, "hd", 6)))
    case("h80 the right child gets 80 percent",
         split(d, "H", 80, T(d, "he", 4), T(d, "hf", 24)))
    case("v50 stacked, half and half",
         split(d, "V", 50, T(d, "va", 4), T(d, "vb", 4)))
    case("v25 stacked, the bottom child gets 25 percent",
         split(d, "V", 25, T(d, "vc", 14), T(d, "vd", 3)))
    case("hfl a fixed 120 point left child",
         split(d, "HFL", 120, T(d, "fa", 9), T(d, "fb", 14)))
    case("hfr a fixed 120 point right child",
         split(d, "HFR", 120, T(d, "fc", 14), T(d, "fd", 9)))
    case("vft a fixed 40 point top child, its long text cut off",
         split(d, "VFT", 40, T(d, "fe", 30), T(d, "ff", 3)))
    case("nobar no divider bar",
         split(d, "H", 50, T(d, "na", 8), T(d, "nb", 8), nobar=1))
    case("noseam no gap between the children, so no bar either",
         split(d, "H", 50, T(d, "sa", 8), T(d, "sb", 8), noseam=1))
    case("nobar and noseam",
         split(d, "H", 60, T(d, "sc", 8), T(d, "sd", 8), nobar=1, noseam=1))
    case("stacked with no bar and no seam",
         split(d, "V", 50, T(d, "se", 3), T(d, "sf", 3), nobar=1, noseam=1))
    case("vcenter the shorter child centred in the row",
         split(d, "H", 50, leaf(d, text(d, words("ca", 3)), fixedheight=30), leaf(d, text(d, words("cb", 3)), fixedheight=90), vcenter=1))
    case("autoheight the top child as tall as it wants",
         split(d, "V", 50, leaf(d, text(d, words("aa", 3)), fixedheight=40), leaf(d, text(d, words("ab", 3)), fixedheight=70), autoheight=1))
    case("minwidth 700, wider than the column: scaled down to fit",
         split(d, "H", 50, T(d, "wa", 24), T(d, "wb", 24), minwidth=700))
    case("minheight 120 on a split of short children",
         split(d, "H", 50, T(d, "ma", 2), T(d, "mb", 2), minheight=120))
    out += "".join(cases) + "The end of the splits.\n\\enddata{text,100}\n"
    write("cont-lset-split.ez", out)


# ---- fixture: nesting ------------------------------------------------------
def nested_doc():
    d = Doc(200)
    out = head(200, "Container fixtures: lsets nested three deep.")
    # a row split 30/70: on the left a stack of two, on the right a split holding a stack
    a = split(d, "V", 50, T(d, "ra", 5), T(d, "rb", 5))
    c = split(d, "V", 50, T(d, "rd", 4), T(d, "re", 4))
    b = split(d, "H", 50, T(d, "rc", 8), c)
    out += "three deep, mixed:\n" + inline(d, split(d, "H", 30, a, b)) + "\n\n"
    # the same shape with the inner splits fixed, seamless and without bars
    a = split(d, "VFT", 50, T(d, "qa", 5), T(d, "qb", 5), noseam=1, nobar=1)
    c = split(d, "HFR", 60, T(d, "qd", 4), T(d, "qe", 4), noseam=1)
    b = split(d, "HFL", 70, T(d, "qc", 8), c, nobar=1)
    out += "three deep, fixed, some seamless:\n" + inline(d, split(d, "H", 40, a, b)) + "\n\n"
    # four deep, all stacked then side by side, a row of cells like an HTML table
    row1 = split(d, "H", 50, T(d, "ta", 3), split(d, "H", 50, T(d, "tb", 3), T(d, "tc", 3)), nobar=1, noseam=1)
    row2 = split(d, "H", 33, T(d, "td", 3), split(d, "H", 50, T(d, "te", 3), T(d, "tf", 3)), nobar=1, noseam=1)
    out += "a table of nested lsets:\n" + inline(d, split(d, "V", 50, row1, row2, nobar=1, noseam=1, autoheight=1)) + "\n\n"
    out += "The end of the nested lsets.\n\\enddata{text,200}\n"
    write("cont-lset-nested.ez", out)


# ---- fixture: every kind of child ------------------------------------------
def kinds_doc():
    d = Doc(300)
    out = head(300, "Container fixtures: every kind of child in an lset.")
    out += "text and image:\n" + inline(d, split(d, "H", 50, T(d, "ka", 8), leaf(d, image(d)))) + "\n\n"
    out += "raster and text:\n" + inline(d, split(d, "H", 60, leaf(d, raster(d)), T(d, "kb", 8))) + "\n\n"
    out += "table and zip:\n" + inline(d, split(d, "H", 50, leaf(d, table(d)), leaf(d, zipdraw(d)))) + "\n\n"
    out += "figure and fad:\n" + inline(d, split(d, "H", 50, leaf(d, figure(d)), leaf(d, fad(d)))) + "\n\n"
    out += "text above an inset that cannot print:\n" + inline(d, split(d, "V", 50, T(d, "kc", 6), leaf(d, noprint(d)))) + "\n\n"
    out += "two that cannot print, side by side:\n" + inline(d, split(d, "H", 50, leaf(d, noprint(d)), leaf(d, noprint(d)))) + "\n\n"
    out += "a cel and a page in cells:\n" + inline(d, split(d, "H", 50, leaf(d, cel(d, text(d, words("kd", 6)))),
                                                                leaf(d, page(d, [("one", text(d, words("ke", 5))), ("two", text(d, words("kf", 5)))], 1)))) + "\n\n"
    out += "an lset in a cell of an lset, a text with an inset in a cell:\n"
    inner = split(d, "H", 50, T(d, "kg", 4), T(d, "kh", 4))
    textin = "Text in a cell with a table inside: " + inline(d, table(d, (("In", "Out"), ("xx", "yy")))) + " and after."
    out += inline(d, split(d, "V", 50, leaf(d, inner), leaf(d, text(d, textin)), autoheight=1)) + "\n\n"
    out += "The end of the kinds.\n\\enddata{text,300}\n"
    write("cont-lset-kinds.ez", out)


# ---- fixture: leaf options -------------------------------------------------
def leaf_doc():
    d = Doc(400)
    out = head(400, "Container fixtures: lset leaf options.")

    def two(a, b, **k):
        return split(d, "H", 50, a, b, **k)

    out += "bgcolor named and numeric:\n" + inline(d, two(leaf(d, text(d, words("la", 6)), bg="yellow"), leaf(d, text(d, words("lb", 6)), bg="#99ccff"))) + "\n\n"
    out += "padding 12:\n" + inline(d, two(leaf(d, text(d, words("lc", 8)), bg="#ffffcc", padding=12), leaf(d, text(d, words("ld", 8)), padding=12))) + "\n\n"
    out += "padding per side 4 20 8 30:\n" + inline(d, two(leaf(d, text(d, words("le", 8)), bg="#ccffcc", padtop=4, padright=20, padbottom=8, padleft=30), T(d, "lf", 4))) + "\n\n"
    for name, v in (("top", 1), ("middle", 2), ("bottom", 3)):
        out += "valign %s in a tall row:\n" % name + inline(d, two(leaf(d, text(d, words("l%s" % name[0], 3)), bg="#eeeeee", valign=v), leaf(d, text(d, words("l%s" % name[0].upper(), 3)), fixedheight=100))) + "\n\n"
    for name, h in (("left", 1), ("center", 2), ("right", 3)):
        out += "halign %s, content 100 wide:\n" % name + inline(d, split(d, "V", 50, leaf(d, text(d, words("h%s" % name[0], 2)), bg="#ddddff", halign=h, contentwidth=100), T(d, "h%s" % name[0].upper(), 2))) + "\n\n"
    out += "fixedheight 24 and minheight 60:\n" + inline(d, two(leaf(d, text(d, words("lg", 10)), bg="#ffdddd", fixedheight=24), leaf(d, text(d, words("lh", 2)), bg="#ddffdd", minheight=60))) + "\n\n"
    out += "an empty cell beside a text:\n" + inline(d, two(leaf(d, None, empty=True), T(d, "li", 4))) + "\n\n"
    out += "The end of the leaf options.\n\\enddata{text,400}\n"
    write("cont-lset-leaf.ez", out)


# ---- fixtures: documents that are only an lset -----------------------------
def lset_docs():
    d = Doc(500)
    top = split(d, "H", 40, split(d, "V", 50, T(d, "da", 6), T(d, "db", 6)),
                split(d, "V", 50, T(d, "dc", 6), leaf(d, table(d), fixedheight=60), autoheight=1))
    write("cont-lset-doc.ez", top[0])
    d = Doc(600)
    top = split(d, "V", 50, leaf(d, text(d, "\n".join(words("ta%d" % k, 14) for k in range(30)))),
                leaf(d, text(d, "\n".join(words("tb%d" % k, 14) for k in range(30)))))
    write("cont-lset-doc-tall.ez", top[0])


# ---- fixture: cels ---------------------------------------------------------
def cel_doc():
    d = Doc(700)
    out = head(700, "Container fixtures: cels.")
    out += "a cel holding text:\n" + inline(d, cel(d, text(d, words("ca", 12)))) + "\n\n"
    out += "a cel holding an image:\n" + inline(d, cel(d, image(d))) + "\n\n"
    out += "a cel holding a raster:\n" + inline(d, cel(d, raster(d))) + "\n\n"
    out += "a cel holding a table:\n" + inline(d, cel(d, table(d))) + "\n\n"
    out += "a cel holding a zip:\n" + inline(d, cel(d, zipdraw(d))) + "\n\n"
    out += "a cel holding a fad:\n" + inline(d, cel(d, fad(d))) + "\n\n"
    out += "a cel holding a figure:\n" + inline(d, cel(d, figure(d))) + "\n\n"
    out += "a cel with its own size, 200 by 60, holding text:\n" + inline(d, cel(d, text(d, words("cb", 20)), desw=200, desh=60)) + "\n\n"
    out += "a cel with its own width, 150, holding text:\n" + inline(d, cel(d, text(d, words("cc", 20)), desw=150)) + "\n\n"
    out += "an invisible cel, nothing:\n" + inline(d, cel(d, text(d, words("cd", 5)), mode=1)) + "\n\n"
    out += "a cel holding a cel holding text:\n" + inline(d, cel(d, cel(d, text(d, words("ce", 6))))) + "\n\n"
    out += "a cel holding something that cannot print:\n" + inline(d, cel(d, noprint(d))) + "\n\n"
    out += "The end of the cels.\n\\enddata{text,700}\n"
    write("cont-cel.ez", out)
    d = Doc(800)
    write("cont-cel-doc.ez", cel(d, text(d, "\n".join(words("cx%d" % k, 14) for k in range(8))))[0])
    d = Doc(900)
    write("cont-cel-doc-image.ez", cel(d, image(d))[0])


# ---- fixture: page stacks --------------------------------------------------
def page_doc():
    d = Doc(1000)
    out = head(1000, "Container fixtures: page stacks.")
    out += "a page stack showing its second page:\n" + inline(d, page(d, [("First", text(d, words("pa", 6))), ("Second", text(d, words("pb", 6))), ("Third", text(d, words("pc", 6)))], 1)) + "\n\n"
    out += "a page stack showing its first page, an image second:\n" + inline(d, page(d, [("First", text(d, words("pd", 6))), ("Second", image(d))], 0)) + "\n\n"
    out += "a page stack showing a table on its last page:\n" + inline(d, page(d, [("First", text(d, words("pe", 6))), ("Second", table(d))], 1)) + "\n\n"
    out += "a page stack with a page that cannot print, between two that can:\n" + inline(d, page(d, [("First", text(d, words("pf", 6))), ("Second", noprint(d)), ("Third", text(d, words("ph", 6)))], 1)) + "\n\n"
    out += "a page stack of two that cannot print and one text, the last current:\n" + inline(d, page(d, [("A", noprint(d)), ("B", text(d, words("pi", 5))), ("C", noprint(d))], 2)) + "\n\n"
    out += "a page stack holding a cel holding text:\n" + inline(d, page(d, [("Only", cel(d, text(d, words("pg", 6))))], 0)) + "\n\n"
    out += "The end of the page stacks.\n\\enddata{text,1000}\n"
    write("cont-page.ez", out)
    d = Doc(1100)
    write("cont-page-doc.ez", page(d, [("First", text(d, words("pq", 10))),
                                       ("Second", text(d, "\n".join(words("pr%d" % k, 14) for k in range(8)))),
                                       ("Third", noprint(d)), ("Fourth", image(d)), ("Fifth", text(d, words("ps", 12)))], 1)[0])


# ---- layouts, boxes and fillers ----------------------------------------------
def layout(doc, comps):
    """a free-form layout: comps are (left, top, width, height, flag, child) in the order written (front first);
    a child of None is a component with no object, written without the flag"""
    i = doc.id()
    s = "\\begindata{layout,%d}\n" % i
    for l, t, w, h, flag, ch in comps:
        if ch is None:
            s += "<%d,%d,%d,%d>\n" % (l, t, w, h)
        else:
            s += "<%d,%d,%d,%d,%s>\n" % (l, t, w, h, flag) + ch[0]
    s += "\\enddata{layout,%d}\n" % i
    return (s, i, "layout", "layoutview")


def box(doc, child):
    i = doc.id()
    s = "\\begindata{box,%d}\n%s\\enddata{box,%d}\n" % (i, child[0] if child is not None else "", i)
    return (s, i, "box", "boxview")


def filler(doc, child=None, desw=0, desh=0):
    """a filler: empty (the screen's list of insets) or holding the child, as a cel does"""
    i = doc.id()
    s = "\\begindata{filler,%d}\n\\V 2\n" % i
    if child is None:
        s += "0 0 0 %d %d 0 \n>OBJ< \n>VIEW< \n>REF< \n" % (desw, desh)
    else:
        s += child[0] + "0 %d 0 %d %d 0 \n>OBJ< %s\n>VIEW< %s\n>REF< %s\n" % (child[1], desw, desh, child[2], child[3], child[2])
    s += "\\enddata{filler,%d}\n" % i
    return (s, i, "filler", "fillerview")


def layout_doc():
    d = Doc(1200)
    out = head(1200, "Container fixtures: layouts.")
    out += ("several children of mixed kinds:\n" + inline(d, layout(d, [
        (10, 10, 200, 60, "V", text(d, words("ya", 12))),
        (230, 10, 64, 64, "F", image(d)),
        (310, 10, 140, 60, "V", table(d)),
        (10, 84, 200, 30, "V", noprint(d)),
        (230, 84, 220, 30, "*", text(d, words("yb", 5)))])) + "\n\n")
    out += ("overlapping: a text in front of a text, a black empty component behind both:\n" + inline(d, layout(d, [
        (60, 20, 160, 44, "V", text(d, words("yc", 6))),
        (0, 0, 300, 90, "V", text(d, words("yd", 30))),
        (200, 60, 140, 60, "V", None)])) + "\n\n")
    out += ("reading order: the third is wholly inside the second, so it goes in front of it:\n" + inline(d, layout(d, [
        (300, 0, 150, 30, "V", text(d, words("ye", 4))),
        (0, 0, 280, 80, "V", text(d, words("yf", 24))),
        (40, 20, 150, 30, "V", text(d, words("yg", 6)))])) + "\n\n")
    out += ("a background (all zero) behind a component that runs out to the right and bottom edges:\n" + inline(d, layout(d, [
        (250, 40, 0, 0, "V", text(d, words("yh", 8))),
        (20, 10, 400, 30, "V", text(d, words("yi", 4))),
        (0, 0, 0, 0, "V", text(d, words("yj", 40)))])) + "\n\n")
    out += ("partly outside: a negative left and top, cut to the layout's edge:\n" + inline(d, layout(d, [
        (-40, -20, 200, 60, "V", text(d, words("yk", 12))),
        (200, 10, 120, 30, "V", text(d, words("yl", 4)))])) + "\n\n")
    out += ("wider than the column, 640 wide: scaled down to fit:\n" + inline(d, layout(d, [
        (0, 0, 300, 40, "V", text(d, words("ym", 8))),
        (320, 0, 320, 40, "V", text(d, words("yn", 8)))])) + "\n\n")
    out += "an empty layout, a blank 100 point square:\n" + inline(d, layout(d, [])) + "\n\n"
    out += "The end of the layouts.\n\\enddata{text,1200}\n"
    write("cont-layout.ez", out)


def layout_nested_doc():
    d = Doc(1300)
    out = head(1300, "Container fixtures: layouts, boxes and fillers inside each other.")
    out += ("a layout holding a box, an empty filler and a filler holding text:\n" + inline(d, layout(d, [
        (10, 10, 180, 60, "V", box(d, text(d, words("za", 6)))),
        (200, 10, 120, 110, "V", filler(d)),
        (330, 10, 130, 60, "V", filler(d, text(d, words("zb", 6))))])) + "\n\n")
    out += "a box holding a layout:\n" + inline(d, box(d, layout(d, [
        (0, 0, 200, 40, "V", text(d, words("zc", 6))),
        (220, 10, 200, 30, "V", noprint(d))]))) + "\n\n"
    out += "a box in a box:\n" + inline(d, box(d, box(d, text(d, words("zd", 8))))) + "\n\n"
    out += ("a box in an lset cell, beside a text:\n" + inline(d, split(d, "H", 50, leaf(d, box(d, text(d, words("ze", 10)))),
                                                                   T(d, "zf", 10))) + "\n\n")
    out += "a layout in a box in a layout:\n" + inline(d, layout(d, [
        (20, 10, 300, 70, "V", box(d, layout(d, [(0, 0, 140, 40, "V", text(d, words("zg", 6))),
                                                  (150, 0, 130, 40, "V", text(d, words("zh", 6)))])))])) + "\n\n"
    out += "The end of the nesting.\n\\enddata{text,1300}\n"
    write("cont-layout-nested.ez", out)


def box_docs():
    d = Doc(1400)
    out = head(1400, "Container fixtures: boxes.")
    out += "a box around text:\n" + inline(d, box(d, text(d, words("xa", 20)))) + "\n\n"
    out += "a box around an image:\n" + inline(d, box(d, image(d))) + "\n\n"
    out += "a box around a table:\n" + inline(d, box(d, table(d))) + "\n\n"
    out += "a box around something that cannot print:\n" + inline(d, box(d, noprint(d))) + "\n\n"
    out += "an empty box, which shows a filler:\n" + inline(d, box(d, None)) + "\n\n"
    out += "a box around a filler holding text:\n" + inline(d, box(d, filler(d, text(d, words("xb", 6))))) + "\n\n"
    out += "The end of the boxes.\n\\enddata{text,1400}\n"
    write("cont-box.ez", out)
    d = Doc(1500)
    out = head(1500, "Container fixtures: boxes around drawings.")
    out += "a box around a raster:\n" + inline(d, box(d, raster(d))) + "\n\n"
    out += "a box around a zip drawing:\n" + inline(d, box(d, zipdraw(d))) + "\n\n"
    out += "a box around a fad:\n" + inline(d, box(d, fad(d))) + "\n\n"
    out += "a box around a figure:\n" + inline(d, box(d, figure(d))) + "\n\n"
    out += "The end of the drawings.\n\\enddata{text,1500}\n"
    write("cont-box-kinds.ez", out)
    d = Doc(1600)
    write("cont-box-doc.ez", box(d, text(d, "\n".join(words("xd%d" % k, 14) for k in range(6))))[0])


def filler_docs():
    d = Doc(1700)
    out = head(1700, "Container fixtures: fillers.")
    out += "an empty filler, its list of insets cut at 100 points:\n" + inline(d, filler(d)) + "\n\n"
    out += "an empty filler 160 by 200, the whole list:\n" + inline(d, filler(d, desw=160, desh=200)) + "\n\n"
    out += "a filler holding text:\n" + inline(d, filler(d, text(d, words("wa", 12)))) + "\n\n"
    out += "a filler holding an image:\n" + inline(d, filler(d, image(d))) + "\n\n"
    out += "a filler holding something that cannot print:\n" + inline(d, filler(d, noprint(d))) + "\n\n"
    out += "The end of the fillers.\n\\enddata{text,1700}\n"
    write("cont-filler.ez", out)
    d = Doc(1800)
    write("cont-filler-doc.ez", filler(d)[0])
    d = Doc(1900)
    write("cont-layout-doc.ez", layout(d, [
        (20, 20, 200, 80, "V", text(d, words("vb", 16))),
        (240, 20, 64, 64, "V", image(d)),
        (20, 120, 400, 40, "V", text(d, words("vc", 10))),
        (320, 20, 100, 60, "V", None)])[0])


def main():
    split_doc()
    nested_doc()
    kinds_doc()
    leaf_doc()
    lset_docs()
    cel_doc()
    page_doc()
    layout_doc()
    layout_nested_doc()
    box_docs()
    filler_docs()


if __name__ == "__main__":
    main()
