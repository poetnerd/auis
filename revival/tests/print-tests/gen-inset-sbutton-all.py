#!/usr/bin/env python3
"""Writes the sbutton fixtures in text/: every style (lit and not), layout,
color slot, font and label kind an sbutton can have, an sbutton in a table
cell, and a document that is only an sbutton.  Run it from anywhere; the
fixtures are checked in, this is how they were made.  check-text.py reads
the tables below."""
import os

here = os.path.dirname(os.path.abspath(__file__))

# An sbutton: (name, rows, cols, policy, prefs, buttons).  prefs is a list of
# button groups (the first is the default group), each a dict with optional
# "style" (an int; absent = not written, so the reader's default), "font" (an
# Andrew font name) and any of the seven color slots.  buttons are in reading
# order (top left first) as (label, lit, group, trigger); an empty label is
# written empty, which the reader leaves unset ("Push Me").
SLOTS = ["background", "topshadow", "top", "bottomshadow", "foreground", "labelforeground", "labelbackground"]


def sb(name, rows, cols, policy, prefs, buttons):
    return (name, rows, cols, policy, prefs, [b if len(b) == 4 else b + ("",) * (4 - len(b)) for b in buttons])


STYLE_NAMES = [("plain", 0), ("boxed", 1), ("threedee", 2), ("plainbox", 3), ("motif", 4), ("unknown-style", 7), ("unset-style", None)]


def styled(style, **kw):
    d = dict(kw)
    if style is not None:
        d["style"] = style
    return d


BASIC = [
    sb("one", 1, 1, "Rows", [{}], [("Press Me", False, 0)]),
    sb("row", 1, 3, "Rows", [{"style": 4}], [("Open", False, 0), ("Save", False, 0), ("Quit", False, 0)]),
    sb("grid", 2, 2, "Rows", [{"style": 2}], [("North", False, 0), ("East", False, 0), ("South", False, 0), ("West", True, 0)]),
]
CELL = sb("cell", 1, 2, "Rows", [{"style": 3}], [("Yes", False, 0), ("No", False, 0)])

STYLES = []
for n, s in STYLE_NAMES:
    STYLES.append(sb(n, 1, 3, "Rows", [styled(s)], [("First", False, 0), ("Lit one", True, 0), ("Third", False, 0)]))
    STYLES.append(sb(n + "-letters", 1, 3, "Rows", [styled(s)], [("A", False, 0), ("?", True, 0), ("g", False, 0)]))

LAYOUTS = [
    sb("row4", 1, 4, "Rows", [{"style": 4}], [("One", False, 0), ("Two", False, 0), ("Three", False, 0), ("Four", False, 0)]),
    sb("column", 4, 1, "Rows", [{"style": 4}], [("One", False, 0), ("Two", False, 0), ("Three", False, 0), ("Four", False, 0)]),
    sb("grid23", 2, 3, "Rows", [{"style": 2}], [("a1", False, 0), ("a2", False, 0), ("a3", False, 0), ("b1", False, 0), ("b2", False, 0), ("b3", False, 0)]),
    sb("short-row", 2, 3, "Rows", [{"style": 4}], [("c1", False, 0), ("c2", False, 0), ("c3", False, 0), ("d1", False, 0), ("d2", False, 0)]),
    sb("grow-rows", 1, 2, "Rows", [{"style": 1}], [("e1", False, 0), ("e2", False, 0), ("e3", False, 0), ("e4", False, 0), ("e5", False, 0)]),
    sb("grow-columns", 2, 1, "Columns", [{"style": 3}], [("f1", False, 0), ("f2", False, 0), ("f3", False, 0), ("f4", False, 0), ("f5", False, 0)]),
    sb("fixed-overflow", 1, 1, "Fixed", [{"style": 4}], [("Shown", False, 0), ("Hidden", False, 0), ("Hidden too", False, 0)]),
    sb("mixed-widths", 1, 3, "Rows", [{"style": 4}], [("A", False, 0), ("Medium label", False, 0), ("x", False, 0)]),
    sb("groups", 1, 3, "Rows", [{"style": 4}, {"style": 1, "font": "andy14b"}, {"style": 2, "font": "andysans10"}, {"style": 0, "font": "andytype12"}],
       [("Boxed group", False, 1), ("Threedee group", False, 2), ("Plain group", False, 3)]),
    sb("long", 1, 2, "Rows", [{"style": 4}], [("A long label with a good many words in it", False, 0), ("Another long label, also with many words", True, 0)]),
    sb("overwide", 1, 1, "Rows", [{"style": 2}], [("A single label so long that the button is wider than the whole column of text", False, 0)]),
    sb("labels", 1, 3, "Rows", [{"style": 2}], [("Open (file) \\ save", False, 0, "opentrigger"), ("", False, 0), ("0123456789 !?&", False, 0)]),
]

