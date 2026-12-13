# Task: phase 5, session J: the bookrack gray frame's top and bottom bands

Work in `/Users/wdc/src/AUIS/postscript/` (Fossil branch `postscript`).
Hard rules: read `revival/doc/sonnet-playbook.md` first and follow it
(shell-command rule, read only what you need, relink recipe, GUI deny
rule). Also: no fossil commits; no `fossil revert`; never `rm`, never
`sed -i`; no parallel builds; build log
`/Users/wdc/src/AUIS/postscript/dependInstall.log`; fresh output
directory per test run; never launch GUI apps (no `htmlprv`,
`messages`); never print to a printer; never read wdc's real mail;
stop and report any permission refusal without retrying another way.
Scratchpad:
`/private/tmp/claude-501/-Users-wdc-src-AUIS/375ea01f-e71c-415c-b64b-1631062793a8/scratchpad/`.

**If you change any `.ch`:** touch every `.c` that includes its `.ih`
(`grep -rl`), `make install` in each directory, check every installed
`.do` is newer than the `.ih`.

**Cost matters.** Read by `grep -n` and line ranges. Read
`revival/doc/claude-history/print-phase5-allheaders-REPORT.md` (item 3)
first.

## The bug

`revival/tests/bookrack.html` (a scrubbed real newsletter, already in
the tree; never add real mail). On screen (`htmlprv`, `messages`) its
content sits in a gray frame: gray above and below the 640 px content
table as well as at the sides. In print the sides show (they are
separate thin colored table columns: 1 px `#998B4A`, a 10 px gap, 4 px
`#787D7D`) but the gray above and below does not. Its structure:

- `<body style="... background: #C9CBCB;">` (CSS background on body);
- `<table width="100%" ... bgcolor="#C9CBCB">` around everything
  (around line 141);
- inside, the side columns and `<table class="wrap" width="640"
  cellpadding="20" ... bgcolor="#F8FBF5">`.

Session I found that a `<div>` background and `<body bgcolor>` print no
color, and that bands around a 600 px inner table print thinner than
on screen. Find what the screen paints for the top and bottom gray
(the body background, the outer table's own area or padding, empty
rows, line-height of font-size:0 cells, ...) by comparing the
renderer's lset tree (`htmlatktest` dump modes) and `lsetv.c`'s screen
drawing with the print path (`lsetv.c` `DrawNode`/`NodeHeight`, the
leaf background, `AdewPrintChild`; `htmlatk.c` for how body and table
backgrounds become lset colors). Make print paint the same areas the
same color, at the same sizes. Fix the `<body>` background and the
`<div>` background on the way if they are the cause or the same code.

## Tests

- Add `bookrack.html` to the HTML print run (`htmlatktest.test print`
  in `run-printtexttest`) if it is not there, plus a check: gray
  `#C9CBCB` ink above and below the content table across its width, as
  well as the side columns, on the first and last page.
- A synthetic html-synth fixture (via `make-fixtures`) reproducing the
  cause in a few lines; its check must fail on the old code.
- `run-printtexttest` ALL PASSED; `--compare` in a fresh dir: name every
  DIFFERS with a reason. Do not `--bless`.
- 100 dpi PNGs of bookrack (first two pages and the last), the new
  fixture and every DIFFERS document into `scratchpad/png/` (prefix
  `p5j-`).
- Relink only if something static in runapp changes; then stop at the
  end and ask wdc with the exact command.

## Stop at the end

Reply in under 15 lines: what the screen paints and why print did not,
the fix, files changed, test results, DIFFERS with reasons, PNG paths,
fixtures for `htmlprv` captures, relink or not, rule deviations. Write
`revival/doc/claude-history/print-phase5-grayframe-REPORT.md` (under 40
lines) and `print-phase5-grayframe-session.diff` in the checkout root.
