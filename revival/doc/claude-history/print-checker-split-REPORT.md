# print-checker-split REPORT

Status: done; nothing committed. Python only, no builds, no GUI.

## What changed (revival/tests/print-tests/)

- New package `printcheck/` (5064 lines in total, moved not rewritten):
  core 385 (helpers, registry, oracle driver), blocks 125, basic 187
  (plain/styles/pages/hdrftr/roundtrip), notes 199, contents 157, eq 314,
  tree 347 (org/chart/tree styles), insets 170 (generic inset layout),
  figtable 442, clock 256, tod 180, pushbutton 268, sbutton 453 (and
  compress), fad 400, containers 1140, stroffet 16, help 21 (rasters, sweep).
- `check-text.py` is now a 20-line driver (same command line).
  `check-cover.py` is a stub (its code is in figtable, clock, containers,
  blocks); nothing loaded it by path except check-text. It could not be
  deleted (no `rm`): `fossil rm` it if wanted.
- The old `main()` set lists and `layout()` elif chain are gone. A family
  calls `register(stems, layout=..., noracle=, inset=, inner=, got=,
  lenient=, sweep=)` and `register_run(name, fn)` at the end of its module;
  `core.py`'s docstring has the 3-step recipe. `inset=True` keeps the
  "one content stream per page" check that `inset_layout` ran first.
- Because `python3 -I` does not put the script directory on the path,
  check-text.py inserts it itself. Modules use `core.HERE` where code used
  `os.path.dirname(os.path.abspath(__file__))`.
- `containers.py` is one module: lset/cel/page and layout/box/filler
  share helpers both ways (a split would be circular).

## Verification

Before (`split-before`) and after (`split-after`) runs of
`run-printtexttest`: 7069 lines each, 6548 PASS, 275 INFO, 0 FAIL, final line
`ALL PASSED: 0 failures`. `cmp` of the two outputs: byte-identical, so also
the same order. Sorted diff empty.
`run-printtexttest --compare`: "every PDF matches its golden copy".
Negative: a scratch copy of plain with one word changed in `.expected`
(outside the tree) gives `FAIL text oracle: PDF text equals the document
text` and "FAILED: 1 failure".

## Deviations / notes

- No rule deviations. One command was denied (a `rm -rf` of my own scratch
  output); I did not retry and worked around it.
- The generated `printcheck/__pycache__` is untracked noise; ignore it.
- Fixture generators (`gen-*.py`) untouched, still loaded by path.
