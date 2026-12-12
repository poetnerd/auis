#!/usr/bin/env python3
"""Writes the ps (embedded PostScript) inset fixtures, text/inset-ps*.ez.

A ps inset holds its program in a child text; its header line is
"iconw iconh haschild pwidth pheight", the last two the print size in
points.  In the text datastream a newline after a non-empty line is
written as an empty line, and backslash and braces are quoted.
Run from anywhere; rewrites the files in place."""
import os

HERE = os.path.dirname(os.path.abspath(__file__))
TEXT = os.path.join(HERE, "text")

VECTOR = r"""%!PS-Adobe-3.0 EPSF-3.0
%%BoundingBox: 100 200 300 300
%%Title: vector test figure
%%EndComments
% a frame, a disc, a diagonal that runs far outside the box, and a label
0 0 1 setrgbcolor 2 setlinewidth
102 202 196 96 rectstroke
1 0 0 setrgbcolor
newpath 150 250 30 0 360 arc fill
0 0.6 0 setrgbcolor 4 setlinewidth
newpath 0 0 moveto 1000 1000 lineto stroke
0 setgray
/Helvetica findfont 12 scalefont setfont
185 262 moveto (Vector PS figure) show
%%EOF"""

NOBBOX = r"""% no bounding box: the print size, 150 by 80 points, is the picture
0.9 0.6 0.2 setrgbcolor 0 0 150 80 rectfill
0 setgray 1 setlinewidth 0.5 0.5 149 79 rectstroke
/Times-Roman findfont 16 scalefont setfont
12 32 moveto (No bounding box) show"""

SHOWPAGE = r"""%!PS-Adobe-3.0 EPSF-3.0
%%BoundingBox: 0 0 200 60
/Helvetica findfont 14 scalefont setfont
10 36 moveto (Before showpage) show
showpage
10 12 moveto (After showpage) show
0 0 1 setrgbcolor 1 setlinewidth 0.5 0.5 199 59 rectstroke
showpage"""

def image_code():
    rows = []
    for y in range(16):
        rows.append("".join("%02x" % ((x * 16 + y * 8) & 255) for x in range(16)))
    hexdata = "\n".join(rows[i] + rows[i + 1] for i in range(0, 16, 2))
    return ("%!PS-Adobe-3.0 EPSF-3.0\n%%BoundingBox: 0 0 120 130\n"
            "gsave 10 10 translate 100 100 scale\n"
            "16 16 8 [16 0 0 -16 0 16] {<\n" + hexdata + "\n>} image\ngrestore\n"
            "/Helvetica findfont 10 scalefont setfont 10 116 moveto (Image PS figure) show")

WIDE = r"""%!PS-Adobe-3.0 EPSF-3.0
%%BoundingBox: 0 0 720 100
0.2 0.5 0.9 setrgbcolor 0 0 720 100 rectfill
1 setgray /Helvetica-Bold findfont 28 scalefont setfont
20 38 moveto (Wide figure scaled to the column) show
0 setgray 3 setlinewidth 1.5 1.5 717 97 rectstroke"""

FIRST = r"""%!PS-Adobe-3.0 EPSF-3.0
%%BoundingBox: 0 0 140 50
0 0.5 0 setrgbcolor 1 setlinewidth 1 1 138 48 rectstroke
0 setgray /Courier findfont 12 scalefont setfont 8 20 moveto (First picture) show"""

SECOND = r"""%!PS-Adobe-3.0 EPSF-3.0
%%BoundingBox: 0 0 160 60
0.6 0 0.6 setrgbcolor newpath 0 0 moveto 160 60 lineto 0 60 lineto closepath fill
0 setgray /Times-Bold findfont 14 scalefont setfont 70 10 moveto (Second picture) show"""

