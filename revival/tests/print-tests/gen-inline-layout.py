#!/usr/bin/env python3
"""Writes text/inline-layout.ez: insets placed inline among words, to check
that print offers an inset the rest of the line (as the screen does), moves
it to the next line when it does not fit there, and never starts a wrapped
line with the blank that followed an inset.  Run it from anywhere; the
fixture is checked in, this is how it was made.  printcheck/inline.py reads
CASES and RUN_WORDS below."""
import os

here = os.path.dirname(os.path.abspath(__file__))

_ids = [40000]


def nid():
    _ids[0] += 10
    return _ids[0]


def pushbutton(label):
    i = nid()
    return ("\\begindata{pushbutton,%d}\nDatastream version: 2\n%s\n2\nandysans12b\nblack\nwhite\n"
            "\\enddata{pushbutton,%d}\n\\view{pushbuttonview,%d,%d,0,0}" % (i, label, i, i, i + 1))


def textinset(words):
    i = nid()
    return ("\\begindata{text,%d}\n\\textdsversion{12}\n\\template{default}\n%s\n\n\\enddata{text,%d}\n"
            "\\view{textview,%d,%d,0,0}" % (i, words, i, i, i + 1))


def clock():
    i = nid()
    return ("\\begindata{clock,%d}\nDatastream version: 1\nhand lengths, 60, 80, -20\nhand widths, 4, 2, 1\n"
            "ticks, 5, 12, 60\nborder, 1, 2\nlabels, 4, 0, Andy\n12\n3\n6\n9\n\\enddata{clock,%d}\n"
            "\\view{clockview,%d,%d,0,0}" % (i, i, i, i + 1))


def sbutton(labels):
    i = nid()
    s = "\\begindata{sbutton,%d}\nDatastream version: 10\n%d 1 %d Rows 1\n\\newprefs\n\n\\style\n4\n\\name\nDefault\n\\endprefs\n\n" % (
        i, len(labels), len(labels))
    for n, lab in enumerate(labels):
        s += "\\label\n%s\n\\litp\nFalse\n\\prefs\n0\n%s\n\n" % (lab, "\\done" if n == len(labels) - 1 else "\\end")
    return s + "\\enddata{sbutton,%d}\n\\view{sbttnav,%d,%d,0,0}" % (i, i, i + 1)


# (case, caption words, inset kind, the inset's first printed word, where it goes, text after)
# where: "beside" = on the caption's line, right of it; "below" = first on the next line
CASES = [
    ("fixed fits", "Caption fixed:", "pb", "Alpha", "beside", "after alpha."),
    ("fixed wraps", "A fixed inset that cannot fit after this rather long caption text here:",
     "pb", "Bravo", "below", "after bravo."),
    ("text inset", "Caption text:", "text", "Charlie", "beside", "after charlie."),
    ("clock", "Caption clock:", "clock", "12", "beside", "after clock."),
    ("sbutton row", "Caption row:", "sbutton", "Delta", "beside", "after row."),
]
TEXT_INNER = "Charlie inner words one two three four five six seven eight."
SB_LABELS = ["Delta", "Echo", "Foxtrot"]

# a long paragraph of words with small buttons among them, so that some
# button ends a line with a blank and more words after it
RUN_WORDS = ("plain words fill this line with text until a small button comes along and then the words go on "
             "past it so that some button lands right at the end of a line with a blank after it and the "
             "next word has to wrap down onto the line below where it must start flush at the left margin "
             "with no blank before it at all").split()
RUN_EVERY = 7


def inset(kind, first):
    if kind == "pb":
        return pushbutton(first if first != "Bravo" else "Bravo is a far too wide button label")
    if kind == "text":
        return textinset(TEXT_INNER)
    if kind == "clock":
        return clock()
    return sbutton(SB_LABELS)


def main():
    body = "Inline inset layout.\n\n"
    for case, cap, kind, first, where, after in CASES:
        body += "%s %s %s\n\n" % (cap, inset(kind, first), after)
    # an inset at the very start and the very end of a line
    body += "%s starts this line, and this line ends with %s\n\n" % (pushbutton("Golf"), pushbutton("Hotel"))
    # two insets side by side, touching and with a blank between
    body += "Side by side: %s%s and %s %s after them.\n\n" % (
        pushbutton("India"), pushbutton("Juliet"), pushbutton("Kilo"), pushbutton("Lima"))
    words = []
    for n, w in enumerate(RUN_WORDS):
        words.append(w)
        if n % RUN_EVERY == RUN_EVERY - 1:
            words.append(pushbutton("M%d" % (n // RUN_EVERY + 1)))
    body += " ".join(words) + "\n\nThe end.\n"
    doc = "\\begindata{text,40000}\n\\textdsversion{12}\n\\template{default}\n" + body + "\\enddata{text,40000}\n"
    with open(os.path.join(here, "text", "inline-layout.ez"), "w") as f:
        f.write(doc)


if __name__ == "__main__":
    main()
