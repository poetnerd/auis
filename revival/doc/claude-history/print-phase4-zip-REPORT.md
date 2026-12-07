# Phase 4, zip inset: report

Approach as recommended: `zipprint` got a printdev mode; the 14 zip object
classes are unchanged (except zipoimbd).

## Changes (all under src/contrib/zip/lib unless noted)
- zipprint.ch: new data fields at the END (`dev`, `devfont`, `devfontsize`),
  no layout change for existing fields; no new zipprint methods.
- zipvr00.c: every primitive (Move_To, Draw_To, Close_Path, Draw_Multi_Line,
  Draw_String, Change_Font, Draw_Line, Draw_Rectangle, Draw_Round_Rectangle,
  Draw_Ellipse/Circle, Draw_Arc, Fill_Trapezoid) draws through printdev when
  `self->dev` is set; the PostScript/troff code is untouched. Datastream
  header/trailer return at once in dev mode.
- zipv.ch/zipv.c: GetDevPrintInterface("generic"), DesiredPrintSize (natural
  = view pixels at 80 px/in, scaled down only, no window), PrintDevRect
  (resets "printinsetsskipped", fits, sets Printer->dev, Print_Pane).
- zipoimbd.c: dev branch prints the inner view if it answers "generic",
  else a dashed placeholder; skipped count added to the zip's
  "printinsetsskipped" (child's count propagated).
- Tests: new text/inset-zip.ez + checks; skip.ez, inset-mixed.ez and
  inset-table-cells.ez switched from zip to calc (still can't print);
  check-text.py and run-printtexttest updated.

## Drawn / not drawn
Drawn: line, polyline, polygon, path, rectangle, round rectangle, circle,
ellipse, arc (polyline approximation), trapezoid, caption text (standard 14
via printfont_Lookup), symbols (Draw_Symbol uses the same primitives; not
separately tested), embedded insets.
Not drawn: Arc_To (unused by any object), line cap/join (printdev has none),
dash only first on/off pair of a pattern.
Arrow: drawn through Draw_Multi_Line; in the test fixture it appears as a
very small mark, not the long shaft I expected; I did not investigate
whether the fixture's coordinates or the arrow code are at fault.
Zip symbols and embedded-inset paths were not exercised by a test.

## Build
`make dependInstall` in src/contrib/zip/lib (clean). zipprint.do, zipv.do,
zipoimbd.do rebuilt. Nothing statically linked changed; no runapp relink.

## Test
Suite: ALL PASSED: 0 failures (scratchpad/ptt-zip1). inset-zip: 1 page,
0 skipped insets, captions present, inside margins.
PNG: scratchpad/png/inset-zip-1.png

## Follow-up: symbols and nested insets (inset-zip-more.ez)
- Symbols print as the real shapes (FlowChart;3 diamond, Mathematical;1
  curve). Sets are named by library file or old name ("FlowChart", not
  "Flowchrt"); a wrong name used to make Print_Object fail, which stopped the
  whole drawing (Print_Image loops while status is ok). ziposym.c now draws a
  dashed box, counts it as skipped and carries on.
- Nested: text inset prints inside the zip; calc gets a dashed box; the
  document-level count is 1 (2 with a bad symbol set, tried by hand).
- Bug found and fixed (zipoimbd.c, ziposym.c): `struct atom *type` was
  uninitialized before dataobject_Get, which compares it, so the skipped
  count was randomly lost. Same pattern is in figv.c FigDevSkipped
  (`struct atom *type;`), not touched: worth a `= NULL` there too.
- Arrow fix by coordinator (DK_POLY starts at origin) kept.
