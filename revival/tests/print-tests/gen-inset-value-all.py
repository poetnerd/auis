#!/usr/bin/env python3
"""Writes the value-inset print fixtures into text/:

  inset-value.ez       every value view in text, with no parameters
  inset-value-cel.ez   every value view in a value cel (a control with a
                       parameter script): labels, fonts, colours, values
  inset-value-lset.ez  value cels in an lset, as arbiter panels hold them

printcheck/value.py imports this file for the tables below (what each
view prints, which views print as placeholders)."""
import os

HERE = os.path.dirname(os.path.abspath(__file__))

# every value view built here, in the order the fixtures hold them
VIEWS = ["sliderV", "sliderstrV", "stringV", "buttonV", "onoffV", "checkv", "controlV", "thumbV", "thumbstrV",
         "bargraphV", "pianoV", "fourwayV", "clicklistV", "enterstrV", "menterstrV", "mbuttonv", "GetRecV"]

# views whose drawing goes through child views: placeholders
OPTOUT = {"clicklistV", "enterstrV", "menterstrV"}

# the value each fixture stores per view (in text)
TEXT_VALUE = 3

# value cels: (view, value, script lines, text the view prints, cel width, cel height)
# A script line is (type, name, value).  The printed text is every word the
# drawing shows, each once.
CELS = [
    ("sliderV", 37, [("string", "label", "Volume"), ("string", "bodyfont", "andysans"), ("long", "bodyfont-size", "12"),
                     ("long", "max_value", "50"), ("long", "min_value", "10")], ["37", "Volume"], 90, 120),
    ("sliderstrV", 61, [("string", "label", "Treble"), ("string", "bodyfont", "andy"), ("long", "bodyfont-size", "10")],
     ["61", "Treble"], 90, 120),
    ("stringV", 0, [("string", "label", "Greeting"), ("string", "bodyfont", "andytype"), ("long", "bodyfont-size", "12"),
                    ("string", "foreground-color", "blue"), ("string", "background-color", "yellow")], ["Greeting"], 120, 40),
    ("buttonV", 0, [("string", "label", "Launch"), ("string", "bodyfont", "andysans"), ("long", "bodyfont-size", "14"),
                    ("string", "foreground-color", "red"), ("string", "style", "4")], ["Launch"], 100, 40),
    ("onoffV", 1, [("string", "top label", "Lights"), ("string", "bottom label", "Dark"), ("string", "bodyfont", "andy"),
                   ("long", "bodyfont-size", "12")], ["Lights", "Dark"], 90, 80),
    ("checkv", 1, [("string", "label", "Agreed"), ("string", "bodyfont", "andysans"), ("long", "bodyfont-size", "12")],
     ["Agreed"], 110, 30),
    ("controlV", 0, [("string", "label", "Control"), ("string", "bodyfont", "andysans"), ("long", "bodyfont-size", "12"),
                     ("string", "background-color", "lightgray")], ["Control"], 100, 40),
    ("thumbV", 7, [("string", "label", "Speed"), ("string", "bodyfont", "andysans"), ("long", "bodyfont-size", "10"),
                   ("long", "max_value", "20")], ["7", "Speed"], 80, 100),
    ("thumbstrV", 12, [("string", "label", "Pitch"), ("string", "bodyfont", "andy"), ("long", "bodyfont-size", "12")],
     ["12", "Pitch"], 80, 100),
    ("bargraphV", 70, [("string", "label", "Level"), ("string", "bodyfont", "andysans"), ("long", "bodyfont-size", "10")],
     ["70", "Level"], 80, 120),
    ("pianoV", 5, [("string", "':' separated labels", "Ca:Cb:Da:Db:Ea:Fa:Fb:Ga:Gb:Aa:Ab:Ba"), ("string", "bodyfont", "andysans"),
                   ("long", "bodyfont-size", "8")], ["Cb", "Da", "Db", "Ea", "Fa", "Fb", "Ga", "Gb", "Aa", "Ab", "Ba"], 160, 80),
    ("fourwayV", 2, [("string", "':' separated labels", "North:East:South:West"), ("string", "bodyfont", "andysans"),
                     ("long", "bodyfont-size", "10")], ["North", "East", "South", "West"], 120, 80),
    ("clicklistV", 0, [("string", "label", "Choices")], [], 100, 60),
    ("enterstrV", 0, [("string", "label", "Name")], [], 120, 40),
    ("menterstrV", 0, [("string", "label", "Lines")], [], 120, 60),
    ("mbuttonv", 0, [("string", "label", "One:Two:Three"), ("string", "bodyfont", "andysans"), ("long", "bodyfont-size", "10")],
     ["One", "Two", "Three"], 150, 40),
    ("GetRecV", 0, [], [], 80, 80),
    # no script at all: the screen asks the user for the parameters, so it prints as a placeholder
    ("sliderV", 20, None, [], 90, 120),
]

