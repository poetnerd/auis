# Phase 5 session G: Preview in messages (2026-12-13)

Status: done, stopped. No commits. Diff: `print-phase5-msgpreview-session.diff`
(fossil diff of 11 tracked files, plus the new untracked
`revival/tests/print-tests/msprintdrv.c` appended).

## What it does
- Menus (`messages.c`): `This Message~30,Preview~42` (proc
  `messages-preview-current`, mask MENUMASK_MSGSHOWING) and
  `Marked Messages~25,Preview All~21` (`messages-preview-marked`,
  MENUMASK_HASMARKS). No key bound. The captions view has no Print menus of its own.
- Flag path: new `AMS_PRINT_PREVIEW` 8 and `AMS_PRINT_HOLD` 16 in `ams.h`.
  `captions_PreviewVisibleMessage` (new method, appended to captions.ch; shares
  its body with PrintVisibleMessage in capaux.c, keeps ROT13/fixed) and
  `MARKACTION_PREVIEW` (captions.c: counts marked captions first, passes HOLD on
  all but the last) call `CUI_PrintBodyFromCUIDWithFlags` -> `MS_PrintMessage`.
  `flags` is already an int through cuilib, the snap stub and the ms server, so
  no stub changed. cuilib's success/failure texts say "preview" for the flag.
- `msprint.c`: a preview request goes to its own queue `.MS.ToPreview.<pid>.<n>`
  (no printer suffix); the preview/hold bits are masked out of
  `X-Andrew-Text822Mode`. Without HOLD it runs that queue at once through the new
  `RunQueue(prefix, preview)` (PrintPendingRequests' old body): `ezprint -o
  Messages_You_Wanted_To_Preview -p -z file...`, no `-S`. PrintPendingRequests
  keeps its delay/collision guard and runs only `.MS.ToPrint`. So a waiting
  print never joins a preview and vice versa.
- Preview failure: `-p` uses only PDFPreviewCommand (print.c never falls back to
  print in that mode); ezprint reports "apparently failed" on stderr and
  renames the queue files PrintErr.N, as for a failed print. messages does not
  wait for ezprint (a viewer that blocks would hang it), so the report is on
  messages' stderr, not its message line.
- Help: msgs.help (Preview, Preview All), msgproc.help (both procs).

## Binaries
make install in ams/libs/hdrs, ams/libs/ms (libmssrv.a), ams/libs/cui
(libcui.a), atkams/messages/lib (amsn.do, captions.do, messages.do relinked),
atkams/messages/doc, ams/msclients/cui (cuin), ams/msclients/imapsync. vui, nns
and ams/ms are not built in this tree (no Makefile / no install target).
`nm -g build/bin/runapp`: none of MS_PrintMessage, CUI_PrintBody*, captions__*
-> no relink needed.

## Tests
- `run-ezprinttest`: new `msg-*` runs drive the real queue code: msprint.o
  extracted from the installed libmssrv.a, linked with `msprintdrv.c` (stubs for
  the rest of the server; flag values taken from ams.h). Checks (new
  `ezprint-msgpreview` in printcheck/mail.py): one message and three marked
  (ezprint runs 0,0,1) each give exactly one PDF to the preview command, nothing
  to print/troff/stub lpr/open, queue files deleted, full mail layout per
  message; mixed: a queued print waits through a preview, then prints alone
  (PRINTER=testq); failing preview command: no PDF printed, files PrintErr.1/2.
  Fresh dirs g1, g2: 320 checks ALL PASSED (55 new).
- `run-printtexttest --compare scratchpad/r5g`: ALL PASSED; DIFFERS msgs.pdf
  only, from the added help text (gs txtwrite diff: the two new paragraphs and
  page reflow). Not blessed: rerun with --bless after reviewing.
- PNGs: scratchpad/png/p5g-marked-{1,2,3}.png.

## Notes
- If an error stops Preview All partway, the held files stay queued and join
  the next preview.