DOC = r"""%!PS-Adobe-3.0 EPSF-3.0
%%BoundingBox: 0 0 300 200
0.95 0.9 0.6 setrgbcolor 0 0 300 200 rectfill
0 setgray 2 setlinewidth 1 1 298 198 rectstroke
newpath 150 100 60 0 360 arc stroke
/Helvetica findfont 18 scalefont setfont 40 20 moveto (Only a PostScript inset) show"""

BAD = r"""% this program fails: the operator does not exist
0 0 moveto 100 100 lineto stroke
notanoperatorxyz"""


def quote(code):
    code = code.replace("\\", "\\\\").replace("{", "\\{").replace("}", "\\}")
    out = []
    for line in code.split("\n"):
        out.append(line + "\n\n" if line else "\n")
    return "".join(out)


def psinset(ident, code, pw, ph, title="PostScript"):
    child = ("\\begindata{text,%d}\n\\textdsversion{12}\n" % (ident + 1)) + quote(code) + \
            "\\enddata{text,%d}\n" % (ident + 1)
    if not code:
        child = "\\begindata{text,%d}\n\\textdsversion{12}\n\\enddata{text,%d}\n" % (ident + 1, ident + 1)
    return ("\\begindata{ps,%d}\n438 244 1 %d %d \n\\title{%s}\n" % (ident, pw, ph, title) + child +
            "\\enddata{ps,%d}\n" % ident)


def view(ident):
    return "\\view{psview,%d,%d,0,0}" % (ident, ident + 2)


def text_doc(body):
    return "\\begindata{text,100}\n\\textdsversion{12}\n\\template{default}\n" + body + "\\enddata{text,100}\n"


def para(s):
    return s + "\n\n"


def inline_doc(stem, items, before, after):
    """items: (ident, code, pw, ph); each inset in its own paragraph"""
    body = para(before)
    for ident, code, pw, ph in items:
        body += psinset(ident, code, pw, ph) + view(ident) + "\n\n"
    body += para(after)
    return body


def write(name, data):
    with open(os.path.join(TEXT, name), "w", encoding="latin-1") as f:
        f.write(data)


def main():
    write("inset-ps.ez", text_doc(
        para("Paragraph 1 of the ps fixture: the PostScript figure below draws a frame, a disc and a label.") +
        "The figure " + psinset(40100, VECTOR, 200, 100) + view(40100) + " sits inline in this line.\n\n" +
        para("Paragraph 3 follows the figure and ends the document.")))
    write("inset-ps-nobbox.ez", text_doc(inline_doc("nobbox", [(40200, NOBBOX, 150, 80)],
        "A ps inset without a bounding box prints at its print size, 150 by 80 points.",
        "The text after the picture.")))
    write("inset-ps-showpage.ez", text_doc(inline_doc("showpage", [(40300, SHOWPAGE, 200, 60)],
        "A ps inset whose program calls showpage twice still prints one picture.",
        "The text after the picture, on the same page.")))
    write("inset-ps-image.ez", text_doc(inline_doc("image", [(40400, image_code(), 120, 130)],
        "A ps inset whose program draws a sampled gray image.",
        "The text after the picture.")))
    write("inset-ps-wide.ez", text_doc(inline_doc("wide", [(40500, WIDE, 720, 100)],
        "A ps inset 720 points wide is scaled down to the width of the column.",
        "The text after the picture.")))
    write("inset-ps-two.ez", text_doc(inline_doc("two", [(40600, FIRST, 140, 50), (40700, SECOND, 160, 60)],
        "Two ps insets in one document, one after the other.",
        "The text after the pictures.")))
    write("inset-ps-doc.ez", psinset(40800, DOC, 300, 200) )
    write("inset-ps-empty.ez", text_doc(inline_doc("empty", [(40900, "", 200, 80)],
        "A ps inset with no program prints a placeholder at its print size.",
        "The text after the placeholder.")))
    write("inset-ps-bad.ez", text_doc(inline_doc("bad", [(41000, BAD, 180, 70)],
        "A ps inset whose program has an error prints a placeholder at its print size.",
        "The text after the placeholder.")))


if __name__ == "__main__":
    main()
