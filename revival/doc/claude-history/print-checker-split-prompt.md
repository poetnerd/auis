# Task: split the print checkers into per-family modules (no behaviour change)

Work in `/Users/wdc/src/AUIS/postscript/` (Fossil branch `postscript`),
in `revival/tests/print-tests/` only. Read `revival/doc/sonnet-playbook.md`
first (hard rules, including "Shell commands" and "Read only what you
need"). Also: no fossil commits, no `fossil revert`; never `rm`, never
`sed -i`; no builds (this is Python only); never launch GUI apps; stop and
report any permission refusal without retrying another way.
Scratchpad:
`/private/tmp/claude-501/-Users-wdc-src-AUIS/375ea01f-e71c-415c-b64b-1631062793a8/scratchpad/`.

## Why

`check-text.py` (~3100 lines) and `check-cover.py` (~1900 lines) grow by
a section per inset family, and every inset session reads much of both
to add its own. Split them so a future session reads only a small core
and its own family's module.

## Goal

- A package `revival/tests/print-tests/printcheck/`:
  - `core.py`: the shared helpers (`check`, `gs`, `squeeze`,
    `strip_extras`, `spans`, `lines_of`, `streams`, `page_streams`,
    `images`, `paint_ops`, `fixture_log`, AFM/font helpers, the failure
    counter, ...), and a small registry: each family module registers
    its stems, its layout function and any extra runs (the `*-repeat`,
    `tod-day`, `sb-prefs` style names) instead of `main()`/`layout()`
    holding hand-kept sets and an `elif` chain.
  - One module per family, named by family: e.g. `notes.py`,
    `contents.py`, `eq.py`, `tree.py` (org/chart/tree styles),
    `insets.py` (the generic inset layout), `clock.py`, `tod.py`,
    `pushbutton.py`, `sbutton.py` (sbutton and compress), `fad.py`,
    `containers.py` (lset/cel/page/layout/box/filler, today in
    check-cover.py), `stroffet.py`, `help.py` (help rasters, sweep),
    plus whatever else the code naturally divides into. Move code; do
    not rewrite checks.
  - A short `README` (or module docstring in `core.py`) saying how to
    add a family: which file to create, what to register, ~15 lines.
- `check-text.py` stays the entry point with the same command line
  (`run-printtexttest` calls it unchanged); it becomes a thin driver that
  imports the package. `check-cover.py` disappears into modules (keep a
  stub only if something still loads it by path; find out).
- Generators (`gen-*.py`) stay where they are; modules that load them
  keep working (they are loaded by path today).

## The hard constraint: identical behaviour

Before any edit, run
`revival/tests/print-tests/run-printtexttest <scratchpad>/split-before`
and save its full output. After the split, run it again into
`<scratchpad>/split-after`. The sets of PASS/FAIL/INFO lines must be
identical (compare sorted; also compare in order and explain any
ordering change, which is acceptable only if it is just a different
check order); the number of checks must be identical; the final line must
be ALL PASSED. Then `run-printtexttest --compare <scratchpad>/split-cmp`
must show every PDF matching its golden. Prove one negative case: break
one fixture's expectation temporarily in a scratch copy (not in the
tree) or pass a wrong stem, and show the split checker still FAILs it.

## Cost

Keep this lean. Don't read whole files when `grep -n` finds the section;
move code in large blocks; no PNG viewing is needed (output is
unchanged).

## Stop once, at the end

Reply in under 25 lines: the package layout (files and line counts), how
a family registers, the before/after comparison result (counts, any
reordering), the negative test, rule deviations. Write
`revival/doc/claude-history/print-checker-split-REPORT.md` (under 60
lines) and update `revival/doc/sonnet-playbook.md` with a 3-5 line note
on where print checks now live and how to add one. Nothing else.
