#!/usr/bin/env python3
"""Checks for printtexttest output (run with python3 -I).

usage: check-text.py outdir stem...

For each stem it looks at outdir/<stem>.pdf, .ps and .expected and checks:
  - Ghostscript accepts both files with exit 0 and nothing on stderr;
  - the text Ghostscript extracts from the PDF equals the expected text,
    ignoring whitespace, the page-number footers and any placeholder
    lines for insets that cannot be printed;
  - the PostScript file gives the same text as the PDF;
  - per-fixture layout checks (margins, justification, line spacing,
    indents, page counts, colours, rules).
Prints PASS or FAIL per check; exit status 1 if any failed.

The checks live in the printcheck package, one module per inset family;
printcheck/core.py says how to add one."""
import os, sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from printcheck import main

if __name__ == "__main__":
    sys.exit(main(sys.argv[1], sys.argv[2:]))
