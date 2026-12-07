import sys
nid = [20000]
def new():
    nid[0] += 1
    return nid[0]

def attrs(**kw):
    order = ["shade", "color", "linewidth", "rrectcorner", "fontsize", "fontstyle", "fontfamily", "textpos"]
    s = "\\figattr{\n"
    for k in order:
        if k in kw:
            s += "%s:%s\n" % (k, kw[k])
    return s + "}\n"

def obj(cls, body, **kw):
    i = new()
    return "\\begindata{%s,%d}\n%s%s$endatt\n\\enddata{%s,%d}\n" % (cls, i, attrs(**kw), body, cls, i)

def rect(x, y, w, h, **kw): return obj("figorect", "$ %d %d\n$ %d %d\n" % (x, y, w, h), **kw)
def rrect(x, y, w, h, **kw): return obj("figorrec", "$ %d %d\n$ %d %d\n" % (x, y, w, h), **kw)
def ell(x, y, w, h, **kw): return obj("figoell", "$ %d %d\n$ %d %d\n" % (x, y, w, h), **kw)

def poly(cls, pts, closed, **kw):
    x0, y0 = pts[0]
    b = "$$ %d %d 0 0\n$ %d %d\n" % (1 if closed else 0, len(pts), x0, y0)
    for x, y in pts[1:]:
        b += "$ %d %d\n" % (x - x0, y - y0)
    return obj(cls, b, **kw)

def plin(pts, closed=False, **kw): return poly("figoplin", pts, closed, **kw)
def spli(pts, closed=False, **kw): return poly("figospli", pts, closed, **kw)

def text(x, y, s, **kw):
    e = ""
    for ch in s:
        o = ord(ch)
        if ch in "\\=" or not (33 <= o <= 126):
            e += "=%03o" % o
        else:
            e += ch
    e += "=000"
    return obj("figotext", "$ %d %d\n$ 0 0\n%s\n" % (x, y, e), **kw)

def group(children, bbox=(0, 61, 102, 2720, 2063), **kw):
    i = new()
    return "\\begindata{figogrp,%d}\n%s$ %d %d %d %d %d\n$endatt\n\\enddata{figogrp,%d}\n%s#end\n" % (
        i, attrs(**kw), bbox[0], bbox[1], bbox[2], bbox[3], bbox[4], i, "".join(children))

def figure(children, origin=(0, 0), pscale=(1.0, 1.0)):
    i = new()
    root = "\\begindata{figogrp,%d}\n\\figattr{\n}\n$ 0 0 0 0 0\n$endatt\n\\enddata{figogrp,%d}\n" % (new(), nid[0])
    return "\\begindata{figure,%d}\n$origin %d %d\n$printscale %f %f\n#none\n%s%s#end\n\\enddata{figure,%d}\n" % (
        i, origin[0], origin[1], pscale[0], pscale[1], root, "".join(children), i), i

def ins(x, y, w, h, inner, **kw):
    return obj("figoins", "$ %d %d\n$ %d %d\n%s" % (x, y, w, h, inner), **kw)

def view(fig_id):
    return "\\view{figview,%d,%d,416,301}\n" % (fig_id, new())

def doc(parts):
    return "\\begindata{text,100}\n\\textdsversion{12}\n\\template{default}\n" + "".join(parts) + "\\enddata{text,100}\n"

def place(label, figtuple):
    s, i = figtuple
    return label + s + view(i) + "\n"

C = []
# ---- shapes: shades, colours, line widths, corners, ellipses, polylines, splines
ch = []
for k, sh in enumerate(range(-1, 9)):
    ch.append(rect(100 + 330 * k, 100, 250, 250, shade=sh, color="black", linewidth=1))
ch.append(rect(100, 450, 250, 250, shade=8, color="red", linewidth=1))
ch.append(rect(430, 450, 250, 250, shade=4, color="blue", linewidth=1))
ch.append(rect(760, 450, 250, 250, shade=2, color="green", linewidth=1))
ch.append(rect(1090, 450, 250, 250, shade=-1, color="red", linewidth=3))
for k, lw in enumerate((0, 1, 3, 8)):
    ch.append(rect(1500 + 330 * k, 450, 250, 250, shade=-1, color="black", linewidth=lw))
