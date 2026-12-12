#!/usr/bin/env python3
"""Writes the timeoday and writestamp fixtures in text/: every format
directive and font variant, an inset in a table cell, and documents that
are only one inset.  Run it from anywhere; the fixtures are checked in,
this is how they were made.  check-text.py reads the tables below."""
import os

here = os.path.dirname(os.path.abspath(__file__))

# the printing time of the tests (SOURCE_DATE_EPOCH in run-printtexttest):
# Tuesday 2023-11-14 22:13:20 UTC
EPOCH = 1700000000

# name, format, font as the datastream writes it (family, size, b/i/f)
FORMATS = [
    ("default", "%o %A, %Y", "andysans12"),
    ("ampm", "%u:%M %P", "andysans12"),
    ("numeric", "%m/%d/%y %O %A", "andysans12"),
    ("slashes", "%D", "andysans12"),
    ("ordinal", "%Z of %o, %Y", "andysans12"),
    ("clock24", "%H:%M:%S %T", "andysans12"),
    ("ampm-full", "%r", "andysans12"),
    ("days", "%j %w %W %a", "andysans12"),
    ("months", "%h %o", "andysans12"),
    ("literal", "a%%b%nc%td", "andysans12"),
    ("lone-percent", "100%", "andysans12"),
    ("empty-format", "", "andysans12"),
    ("short", "%A", "andysans12"),
    ("long-text", "%W, %o %Z, %Y at %H:%M:%S", "andysans12"),
]
FONTS = [
    ("andy", "%o %A, %Y", "andy12"),
    ("andy-bold", "%o %A, %Y", "andy14b"),
    ("andy-italic", "%o %A, %Y", "andy10i"),
    ("andy-bolditalic", "%o %A, %Y", "andy18bi"),
    ("andy-fixed", "%o %A, %Y", "andy12f"),
    ("sans-small", "%o %A, %Y", "andysans8"),
    ("sans-bold", "%o %A, %Y", "andysans12b"),
    ("sans-italic", "%o %A, %Y", "andysans12i"),
    ("sans-large", "%o %A, %Y", "andysans24"),
    ("type", "%o %A, %Y", "andytype12"),
    ("type-bold", "%u:%M %P", "andytype14b"),
    ("font-empty", "%o %A, %Y", ""),
]
TIMEODAY = FORMATS + FONTS

# writestamp: name, format, font, stored time.  The stored time differs from
# the printing time, and includes the 12 AM and 12 PM hours.
STAMPS = [
    ("default", "%o %A, %Y", "andysans12", 1234567890),
    ("ampm", "%u:%M %P", "andysans12", 1234567890),
    ("midnight", "%u:%M %P", "andysans12", 1699920300),
    ("noon", "%u:%M %P", "andysans12", 1699963200),
    ("clock24", "%H:%M:%S %T", "andysans12", 1000000000),
    ("full", "%W, %o %Z, %Y %r", "andysans12", 1000000000),
    ("numeric", "%m/%d/%y %D %j %w", "andysans12", 1234567890),
    ("literal", "a%%b%nc%td", "andysans12", 1000000000),
    ("andy-bold", "%o %A, %Y", "andy14b", 1234567890),
    ("andy-italic", "%o %A, %Y", "andy10i", 1234567890),
    ("sans-large", "%o %A, %Y", "andysans24", 1234567890),
    ("type", "%o %A, %Y", "andytype12", 1234567890),
    ("font-empty", "%o %A, %Y", "", 1234567890),
]


def inset(kind, uid, fmt, font, stored=None):
    s = "\\begindata{%s,%d}\nDatastream version: 1\n%s\n%s\n" % (kind, uid, fmt, font)
    if stored is not None:
        s += "%d\n" % stored
    s += "\\enddata{%s,%d}\n\\view{%sview,%d,%d,0,0}" % (kind, uid, kind, uid, uid + 1)
    return s


def bare(kind, uid, fmt, font, stored=None):
    return inset(kind, uid, fmt, font, stored).split("\n\\view")[0]


def write(name, text):
    open(os.path.join(here, "text", name), "w").write(text)


def all_doc(tid, kind, title, items):
    out = "\\begindata{text,%d}\n\\textdsversion{12}\n\\template{default}\n%s\n\n" % (tid, title)
    uid = tid + 10
    for it in items:
        name = it[0]
        out += "%s: " % name + inset(kind, uid, it[1], it[2], it[3] if len(it) > 3 else None) + " end.\n\n"
        uid += 10
    out += "The end of the insets.\n\\enddata{text,%d}\n" % tid
    return out


def one_doc(tid, kind, title, stored):
    out = "\\begindata{text,%d}\n\\textdsversion{12}\n\\template{default}\n%s\n\n" % (tid, title)
    out += "Before the inset.\n\nThe date here: " + inset(kind, tid + 10, "%o %A, %Y", "andysans12", stored)
    out += " and text after it, and a time in a line: "
    out += inset(kind, tid + 20, "%u:%M %P", "andy12", stored)
    out += " with more text after it.\n\nAn inset in a table cell:\n\n"
    # a table row needs the trailing tab and space its rows end with
    out += "\\begindata{table,%d}\n\\cols 80 120 80\n-\t-\t-\t\n| ^Label\t| " % (tid + 30)
    out += bare(kind, tid + 31, "%o %A, %Y", "andysans12", stored) + "\n"
    out += "\t| 'beside\t| \n-\t-\t-\t\n\\enddata{table,%d}\n\\view{spread,%d,%d,0,0} and text after the table.\n\n" % (tid + 30, tid + 30, tid + 32)
    out += "The end.\n\\enddata{text,%d}\n" % tid
    return out


def main():
    write("inset-timeoday.ez", one_doc(32000, "timeoday", "A timeoday inset in text.", None))
    write("inset-writestamp.ez", one_doc(32100, "writestamp", "A writestamp inset in text.", 1234567890))
    write("inset-timeoday-all.ez", all_doc(32200, "timeoday", "Every format and font a timeoday can have.", TIMEODAY))
    write("inset-writestamp-all.ez", all_doc(32500, "writestamp", "Every format and font a writestamp can have.", STAMPS))
    write("timeoday-doc.ez", bare("timeoday", 32900, "%o %A, %Y", "andysans12") + "\n")
    write("writestamp-doc.ez", bare("writestamp", 32950, "%o %A, %Y", "andysans12", 1234567890) + "\n")


if __name__ == "__main__":
    main()
