#!/usr/bin/env python3
"""Writes the fad fixtures in text/: one drawing for every kind of element a
fad holds (lines, boxes, labels in every label font, icons from each icon
font, an animation button, a font that is not installed), the picture sizes,
a drawing that reaches outside its box, several frames, an inset in a table
cell and a document that is only a fad.  Run it from anywhere; the fixtures
are checked in, this is how they were made.  check-text.py reads the tables
below and its own reading of the datastream."""
import os

here = os.path.dirname(os.path.abspath(__file__))

# An element of a frame:
#   ("V", x1, y1, x2, y2)       a line
#   ("B", x1, y1, x2, y2)       a box with those two corners
#   ("A", x1, y1, x2, y2)       an animation-mode vector: a line unless its end is an icon
#   ("S", x, y, text)           a label, the left end of its baseline at x, y
#   ("I", x, y, font, code)     an icon: font is the 1-based number of the font in $N lines
#   ("AI", x, y, font, code)    an animation button: an icon vector in animation mode
# A drawing is a dict: frames (lists of elements), icons (the $N fonts), font
# (the label font, $L), desw and desh ($P: the size the picture asks for).


def F(frames, icons=(), font="andy12", desw=20000, desh=110):
    if frames and not isinstance(frames[0], list):
        frames = [frames]
    return {"frames": frames, "icons": list(icons), "font": font, "desw": desw, "desh": desh}


def labels(font):
    return F([("S", 10, 20, "Plain label"), ("S", 10, 50, "Another one, lower"),
              ("S", 200, 80, "(parens) and ) a backslash \\ here"), ("S", 330, 20, "x")], font=font)


ICON12 = "icon12"
ALL = [
    ("lines", F([("V", 10, 20, 200, 20), ("V", 10, 30, 10, 100), ("V", 20, 30, 120, 100), ("V", 300, 20, 250, 90),
                 ("V", 60, 40, 60, 40), ("V", 400, 100, 380, 30), ("V", 30, 60, 30, 60)])),
    ("boxes", F([("B", 10, 10, 100, 60), ("B", 200, 90, 150, 30), ("B", 300, 10, 360, 10), ("B", 400, 20, 406, 27),
                 ("B", 20, 70, 20, 100)])),
    ("labels-andy12", labels("andy12")),
    ("labels-andy14b", labels("andy14b")),
    ("labels-andysans10", labels("andysans10")),
    ("labels-andysans12i", labels("andysans12i")),
    ("labels-andytype12", labels("andytype12")),
    ("labels-andy18bi", labels("andy18bi")),
    ("labels-empty", F([("S", 10, 20, ""), ("S", 10, 50, "after an empty label")])),
    ("icons-icon12", F([("I", 20, 30, 1, 33), ("I", 60, 30, 1, 39), ("I", 100, 30, 1, 40), ("I", 140, 30, 1, 41),
                        ("I", 180, 30, 1, 42), ("I", 230, 60, 1, 76), ("I", 280, 60, 1, 35), ("I", 320, 60, 1, 36)],
                       icons=[ICON12])),
    ("icons-con10", F([("I", 20, 25, 1, 48), ("I", 80, 25, 1, 49), ("I", 140, 25, 1, 50)], icons=["con10"], desh=70)),
    ("icons-con12", F([("I", 20, 10, 1, 48), ("I", 80, 10, 1, 49)], icons=["con12"], desh=70)),
    ("icons-two-fonts", F([("I", 20, 40, 1, 33), ("I", 80, 25, 2, 48), ("I", 150, 60, 1, 76), ("I", 200, 25, 2, 49)],
                          icons=[ICON12, "con10"], desh=80)),
    ("icons-missing-font", F([("I", 20, 40, 1, 97), ("I", 100, 40, 2, 33), ("S", 150, 40, "label beside")],
                             icons=["nosuch12", ICON12])),
    ("animate", F([("AI", 50, 60, 1, 76), ("A", 100, 10, 200, 80), ("V", 220, 10, 300, 80)], icons=[ICON12])),
    ("mixed", F([("V", 10, 10, 440, 10), ("B", 20, 20, 200, 120), ("S", 30, 60, "label over a box"),
                 ("I", 60, 100, 1, 33), ("V", 20, 20, 200, 120), ("I", 100, 100, 2, 48), ("S", 250, 40, "second label"),
                 ("B", 240, 20, 420, 120), ("AI", 330, 100, 1, 76), ("V", 10, 200, 440, 230)],
                icons=[ICON12, "con10"], font="andysans12b", desh=256)),
    ("size-small", F([("B", 5, 5, 190, 70), ("S", 15, 30, "small"), ("I", 100, 40, 1, 33), ("V", 15, 60, 180, 40)],
                     icons=[ICON12], desw=200, desh=80)),
    ("size-clipped", F([("B", 10, 10, 300, 100), ("S", 20, 40, "wider than the picture"), ("V", 10, 10, 300, 100),
                        ("I", 200, 60, 1, 33)], icons=[ICON12], desw=120, desh=60)),
    # a frame of its own width, 600, wider than the column: the whole frame is scaled to the column (and the box is as tall as the scaled frame)
    ("wide", F([("V", 10, 10, 590, 190), ("B", 20, 20, 560, 180), ("S", 100, 100, "scaled whole"), ("I", 300, 100, 1, 76)],
               icons=[ICON12], desw=600, desh=200)),
    # like the "Hello" drawings in the tree: an explicit small frame with zero-length anchor points and an icon sentinel far outside it
    ("anchors-outside", F([("S", 10, 30, "Hello"), ("B", 10, 40, 100, 90), ("V", 2000, 2000, 2000, 2000), ("V", 900, 700, 900, 700),
                           ("I", 3000, 3000, 1, -1)], desw=420, desh=128)),
    # like src/ams/demo/d10: the default frame, a label below its 256 points that the screen never shows
    ("label-below-frame", F([("S", 10, 50, "visible label"), ("B", 10, 70, 200, 120), ("S", 10, 300, "abandoned draft label below the frame")],
                            desh=256)),
    ("wide-label", F([("S", 380, 30, "a label that runs past the column edge"), ("V", 10, 80, 100, 80)])),
    ("empty", F([], desh=40)),
]

