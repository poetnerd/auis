"""Help files (raster counts) and the sweep of documents that only have to print validly."""
import os, re
from .core import HERE, check, images, page_streams, register


# documents printed only to prove that creating every kind of inset view
# headless does no harm: the output must be valid, nothing more
SWEEP = {"testing", "render_test", "piano_isolated", "keymap", "happybday", "xmas", "README",
         "linkins", "circpi", "clock", "gemacsdf", "layout", "mkbrowse", "pshbttn", "timeday", "wrtstmp"}

HELP_RASTERS = {"ezscan", "headertxt", "note", "psinset", "stroffet"}

def help_rasters(stem, base):
    root = os.path.abspath(os.path.join(HERE, "..", "..", ".."))
    src = open(os.path.join(root, "build", "help", stem + ".help"), "rb").read()
    want = len(re.findall(rb"\\view\{rasterview", src))
    got = sum(len(images(t)) for t in page_streams(base + ".pdf"))
    check(want > 0 and got == want, "%s: all %d rasters of the help file are drawn (%d)" % (stem, want, got))

register(SWEEP, sweep=True)
register(HELP_RASTERS, layout=lambda stem, base, pages: help_rasters(stem, base))