ch.append(rect(3100 + 250, 450 + 250, -250, -250, shade=1, color="black", linewidth=1))   # drawn backwards
for k, cr in enumerate((0, 4, 12, 100)):
    ch.append(rrect(100 + 500 * k, 800, 400, 250, shade=-1 if k < 3 else 2, color="black", linewidth=2, rrectcorner=cr))
ch.append(ell(2200, 800, 250, 250, shade=-1, color="black", linewidth=1))
ch.append(ell(2550, 800, 500, 200, shade=4, color="black", linewidth=1))
ch.append(ell(3150, 800, 200, 300, shade=-1, color="blue", linewidth=2))
ch.append(plin([(100, 1250), (400, 1450), (700, 1250)], False, shade=-1, color="black", linewidth=0))
ch.append(plin([(800, 1250), (1000, 1450), (1200, 1250), (1400, 1450)], False, shade=-1, color="black", linewidth=1))
ch.append(plin([(1500, 1450), (1800, 1450), (1650, 1250)], True, shade=2, color="black", linewidth=1))
ch.append(plin([(2000, 1250), (2300, 1250), (2400, 1400), (2150, 1500), (1950, 1400)], True, shade=6, color="green", linewidth=3))
ch.append(plin([(2600, 1250), (2900, 1250), (2900, 1450), (2600, 1450)], True, shade=-1, color="black", linewidth=2))
ch.append(spli([(100, 1750), (300, 1600), (500, 1900), (700, 1700), (900, 1850)], False, shade=-1, color="black", linewidth=1))
ch.append(spli([(1100, 1700), (1400, 1600), (1700, 1750), (1500, 1950), (1250, 1900)], True, shade=3, color="black", linewidth=1))
ch.append(spli([(1900, 1850), (2200, 1650), (2500, 1950), (2800, 1700)], False, shade=-1, color="blue", linewidth=4))
C.append(("Shapes: ", figure(ch)))

# ---- text: families, styles, sizes, alignments, multi-line, colours
ch = []
for k, fam in enumerate(("andy", "andysans", "andytype", "andysymbol")):
    ch.append(text(100 + 900 * k, 200, "Fam%d abc" % k, fontfamily=fam, fontsize=12, fontstyle=0, textpos=1, color="black", shade=0, linewidth=1))
for k, st in enumerate((0, 1, 2, 3)):
    ch.append(text(100 + 900 * k, 450, "Style%d" % st, fontfamily="andysans", fontsize=14, fontstyle=st, textpos=1, color="black", shade=0, linewidth=1))
for k, sz in enumerate((8, 12, 18, 24)):
    ch.append(text(100 + 900 * k, 750, "Size%d" % sz, fontfamily="andy", fontsize=sz, fontstyle=0, textpos=1, color="black", shade=0, linewidth=1))
for k, (pos, nm) in enumerate(((1, "LeftAlign"), (0, "CenterAlign"), (2, "RightAlign"))):
    ch.append(text(1800, 1000 + 250 * k, nm, fontfamily="andysans", fontsize=14, fontstyle=0, textpos=pos, color="black", shade=0, linewidth=1))
ch.append(text(500, 1000, "Multi one\nMulti two\nMulti three", fontfamily="andy", fontsize=14, fontstyle=0, textpos=0, color="black", shade=0, linewidth=1))
ch.append(text(2600, 1000, "Red words", fontfamily="andysans", fontsize=16, fontstyle=1, textpos=1, color="red", shade=0, linewidth=1))
ch.append(text(2600, 1300, "Blue words", fontfamily="andysans", fontsize=16, fontstyle=2, textpos=1, color="blue", shade=0, linewidth=1))
C.append(("Text: ", figure(ch)))

