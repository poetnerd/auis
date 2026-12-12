# Phase 4: image inset printing

Changed:
- src/atk/image/imagev.ch, imagev.c: overrides GetDevPrintInterface ("generic"),
  DesiredPrintSize, PrintDevRect (one printdev_Image call). Only imagev changed;
  image.ch untouched. Rebuilt with make dependInstall in src/atk/image (log in
  dependInstall.log); imagev.do is dynamic, no runapp relink needed.
- revival/tests/print-tests/text/inset-image.ez (new, 64x64 colour GIF from testing.ez),
  run-printtexttest (fixture + stem), check-text.py (inset-image checks only).

Size rule: pixel size at 72 dpi (1 px = 1 pt); if wider than the width offered,
scaled down proportionally; never scaled up. Uses the original image, not the
on-screen scaled copy.

Flattening: all four image types converted to 8-bit samples for printdev_Image:
bitmap -> 1 component grey (set bit = black); greyscale -> 1; mapped RGB (colormap
>>8) -> 3; true colour -> 3. No alpha/other formats exist in image.

Test: run-printtexttest says ALL PASSED: 0 failures (valid PDF/PS, 0 inset(s) not
printed, one image inside margins, 64x64 pt).
PNG: scratchpad/png/inset-image-1.png (100 dpi).

wdc: nothing to run; optionally eyeball the PNG and a live print of a doc with an image.
Open question: none.
