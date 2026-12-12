# Task: PDF printing, phase 4: psview (embedded PostScript)

Work in `/Users/wdc/src/AUIS/postscript/` (Fossil branch `postscript`).
Hard rules: read `revival/doc/sonnet-playbook.md` first and follow it
(shell-command rule, read only what you need, relink recipe, GUI deny
rule). Also: no fossil commits; no `fossil revert`; never `rm`, never
`sed -i`; no parallel builds; build log
`/Users/wdc/src/AUIS/postscript/dependInstall.log`; fresh output
directory per test run; never launch GUI apps; never print to a printer;
stop and report any permission refusal without retrying another way.
Scratchpad:
`/private/tmp/claude-501/-Users-wdc-src-AUIS/375ea01f-e71c-415c-b64b-1631062793a8/scratchpad/`.

**Cost matters (wdc has a usage budget).** Read by `grep -n` and line
ranges, not whole files. Print checks live in
`revival/tests/print-tests/printcheck/`: read `core.py`'s docstring and
add a `psview.py` module; do not read other family modules except one
short example (`stroffet.py`, `pushbutton.py`). Look at your own PNGs
only, once each.

## Goal (decided by wdc)

A `ps` inset (`src/contrib/mit/annot/ps.c`, `psview.c`; an `icon`
subclass whose child text holds the user's PostScript, with a print size
`pwidth`/`pheight` in points, set from the menu or from
`%%BoundingBox`) prints the **rendered PostScript** at its print size,
not the icon and not the source text:

- **PostScript output (`psdev`):** pass the code through as EPS:
  `save`, translate/scale so the BoundingBox (or 0 0 pwidth pheight)
  fills the inset's rectangle, `/showpage {} def` inside the save
  (psview.c already notes "showpages are wiped out"), the code,
  `restore`. Follow what the troff path did (psview's/ps's Print) for
  the transform.
- **PDF output (`pdfdev`):** run Ghostscript at print time on an EPS
  wrapper (`gs -q -dSAFER -dBATCH -dNOPAUSE -sDEVICE=pdfwrite
  -dEPSCrop ...` to a temp file in a private temp dir, removed after),
  then import the resulting page into our PDF **as a vector form
  XObject** (`/Type /XObject /Subtype /Form /BBox ... /Resources ...`
  with the page's content stream and every object it references copied
  in and renumbered), drawn with `cm` at the inset's rectangle. Keep it
  vector; do not rasterise. You will need a small reader for gs's
  output: ask gs for an uncompressed, xref-table PDF if that makes
  reading simpler (`-dCompressPages=false`, and no object streams:
  check which switches this gs honours, e.g. `-dNOOBJSTM` or
  `-dWriteObjStms=false`, and `gs --version`); handle what gs actually
  writes (fonts, images, ExtGState, indirect lengths), and fail safe:
  on any parse surprise, fall back to the placeholder.
- **No Ghostscript, or gs fails, or the code is empty:** the standard
  labelled placeholder at the print size, counted as not printed.
- Determinism: goldens must stay byte-reproducible on this machine
  (`SOURCE_DATE_EPOCH`); strip or fix any dates/IDs gs writes that end
  up in our file. Never let gs run unsandboxed (`-dSAFER` always).
- Find where `ps`/`psview` live and how a printdev view reaches the
  device kind (psdev vs pdfdev). If this needs a new `printdev` method
  (e.g. "embed raw PostScript" / "embed form XObject"), add it to
  `printdev.ch` and both devices, rebuild `src/atk/printdev` (check
  with `nm -g build/bin/runapp`, relative path from the checkout root,
  whether anything there is static; if a relink is needed, stop once
  and ask wdc, giving the exact command from the postscript root).
- `GetDevPrintInterface("generic")`, `DesiredPrintSize` (the print size;
  scale down to fit the column, never up), `PrintDevRect`,
  `PrintDevDoc` if a document can be only a ps inset.

## Step 1: inventory (no edits)

What the screen shows (icon; opened: source text), the datastream
(find or build an example: `build/help/psinset.help` has one?), how the
print size is stored and set, what the troff Print did. Every case
below needs a fixture.

## Tests

- Fixtures `inset-ps*.ez` in `revival/tests/print-tests/text/`
  (a generator script if convenient): a simple vector figure (lines,
  fill, text in a standard font) with a BoundingBox; one without a
  BoundingBox (print size from pwidth/pheight); one that calls
  `showpage`; one with an embedded image (`image` operator); one wider
  than the column (scaled down); two in one document; inline and
  whole-document; empty code; invalid PostScript (gs errors →
  placeholder, counted).
- `printcheck/psview.py`: valid PDF/PS; in the PDF a Form XObject is
  present and used, no raster image where the source had none, the
  figure's text extractable at the right place (gs txtwrite), ink inside
  the inset's rectangle; in the PS the EPS code appears once inside
  save/restore; placeholders and skipped counts exactly as above; bytes
  identical on a second run. Plus one run with gs off the PATH (set
  PATH in a run line in `run-printtexttest`) showing placeholders.
- Add fixtures to `run-printtexttest`, `ez-print-text-gui-test`'s
  `ALLDOCS`, `steps()` and `expected_pages()`.
- `run-printtexttest` ALL PASSED, then `--compare` in a fresh dir:
  NEW for yours, DIFFERS only for documents with ps insets
  (`psinset.help`?): name each and why. Do not `--bless`.
- 100 dpi PNGs of your fixtures into `scratchpad/png/` (`inset-ps*`).

## Stop at the end

Reply in under 25 lines: inventory, design (how the XObject import
works, what gs switches), files changed, test results, golden diffs, PNG
paths, the fixture list for screen captures, rule deviations. Draft
`revival.md`/`porting-changelog.md` text for any genuine old bug. Write
`revival/doc/claude-history/print-phase4-psview-REPORT.md` (under 80
lines). If you hit a real design question, stop and ask it.
