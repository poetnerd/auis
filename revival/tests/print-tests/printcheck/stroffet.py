"""Troff-only (stroffet) insets print nothing."""
import re
from .core import check, fixture_log, register


def stroffet_layout(stem, base, pages):
    # troff requests print nothing: no troff text, no placeholder, not counted as skipped
    text = " ".join(t for pg in pages for (x0, x1, y, sz, t) in pg)
    check("TROFFONLYWORD" not in text and ".sp" not in text and ".bp" not in text,
          "inset-stroffet: no troff request or text is printed")
    check("could not be printed" not in text, "inset-stroffet: no placeholder is drawn")
    check(re.search(r"INFO  inset-stroffet\.pdf: \d+ page\(s\), 0 inset\(s\) not printed", fixture_log(base)) is not None,
          "inset-stroffet: no inset is counted as not printed")
    check("goes on after them" in text and "Paragraph 4" in text, "inset-stroffet: the text around the requests prints")

register(["inset-stroffet"], layout=stroffet_layout)
