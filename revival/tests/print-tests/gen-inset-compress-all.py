#!/usr/bin/env python3
"""Writes the compress fixtures in text/: folded regions of one, a few and
many lines, several in one document, at the start and at the end of the
text, one in the middle of a line, one holding another, and a document that
is only a compress.  Run it from anywhere; the fixtures are checked in,
this is how they were made.  check-text.py reads the tables below.  Every
hidden word starts with zzhidden, which the checker must never find."""
import os

here = os.path.dirname(os.path.abspath(__file__))


def hidden(tag, n):
    """n lines of hidden text"""
    return ["zzhidden%s line %d of %d" % (tag, i, n) for i in range(1, n + 1)]


def body(lines):
    """text lines as the datastream holds them: a blank line between lines,
    no newline after the last"""
    return "\n\n".join(lines) + "\\\n"


# the newline after a box that starts its line, as the text writer puts it:
# one newline in the file (the view character does not count as text on the
# line, so the newline after it is not doubled)
AFTER = "\n"


def compress(uid, lines, inner=None):
    """a compress inset over the given lines; inner, if given, is a
    (position, uid, lines) compress nested after that line"""
    if inner is None:
        text = body(lines)
    else:
        pos, iuid, ilines = inner
        text = "\n\n".join(lines[:pos]) + "\n\n" + compress(iuid, ilines) + AFTER + body(lines[pos:])
    return ("\\begindata{compress,%d}\n\\textdsversion{12}\n%s\\enddata{compress,%d}\n"
            "\\view{compressv,%d,%d,0,0}") % (uid, text, uid, uid, uid + 1)


# The boxes of inset-compress.ez, in document order: (name, label the box shows)
BOXES = [
    ("start", "3 compressed lines"),
    ("one", "1 compressed line"),
    ("two", "2 compressed lines"),
    ("long", "150 compressed lines"),
    ("inline", "1 compressed line"),
    # 10 lines are hidden, but a box inside a box adds its own count less
    # one, and that count is only set when the inner box is shown, which it
    # never is after a read: 7 - 1 = 6, on the screen too (the same count)
    ("nested", "6 compressed lines"),
    ("end", "4 compressed lines"),
]


def main():
    out = compress(35010, hidden("start", 3)) + "\n\n"
    out = "\\begindata{text,35000}\n\\textdsversion{12}\n\\template{default}\n" + out
    out += "The box above folds the three lines that open this text.\n\n"
    out += "int main(void)\n\n{\n\n"
    out += compress(35020, hidden("one", 1)) + AFTER
    out += "    visible statement one;\n\n"
    out += compress(35030, hidden("two", 2)) + AFTER
    out += "    visible statement two;\n\n"
    out += compress(35040, hidden("long", 150)) + AFTER
    out += "}\n\nA line with " + compress(35050, ["zzhiddeninline words in the middle"]) + " a box in the middle of it.\n\n"
    out += "A box that holds another box:\n\n"
    out += compress(35060, hidden("outer", 6), inner=(3, 35070, hidden("inner", 4))) + AFTER
    out += "The last box ends the text:\n\n"
    out += compress(35080, hidden("end", 4)) + "\n\\enddata{text,35000}\n"
    open(os.path.join(here, "text", "inset-compress.ez"), "w").write(out)
    # a document that is only a compress: it opens (and prints) as text
    doc = "\\begindata{compress,35500}\n\\textdsversion{12}\n\\template{default}\n"
    doc += body(["Folded line %d of a document that is only a compress." % i for i in range(1, 6)])
    doc += "\\enddata{compress,35500}\n"
    open(os.path.join(here, "text", "inset-compress-doc.ez"), "w").write(doc)


if __name__ == "__main__":
    main()
