"""Insets placed inline among words (inline-layout.ez): where each inset
lands relative to its caption, no wrapped line starting with a blank, and
the words in their order."""
import os
from .core import HERE, check, register

STEMS = {"inline-layout"}
MARGIN = 72.0


def load_gen():
    import importlib.machinery, importlib.util
    loader = importlib.machinery.SourceFileLoader("gen_inline", os.path.join(HERE, "gen-inline-layout.py"))
    spec = importlib.util.spec_from_loader("gen_inline", loader)
    g = importlib.util.module_from_spec(spec)
    loader.exec_module(g)
    return g


def inline_layout(stem, base, pages):
    g = load_gen()
    check(len(pages) == 1, "%s: one page (%d)" % (stem, len(pages)))
    page = [s for s in pages[0] if s[3] >= 5]
    words = [s for s in page if abs(s[3] - 12.0) < 0.1]

    def first(text, after_y=-1.0):
        for s in sorted(words, key=lambda s: (s[2], s[0])):
            if s[4] == text and s[2] > after_y:
                return s
        return None

    # inset labels and the text inset's own line are not body text
    inset_words = {"Golf", "Hotel", "India", "Juliet", "Kilo", "Lima"} | set(g.SB_LABELS)
    inset_words |= {"M%d" % (n + 1) for n in range(len(g.RUN_WORDS) // g.RUN_EVERY)}
    inner_y = None
    y = -1.0
    for case, cap, kind, ins, where, after in g.CASES:
        capw = first(cap.split()[-1], y)
        if kind == "clock":
            ispan = min((s for s in page if s[4] in ("12", "3", "6", "9") and s[2] > capw[2] - 1), key=lambda s: s[0])
        else:
            ispan = first(ins, capw[2] - 1) if kind != "pb" or ins != "Bravo" else \
                next(s for s in sorted(words, key=lambda s: (s[2], s[0])) if s[4].startswith("Bravo") and s[2] > capw[2] - 1)
            inset_words.add(ispan[4])
        aft = first(after.split()[0], capw[2] - 1)
        if kind == "text":
            inner_y = ispan[2]
        if where == "beside":
            ok = ispan[0] > capw[1] and capw[2] - 1 <= ispan[2] <= aft[2] + 1
            check(ok, "%s: %s: the inset is beside its caption (inset x %.1f y %.1f, caption ends x %.1f y %.1f)"
                  % (stem, case, ispan[0], ispan[2], capw[1], capw[2]))
        else:
            ok = ispan[0] < MARGIN + 12 and ispan[2] > capw[2] + 5
            check(ok, "%s: %s: the inset moved to the next line (inset x %.1f y %.1f, caption y %.1f)"
                  % (stem, case, ispan[0], ispan[2], capw[2]))
        check(ispan[1] <= 540.6, "%s: %s: the inset stays inside the right margin (x1 %.1f)" % (stem, case, ispan[1]))
        y = capw[2]

    # an inset at the start and at the end of a line
    golf, starts, with_, hotel = first("Golf"), first("starts"), first("with", y), first("Hotel")
    check(golf[0] < MARGIN + 12 and abs(golf[2] - starts[2]) < 2 and golf[1] < starts[0],
          "%s: an inset starts the line, before its words" % stem)
    check(abs(hotel[2] - with_[2]) < 2 and hotel[0] > with_[1], "%s: an inset ends the line, after its words" % stem)

    # two insets side by side, touching and with a blank between
    side = [first(t) for t in ("India", "Juliet", "and", "Kilo", "Lima", "after")]
    side[2] = first("and", side[0][2] - 1)
    side[5] = first("after", side[0][2] - 1)
    check(all(abs(s[2] - side[0][2]) < 2 for s in side) and all(a[1] <= b[0] for a, b in zip(side, side[1:])),
          "%s: insets side by side sit in order on one line" % stem)

    # body words: in order, and no wrapped line starts with a blank
    body = sorted((s for s in words if s[4] not in inset_words and not s[4].startswith("Bravo")
                   and (inner_y is None or abs(s[2] - inner_y) > 0.5)), key=lambda s: (round(s[2]), s[0]))
    want = "Inline inset layout.".split()
    for case, cap, kind, ins, where, after in g.CASES:
        want += cap.split() + after.split()
    want += "starts this line, and this line ends with".split() + "Side by side: and after them.".split()
    want += g.RUN_WORDS + "The end.".split()
    got = [s[4] for s in body]
    check(got == want, "%s: the words print in document order (%d of %d)" % (stem, len(got), len(want)))
    lines = {}
    for s in body:
        lines.setdefault(round(s[2]), []).append(s)
    starts_ok = True
    for ly in sorted(lines):
        f = min(lines[ly], key=lambda s: s[0])
        # a line that starts with a word, not an inset, starts at the margin
        insetfirst = any(abs(s[2] - f[2]) < 2 and s[0] < f[0] for s in page if s not in lines[ly])
        if not insetfirst and (abs(f[0] - MARGIN) > 0.6 or f[4].startswith(" ")):
            starts_ok = False
            print("      line at y %.1f starts at x %.1f with %r" % (f[2], f[0], f[4]))
    check(starts_ok, "%s: no line starts with a blank" % stem)
    # the run has a button that ends a line with a blank and a word after it
    ms = [s for s in words if s[4].startswith("M") and s[4][1:].isdigit()]
    ends = [m for m in ms if not any(abs(s[2] - m[2]) < 2 and s[0] > m[1] for s in words)]
    check(len(ends) > 0, "%s: a button ends a line with words after it on the next (%s)"
          % (stem, ", ".join(sorted({m[4] for m in ends}))))


register(STEMS, layout=inline_layout, noracle=True, inset=True)
