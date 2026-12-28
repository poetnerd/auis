# Task: rewrite `revival.md` so a person can read it

Read `revival/doc/sonnet-playbook.md` first. This is a **debug
session** in `/Users/wdc/src/AUIS/trunk` (documentation only). Task name
for the report: `revival-rewrite`.

**Run this after the roadmap rewrite (`roadmap-rewrite-prompt.md`) is
finished and committed.** Both sessions add to `porting-changelog.md`
and `html-mail-rendering-design.md`. If `fossil status` shows either of
those files, `roadmap.md` or `revival.md` edited when you start, stop
and say so.

## Why

`revival/doc/revival.md` is the narrative of the revival that wdc wants
to tell people outside the project: readers who know ATK and readers
meeting it for the first time. The standard for it is already written
down in `update-revival-doc-workflow.md` ("What revival.md is, and
isn't"): a measured technical retrospective, readable in about ten
minutes, not a changelog or an exhaustive bug list, without file:line
references, commit hashes or blow-by-blow debugging. Read that section
first. The document has drifted far from it: 1,919 lines, of which
"Old bugs never found till now" is about 1,300.

wdc **definitely** wants to keep two sections and communicate them:
"Finding ATK lessons in modern implementations" and "Old bugs never
found till now". The aim is the same story at a readable depth, not a
shorter list.

## The sections (2026-12-28)

| Section | Lines | What to do |
|---|---|---|
| What AUIS is; Modernizing (Required to run at all; Bison and flex; anti-aliased text) | ~150 | Keep; trim |
| Finding ATK lessons in modern implementations | 53 | Keep as it is, apart from editorial fixes |
| Old bugs never found till now | ~1,300 (55 entries) | Rewrite, below |
| Word size issues | 162 | Keep the story; tables and code paths go to `porting-assessment.md` if not there already |
| Migrating to ANSI C | 77 | Keep; trim |
| Where things stand today; Open issues | ~150 | Replace with a short paragraph pointing to `roadmap.md`: status lives only there. Check first that every open issue here is in the roadmap; any that is not, report (don't add it to the roadmap yourself) |
| Further reading | 10 | Keep, update |

## Old bugs never found till now

**What is wrong with it now:**

1. **Entries that are not old bugs.** Move them out:
   - "Book Rack's review cards and page margin" (about 295 lines; by its
     own title, this project's own code, misdiagnosed) and "Forward
     paging through a long HTML mail message" (about 43 lines): HTML
     renderer development history. Move to
     `html-mail-rendering-design.md`, keeping any fact that is in no
     other document.
   - "One exception, caught the same day it was made" (a regression the
     revival made and caught), "Ness, built at last", "The piano, in a
     mail message": project events, not hidden defects. Decide per entry:
     the relevant design doc (`play-sound-design.md` for the piano), the
     changelog, or a sentence in the narrative sections. Report what you
     chose.
   - Check every other entry against the same test: **a defect that was
     in the original source and went unnoticed until now.** Report any
     other entry that fails it.
2. **Uneven depth.** Most entries are 6–25 lines; a few carry full
   debugging detail (the demo's `short` overflow is about 90 lines, the
   build-bug digression 34, the two header parsers 30). The narrative
   needs: what was wrong, why it stayed hidden, how it surfaced, and in
   a clause how it was fixed. The code paths and mechanics are in
   `porting-changelog.md` (check; add a dated entry in its style only if
   missing).
3. **Two formats, no grouping.** The first 25 entries are bullets, the
   rest bold-titled dated paragraphs, in the order found.

**The new shape:**

- A short introduction: why a modern compiler, C library and stricter
  checks exposed defects that had sat untriggered for decades. Update
  its claim that the fuller catalog "is not yet consolidated" to what is
  true now.
- Entries grouped by kind, each group with a one-sentence lead. Choose
  the groups from the entries; likely ones: declarations nothing ever
  checked; memory and pointers; word size; scrolling and layout;
  printing; mail and messages.
- One format for every entry: **a plain descriptive title, the date
  found**, then about 5–12 lines. The most illustrative may run to 15.
- Keep every genuine old bug. Only depth and placement change.
- Target for the section: about 450–550 lines; for the whole document,
  about 700–900. Completeness of genuine old bugs beats the target.

**Titles.** wdc's editorial rule cuts over-dramatic vignette titles.
Some current titles are vignette-style ("Error messages sent to a
stranger", "Labels hidden for thirty years", "Buttons that vanished
three ways"). For outreach some flavour may be wanted, so this is
**wdc's call at Gate 1**: propose a plain title next to each current
one, and change none until he decides.

## Writing rules

As `update-revival-doc-workflow.md` says, plus wdc's: no dramatic
titles or episodes unless he keeps them at Gate 1; no clauses that
restate why something matters; check that any comparison or metaphor is
literally true; plain short sentences; define a term the first time a
newcomer would need it.

## Gate 1: inventory and outline

1. Save the current file verbatim as
   `revival/doc/claude-history/revival-2026-12-28.md` (`cp`, then
   `fossil add`), and add a line for it to `claude-history/README.md`.
2. Write `revival/doc/claude-history/revival-rewrite-inventory.md`: a
   numbered list of every entry in "Old bugs", and of every open issue
   and every fact-bearing paragraph elsewhere. For each: one line, the
   section, the decision (keep, shorten, move to <document>, replace by
   a pointer), and for "Old bugs" entries the proposed group and the
   proposed plain title beside the current one.
3. Write the outline: the sections and groups, with the entry titles in
   each.

**Gate 1 report:** the counts (genuine old bugs kept, entries moved and
where, open issues missing from the roadmap), the outline, the title
table for wdc's decision, and anything you were unsure about. Then stop.

## Gate 2: the rewrite

After wdc approves the outline and decides the titles:

1. Rewrite `revival.md` to the outline. Update "Last updated".
2. Move text as decided at Gate 1. Prefer adding nothing elsewhere;
   when you add, report it file by file.
3. If the new entry format needs a note for future contributors, put it
   in `update-revival-doc-workflow.md`, not in `revival.md`.

**Gate 2 report:** the new line count; where each old section and each
moved entry went; every addition to another document. Then stop.

## Gate 3: check against the inventory

1. Add a column to the inventory: where each item now lives. Any item
   with no home is a finding: fix it or list it.
2. Check that every document and section `revival.md` points to exists.
3. Read the new document once from top to bottom as a reader new to
   ATK, and time it roughly against the ten-minute aim; list what is
   unclear.

**Gate 3 report:** items with no home (should be none), broken
pointers, the reading notes. Then the playbook's end-of-session steps.

## Constraints

- Documentation only: no changes under `src/`, `build/` or
  `revival/dist/`.
- Files you may change: `revival.md`, `porting-changelog.md`,
  `porting-assessment.md`, `html-mail-rendering-design.md`,
  `play-sound-design.md`, `update-revival-doc-workflow.md`,
  `claude-history/README.md`, and the two new files in
  `claude-history/`. Report, don't make, any change you think
  `roadmap.md` or another document needs.
- No commits (the playbook's rule). The session diff and report go
  where the playbook says.
- If any file you may change is modified on disk during the session by
  someone else, stop at the next gate and report it.

## STOP

Write `revival/doc/claude-history/revival-rewrite-REPORT.md` in the
playbook's report format and `revival-rewrite-session.diff` in the tree
root (`fossil diff -N`). Include a **"Notes on these instructions"**
section: anything unclear, wrong or in your way, including any command
you were not permitted to run. Then stop and say you have stopped.
