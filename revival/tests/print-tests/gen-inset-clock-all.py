#!/usr/bin/env python3
"""Writes text/inset-clock-all.ez and text/clock-long.ez: clock insets
covering every option a clock datastream can hold (shape, border width,
labels, tick counts and length, seconds hand, hand lengths and widths,
font family and face).  Run it from anywhere; the fixtures are checked in,
this is how they were made.  The same VARIANTS table is read by
check-text.py."""
import os

here = os.path.dirname(os.path.abspath(__file__))

ARABIC12 = [str(n) for n in [12] + list(range(1, 12))]
ROMAN12 = "XII I II III IIII V VI VII VIII IX X XI".split()
ENGLISH12 = "Twelve One Two Three Four Five Six Seven Eight Nine Ten Eleven".split()
ARABIC4 = ["12", "3", "6", "9"]
ENGLISH4 = ["Twelve", "Three", "Six", "Nine"]

# name, hand lengths (h, m, s), hand widths, (tick length, major, minor),
# (shape 0 circle 1 square, border width), (face, family), labels
VARIANTS = [
    ("circle-thin", (60, 80, -20), (4, 2, 1), (5, 12, 60), (0, 1), (0, "Andy"), ARABIC12),
    ("square-noborder", (60, 80, -20), (4, 2, 1), (5, 12, 60), (1, 0), (0, "Andy"), ARABIC4),
    ("no-seconds", (60, 80, 0), (4, 2, 1), (5, 12, 60), (0, 2), (0, "Andy"), ARABIC4),
    ("no-labels", (60, 80, -20), (4, 2, 1), (5, 12, 60), (1, 2), (0, "Andy"), []),
    ("one-roman", (60, 80, -20), (4, 2, 1), (5, 12, 60), (0, 2), (0, "Andy"), ["XII"]),
    ("four-english", (60, 80, -20), (4, 2, 1), (5, 4, 12), (0, 2), (0, "Andy"), ENGLISH4),
    ("twelve-roman", (60, 80, -20), (4, 2, 1), (5, 12, 60), (1, 2), (0, "Andy"), ROMAN12),
    ("ticks-none", (60, 80, -20), (4, 2, 1), (5, 0, 0), (0, 2), (0, "Andy"), ARABIC4),
    ("ticks-1-4", (60, 80, -20), (4, 2, 1), (5, 1, 4), (1, 2), (0, "Andy"), ARABIC4),
    ("ticks-4-12", (60, 80, -20), (4, 2, 1), (5, 4, 12), (0, 2), (0, "Andy"), ARABIC4),
    ("ticks-long", (60, 80, -20), (4, 2, 1), (10, 12, 60), (0, 2), (0, "Andy"), ARABIC12),
    ("ticks-zero-length", (60, 80, -20), (4, 2, 1), (0, 12, 60), (0, 2), (0, "Andy"), ARABIC4),
    ("sans-bold", (60, 80, -20), (4, 2, 1), (5, 12, 60), (1, 2), (1, "andysans"), ARABIC12),
    ("type-italic", (60, 80, -20), (4, 2, 1), (5, 4, 12), (0, 2), (2, "andytype"), ENGLISH4),
    ("radial-thick", (50, 70, 100), (8, 4, 2), (5, 12, 60), (0, 6), (0, "Andy"), ARABIC12),
    ("square-tail", (60, 80, -40), (4, 2, 1), (5, 12, 60), (1, 3), (0, "Andy"), ENGLISH12),
]

# the document of long and negative hands: hands longer than the face are
# clipped to it, as on the screen
LONG = ("long-hands", (150, 130, -150), (6, 4, 3), (5, 12, 60), (1, 2), (0, "Andy"), ARABIC4)
NEG = ("negative-hands", (-60, -90, -100), (6, 4, 3), (5, 12, 60), (0, 2), (0, "Andy"), ARABIC4)


def clock(cid, v):
    name, (hl, ml, sl), (hw, mw, sw), (tl, mj, mn), (shape, bw), (face, fam), labels = v
    s = "\\begindata{clock,%d}\nDatastream version: 1\n" % cid
    s += "hand lengths, %d, %d, %d\nhand widths, %d, %d, %d\n" % (hl, ml, sl, hw, mw, sw)
    s += "ticks, %d, %d, %d\nborder, %d, %d\n" % (tl, mj, mn, shape, bw)
    s += "labels, %d, %d, %s\n" % (len(labels), face, fam)
    for l in labels:
        s += l + "\n"
    s += "\\enddata{clock,%d}\n\\view{clockview,%d,%d,0,0}" % (cid, cid, cid + 1)
    return s


def main():
    out = "\\begindata{text,30000}\n\\textdsversion{12}\n\\template{default}\nEvery option a clock can have.\n\n"
    cid = 30010
    for i in range(0, len(VARIANTS), 2):
        a, b = VARIANTS[i], VARIANTS[i + 1]
        out += "%s: " % a[0] + clock(cid, a) + " %s: " % b[0] + clock(cid + 10, b) + " end of the pair.\n\n"
        cid += 20
    out += "The end of the clocks.\n\\enddata{text,30000}\n"
    open(os.path.join(here, "text", "inset-clock-all.ez"), "w").write(out)

    # inset-clock.ez: the table needs the trailing tab and space its rows end with
    dflt = ("default", (60, 80, -20), (4, 2, 1), (5, 12, 60), (1, 2), (0, "Andy"), ARABIC4)
    mid = ("middle", (60, 80, -20), (4, 2, 1), (5, 12, 60), (0, 2), (1, "andysans"), ARABIC12)
    cell = ("cell", (60, 80, -20), (4, 2, 1), (5, 12, 60), (0, 2), (0, "Andy"), ARABIC4)
    out = "\\begindata{text,30500}\n\\textdsversion{12}\n\\template{default}\nBefore the clock.\n\nHere's a clock:\n\n" + clock(30510, dflt)
    out += "\nand text after it, and a clock in the middle of a line" + clock(30520, mid)
    out += " with more text after it.\n\nA clock in a table cell narrower than the clock:\n\n"
    out += "\\begindata{table,30530}\n\\cols 80 120 80\n-\t-\t-\t\n| ^Label\t| " + clock(30531, cell).split("\n\\view")[0] + "\n"
    out += "\t| 'beside\t| \n-\t-\t-\t\n\\enddata{table,30530}\n\\view{spread,30530,30532,0,0} and text after the table.\n\n"
    out += "The end of the clocks.\n\\enddata{text,30500}\n"
    open(os.path.join(here, "text", "inset-clock.ez"), "w").write(out)

    out = "\\begindata{text,31000}\n\\textdsversion{12}\n\\template{default}\nLONG HANDS CLIPPED TO THE FACE:\n\n\n" + clock(31010, LONG)
    out += "\n\nHANDS FROM THE EDGE:\n\n\n" + clock(31030, NEG) + "\n\nThe end.\n\\enddata{text,31000}\n"
    open(os.path.join(here, "text", "clock-long.ez"), "w").write(out)


if __name__ == "__main__":
    main()
