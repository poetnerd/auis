import sys
nid = [30000]
def new():
    nid[0] += 1
    return nid[0]

def table(body, cols=None, rows=None):
    i = new()
    s = "\\begindata{table,%d}\n" % i
    if rows:
        s += "\\rows " + " ".join(str(r) for r in rows) + "\n"
    if cols:
        s += "\\cols " + " ".join(str(c) for c in cols) + "\n"
    return s + body + "\\enddata{table,%d}\n" % i, i

def place(label, t):
    s, i = t
    return "%s %s\\view{spread,%d,%d,0,0}\n\n" % (label, s, i, new())

def edge(spec):
    # spec string over columns: '-' black, '=' joined, '.' none
    out = []
    last = max([k for k, ch in enumerate(spec) if ch in "-="] + [-1])
    for k in range(last + 1):
        ch = spec[k]
        out.append(ch if ch in "-=" else "")
    return "\t".join(out) + "\n"

def row(cells, right=True):
    # each cell is already prefixed ("| " for a left rule, "= " for joined)
    s = "\t".join(cells)
    if right:
        s += "\t| "
    return s + "\n"

parts = []

# 1 ---- number formats, precision, errors, formulas
R = []
R.append(edge("----"))
R.append(row(["| 'general F4", "| {G4} 3.14159", "| {F8} 3.14159265", "| {F2} 123456789"]))
R.append(edge("----"))
R.append(row(["| 'general trims zeros", "| {G4} 2.5"]))
R.append(row(["| 'fixed F3", "| {F3} 2.5"]))
R.append(row(["| 'exponential E2", "| {E2} 1234.5"]))
R.append(row(["| 'percent %1", "| {%1} 0.256"]))
R.append(row(["| 'currency", "| $1234.5"]))
R.append(row(["| 'currency 0 places", "| {$0} 1234.7"]))
R.append(row(["| 'date dd mmm yyyy", "| {Q} 35000"]))
R.append(row(["| 'date mmm yyyy", "| {R} 35000"]))
R.append(row(["| 'date dd mmm", "| {S} 35000"]))
R.append(row(["| 'default precision", "| 3.14159"]))
R.append(row(["| 'hbar 0.5", "| {H} 0.5"]))
R.append(row(["| 'hbar -0.25", "| {H} -0.25"]))
R.append(row(["| 'hbar 3 (clamped)", "| {H} 3"]))
R.append(row(["| 'vbar 0.75", "| {V} 0.75"]))
R.append(row(["| 'vbar -0.5", "| {V} -0.5"]))
R.append(row(["| 'vbar -3 (clamped)", "| {V} -3"]))
R.append(row(["| 'sum", "| {F1} =sum([5,2]:[6,2])"]))
R.append(row(["| 'max minus min", "| {F0} =max([5,2]:[6,2])-min([5,2]:[6,2])"]))
R.append(row(["| 'functions", "| {F0} =sqrt(16)+abs(-2)+floor(2.7)+mod(7,3)"]))
R.append(row(["| 'division by zero", "| =1/0"]))
R.append(row(["| 'syntax error", "| =1+"]))
R.append(row(["| 'unknown function", "| =nosuchfun(1)"]))
R.append(row(["| 'error function", "| =error()"]))
R.append(row(["| 'square root of minus one", "| =sqrt(-1)"]))
R.append(row(["| 'text reference", "| =[1,1]+1"]))
R.append(row(["| 'locked cell", "| {G L} 7"]))
R.append(edge("----"))
parts.append(place("Formats:", table("".join(R), cols=[150, 190, 50, 20])))

# 2 ---- justification and long text
R = []
R.append(edge("---"))
R.append(row(["| 'Left", "| ^Center", "| \"Right"]))
R.append(edge("---"))
R.append(row(["| Plain", "| ^Mid", "| \"End"]))
R.append(row(["| 'a", "| ^b", "| \"c"]))
R.append(edge("---"))
parts.append(place("Justify:", table("".join(R), cols=[100, 100, 100])))
R = []
R.append(edge("--"))
R.append(row(["| 'Overflowing text is clipped here", "| \"Right overflow text is clipped"]))
R.append(edge("--"))
parts.append(place("Clip:", table("".join(R), cols=[40, 40])))

# 3 ---- joined cells
R = []
R.append(edge("---"))
R.append(row(["| ^Joined across three", "= ", "= "]))
R.append(edge("---"))
R.append(row(["| 'Tall joined", "| 'b1", "| 'c1"]))
R.append(edge("=--"))
R.append(row(["| ", "| 'b2", "| 'c2"]))
R.append(edge("---"))
R.append(row(["| ^Block", "= ", "| 'x"]))
R.append(edge("==-"))
R.append(row(["| ", "= ", "| 'y"]))
R.append(edge("---"))
parts.append(place("Joined:", table("".join(R), cols=[90, 90, 90])))

