# Task: PDF printing, phase 4: sbutton, compress, chomp

Work in `/Users/wdc/src/AUIS/postscript/` (Fossil branch `postscript`).
Hard rules (`revival/doc/sonnet-playbook.md`, read it, including the
relink recipe and the GUI deny-rule note): no fossil commits; no
`fossil revert`; never `rm`, never `sed -i`; edit files only with the
file-editing tool (fixtures with significant trailing whitespace may be
written by a generator script you add to the tree); ONE plain command
per Bash call (no `;`, `&&`, `|`, loops or command substitution; to trim
output, redirect to a scratchpad file and read it with the Read tool);
always `cd` into the postscript checkout in absolute paths (an earlier
session built in trunk by mistake); no parallel builds; build log
`/Users/wdc/src/AUIS/postscript/dependInstall.log`; fresh output
directory per test run; stop and report any permission refusal without
retrying another way; never launch GUI apps; never print to a printer;
never edit `site.h` or the config files.
Scratchpad:
`/private/tmp/claude-501/-Users-wdc-src-AUIS/375ea01f-e71c-415c-b64b-1631062793a8/scratchpad/`.

Lean in process; **complete in coverage**: every style and option each
inset supports gets a fixture and a check. Look at every page of every
PNG yourself.

## Goal

These views print what the screen shows, through `printdev`
(design doc section 7.2: "sbuttonv, compressv: troff boxes, small"):

- **`sbuttonv`** (`src/atk/supportviews/sbuttonv.c`, data
  `sbutton.c`): a row/grid of buttons, each with a label and a style
  (the same style family as `pushbutton`: plain, boxed, 3-D, rounded,
  simple box, Motif, ...), colours and fonts from its prefs. Print
  every button as the screen draws it, in its screen layout (rows and
  columns, sizes). Reuse what the pushbutton work did
  (`src/atk/value/pshbttnv.c` print code, its `ButtonStyle()` fallback
  for unknown styles, and its bad-colour fallback): share code rather
  than copy it if that is clean, and say which you did.
- **`compressv`** (`src/atk/srctext/compressv.c`): a folded region of
  source text shown as a one-line box ("n lines compressed" or
  similar). Print what the screen shows: the box with its label, not
  the hidden text.
- **`chompv`** (`src/contrib/champ/chompv.c`): **not built**
  (`MK_CHAMP` is off in the site configuration, like ness). Do not
  enable it. Inventory what it shows and say what building champ would
  take (which config switch, what else it pulls in, any known build
  problems); write no chomp code.

Each printing view gets `GetDevPrintInterface("generic")`,
`DesiredPrintSize` (no window: never call `DesiredSize`), `PrintDevRect`,
and `PrintDevDoc` if a document can be only that inset. Follow the
existing pattern (`pshbttnv.c`, `clockv.c`, `src/atk/adew/adewprt.h`
for child printing helpers). Scale down to fit, never up (the
project-wide rule for now).

**sbuttonv is linked statically into `runapp`** (check with
`nm -g build/bin/runapp`, run from `/Users/wdc/src/AUIS/postscript`,
relative path only), and it has subclasses: `sbttnav`
(supportviews), `prefsbv` (prefed), `nbutterv` and `mailobjv`
(`src/atkams/messages/lib`). A `sbuttonv.ch` change means `make clean`
plus rebuild in supportviews and in every directory with a subclass or
an includer (find them all; stale `.eh`/`.ih` hazard, see the playbook),
then the library install the playbook describes, then a relink of
`runapp`, which **wdc does**. When you need that relink, stop and ask
for it, giving him the exact command to run from the postscript
checkout root; that is the one stop allowed before the end. Check
afterwards that `build/bin/runapp`'s time is newer than your build.

Known, deferred, do not change: inline insets get the whole column
width, and a line after an inset starts with a space (`txtvps.c`;
roadmap "After all target insets print").

## Step 1: inventory (no edits)

From the sources (`.c`, `.ch`, `.doc`/`.help`): every style, option and
pref of sbutton; what compressv draws and its states; what chomp shows.
Which real documents use each (search `build/help`, `build/lib`,
`revival/`, `src/` for `\begindata{sbutton` and `\begindata{compress`;
note any document counted as not printed today because of them). Every
item needs a fixture.

## Tests

- Fixtures in `revival/tests/print-tests/text/`, named `inset-sbutton*`
  and `inset-compress*`: every style, single and multi-row/column
  layouts, long labels, unknown style and bad colour names, fonts,
  inline and whole-document cases; compress with short and long folded
  regions, several in one document, at the start and end of a text.
- Checks (`check-text.py`, `check-cover.py`): valid PDF/PS, labels
  present once, skipped counts right, each inset's ink inside its
  rectangle, bytes identical on a second run.
- Add the fixtures to `run-printtexttest`, `ez-print-text-gui-test`'s
  `ALLDOCS`, `steps()` (self-contained entries) and `expected_pages()`.
- `run-printtexttest` (ALL PASSED), then `--compare` in a fresh dir.
  Expect NEW for your fixtures and DIFFERS only for documents holding
  these insets: name each and why. Do not `--bless`.
- 100 dpi PNGs into `scratchpad/png/` (`inset-sbutton*-N.png` etc.).

## Screen comparison

Do not launch ez. The orchestrator captures the screen renders itself
(520 px wide window) after you stop. Keep each fixture to one screenful
(under about 1250 px tall on screen) where you can.

## Stop at the end

Reply in under 30 lines: inventory, files changed, what prints and what
doesn't, the chomp/champ findings, test results, golden diffs, PNG
paths, the fixture list for the screen captures, rule deviations, and
the `ez-print-text-gui-test run <fixtures>` / `check` commands. Draft
`revival.md`/`porting-changelog.md` entries for any genuine old bug,
marking hunks portable to trunk. Write
`revival/doc/claude-history/print-phase4-sbutton-REPORT.md` (under 90
lines). If you hit a real design question first, stop and ask it.