# cels printed as placeholders: the opted-out views and the cel with no script
CEL_SKIPPED = len([c for c in CELS if c[0] in OPTOUT or c[2] is None])


def value(vid, v):
    return "\\begindata{value,%d}\n>%d\n\\enddata{value,%d}\n" % (vid, v, vid)


def cel(cid, view, v, script, w, h, ref):
    s = "\\begindata{cel,%d}\n\\V 2\n" % cid
    s += value(cid + 1, v)
    s += "10 %d %d %d %d 0 \n>OBJ< value\n>VIEW< %s\n>REF< %s\n" % (cid + 1, 0 if script is None else 1, w, h, view, ref)
    if script is not None:
        s += "\\begindata{text,%d}\n\\textdsversion{12}\n" % (cid + 2)
        for t, n, val in script:
            s += "[%s] <%s> (%s)\n\n" % (t, n, val)
        s += "\\enddata{text,%d}\n" % (cid + 2)
    s += "\\enddata{cel,%d}\n" % cid
    return s


def text_fixture():
    out = "\\begindata{text,40000}\n\\textdsversion{12}\n\\template{default}\nEvery value view in text, with no parameters.\n\n"
    vid = 40010
    for view in VIEWS:
        out += "%s here: %s\\view{%s,%d,%d,0,0} after it.\n\n" % (view, value(vid, TEXT_VALUE), view, vid, vid + 1)
        vid += 10
    return out + "The end.\n\\enddata{text,40000}\n"


def cel_fixture():
    out = "\\begindata{text,41000}\n\\textdsversion{12}\n\\template{default}\nEvery value view in a value cel.\n\n"
    cid = 41010
    for view, v, script, words, w, h in CELS:
        out += "%s cel: %s\\view{celview,%d,%d,0,0} after it.\n\n" % (view, cel(cid, view, v, script, w, h, "ref%d" % cid),
                                                                    cid, cid + 5)
        cid += 10
    return out + "The end.\n\\enddata{text,41000}\n"


# the lset panel: two rows of two cels (slider, onoff / piano, thumbstr)
LSET_CELS = ["sliderV", "onoffV", "pianoV", "thumbstrV"]


def lset_fixture():
    by = {}
    for c in CELS:
        by.setdefault(c[0], c)
    leaves = []
    cid = 42100
    for view in LSET_CELS:
        _, v, script, words, w, h = by[view]
        body = cel(cid, view, v, script, 0, 0, "lset" + view)
        leaves.append((cid + 50, "\\begindata{lset,%d}\n\\V 1\n%s0 0 5 %d 0 0 0\n>OBJ< cel\n>VIEW< celview\n>REF< \n"
                       "\\enddata{lset,%d}\n" % (cid + 50, body, cid, cid + 50)))
        cid += 100

    def split(lid, kind, a, b):
        """kind 1: side by side, 2: stacked; each half 50%"""
        return (lid, "\\begindata{lset,%d}\n\\V 1\n%s%s%d %d 0 0 %d %d 0\n>OBJ< \n>VIEW< \n>REF< \n\\enddata{lset,%d}\n"
                % (lid, a[1], b[1], kind, 50, a[0], b[0], lid))
    row1 = split(42010, 1, leaves[0], leaves[1])
    row2 = split(42020, 1, leaves[2], leaves[3])
    top = split(42030, 2, row1, row2)
    return ("\\begindata{text,42000}\n\\textdsversion{12}\n\\template{default}\nValue cels in an lset panel.\n\n"
            + top[1] + "\\view{lsetview,%d,42031,0,0}\nThe end.\n\\enddata{text,42000}\n" % top[0])


def main():
    for name, body in (("inset-value.ez", text_fixture()), ("inset-value-cel.ez", cel_fixture()),
                       ("inset-value-lset.ez", lset_fixture())):
        with open(os.path.join(HERE, "text", name), "w") as f:
            f.write(body)


if __name__ == "__main__":
    main()
