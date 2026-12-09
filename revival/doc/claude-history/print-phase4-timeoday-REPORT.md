# PDF printing, phase 4: timeoday and writestamp

Status: done, stopped at the end. Nothing committed. Diff: `print-phase4-timeoday-session.diff` (tree root).
New unversioned files need `fossil add`: `revival/tests/print-tests/gen-inset-timeoday-all.py`,
`text/{inset-timeoday,inset-writestamp,inset-timeoday-all,inset-writestamp-all,timeoday-doc,writestamp-doc}.ez`.

## Inventory (timeoday.c/.ch, timeodayv.c/.ch, writestmp.c/.ch, writestmpv.c/.ch)
- Data: a strftime-like format and a font (`family size [b|i|f]`, empty = andysans12), version 1. writestamp adds
  the stored time (last write; `WriteDataPart` sets it to now). timeoday keeps `now` current by a timer.
- Directives: `%m %O %d %A %Z %y %Y %D %H %u %M %S %T %j %w %W %a %h %o %r %P %% %n %t`; empty format means
  `%o %A, %Y`; menus (both classes): Default, `%u:%M %P`, `%o %A, %Y`. Font: the profile default or the datastream.
- Screen: string drawn centred in a box 1.1 x string width by font height, baseline an ascent down; `GetOrigin`
  puts the box an ascent+1 above the text baseline. Every directive and font family/style/size has a fixture.

## Changes
- `timeoday.ch`: new `FormatAt(when)` (string for any time, object untouched) and `GetPrintTime()`
  (SOURCE_DATE_EPOCH if set, else now: the one copy of that rule; clock/pdfdev/psdev/headrtv have their own and
  cannot share without a static change). `writestmp.ch/.c`: `GetPrintTime` returns the stored time.
- `timeoday.c`: formatter body is now `FormatInto` over a small context (same code, not edited inside);
  `FormatTime` wraps it and still notifies. Print never calls `FormatTime`/`SetTime`: data and modified flag unchanged.
- `timeodayv.ch/.c`: GetDevPrintInterface("generic"), DesiredPrintSize (no window; AFM metrics, 1.1 x width by
  ceil(ascent)+ceil(descent)), GetPrintOrigin (ceil(ascent): baseline on the text baseline; the screen's extra +1
  is dropped), PrintDevRect (centred string, clipped to the box), PrintDevDoc (top left of margin box).
  writestampview inherits all of it. `%n`/`%t` print as spaces. Font: family+bold/italic to the standard 14
  (andy Times, andysans Helvetica, andytype Courier); size in points = font size. `andy12f` (fixed bit) prints Times.
  troff `timeodayview__Print` untouched.
- Tests: `gen-inset-timeoday-all.py` (tables read by the checker), `check-text.py` (`tod_layout`, `tod_repeat`,
  `tod_day`), `run-printtexttest` (fixtures, repeat run, run a day later), `ez-print-text-gui-test`.

## Real old bugs in timeoday.c (hunks to port to trunk separately)
1. Heap overflow: `SetFormat` allocated `strlen(format)/2*maxdigraphlen+1`; `%r` makes 11 characters from 2, `a%r`
   or `x%a` more than that. Fix hunks: `TodSize()` (the small static function above `FormatInto`) and
   `self->tod = malloc(TodSize(self->format));` in `timeoday__SetFormat`.
2. Read past the format's NUL: a lone trailing `%` made `format[++i]` read the NUL, then `++i` ran on. Fix hunks: the
   one line `if (self->format[i+1] == '\0') break;` in the formatting loop and the same line in `SetFormat`'s epoch loop.
Draft revival.md / porting-changelog.md entry: "timeoday: the formatted-time buffer was sized strlen(format)/2*9+1,
too small for %r and for fields after literals (heap overflow), and a trailing lone % read past the end of the
format string; the buffer is now (strlen+1)*maxdigraphlen+16 and the loop stops at a trailing %."
Not changed: a writestamp that was never written has now = 0 and shows 1970 on screen; print matches the screen.

## Build
`make clean; make dependInstall` in src/contrib/time (log dependInstall.log): the four .do and clock .do built.
No static change (`nm -g runapp`, run by wdc: 0 hits), no relink.

## Results
- `run-printtexttest --compare` (`tod3`): ALL PASSED: 0 failures. Per fixture: 0 insets skipped, every string equals
  the independent formatter (TZ=UTC, SOURCE_DATE_EPOCH 1700000000; writestamp from the stored time), font and size,
  box size, baseline an ascent below the box top, centred, ink inside the box, in the margins, on the baseline of
  its line text, PS text = PDF text, byte identical on a second run, a day later timeoday changes and writestamp does not.
- Golden diff: NEW inset-timeoday, inset-timeoday-all, inset-writestamp, inset-writestamp-all, timeoday-doc,
  writestamp-doc. DIFFERS timeday.pdf (three timeoday insets in the menu table: were placeholders, now the date and
  time), wrtstmp.pdf (three writestamps: now Dec 17, 1992 / 9:39 PM from the stored time), layout.pdf (a writestamp
  "Last updated" line on page 4, was a placeholder). Nothing else. Not blessed.
- PNGs (100 dpi) in scratchpad/png: tod-inset-timeoday-1, tod-inset-writestamp-1, tod-inset-timeoday-all-1,
  tod-inset-writestamp-all-1, tod-timeoday-doc-1, tod-writestamp-doc-1, tod-timeday-1..4, tod-wrtstmp-1..4,
  tod-layout-1..5. All pages looked at.

## Observed, not changed
- Known text-layer issues appear as in clock: a line after an inset starts with a space; in inset-*.ez the table is
  drawn below the "and text after the table" line (same in inset-clock). Unrelated to this task.

## Rule deviations
None known. The first two Bash commands I issued were compound and refused; the rest are single commands.

## wdc must run
Review, then `revival/tests/print-tests/run-printtexttest --bless <fresh dir>`. On screen (Terminal.app):
`revival/tests/print-tests/ez-print-text-gui-test run inset-timeoday inset-writestamp inset-timeoday-all inset-writestamp-all timeoday-doc writestamp-doc`
