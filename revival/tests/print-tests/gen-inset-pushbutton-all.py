#!/usr/bin/env python3
"""Writes the pushbutton and link fixtures in text/: every style, font,
color and label variant, an inset in a table cell, and documents that are
only one button.  Run it from anywhere; the fixtures are checked in, this is
how they were made.  check-text.py reads the tables below."""
import os

here = os.path.dirname(os.path.abspath(__file__))

# A button as the datastream holds it: label, style, font (family, size,
# b/i/f), foreground, background.  An empty field is left to its default
# (label "Push Me", style 2 = three dimensional, font andysans12b, colors
# black on white).
# name, label, style, font, fg, bg
STYLE_NAMES = [
    ("plain", 0), ("boxed", 1), ("threedee", 2), ("roundrect", 3),
    ("plainbox", 4), ("motif", 5), ("unknown-style", 9),
]
BASE = ("Press Me", "andysans12b", "black", "white")
BIG = ("Big Label", "andy18bi", "black", "white")
STYLES = [("%s" % n, BASE[0], s, BASE[1], BASE[2], BASE[3]) for n, s in STYLE_NAMES]
STYLES += [("%s-big" % n, BIG[0], s, BIG[1], BIG[2], BIG[3]) for n, s in STYLE_NAMES]

FONTS = [(n, "Font test", 2, f, "black", "white") for n, f in [
    ("andy", "andy12"), ("andy-bold", "andy14b"), ("andy-italic", "andy10i"),
    ("andy-bolditalic", "andy18bi"), ("andy-fixed", "andy12f"),
    ("sans-small", "andysans8"), ("sans-bold", "andysans12b"),
    ("sans-italic", "andysans12i"), ("sans-large", "andysans24"),
    ("type", "andytype12"), ("type-bold", "andytype14b"), ("font-empty", ""),
]]

COLORS = [("red-on-yellow-%s" % n, "Colors", s, "andysans12b", "red", "yellow") for n, s in STYLE_NAMES]
COLORS += [
    ("hex-threedee", "Hex colors", 2, "andysans12b", "0x336699", "0xffcc00"),
    ("hex-plain", "Hex colors", 0, "andysans12b", "0x336699", "0xffcc00"),
    ("hex-boxed", "Hex colors", 1, "andysans12b", "0x336699", "0xffcc00"),
    ("hex-motif", "Hex colors", 5, "andysans12b", "0x336699", "0xffcc00"),
    ("white-on-black", "Reverse", 2, "andysans12b", "white", "black"),
    ("white-on-black-plain", "Reverse", 0, "andysans12b", "white", "black"),
    ("capitalised", "Capitals", 2, "andysans12b", "Black", "White"),
    ("name-fg-hex-bg", "Mixed", 2, "andysans12b", "darkgreen", "0xe0e0ff"),
    ("unknown-name", "Unknown", 2, "andysans12b", "nosuchcolor", "nosuchcolor"),
    ("unknown-name-boxed", "Unknown", 1, "andysans12b", "nosuchcolor", "nosuchcolor"),
    ("colors-empty", "Defaults", 2, "andysans12b", "", ""),
]

LABELS = [
    ("label-empty", "", 2, "andysans12b", "black", "white"),
    ("label-empty-plain", "", 0, "andysans12b", "black", "white"),
    ("label-one", "X", 2, "andysans12b", "black", "white"),
    ("label-multiword", "Save this file now", 2, "andysans12b", "black", "white"),
    ("label-long", "A long button label with many words in it, nearly a line wide", 2, "andysans12b", "black", "white"),
    ("label-long-boxed", "A long button label with many words in it, nearly a line wide", 1, "andysans12b", "black", "white"),
    # wider than the column: the layout offers the column and the button is clipped to it, as on screen
    ("label-overwide", "A very long button label with many words, to see how wide a button can get on the page", 2, "andysans12b", "black", "white"),
    ("label-parens", "Open (file) \\ save", 2, "andysans12b", "black", "white"),
    ("label-digits", "0123456789 !?&", 4, "andysans12b", "black", "white"),
    ("all-defaults", "", "", "", "", ""),
]

BUTTONS = STYLES + FONTS + COLORS + LABELS

