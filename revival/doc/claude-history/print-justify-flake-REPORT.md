# print-justify-flake REPORT

Status: done; stopped at the end of the task.

## What varied
Not the output path or document order: uninitialised heap. Under
`MallocScribble=1 MallocPreScribble=1` ezscan.pdf matches the golden;
without it, it matches the "new" bytes. (Note: any value of these variables,
including `=0`, enables scribbling on macOS; unset them for a plain run.)

## Cause
`src/atk/text/txtvps.c`, line breaking in the function that measures a line
(the "break at the last place where it fit" branch, about line 1592):

    beforeplaceholder = slurp->tmpwords[eattoword].placeholder
      || slurp->tmpwords[eattoword].start == wordflag_View;

When the words read so far fill the line except for the last word's trailing
space (`widthsofar >= linewidth` at the top of the loop, nothing further
read), `eattoword == numwords`, so `tmpwords[eattoword]` is past the words
read: whatever malloc left there. Garbage there made `beforeplaceholder`
true, which turns off justification for the line (`just` becomes
LeftJustified). Temporary tracing showed: ezscan line 1, nw=21 eat=21,
placeholder/start = 0xAAAAAAAA with scribble, 0 without.

## Which result is correct
The justified one (the "new" bytes, 146.2 157.3 ...). The line is a full
line of a justified paragraph (4292 of 4320 units before the trailing space),
the next word is ordinary text, and nothing about it is a placeholder or an
inset. The golden (146 157 165.3, no stretch at all) was the garbage case.
Double spaces are counted properly in both: the empty word after the italic
word carries `spaces=60` (two spaces), and gets twice the stretch of a
single space.

## Fix
Same place: if `eattoword >= slurp->numwords`, call `SlurpWord` once to
read the next word, then look at it only if `eattoword < slurp->numwords`
(at the end of the text there is none: not before a placeholder).

## Test
- Fixture `revival/tests/print-tests/text/justify-double.ez` (help template,
  24 copies of the ezscan paragraph with the italic word lengthened by 0..23
  letters so some line fills this way), in `run-printtexttest` (files and
  stems) and a `justify-double` layout check in `check-text.py` (every line
  but the 24 paragraph ends and the two headings reaches the right margin
  within 2 pt).
- Before the fix: plain vs scribbled runs gave different PDFs and the check
  failed in both. After: both identical (md5 c83397f2...), check passes.
- `run-printtexttest --compare` twice, plain and with MallocScribble=1
  MallocPreScribble=1: all checks pass; same differences both times:
  DIFFERS `ezscan.pdf` (now the justified result, so the golden needs a
  --bless after review), DIFFERS `testing.pdf` (note work), NEW: the 9
  `inset-note*.pdf`, plus `justify-double.pdf`. Not blessed.

## Files touched
- `src/atk/text/txtvps.c` (compiled, installed with `make dependInstall` in
  `src/atk/text`; temporary tracing removed)
- `revival/tests/print-tests/run-printtexttest`, `check-text.py`
- new `revival/tests/print-tests/text/justify-double.ez`

txtvps is static in runapp: wdc must relink runapp (`cd src/atk/apps && make
runapp`, then `install -m 755 runapp ../../../build/bin/runapp`) for the
GUI; the headless driver loads the .do and is already current.

## Draft revival.md entry
Print: a justified line could print unjustified from run to run. When the
words read so far filled the line except for the last word's trailing space,
the line-breaking code looked at the word after the line before it had been
read, and so at uninitialised heap; garbage that looked like a placeholder
or inset turned justification off for that line. Found as a golden PDF that
matched in a third of runs; reproduced with MallocScribble. Fix: read the
next word before looking at it. Likely present in the 8.0 text-printing code
too (txtvps came from 8.0; not checked against the 8.0 source).
