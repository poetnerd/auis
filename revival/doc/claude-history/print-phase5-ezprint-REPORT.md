# Phase 5 session A: ezprint on the PDF path, mail fixtures (2026-12-12)

Status: done, stopped. No commits. Diff: `print-phase5-ezprint-session.diff`
(its run-printtexttest hunk also holds the earlier session's uncommitted edits).

## ezprint
- `ezprinta.c`: PRINT = `print_PRINTAUTO`, PREVIEW (`-p`) = `print_PREVIEWAUTO`,
  TROFF (`-t`) = -1 (it was 2, the same value as `print_PRINTPDF`).
  `make install` in src/atk/ezprint: only `ezprinta.do` changes, no relink.
- Printer name: `-P`/`-S` put it in `LPDEST` and `PRINTER`. print.c's default
  PDF command becomes `lpr -P <name>`; a custom `PDFPrintCommand` gets it only
  through those two variables (the log showed `PRINTER=testq LPDEST=testq`).
- Scratch HOME preferences: `PrintMethod: pdf`, PDFPrint/PreviewCommand = `cp %s
  <scratch>/...`, troff print/preview commands = echo. A stub `lpr` and `open`
  were also put first on PATH. The first `-p` run reached the copy command
  (cmd.log said "preview", not "STUB open").
- `-p` on an .ez gives a valid PDF (gs nullpage OK). Its /tmp PDF stays behind
  (that is the open preview temp-file item).
- `-o Messages_You_Wanted_To_Print -z -S testq a.ez mail.ez` (msprint's call):
  two valid PDFs, two print jobs, both sources deleted, no /tmp PDF left.
- `-t -o f` writes troff (208 lines) and runs no command.

## Found on the way
1. **gethome() truncates HOME at 99 characters** (overhead/util/lib/gethome.c,
   `static char home[100]`, strncpy with no terminator). The first profile read
   uses getenv; any later re-read (AMS's `MS_ReInitialize` calls
   `refreshprofile`) loads `<truncated>/preferences`, so every preference is
   lost. With my first (101-character) scratch HOME, the MIME mail's job went
   to **`lpr`** (the stub caught it). Not fixed: it is static (libutil, linked
   into runapp). Tests now use HOME paths of 99 characters or fewer. Fixing it
   needs MAXPATHLEN plus termination and a relink.
2. **text822 started the message server just to name a temp file.** In
   printtexttest this crashed (amsn `CUI_Initialize` strcpy of a NULL program
   name). In ezprint it ran the whole MS_Initialize. Fixed: text822.c gets a
   static `GenTmpFileName()` (mkstemp in `AMStempfilelocation` or /tmp) for
   its 4 calls. `make install` in src/atkams/messages/lib, no relink. amsutil
   still writes `messages.BinaryOptions` to the scratch preferences.

## Mail fixtures (text/mail-plain, mail-mime, mail-headers .ez)
Written as msprint writes them (`\begindata{text822, N}`, Printed-For/From/
Date, raw message). All content is synthetic (example.com, 192.0.2.x). mail-mime
is multipart/mixed: a text part plus an HTML part. `printcheck/mail.py` checks
that Date/From/To(/Cc)/Subject each print once and in order, that the body text
prints, that every minor header comes after the body, and that there is one
footnote mark. `mail-repeat` checks the bytes are the same on a second run.

Today's look against decision 2: it already matches. Key headers are in the
body in bold. The minor headers, Printed-* first, are in a footnote whose mark
follows the Subject. Two points to note: the footnote prints at 12 pt, body
size, not small text; and the HTML part of a multipart/mixed prints only as
"[attachment: unnamed (text/html, 235 bytes)]".

## Tests
`run-printtexttest --compare scratchpad/r1`: ALL PASSED in every run. NEW:
mail-plain, mail-mime, mail-headers, and skip-inline (the earlier session's).
DIFFERS: cont-lset-scroll, contents, contents-numbered, contents-titlehdr,
inset-mixed, inset-value, piano_isolated, skip, styles and xmas. This is the
same list print-polish-horizontal-REPORT gives for the uncommitted txtvps.c
work; none comes from this session. Not blessed.
PNGs: scratchpad/png/p5a-mail-{plain,mime,headers}-1.png.

## Files
ezprinta.c, text822.c (both compile, installed); run-printtexttest,
printcheck/__init__.py, new printcheck/mail.py, and 3 new fixtures (not
`fossil add`ed).
