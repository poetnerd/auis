# roadmap-rewrite report

## 1. Status

Stopped at Gate 3. Nothing committed.

## 2. What was done

- Gate 1: snapshot (`cp`, `fossil add`), inventory, README entry, outline.
- Gate 2: `roadmap.md` rewritten from 1,826 lines; condensed HTML history
  added to `porting-changelog.md`; the stale "Delegated work queue"
  sentence in `claude-history/README.md` fixed.
- Gate 3:
  - Moved the six HTML changelog entries into date order (a Python
    script splitting on `### `; line count unchanged at 3740).
  - Added section 7.5 to `pdf-printing-design.md` (per-inset print
    choices it did not record; stroffet, scroll positions and the
    accepted differences were already there).
  - Repointed two `roadmap.md item N` references in
    `html-mail-rendering-design.md` to the changelog.
  - Roadmap: added the `contentv` clause; removed the empty-`CC:` open
    item (design doc decision 7 accepts it); added two HTML limitations
    missed at Gate 1 (CSS `background-image`; multi-row rounded tables
    untested); noted that the forwarding patch no longer applies
    cleanly; date.
  - Added the "where each item lives" table and the snapshot-only list
    to `roadmap-rewrite-inventory.md`.

## 3. Findings

- Items with no home: none.
- Pointers: every document, directory and section that `roadmap.md`
  names exists, including HD "Open questions",
  `porting-assessment.md` section 23 and
  `patches/forwarding-mime-wip.patch`. `claude-history/print-*-REPORT.md`
  matches files. (`darwin/system.h` is `src/config/darwin/system.h`,
  written short, as before.)
- The forwarding patch resolves but is stale:
  `patch -p0 --dry-run` reports 1 of 7 hunks failing in `mimepart.c`
  and 3 of 6 in `text822.c`.
- References into the roadmap from other files that now dangle, because
  its numbered HTML list is gone. Not changed (outside this task's
  files); the numbers can be looked up in the snapshot:
  - `revival/tests/README.md` (items 7, 12, 13)
  - `revival/tests/html-synth/README.md` (items 7, 12, 13)
  - `revival/doc/porting-assessment.md` (items 1, 2)
  - `revival/doc/revival.md` (item 1, twice)
  - `revival/doc/html-scroll-plan.md` ("Open items", item 1)
- Older changelog headings also say "roadmap.md item 1/6"; they are
  dated history and were left.

### Newcomer's notes

Unclear without the old text or other documents:

- "wdc" is used throughout and never introduced.
- "phase 0-5" in the PDF entry is defined only in the design doc.
- "value family", "peeling wrapper tables", "golden PDFs", `lset`/
  `lpair`, XOAUTH2, ATK/AMS and ANDREWDIR are not glossed. The audience
  paragraph says the file is for revival participants, so left as is.
- "Major milestones", 2026-12-11 says the `postscript` branch stays open
  for mail printing; the 2026-12-13 entry above it closes that. Correct
  as a dated entry.
- 446 lines, above the 400 guide.

## 4. Files touched (documentation only; nothing to compile)

- `revival/doc/roadmap.md`
- `revival/doc/porting-changelog.md`
- `revival/doc/pdf-printing-design.md`
- `revival/doc/html-mail-rendering-design.md`
- `revival/doc/claude-history/README.md`
- `revival/doc/claude-history/roadmap-2026-12-28.md` (new)
- `revival/doc/claude-history/roadmap-rewrite-inventory.md` (new)
- `revival/doc/claude-history/roadmap-rewrite-REPORT.md` (new)

## 5. Open questions

- Whether to repoint the dangling item-number references above.
- The lset section for the HTML design doc is a separate task, after
  this is committed.

## Notes on these instructions

- "Most are already in the changelog" did not hold for HTML mail; about
  230 lines had to be added.
- The prompt's list of changeable files does not include the test
  READMEs or `porting-assessment.md`, which point at roadmap item
  numbers.
- No command was refused.
