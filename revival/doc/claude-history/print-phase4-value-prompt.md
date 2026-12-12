# Task: PDF printing, phase 4: the value family, through one common routine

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
ranges. Print checks: `revival/tests/print-tests/printcheck/` (read
`core.py`'s docstring, add a `value.py`). Look at your own PNGs once.

## Goal (wdc's choice: one common print routine, not per-view ports)

The value views (`src/atk/value/*v.c`, all `valueview` subclasses:
piano, slider, button, onoff, bargraph, check, fourway, clicklist,
thumb, string/entry fields, mbutton, control, ...) print what the screen
draws, **by running their own screen drawing code against a print
drawable**:

- A new `graphic` subclass (e.g. `printgraphic`, in `src/atk/printdev`,
  dynamic) whose drawing methods forward to a `printdev`: lines, rects
  (fill/border), ovals/arcs, trapezoids/polygons, strings (`DrawText`/
  `DrawString` with the alignment flags), fonts (map the ATK fontdesc to
  the print fonts as txtvps does), colours (fore/back, named and RGB),
  transfer modes (COPY/BLACK/WHITE/INVERT: map to sensible fills; INVERT
  over a known background), gray tiles (to gray levels), clipping,
  coordinate origin and visual bounds. Pixel operations (BitBlt,
  WritePixImage, ReadPixImage) are not supported: report their use.
- **Font metrics** must work with no window: views call
  `fontdesc_FontSummary`/`StringSize`/`CharSummary(font, GetDrawable(self))`.
  Find how fontdesc dispatches on the graphic and make the print
  drawable answer from the print fonts' AFM metrics (or another sound
  way); never touch X.
- `valueview` gets the printdev view protocol once, for every subclass:
  `GetDevPrintInterface("generic")`, `DesiredPrintSize` (the screen's
  natural size computed without a window, or a fixed size per class if
  the screen asks only of the parent: find out; never call
  `DesiredSize`), `PrintDevRect` (install the print drawable as the
  view's drawable for the duration, set its bounds to the rectangle,
  call the view's `DrawFromScratch`, restore), `PrintDevDoc`. A subclass
  that cannot print this way (pixel ops, X state) opts out and gets the
  placeholder, counted.

## Step 1: feasibility gate (stop if it fails)

Survey which graphic calls the value views make (grep their `.c` files
for `<prefix>_Draw*`, `_Fill*`, `_Set*`, `fontdesc_*`, `GetDrawable`,
`BitBlt`, `PixImage`) and how a view reaches its drawable (`view.ch`,
`graphic.ch`). Build the print drawable for that set and prove it on two
views first: **pianoV** (keys, labels) and **sliderV** (metrics,
borders, value text). If either cannot be made to work without
per-view code or without X, **stop and report** what blocks it, with a
recommendation; do not fall back to hand ports on your own.

## Then: the whole family

Every value view built here (see
`revival/doc/claude-history/print-inventory-REPORT.md`). Check whether
any statics are involved (`nm -g build/bin/runapp`, relative path from
the checkout root); if a relink is needed, stop once and ask wdc,
giving the exact command from the postscript root.

## Tests

- Fixtures `inset-value*.ez` (generator if convenient): every value view
  at least once, in text and in an lset/arbiter cell as real documents
  use them (see `revival/piano_isolated.ez`, `build/lib/arbiters/Arb`,
  `vallist`); labels, values, colours/fonts where the views have them.
- `printcheck/value.py`: valid output, each view's ink inside its
  rectangle, its label/value text present once, skipped counts exactly
  the opted-out views, bytes identical on a second run.
- `run-printtexttest` ALL PASSED; `--compare` in a fresh dir: NEW for
  yours, DIFFERS only for documents holding value views
  (`piano_isolated` should drop from 15 not printed to 0, `xmas` from 2
  to 1): name each. Do not `--bless`.
- 100 dpi PNGs into `scratchpad/png/` (`inset-value*`, `piano_isolated`).

## Stop at the end

Reply in under 25 lines: the survey result, the print drawable's design
(what maps to what, how metrics work), files changed, which views print
and which opt out and why, test results, golden diffs, PNG paths, the
fixture list for screen captures (short), rule deviations. Write
`revival/doc/claude-history/print-phase4-value-REPORT.md` (under 80
lines). Note in it which other unprinted insets from the inventory
(lookz, label, strtbl, suite, ...) the print drawable could cover later.
