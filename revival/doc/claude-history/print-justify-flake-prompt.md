# Task: a line of ezscan.help justifies differently from run to run

Work in `/Users/wdc/src/AUIS/postscript/` (Fossil branch `postscript`).
Hard rules (`revival/doc/sonnet-playbook.md`): no fossil commits; no
`fossil revert`; no `rm -rf`; no `rm` on test output or on a
shell-variable path (fresh output directory per run); one plain command
per Bash call; no parallel builds; file edits through the file-editing
tool; stop and report any permission refusal without retrying another
way; never print to a printer. Build log:
`/Users/wdc/src/AUIS/postscript/dependInstall.log`. Scratchpad:
`/private/tmp/claude-501/-Users-wdc-src-AUIS/375ea01f-e71c-415c-b64b-1631062793a8/scratchpad/`.
Lean in process; short replies. Other uncommitted work (notes) is in the
tree; leave it alone except for the fix.

## Symptom

`run-printtexttest --compare` reports `ezscan.pdf` differing from
`revival/tests/print-tests/golden/pdf/ezscan.pdf` in some runs and not
others (across past runs in the scratchpad, `ptt-*/ezscan.pdf`, about a
third match the golden). The only difference is the x positions of the
words on one line: the first line of the paragraph at
`build/help/ezscan.help:14`,
`\leftindent{\italic{ezscan}  is a program used to capture an image in a file. `
(note the two spaces after the italic word, and the line ends in a space
before a newline). Golden: `146 157 165.3 209 234 ...`; other runs:
`146.2 157.3 165.7 209.5 234.6 ...` (see `/private/tmp/.../scratchpad/ez-g.txt`
vs `ez-n.txt`, decompressed with `scratchpad/pdfstreams.py`). Within one
setup the result is stable: running
`SOURCE_DATE_EPOCH=1700000000 HOME=<dir> TZ=UTC src/atk/printdev/printtexttest.test <dir> build/help/ezscan.help`
twice gives the same bytes (the "new" version).

So the justification of that line depends on something that varies
between runs: uninitialised memory, an address, a stale static, the
output path, or the order of documents in one process. Suspects: the
space counting or justification code in `src/atk/text/txtvps.c` (the
word struct's `spaces`, how a double space or a style change between
words is counted, the stretch per space), and anything reading
uninitialised fields in a `textps_tmp_word` or line.

## Do

1. Find what varies (try a different output directory name, documents
   before ezscan in one process, `MallocScribble=1`/`MallocPreScribble=1`
   in the environment to expose uninitialised heap reads).
2. Find the cause in the code and fix it. Decide which of the two
   results is correct (count the spaces; which matches how the screen
   and other paragraphs treat a double space) and say why.
3. Make a small fixture (`revival/tests/print-tests/text/justify-double.ez`)
   that reproduces it if possible, add it to `run-printtexttest` and a
   check in `check-text.py`, and check that it is stable under scribble.
4. Rebuild (`src/atk/text`: `make dependInstall`; txtvps is static in
   runapp, so wdc must relink afterwards: say so). Run
   `run-printtexttest --compare <fresh dir>` twice, once with
   `MallocScribble=1`: report which goldens differ. Expected: testing.pdf
   (note work), the new note fixtures (NEW), and ezscan.pdf if the
   correct result is not the golden one. Do not `--bless`.

## Stop once, at the end

Reply in under 20 lines: what varied, the cause (file:line), which result
is correct and why, the fix, the test results, and whether this is a bug
the 8.0 code had too (txtvps came from 8.0) for a `revival.md` entry
(draft it). Write `revival/doc/claude-history/print-justify-flake-REPORT.md`.
