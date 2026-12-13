# Phase 5 (mail printing) survey, 2026-12-11

Reading only; nothing run, no code written.

## What each path does today
- **Print chain.** captions__PrintVisibleMessage (capaux.c:176) and
  MARKACTION_PRINT (captions.c:1721, Print Marked at messages.c:671) both call
  ams_CUI_PrintBodyFromCUIDWithFlags -> MS_PrintMessage (msprint.c:71). It
  writes `~/.MS.ToPrint.<pid>.<n>[_printer]`: a `\begindata{text822,id}`
  wrapper with Printed-For/From/Date headers, optional X-Andrew-Text822Mode
  (ROT13/FIXED flags), then the RAW message file. So print goes THROUGH the
  text822 class, not plain text. PrintPendingRequests (msprint.c:190) then
  vforks `ezprint -o Messages_You_Wanted_To_Print -z [-S<printer>] files...`
  (-z = lock and delete after printing; failed files are renamed PrintErr.N).
- **ezprint.** `build/bin/ezprint` exists. ezprinta.c reads each file through
  filetype/class_NewObject, then print_ProcessView(v, popt, ...). popt defaults
  to PRINT = 1 = print_PRINTTROFF, `-p` = 0 = PREVIEWTROFF, `-t` writes troff
  to stdout. So ezprint STILL FORCES TROFF: print.c only takes the PDF path for
  modes 2-5 (PRINTPDF/PREVIEWPDF/PRINTAUTO/PREVIEWAUTO). ezprint's mode
  constants are private (ezprinta.c:70-72) and do not use print.ch's names.
  PrintAuto honours the PrintMethod pref (pdf/troff/auto, fallback if no pages).
  ProcessViewPDF uses PDFPrintCommand/PDFPreviewCommand (default lpr [-P q] /
  open). ProcessPDF with removewhendone deletes the temp PDF after lpr.
- **sendmessage Preview** (sendaux.c:472 DoPreview): writes a temp file
  (unscribed text, or raw formatting with mode 12), vforks
  `ezprint -p -z <file>`. Vector is {ezprint, "-p", "-z", file}. With ezprint
  on PREVIEWAUTO it would open a PDF via PDFPreviewCommand; the -z deletes the
  temp file after the viewer is launched, which races `open` (see decisions).
- **text822 headers** (text822.c:383-600): major (key) headers always shown;
  minors go into a footnote (usefn = usefootnote AND printminorheaders, both
  profile prefs default TRUE) or, with usefn off, small 8pt text above the body.
  When read via captions (IsReallyTextObject, capaux.c:825) minors are always
  inserted as tiny text above StartOfRealBody and screen scrolls past them. When
  ezprint reads the wrapper, text822__Read passes IsReallyTextObject=FALSE, so
  the footnote path applies (fnote insets: PDF text print handles footnotes).
  Unknown: whether the print-time headers (Printed-For etc.) look sane in PDF.
- **HTML lset options.** htmlatk.c sets toporigin (InsertRowView), radius,
  borderwidth, bordercolor (RoundLeaf, line 3822) and shrinkwidth on lset
  leaves in memory only. The print code (lsetv.c DrawNode 1504, LeafPad ~1390)
  draws bgcolor and pads for borderwidth but never draws the rounded corners or
  border line; shrinkwidth and toporigin are not consulted (PrintNatW,
  NodeHeight use contentwidth/natural sizes only). Screen code to mirror:
  lsetv.c:289-400 (corners/border), 220-260 (shrink), 715-725 (toporigin).

## Test route (no GUI, no printer)
- A fixture is exactly what MS_PrintMessage writes: a scrubbed .eml wrapped in
  `\begindata{text822,1}` ... `\enddata{text822,1}`. printtexttest.c ReadText
  already reads any `\begindata{<class>` file, so text822 needs no new driver
  code, only fixtures in revival/tests/print-tests/text and a golden or text
  check through printcheck/. For HTML mail the lset options are in-memory, so
  they need a new printtexttest mode (or htmlatktest mode) that renders the HTML
  via htmlatk.c into a text, then prints without a write/read round trip.
  Fixtures: scrub as in feedback rules; revival/tests/html-synth/*.html are
  synthetic and safe.
- Never run messages/ezprint on real HOME; ezprint tests use PDFPrintCommand
  set to a harmless command and a scratch HOME.

## Plan (small sessions)
1. **ezprint to PDF.** ezprinta.c: PRINT -> print_PRINTAUTO, `-p` ->
   print_PREVIEWAUTO, keep `-t` troff. Files: ezprinta.c only (ezprint is a
   .do/bin, no runapp relink; `make install` in src/atk/ezprint). Check: `ezprint
   -p` with a scratch HOME and PDFPreviewCommand=cp-to-scratch yields a valid PDF
   (gs nullpage) for an .ez; a `-z` file is deleted afterward.
2. **Mail wrapper fixtures + text822 print check.** Add 3 scrubbed text822
   fixtures (plain, MIME multipart, with Printed-* headers) and a check in
   printcheck/. Finds the header look. No relink if only fixtures; text822
   changes need `make install` in atkams/messages/lib (amsn.do/text822.do).
3. **Header trimming.** Implement the decided header set (text822.c print
   path; maybe drop Printed-* lines in msprint.c). Needs make install in
   ams/libs/ms then atkams/messages/lib then ams/msclients/cui.
4. **messages Print/Print All end to end.** Check PrintPendingRequests under a
   scratch HOME with a fake lpr; fix -S/printer plumbing for PDF (print.c uses
   LPDEST/PRINTER, set by ezprint -P/-S). Checks: queue files removed, one PDF
   job, PrintErr rename on failure. No relink.
5. **sendmessage Preview.** Make DoPreview match decision; mind -z delete vs
   viewer startup. sendaux.c in amsn.do; no relink.
6. **lset print: rounded corners/border.** lsetv.c DrawNode/AdewPrintChild;
   new HTML-print test mode + fixtures from html-synth. adew is dynamic? verify
   with `nm -g build/bin/runapp | grep lsetview` first; relink only if static.
7. **lset print: shrinkwidth and toporigin** (same files, same fixtures).

## Decisions for wdc
1. Should messages Print send a PDF to `lpr` (as File > Print does), or only
   preview, or follow the PrintMethod pref (auto, with troff fallback)?
2. Which headers does a printed message show: key headers only, key plus minors
   as a footnote (today's printminorheaders default), or everything? Keep the
   Printed-For/From/Date lines and the cover-banner style?
3. One PDF per message (today's queue) or one job for all marked messages?
4. What should sendmessage Preview open: a PDF of the formatted message in the
   viewer, keeping today's two choices (unformatted / raw formatting)?
5. Should `-z`/temp files be kept until the viewer exits (a few seconds), since
   `open` returns immediately?
6. Is it acceptable that rounded corners/borders print as simple square boxes
   if exact corner drawing proves costly (session 6 scope)?
