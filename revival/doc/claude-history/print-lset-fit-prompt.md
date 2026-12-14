# Task: wide flexible inset wraps in print; stacked lset height on screen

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

**Cost matters.** Read only the ranges you need (`grep -n` first).
`txtvps.c`: `MeasureView` (~line 1467) and the break test after it
(~line 1644). `lsetv.c`: `lsetview__DesiredSize` (~line 757) and
`lsetview__DesiredPrintSize`. `lpair.c`: its `DesiredSize`. Look at
PNGs only for pages whose goldens change: at most ~10 page images.

Background: `claude-history/print-inline-layout-REPORT.md` (the rule
print copies from the screen, `drawtxtv.c:331`).

## Fault 1 (print): an inset with a minimum width shrinks into the rest of the line

Fixture `revival/tests/print-tests/text/cont-lset-split.ez`, the line
"minwidth 700, wider than the column: scaled down to fit:".

- **Screen:** the lset (minwidth 700) does not fit in the rest of the
  caption's line, so it moves to a line of its own at full width.
- **Print:** `MeasureView`'s probe classes it as flexible (it takes any
  width it's given, from 700 up), so it is offered the rest of the line
  (~150 pt) and scaled down into it: about a fifth of its size,
  unreadable.
- **Wanted:** the screen's rule. A flexible inset that needs more than
  the rest of the line goes to a line of its own. There it is offered
  the full column and scaled down only if still wider (here 468/700).
- Find out what `lsetview`'s print size answers when offered less than
  its minwidth (its minimum, or the offered width?).
  - Prefer a general rule in `txtvps.c` that would work for any inset
    with a minimum, not an lset test.
  - If print size methods hide the minimum by answering the offered
    width, say so and propose the smallest general fix (for example, an
    answer at the rest of the line that exceeds it means "wrap"). Then
    implement it.
- `txtvps.c` is linked statically into runapp. wdc relinks; tell them.

## Fault 2 (screen): a stacked lset is cut off at the bottom

Same fixture, "v50 stacked, half and half" (and "v25"). On screen only
the top half's text and the bar show; the bottom half is cut off. Print
shows both halves.

- `lsetview__DesiredSize` answers properly for a leaf. A split node
  (`mode == lsetview_IsSplit`) falls through to lpair's DesiredSize,
  which echoes back the height offered and never asks the two halves.
- Make a split node ask its two children:
  - **stacked:** total = the larger of (each child's height ÷ its
    share);
  - **side by side:** the taller child.
  - Use the same arithmetic the lset print size already uses for
    splits, and say where that is.
- Keep the existing guards: unlinked child (`view_GetIM` NULL), empty
  leaf, natural-width probes (`NATURAL_PROBE_MIN`).
- Respect `minheight` and fixed splits as the print code does.
- `lsetv.c` is in the dynamic adew `.do`: `make dependInstall` in
  `src/atk/adew` only, no relink.
- **Risk: HTML mail builds its tables from lsets.**
  - Run `htmlatktest.test` dumps on `revival/tests/html-synth/` and
    `revival/tests/bookrack.html`, before and after, and diff them.
  - Explain every difference.
  - Rebuild the driver first: `(cd src/atkams/messages/lib && make
    htmlatktest.test)`, removing a stale one per the playbook.

## Tests

- `run-printtexttest` must end ALL PASSED. Then run `--compare` in a
  fresh dir. Expect `cont-lset-split` to DIFFER, and any other golden
  with a wide flexible inset after a caption.
  - Group the DIFFERS by fault.
  - Look at one sample per group.
  - A DIFFERS neither fault explains is a bug: find it before stopping.
  - No `--bless`.
- Add a check to the inline checks module (`printcheck/inline.py` or
  wherever cont-lset checks live). Under the minwidth-700 caption, the
  lset must start on the next line, at the left margin, and be at
  least 60% of 700 px in width.
- Fault 2 has no print golden. For screen captures, list exact commands
  for the orchestrator (do not run GUI apps).

## Stop at the end

Reply in under 25 lines:
- the rule you found and changed (file:line), for each fault;
- the DIFFERS groups and counts;
- the htmlatktest dump differences;
- the PNG paths you looked at;
- screen capture commands for `cont-lset-split.ez` and two html-synth
  fixtures with stacked lsets, if any exist;
- whether a relink is needed;
- rule deviations.

Write `revival/doc/claude-history/print-lset-fit-REPORT.md` (under 60
lines). If you hit a real design question, stop and ask it.
