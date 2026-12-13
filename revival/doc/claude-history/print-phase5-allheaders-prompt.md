# Task: phase 5, session I: Show All Headers; tall mail bodies; gray frame bands; UseFootnote option

Work in `/Users/wdc/src/AUIS/postscript/` (Fossil branch `postscript`).
Hard rules: read `revival/doc/sonnet-playbook.md` first and follow it
(shell-command rule, read only what you need, relink recipe, GUI deny
rule). Also: no fossil commits; no `fossil revert`; never `rm`, never
`sed -i`; no parallel builds; build log
`/Users/wdc/src/AUIS/postscript/dependInstall.log`; fresh output
directory per test run; never launch GUI apps (no `messages`,
`sendmessage`, `htmlprv`); never print to a printer (any ezprint run
uses `revival/tests/print-tests/run-ezprinttest`'s safe setup; its
outdir must be short, e.g. under `/private/tmp/claude-501/`); never
read wdc's real mail (`~/.MESSAGES`, `~/.IMAP`); stop and report any
permission refusal without retrying another way. Scratchpad:
`/private/tmp/claude-501/-Users-wdc-src-AUIS/375ea01f-e71c-415c-b64b-1631062793a8/scratchpad/`.

**If you change any `.ch`:** its `_VERSION` changes and this tree does
not track `.ih` dependencies. `grep -rl "<class>.ih" --include=*.c src`,
`touch` those sources, `make install` in each directory, and check
every installed `.do` is newer than the `.ih`. (Skipping this crashed
`messages` once already.) Prefer designs that need no `.ch` change.

**Cost matters.** Read by `grep -n` and line ranges. Read
`revival/doc/claude-history/print-phase5-headers-REPORT.md` first.

## 1. This Message > Show All Headers

Minor headers are now hidden by default (`ams.hideminorheaders`,
`text822.c` around line 240). `ReadMessage` has a `DisplayAllHeaders`
argument, but `text822__ReadIntoText` (`text822.c:366`) always passes
0, so nothing can show them. Add a `messages` menu command, "This
Message~30,Show All Headers~NN" (same mask as the others on that card,
`messages.c` around lines 270-360), proc `messages-show-all-headers`,
that redisplays the message on display with every header (look at how
`BSM_ShowRaw`, `messages.c:1083`, redisplays with an override and
mirror it; carry the flag the least invasive way, e.g. a `MODE822_*`
bit). It applies to that display only; the next message opens with the
normal setting. Update `msgs.help`/`msgproc.help` and the "Hide minor
headers" option text in `options.c` so they name the command.

## 2. A tall HTML body starts on page 2

A message whose body is one tall HTML inset (an lset taller than the
rest of page 1) prints its headers alone on page 1 and starts the body
on page 2. Our HTML fixtures never showed it because they print with
nothing above the body. Find the rule in `src/atk/text/txtvps.c` that
moves an inset that does not fit to the next page: an inset taller than
the space left should start where it is and be sliced across pages, as
tall insets already are once they start at a page top; an inset shorter
than a page that does not fit keeps moving to the next page.
Reproduce with a synthetic mail fixture (key headers plus a tall HTML
body, written as `MS_PrintMessage` writes it; see the existing
`revival/tests/print-tests/text/mail-*.ez`), checked through the print
driver. Check `render_test` and other tall-inset documents still
behave.

## 3. The gray frame loses its top and bottom bands

Newsletter-style mail frames its content in gray: an outer table cell
with a gray background, padding at the sides, and usually empty
colored rows (or padding) above and below. On screen the frame shows
on all four sides; in print the sides show but the top and bottom do
not. Suspects: the print path drops empty colored spacer rows (the
screen once had this bug; see `revival/doc/revival.md` and the roadmap
for the lset seam/border fix, and compare `lsetv.c`'s screen sizing
with its print `NodeHeight`/`LeafHeight`), or slicing across pages
clips the first and last bands. Reproduce with a new synthetic
`revival/tests/html-synth/` fixture (via `make-fixtures`) built the way
such mail is (outer gray table, padding, spacer rows, a white inner
table), short enough for one page and also tall enough to slice.

## 4. UseFootnote on the options screen

Add "Print minor headers as a footnote" to `options.c` as an
`OT_PROFSWITCH` row next to "Print minor headers" (key
`ams.usefootnote`, default on; its text says it only matters when
"Print minor headers" is on and takes effect next start). In
`text822.c`, read `ams.usefootnote` with the bare `usefootnote` as the
fallback, like the other two. Update `msgs.help`.

## Tests

- printcheck checks for items 2 and 3 (the body's first line on page 1
  below the headers; gray ink on all four sides of the frame, on the
  first and last page when sliced). The new checks must fail on the old
  code.
- A headless check for item 1 if the driver can build a message as the
  screen does; otherwise say exactly what wdc should check.
- A `run-printtexttest` run with `ams.PrintMinorHeaders: yes` and
  `ams.UseFootnote: no` (small type above the body).
- `run-printtexttest` and `run-ezprinttest` ALL PASSED; `--compare`:
  name every DIFFERS with a reason. Do not `--bless`.
- 100 dpi PNGs of the new fixtures and every DIFFERS document into
  `scratchpad/png/` (prefix `p5i-`).
- If anything static in runapp changes (`txtvps.c` is), stop at the end
  and ask wdc for the relink with the exact command from the postscript
  root.

## Stop at the end

Reply in under 20 lines: each of the four items (cause and fix), files
changed, test results, DIFFERS list with reasons, PNG paths, fixtures
for `htmlprv` captures, what wdc should check in `messages`, relink
needed or not, rule deviations. Write
`revival/doc/claude-history/print-phase5-allheaders-REPORT.md` (under
60 lines) and `print-phase5-allheaders-session.diff` in the checkout
root.