# ---- groups: nested, inheriting attributes
inner = group([rrect(1500, 700, 500, 300)], bbox=(0, 1500, 700, 500, 300), shade=6)
g1 = group([rect(100, 200, 500, 400), ell(700, 200, 500, 400),
            rect(1300, 200, 500, 400, color="blue"), inner],
           bbox=(0, 100, 200, 1900, 800), color="red", shade=3, linewidth=2, rrectcorner=20)
ch = [g1, rect(2200, 200, 500, 400, shade=-1, color="black", linewidth=1)]
C.append(("Groups: ", figure(ch)))

# ---- empty figure, scaled print (printscale 0.5), origin offset
C.append(("Empty: ", figure([])))
ch = [rect(1000, 1000, 800, 400, shade=2, color="black", linewidth=1), text(1000, 1600, "Half size", fontfamily="andysans", fontsize=12, fontstyle=0, textpos=1, color="black", shade=0, linewidth=1)]
C.append(("Printscale: ", figure(ch, origin=(800, 800), pscale=(0.5, 0.5))))

# ---- wider than the page
ch = [rect(100, 100, 6200, 300, shade=1, color="black", linewidth=1),
      text(6100, 600, "WideRightEnd", fontfamily="andysans", fontsize=12, fontstyle=0, textpos=2, color="black", shade=0, linewidth=1),
      text(200, 600, "WideLeftEnd", fontfamily="andysans", fontsize=12, fontstyle=0, textpos=1, color="black", shade=0, linewidth=1)]
C.append(("Wide: ", figure(ch)))

# ---- taller than a page
ch = [text(200, 200, "TallTopMark", fontfamily="andysans", fontsize=12, fontstyle=0, textpos=1, color="black", shade=0, linewidth=1),
      rect(100, 100, 800, 7000, shade=-1, color="black", linewidth=1),
      text(200, 6900, "TallBottomMark", fontfamily="andysans", fontsize=12, fontstyle=0, textpos=1, color="black", shade=0, linewidth=1)]
C.append(("Tall: ", figure(ch)))

# ---- insets inside a figure
txt = "\\begindata{text,%d}\n\\textdsversion{12}\n\\template{default}\nInner words in the figure.\n\\enddata{text,%d}\n"
tid = new()
# fad: the inset that cannot be printed yet (it was calc until calc learned to print)
calc1 = "\\begindata{fad,%d}\n$N icon12\n$C 30\n$T 0\n$L andy25\n$P 0,0,420,128\n$F\n$A 19,113 -1,76\n$V 113,32 137,103\n$V 113,32 182,11\n$S 145,49\nCarnegie\n$$\n\\enddata{fad,%d}\n"
tbl = "\\begindata{table,%d}\n\\cols 60 60\n-\t-\t\n| ^TblA\t| ^TblB\t| \n-\t-\t\n\\enddata{table,%d}\n"
c2 = new()
innerfig, inner_id = figure([rect(100, 100, 1200, 500, shade=1, color="black", linewidth=1),
                              text(150, 400, "Deep label", fontfamily="andysans", fontsize=12, fontstyle=0, textpos=1, color="black", shade=0, linewidth=1),
                              ins(150, 450, 600, 150, calc1 % (c2, c2), shade=-1, color="black", linewidth=1)])
tb = new()
ch = [ins(200, 200, 1200, 400, txt % (tid, tid), shade=-1, color="black", linewidth=1),
      ins(1600, 200, 1400, 700, innerfig, shade=-1, color="black", linewidth=1),
      ins(200, 800, 1200, 300, calc1 % (new(), nid[0]), shade=-1, color="black", linewidth=1),
      ins(200, 1250, 1500, 300, tbl % (tb, tb), shade=-1, color="black", linewidth=1)]
C.append(("Insets: ", figure(ch)))

parts = []
for label, ft in C:
    parts.append(place(label, ft))
    parts.append("\n")
parts.append("The end of the figures.\n")
sys.stdout.write(doc(parts))