# 4 ---- rule styles: every edge kind
R = []
R.append(edge("-.-"))
R.append(row(["| 'r1c1", "'r1c2", "| 'r1c3"], right=False))
R.append(edge("..-"))
R.append(row(["'r2c1", "| 'r2c2", "'r2c3"]))
R.append(edge(".-."))
R.append(row(["'r3c1", "'r3c2", "'r3c3"], right=False))
parts.append(place("Rules:", table("".join(R), cols=[70, 70, 70])))
R = []
R.append(row(["'no", "'rules", "'at all"], right=False))
R.append(row(["'in", "'this", "'table"], right=False))
parts.append(place("Ghost:", table("".join(R), cols=[70, 70, 70])))

# 5 ---- column widths and row heights
R = []
R.append(edge("---"))
R.append(row(["| 'narrow", "| 'medium width", "| 'a wide column holds this"]))
R.append(edge("---"))
R.append(row(["| 'tall", "| 'row", "| 'height 40"]))
R.append(edge("---"))
R.append(row(["| 'after", "| 'the", "| 'tall row"]))
R.append(edge("---"))
parts.append(place("Sizes:", table("".join(R), cols=[50, 100, 180], rows=[0, 40, 0])))

# 6 ---- wider than the page (scaled)
R = []
R.append(edge("---"))
R.append(row(["| 'WideLeftCell", "| ^WideMiddleCell", "| \"WideRightCell"]))
R.append(edge("---"))
parts.append(place("Wide:", table("".join(R), cols=[200, 200, 200])))

# 7 ---- insets in cells: text, figure, nested table (with a calc), calc
tid = new()
txt = "\\begindata{text,%d}\n\\textdsversion{12}\n\\template{default}\nCell text inset.\n\\enddata{text,%d}\n" % (tid, tid)
fid = new(); rid = new(); gid = new(); tx = new(); rg = new()
fig = ("\\begindata{figure,%d}\n$origin 0 0\n$printscale 1.000000 1.000000\n#none\n"
       "\\begindata{figogrp,%d}\n\\figattr{\n}\n$ 0 0 0 0 0\n$endatt\n\\enddata{figogrp,%d}\n"
       "\\begindata{figorect,%d}\n\\figattr{\nshade:3\ncolor:black\nlinewidth:1\n}\n$ 100 100\n$ 400 200\n$endatt\n\\enddata{figorect,%d}\n"
       "\\begindata{figotext,%d}\n\\figattr{\nshade:0\ncolor:black\nlinewidth:1\nfontsize:12\nfontstyle:0\nfontfamily:andysans\ntextpos:1\n}\n$ 120 300\n$ 0 0\nCellFig=000\n$endatt\n\\enddata{figotext,%d}\n"
       "#end\n\\enddata{figure,%d}\n") % (fid, rid, rid, gid, gid, tx, tx, fid)
c1 = new(); c2 = new()
# fad: the inset that cannot be printed yet (it was calc until calc learned to print)
calc = "\\begindata{fad,%d}\n$N icon12\n$C 30\n$T 0\n$L andy25\n$P 0,0,420,128\n$F\n$A 19,113 -1,76\n$V 113,32 137,103\n$V 113,32 182,11\n$S 145,49\nCarnegie\n$$\n\\enddata{fad,%d}\n"
inner, inner_id = table("-\t-\t\n| 'InnerA\t| " + calc % (c1, c1) + "\t| \n-\t-\t\n", cols=[60, 60])
body = ("-\t-\t\n"
        "| 'TextInset\t| " + txt + "\t| \n"
        "-\t-\t\n"
        "| 'FigureInset\t| " + fig + "\t| \n"
        "-\t-\t\n"
        "| 'NestedTable\t| " + inner + "\t| \n"
        "-\t-\t\n"
        "| 'FadInset\t| " + calc % (c2, c2) + "\t| \n"
        "-\t-\t\n")
parts.append(place("Insets:", table(body, cols=[90, 150])))

# 8 ---- taller than the page
R = []
R.append(edge("--"))
for k in range(1, 71):
    R.append(row(["| 'TallRow%02d" % k, "| {F0} %d" % (k * 10)]))
R.append(edge("--"))
parts.append(place("Tall:", table("".join(R), cols=[100, 60])))

sys.stdout.write("\\begindata{text,100}\n\\textdsversion{12}\n\\template{default}\n" + "".join(parts) + "The end of the tables.\n\\enddata{text,100}\n")
