# Task: inventory of view classes and their print support (read-only)

Work in `/Users/wdc/src/AUIS/postscript/` (Fossil branch `postscript`).
Read-only except for one file you write (below). Read
`revival/doc/sonnet-playbook.md`'s "Hard rules" and "Shell commands"
first. No edits to sources, no builds, no fossil commits, never `rm`,
never launch GUI apps; stop and report any permission refusal.
Scratchpad:
`/private/tmp/claude-501/-Users-wdc-src-AUIS/375ea01f-e71c-415c-b64b-1631062793a8/scratchpad/`.
Keep it cheap: work from `grep` output, small Python scripts reading
`.ch` files, and file lists; do not read `.c` bodies except to resolve
a doubt.

## Question

For every **view** class that is **built** in this tree, can it print
through the new printdev path, and how?

1. Built classes: the `.do` files in `build/dlib/atk/` plus the classes
   statically linked into `runapp` (`nm -g build/bin/runapp`, run from
   the checkout root with that relative path; class symbols look like
   `<name>__...`). Map each to its `.ch` under `src/` (class name and
   `[shortname]` in the `class` line).
2. Keep only views: classes whose superclass chain reaches `view`
   (follow `class x[...] : parent[...]` through the `.ch` files).
3. For each view, decide its print support by walking the chain:
   - **own:** its `.ch` declares `GetDevPrintInterface` (generic or text);
   - **inherited:** a superclass declares it; name the superclass and say
     whether that actually prints this class sensibly (e.g. an iconview
     subclass inheriting iconview's behaviour, a scroll subclass
     delegating to its child) or is a coincidence;
   - **none:** nothing in the chain; it will print as a placeholder.
   Note views that never appear in documents (dialog boxes, menus,
   scrollbars, frames, panes, matte/lpair plumbing, app-only views): mark
   them "not a document inset" rather than missing.
4. For each "none" document inset, one line: what it shows, and any
   document in `build/help`, `build/lib`, `revival/` or `src/` that
   holds one (`grep -l "begindata{<dataname>"` with the data class name).
5. Also list document insets in `src/` that are **not built** (their
   directory is off in the site configuration, like ness and champ) with
   the switch that controls them.

## Output

Write `revival/doc/claude-history/print-inventory-REPORT.md`: a table
(class, short name, directory, built static/.do, support own/inherited/
none/not-an-inset, notes), sorted with the "none" document insets first,
then the unbuilt ones, then the rest; under 200 lines. Reply in under 20
lines: counts per category, the "none" document insets by name with
their documents, the unbuilt ones, anything surprising.
