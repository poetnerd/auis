# Task: string widths measured with core-font metrics under Xft (trunk)

Work in `/Users/wdc/src/AUIS/trunk/`. Hard rules
(`revival/doc/sonnet-playbook.md`): no fossil commits; no `fossil
revert`; never `rm` and never `sed -i`; edit files only with the
file-editing tool; one plain command per Bash call (no `;`, `&&`, `|`,
no command substitution; to trim output, redirect to a scratchpad file
and read it); no parallel builds; build log
`/Users/wdc/src/AUIS/trunk/dependInstall.log`; stop and report any
permission refusal without retrying another way; never launch a GUI app
yourself (wdc drives the screen); never print. Note the project deny
rule `Bash(*/build/bin/runapp*)`: inspect the binary only as
`nm -g build/bin/runapp` run from the checkout root (relative path).
Scratchpad:
`/private/tmp/claude-501/-Users-wdc-src-AUIS/375ea01f-e71c-415c-b64b-1631062793a8/scratchpad/`.
Lean in process; short replies.

## The bug

Since the Xft work (August 2026), `xgraphic_DrawChars`
(`src/atk/basics/x/xgraphic.c`) places each glyph at the advance in
`fontdesc_WidthTable`, which `xfontdesc_WidthTable`
(`src/atk/basics/x/xfontd.c:942-`) fills from the resolved Xft font
(`XftTextExtents8`). Three measurements still use the core font's
`XTextWidth` and so disagree with what is drawn:

1. `xfontdesc__StringSize` (`xfontd.c:1050`);
2. `xfontdesc__TextSize` (`xfontd.c:923`);
3. the `graphic_ATRIGHT` / `graphic_BETWEENLEFTANDRIGHT` offset in
   `xgraphic_DrawChars` (`xgraphic.c:658-667`; the comment at
   `xgraphic.c:593-602` predates the WidthTable switch and is now wrong).

Symptom: the timeoday inset sizes its box with `fontdesc_StringSize`
and draws centred: "December 8, 202" and "8:19 PN" are clipped. The
August scope note is `revival/doc/porting-assessment.md:652-659` (and
:745); the changelog entry is around `porting-changelog.md:1903`.

## Fix

Make all three sum the same per-character advances `DrawChars` uses
(the font's width table, honouring whatever `DrawChars` adds per glyph,
e.g. `spaceShim` for spaces if it applies), so measured and drawn widths
agree by construction; for fonts without an Xft face the width table
holds core widths, so behaviour there is unchanged. Check: the width
table's handling of characters outside its range or invalid ones (match
`DrawChars`), 8-bit characters (signed `char` indexing), `TextSize`'s
explicit length, and NULL strings. Check `CharSummary` and
`StringBoundingBox` (`atk/basics/common/fontdesc.c:~310`, which calls
`StringSize`): say whether `CharSummary`'s per-character x metrics also
need the Xft advance for consistency, and fix if cheap and safe; leave
the vertical metrics alone. Update the stale comments, and the scope
note in `porting-assessment.md` (a short dated paragraph saying what
changed and why).

`menubar.c` measures and draws menus with core fonts consistently:
leave it alone (a later experiment may try Xft menus).

## Builds

`src/atk/basics/x` is static in `runapp`: build there with `make
dependInstall` (see the memory/playbook notes on rebuilding basics;
never use `ar` by hand on `libbasics.a`), then STOP short of relinking
`runapp`: wdc relinks (`cd src/atk/apps && make dependInstall`). Say
exactly what wdc must run.

## Tests

Headless: a small test (a `.test` driver in the scratchpad, or reuse an
existing one) is optional; the real check is visual. Write
`/Users/wdc/src/AUIS/trunk/revival/tests/xft-width-check.sh` (or a
plain list in the report) that wdc runs before and after the relink to
open, one at a time with a scratch HOME (never his real preferences),
documents that exercise the callers: `build/help/timeday.help`,
`build/help/wrtstmp.help`, `build/help/pshbttn.help`, a tree/org
document, a chart, a table with right-aligned numbers and decimals, a
figure with text boxes, a zip with captions (find suitable files under
`revival/tests/print-tests/text/` or `build/help`, `build/doc`), and a
frame dialog (e.g. quit with unsaved changes). For each, say what to
look for (labels no longer clipped; centred text centred; number
columns aligned).

Caller inventory (56 sites, ~30 files) is in
`scratchpad/ssize.txt`; centred/right-aligned DrawString users span
~40 files. Say if any caller compensates for the old widths (a fudge
factor that now over-sizes) and should change.

## Stop once, at the end

Reply in under 20 lines: the change (file:line), how widths now match,
what you checked about CharSummary/BoundingBox, build result, what wdc
must run (relink + the check script), and draft `revival.md` and
`porting-changelog.md` entries. Write
`/Users/wdc/src/AUIS/trunk/xft-string-width-session.diff` and
`revival/doc/claude-history/xft-string-width-REPORT.md`.