# links: name, target, pos, len, then the button fields.  A link prints as
# its button; the target is data the print does not use.
LINKS = [
    ("target-file", "/tmp/auis-nofile.ez", 0, 0, "Go to file", 2, "andysans12b", "black", "white"),
    ("target-pos", "/tmp/auis-nofile.ez", 1234, 56, "Go to position", 2, "andysans12b", "black", "white"),
    ("target-env", "${ANDREWDIR}/doc/atk/classes.org", 0, 0, "classes", 2, "andysans10b", "Black", "White"),
    ("target-home", "$HOME/notes.ez", 0, 0, "notes", 2, "andysans12b", "black", "white"),
    ("no-target", "", 0, 0, "No target", 2, "andysans12b", "black", "white"),
    ("no-label", "/tmp/auis-nofile.ez", 0, 0, "", 2, "andysans12b", "black", "white"),
    ("andy-font", "/tmp/auis-nofile.ez", 0, 0, "Times link", 2, "andy14b", "black", "white"),
    ("colored", "/tmp/auis-nofile.ez", 0, 0, "Colored link", 2, "andysans12b", "0x003399", "0xffff99"),
]
LINKS += [("style-%s" % n, "/tmp/auis-nofile.ez", 0, 0, "Link " + n, s, "andysans12b", "black", "white") for n, s in STYLE_NAMES]


def quote(s):
    """a datastream line: a backslash is doubled"""
    return s.replace("\\", "\\\\")


def fields(label, style, font, fg, bg, version=2):
    return "Datastream version: %d\n%s\n%s\n%s\n%s\n%s\n" % (version, quote(label), style, font, fg, bg)


def pushbutton(uid, label, style, font, fg, bg, view=True):
    s = "\\begindata{pushbutton,%d}\n%s\\enddata{pushbutton,%d}" % (uid, fields(label, style, font, fg, bg), uid)
    if view:
        s += "\n\\view{pushbuttonview,%d,%d,0,0}" % (uid, uid + 1)
    return s


def link(uid, target, pos, ln, label, style, font, fg, bg, view=True):
    s = "\\begindata{link,%d}\nDatastream version: 3\n%s\n%d\n%d\n" % (uid, quote(target), pos, ln)
    s += "\\begindata{link,%d}\n%s\\enddata{link,%d}\n\\enddata{link,%d}" % (uid, fields(label, style, font, fg, bg), uid, uid)
    if view:
        s += "\n\\view{linkview,%d,%d,0,0}" % (uid, uid + 1)
    return s


def write(name, text):
    open(os.path.join(here, "text", name), "w").write(text)


def head(tid, title):
    return "\\begindata{text,%d}\n\\textdsversion{12}\n\\template{default}\n%s\n\n" % (tid, title)


def all_doc(tid, title, items, make):
    out = head(tid, title)
    uid = tid + 10
    for it in items:
        out += "%s: " % it[0] + make(uid, *it[1:]) + " end.\n\n"
        uid += 10
    out += "The end of the buttons.\n\\enddata{text,%d}\n" % tid
    return out


def one_doc(tid, title, kind, make, first, second, third):
    """a button in a paragraph, one in a line of text, one in a table cell"""
    out = head(tid, title)
    out += "Before the inset.\n\nThe button here: " + make(tid + 10, *first)
    out += " and text after it, and a plain one in a line: "
    out += make(tid + 20, *second)
    out += " with more text after it.\n\nAn inset in a table cell:\n\n"
    # a table row needs the trailing tab and space its rows end with
    out += "\\begindata{table,%d}\n\\cols 80 120 80\n-\t-\t-\t\n| ^Label\t| " % (tid + 30)
    out += make(tid + 31, *third, view=False) + "\n"
    out += "\t| 'beside\t| \n-\t-\t-\t\n\\enddata{table,%d}\n\\view{spread,%d,%d,0,0} and text after the table.\n\n" % (tid + 30, tid + 30, tid + 32)
    out += "The end.\n\\enddata{text,%d}\n" % tid
    return out


def main():
    pb = lambda *a, **k: pushbutton(*a, **k)
    write("inset-pushbutton.ez", one_doc(33000, "A pushbutton inset in text.", "pushbutton", pb,
                                         ("Press Me", 2, "andysans12b", "black", "white"),
                                         ("a plain one", 0, "andy12", "black", "white"),
                                         ("In a cell", 1, "andysans12b", "black", "white")))
    write("inset-link.ez", one_doc(33100, "A link inset in text.", "link", link,
                                   ("/tmp/auis-nofile.ez", 0, 0, "Go there", 2, "andysans12b", "black", "white"),
                                   ("/tmp/auis-nofile.ez", 1234, 56, "plain link", 0, "andy12", "black", "white"),
                                   ("/tmp/auis-nofile.ez", 0, 0, "Cell link", 4, "andysans12b", "black", "white")))
    write("inset-pushbutton-all.ez", all_doc(33200, "Every style, font, color and label a pushbutton can have.", BUTTONS, pushbutton))
    write("inset-link-all.ez", all_doc(33500, "Every kind of link: targets, styles and fonts.", LINKS, link))
    write("pushbutton-doc.ez", pushbutton(33900, "Press Me", 2, "andysans12b", "black", "white", view=False) + "\n")
    write("link-doc.ez", link(33950, "/tmp/auis-nofile.ez", 0, 0, "Go there", 2, "andysans12b", "black", "white", view=False) + "\n")


if __name__ == "__main__":
    main()
