# Task: rewrite `roadmap.md` so a person can follow it

Read `revival/doc/sonnet-playbook.md` first. This is a **debug
session** in `/Users/wdc/src/AUIS/trunk` (documentation only). Task name
for the report: `roadmap-rewrite`.

## Why

`revival/doc/roadmap.md` is meant to say, for revival participants,
what runs, what is being worked on, what is next, and why the main
tradeoffs were made. It has grown to about 1,800 lines and become a
log. wdc finds it too detailed and hard to follow. Where the bulk is
(lines per section, 2026-12-28):

| Section | Lines | What it has become |
|---|---|---|
| Projects → HTML mail rendering | ~1,140 | a 1,070-line "Open items" list, most of it resolved work |
| Projects → PDF printing | ~300 | a "Done: phase …" log, one entry per phase |
| Applications and insets (table) | 25 rows | some rows are whole paragraphs of history |
| Open issues | 25 | many entries marked RESOLVED, with full write-ups |
| everything else | ~300 | mostly fine |

The word RESOLVED appears 58 times in the file.

## The rules the new roadmap follows

- **Status lives in exactly one place: the roadmap.** Other documents
  point to it and do not repeat it. So open items, decisions and next
  steps stay in the roadmap, as short entries; analysis, history and
  how-it-was-done move out.
- **Where moved text goes:**
  - finished work and resolved bugs: `porting-changelog.md`, which is
    the dated record of every fix. Most are already there: check, and
    add only what is missing, as dated entries in its existing style.
    Do not duplicate.
  - design detail and the reasoning behind a project: that project's
    design doc (`html-mail-rendering-design.md`,
    `pdf-printing-design.md`, `play-sound-design.md`,
    `binary-dist-design.md`, `ams-IMAP-project.md`). Add a section there
    if needed.
  - notable long-hidden bugs: `revival.md` already tells these as a
    narrative; leave it alone unless an item is missing from both it and
    the changelog (then report it, don't write it).
- **Each project entry**: a description of two or three lines, its
  status, its next step, its open items (one line each, with a pointer
  to detail), and its design doc. Nothing else.
- **The applications table**: one short line of notes per row, at most.
  Move the rest to the project entry, the design doc or the changelog.
- **Open issues**: open ones only, one or two lines each. Resolved ones
  go (they are in the changelog, or go there).
- **Keep as they are, apart from trimming**: Key tradeoffs (these are
  the "why"; keep every decision and its reason), Major milestones,
  Stretch goals, Further reading.
- **Writing**: plain and short, for a person skimming. No dramatic
  titles for bugs or episodes; no clauses that restate why something
  matters; check that any comparison or metaphor is literally true.
  Keep commit ids where they let a reader find the work.
- **Target**: under about 400 lines. This is a guide, not a limit:
  completeness of open items beats brevity.

## Gate 1: inventory and outline

1. `fossil status` must show `roadmap.md` unchanged. If it is edited,
   stop and say so: another session may be working on it.
2. Save the current roadmap verbatim as
   `revival/doc/claude-history/roadmap-2026-12-28.md` (`cp`, then
   `fossil add`). Everything removed from the live roadmap stays
   findable there. Add a line for it to `claude-history/README.md`, next
   to the existing `roadmap-old.md` entry.
3. Write `revival/doc/claude-history/roadmap-rewrite-inventory.md`: a
   numbered list of every item the new roadmap must still account for:
   - every open item, open issue and next step (anything not done);
   - every decision and its reason (Key tradeoffs, the "Decisions" of
     each project, out-of-scope rulings);
   - every pointer to another document.
   For each: one line, the section it comes from, and whether it is
   open or done. Done items need no further action unless they hold a
   fact that is in no other document; mark those.
4. Write the proposed outline of the new roadmap: its sections, and for
   each project what it will say in a sentence. Put it in the report.

**Gate 1 report:** the counts (open items, decisions, pointers, done
items with facts found nowhere else), the outline, and anything you
were unsure how to classify. Then stop.

## Gate 2: the rewrite

After wdc approves the outline:

1. Rewrite `roadmap.md` to the outline.
2. Move text to the changelog and the design docs as the rules say.
   Prefer adding nothing: most finished work is already in the
   changelog. When you do add, say so in the report, file by file.
3. Keep the top matter (title, "Last updated", audience paragraph, the
   table of documents).

**Gate 2 report:** the new line count; for each section of the old
roadmap, where its content went; every addition to another document.
Then stop.

## Gate 3: check against the inventory

1. For every inventory item, record where it now lives: a section of
   the new roadmap, or another document and section. Add that column to
   the inventory file. Any item with no home is a finding: fix it, or
   list it.
2. Check that every document and section the new roadmap points to
   exists.
3. Read the new roadmap once from top to bottom as a newcomer would, and
   list anything that is unclear without the old text.

**Gate 3 report:** items with no home (should be none), broken
pointers, and the newcomer's notes. Then the playbook's end-of-session
steps.

## Constraints

- Documentation only: no changes under `src/`, `build/` or
  `revival/dist/`.
- Files you may change: `roadmap.md`, `porting-changelog.md`, the design
  docs listed above, `claude-history/README.md`, and the two new files
  in `claude-history/`. Report, don't make, any change you think
  `revival.md`, `quickstart.md` or another document needs.
- No commits (the playbook's rule). The session diff and report go
  where the playbook says.
- If `roadmap.md` changes on disk during the session (another session),
  stop at the next gate and report it rather than merging.

## STOP

Write `revival/doc/claude-history/roadmap-rewrite-REPORT.md` in the
playbook's report format and `roadmap-rewrite-session.diff` in the tree
root (`fossil diff -N`). Include a **"Notes on these instructions"**
section: anything unclear, wrong or in your way, including any command
you were not permitted to run. Then stop and say you have stopped.