# several frames: only the first is on the page
FRAMES = F([[("S", 10, 30, "Frame one"), ("B", 10, 40, 120, 90), ("V", 130, 40, 230, 90)],
            [("S", 10, 30, "Frame two"), ("B", 40, 40, 150, 90)],
            [("S", 10, 30, "Frame three"), ("V", 10, 10, 100, 100)],
            []], desh=120)

# the small one used in the first fixtures
SMALL = F([("S", 10, 20, "Hello"), ("B", 10, 30, 120, 70), ("V", 130, 30, 200, 70), ("I", 230, 50, 1, 33)],
          icons=[ICON12], desh=90)
SMALL2 = F([("V", 10, 10, 200, 60), ("S", 10, 80, "A second drawing")], desh=100)
CELL = F([("B", 5, 5, 70, 40), ("S", 10, 25, "cell"), ("I", 90, 40, 1, 33)], icons=[ICON12], desw=130, desh=60)
DOC = F([("S", 20, 30, "A document that is only a fad"), ("B", 20, 40, 200, 100), ("V", 20, 110, 200, 140),
         ("I", 240, 80, 1, 76)], icons=[ICON12], desh=256)


def fad(uid, d, view=True):
    s = "\\begindata{fad,%d}\n" % uid
    for n in d["icons"]:
        s += "$N %s\n" % n
    s += "$C 10\n$T 30\n$L %s\n$P 0,0,%d,%d\n" % (d["font"], d["desw"], d["desh"])
    for fr in d["frames"] or [[]]:
        s += "$F\n"
        for e in fr:
            k = e[0]
            if k in ("V", "B", "A"):
                s += "$%s %d,%d %d,%d\n" % (k, e[1], e[2], e[3], e[4])
            elif k in ("I", "AI"):
                s += "$%s %d,%d %d,%d\n" % ("V" if k == "I" else "A", e[1], e[2], -e[3], e[4])
            else:
                s += "$S %d,%d\n%s\n" % (e[1], e[2], e[3])
    s += "$$\n\\enddata{fad,%d}" % uid
    if view:
        s += "\n\\view{fadview,%d,%d,0,0}" % (uid, uid + 1)
    return s


def write(name, text):
    open(os.path.join(here, "text", name), "w").write(text)


def head(tid, title):
    return "\\begindata{text,%d}\n\\textdsversion{12}\n\\template{default}\n%s\n\n" % (tid, title)


def main():
    out = head(34000, "A fad inset in text.")
    out += "Before the inset.\n\nThe drawing here: " + fad(34010, SMALL) + " and text after it.\n\n"
    out += "A second paragraph, then a drawing with only a line and a label:\n\n" + fad(34020, SMALL2) + "\n\nThe end.\n\\enddata{text,34000}\n"
    write("inset-fad.ez", out)

    out = head(34100, "Every kind of element a fad can hold.")
    uid = 34110
    for name, d in ALL:
        out += "%s: " % name + fad(uid, d) + " end.\n\n"
        uid += 10
    out += "The end of the drawings.\n\\enddata{text,34100}\n"
    write("inset-fad-all.ez", out)

    out = head(34500, "A fad with four frames: only the first prints.")
    out += "Frames:\n\n" + fad(34510, FRAMES) + "\n\nText after the frames.\n\\enddata{text,34500}\n"
    write("inset-fad-frames.ez", out)

    out = head(34600, "A fad in a table cell.")
    out += "Before the table.\n\n"
    out += "\\begindata{table,34610}\n\\cols 80 150 80\n-\t-\t-\t\n| ^Label\t| " + fad(34611, CELL, view=False) + "\n"
    out += "\t| 'beside\t| \n-\t-\t-\t\n\\enddata{table,34610}\n\\view{spread,34610,34612,0,0} and text after the table.\n\nThe end.\n\\enddata{text,34600}\n"
    write("inset-fad-cell.ez", out)

    write("fad-doc.ez", fad(34900, DOC, view=False) + "\n")


if __name__ == "__main__":
    main()