COLORS = []
for n, s in STYLE_NAMES[:5]:
    COLORS.append(sb("blue-on-yellow-" + n, 1, 2, "Rows", [{"style": s, "foreground": "blue", "background": "yellow"}], [("Colors", False, 0), ("Lit", True, 0)]))
ALL = {"background": "#dddddd", "topshadow": "white", "top": "#c0c0ff", "bottomshadow": "#404040",
       "foreground": "black", "labelforeground": "red", "labelbackground": "yellow"}
for n, s in STYLE_NAMES[:5]:
    d = dict(ALL)
    d["style"] = s
    COLORS.append(sb("all-slots-" + n, 1, 2, "Rows", [d], [("Every slot", False, 0), ("Lit", True, 0)]))
COLORS += [
    sb("hex-motif", 1, 2, "Rows", [{"style": 4, "foreground": "#336699", "background": "#ffcc00"}], [("Hex colors", False, 0), ("Lit", True, 0)]),
    sb("hex-threedee", 1, 2, "Rows", [{"style": 2, "foreground": "#336699", "background": "#ffcc00"}], [("Hex colors", False, 0), ("Lit", True, 0)]),
    sb("reverse-motif", 1, 2, "Rows", [{"style": 4, "foreground": "white", "background": "black"}], [("Reverse", False, 0), ("Lit", True, 0)]),
    sb("reverse-plain", 1, 2, "Rows", [{"style": 0, "foreground": "white", "background": "black"}], [("Reverse", False, 0), ("Lit", True, 0)]),
    sb("capitalised", 1, 2, "Rows", [{"style": 2, "foreground": "Red", "background": "YELLOW"}], [("Capitals", False, 0), ("Lit", True, 0)]),
    sb("unknown-names-motif", 1, 2, "Rows", [{"style": 4, "foreground": "nosuchcolor", "background": "nosuchcolor"}], [("Unknown", False, 0), ("Lit", True, 0)]),
    sb("unknown-names-plain", 1, 2, "Rows", [{"style": 0, "foreground": "nosuchcolor", "background": "nosuchcolor"}], [("Unknown", False, 0), ("Lit", True, 0)]),
    sb("unknown-slot", 1, 2, "Rows", [{"style": 2, "topshadow": "nosuchcolor", "labelbackground": "nosuchcolor"}], [("Bad slot", False, 0), ("Lit", True, 0)]),
]

FONTS = [sb("font-" + f if f else "font-default", 1, 2, "Rows", [{"style": 4, "font": f} if f else {"style": 4}], [("Font test", False, 0), ("Ag", False, 0)])
         for f in ["andy12", "andy14b", "andy10i", "andy18bi", "andy12f", "andysans8", "andysans12i", "andysans24", "andytype12", "andytype14b", ""]]

DOC = sb("doc", 2, 3, "Rows", [{"style": 4}], [("New", False, 0), ("Open", False, 0), ("Save", True, 0), ("Print", False, 0), ("Close", False, 0), ("Quit", False, 0)])

FIXTURES = {
    "inset-sbutton-styles": ("Every sbutton style, with a lit button and one-letter labels.", STYLES),
    "inset-sbutton-layout": ("Rows, columns, grids, growth policies, groups and long labels.", LAYOUTS),
    "inset-sbutton-colors": ("Colors: foreground and background, every slot, hex, reverse and unknown names.", COLORS),
    "inset-sbutton-fonts": ("Fonts: Andy, AndySans and AndyType, sizes and faces.", FONTS),
}


def quote(s):
    """a datastream line: a backslash is doubled"""
    return s.replace("\\", "\\\\")


def sbutton(uid, spec, view=True):
    name, rows, cols, policy, prefs, buttons = spec
    s = "\\begindata{sbutton,%d}\nDatastream version: 10\n%d %d %d %s %d\n" % (uid, len(buttons), rows, cols, policy, len(prefs))
    for i, p in enumerate(prefs):
        s += "\\newprefs\n\n"
        if "style" in p:
            s += "\\style\n%d\n" % p["style"]
        if p.get("font"):
            s += "\\font\n%s\n" % p["font"]
        for slot in SLOTS:
            if slot in p:
                s += "\\%s\n%s\n" % (slot, p[slot])
        s += "\\name\n%s\n\\endprefs\n\n" % ("Default" if i == 0 else "Group %d" % i)
    for k, (label, lit, group, trigger) in enumerate(buttons):
        s += "\\label\n%s\n\\litp\n%s\n\\prefs\n%d\n" % (quote(label), "True" if lit else "False", group)
        if trigger:
            s += "\\trigger\n%s\n" % trigger
        if k < len(buttons) - 1:
            s += "\\end\n\n"
    s += "\\done\n\n\\enddata{sbutton,%d}" % uid
    if view:
        s += "\n\\view{sbttnav,%d,%d,0,0}" % (uid, uid + 1)
    return s


def write(name, text):
    open(os.path.join(here, "text", name), "w").write(text)


def head(tid, title):
    return "\\begindata{text,%d}\n\\textdsversion{12}\n\\template{default}\n%s\n\n" % (tid, title)


def all_doc(tid, title, items):
    out = head(tid, title)
    uid = tid + 10
    for it in items:
        out += "%s: " % it[0] + sbutton(uid, it) + " end.\n\n"
        uid += 10
    out += "The end of the sbuttons.\n\\enddata{text,%d}\n" % tid
    return out


def basic_doc(tid):
    """one button in a sentence, a row and a grid in lines of text, a row in a table cell"""
    out = head(tid, "Sbutton insets in text.")
    out += "Before the insets.\n\nOne button here: " + sbutton(tid + 10, BASIC[0])
    out += " and text after it.\n\nA row of three: " + sbutton(tid + 20, BASIC[1])
    out += " with more text after it.\n\nA grid of four: " + sbutton(tid + 30, BASIC[2]) + " after the grid.\n\n"
    out += "An sbutton in a table cell:\n\n"
    # a table row needs the trailing tab and space its rows end with
    out += "\\begindata{table,%d}\n\\cols 80 160 80\n-\t-\t-\t\n| ^Label\t| " % (tid + 40)
    out += sbutton(tid + 41, CELL, view=False) + "\n"
    out += "\t| 'beside\t| \n-\t-\t-\t\n\\enddata{table,%d}\n\\view{spread,%d,%d,0,0} and text after the table.\n\n" % (tid + 40, tid + 40, tid + 42)
    out += "The end.\n\\enddata{text,%d}\n" % tid
    return out


def main():
    write("inset-sbutton.ez", basic_doc(34000))
    tid = 34100
    for stem, (title, items) in FIXTURES.items():
        write(stem + ".ez", all_doc(tid, title, items))
        tid += 1000
    write("inset-sbutton-doc.ez", sbutton(39000, DOC, view=False) + "\n")


if __name__ == "__main__":
    main()
