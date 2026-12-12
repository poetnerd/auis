# Task: PDF printing, phase 3b (footnotes, headers and footers)

Read `revival/doc/sonnet-playbook.md` first. Its hard rules apply
(no fossil commits, gates are stop points, C style, build rules).

## Where you are

This is a **project session** on the Fossil branch `postscript`, in the
checkout `/Users/wdc/src/AUIS/postscript/`. Use absolute paths under that
directory for everything. Do not touch `/Users/wdc/src/AUIS/trunk/`. Run
`fossil status` before you start; the tree should be clean.

Build logs go to `/Users/wdc/src/AUIS/postscript/dependInstall.log`
(one fixed path, overwritten each time). Never run two builds at once;
check `ps aux | grep -E '[m]ake|[b]ison'` first.

**Permission refusals.** If the permission system refuses any command,
stop that line of work and report it at your next gate. Do not run the
same thing another way: not through a wrapper script, not with
different arguments, not split into steps. The orchestrating session
hands such steps to wdc. In phase 3a the `runapp` install was refused,
and wdc ran `cd src/atk/apps && make dependInstall` himself. Expect the
same, and list it as a step for wdc rather than attempting it.

## Background (read these)

- `revival/doc/pdf-printing-design.md`: section 2 (the "text" interface
  and the Header callback decision), section 8 (phase 3, steps 4 and 5),
  section 10 item 2 (`bp` page numbers) and section 11 (risks, including
  `texttagv`/`textrefv`).
- `revival/doc/postscript-printing-model.md`: section 2.5 (the "text"
  interface), sections 4.6 and 4.8 (8.0's footnotes, headers, footers
  and page numbers), section 7 (rows for `bp`/`bpv`, `header`/`headrtv`
  and `fnote`/`fnotev`) and section 8 item 5.
- `revival/doc/claude-history/print-phase3a-REPORT.md`: what `txtvps.c`
  does now, the stale-`.o` build lesson, and the fixture and test
  tooling in `revival/tests/print-tests/`.
- 8.0's source, read-only, in `/Users/wdc/src/AUIS/andrew-8.0/atk/text/`:
  the footnote, header and page-number parts of `txtvps.C`, plus
  `fnotev.C`, `headrtv.C` (`GetExpandedString` and the `PrintLine`
  refactor), `bp.C` and `bpv.C`.

## Scope: steps 4 and 5 of design section 8, phase 3

4. **Footnotes and endnotes.**
   - `fnotev` answers `GetDevPrintInterface("text")` with the Footnote
     type.
   - `txtvps.c` lays footnotes out at the bottom of the page they are
     referenced on, as 8.0 does: reference marks, a separator rule, and
     continuation when a footnote does not fit.
   - The `endnotes` print option collects them at the end of the
     document instead.
   - Footnotes no longer get a placeholder box.
   - `texttagv` and `textrefv` must **not** print as footnotes, which
     was an 8.0 bug (design section 11). Give them explicit null
     interfaces. Whether they reserve space or print anything is your
     proposal at Gate 1.
5. **Running headers and footers.** The header/footer object is
   `header`/`headrtv` in `src/contrib/mit/util/`. wdc co-wrote it.
   - Per design section 2, `atk/text` must not depend on `contrib`.
     The "text" interface's Header case passes the header's expanded
     strings through a **callback**, not a `headrtv *`.
   - Port 8.0's `headrtv::GetExpandedString`, which expands `$page`,
     `$date`, `$year` and the rest (see `headertxt.help`). Port the
     `PrintLine` refactor as far as it is needed.
   - Headers and footers start applying from the page where the object
     appears, as in 8.0.
   - The default bottom-centre "- N -" from phase 3a is replaced
     whenever a document supplies its own footer. It stays otherwise.
   - **`bp` page-number resets:** add the `haspagenum`/`pagenum` data to
     `bp`. Read 8.0's `Version 2` body, and write it **only when a page
     number is set** (design section 10 item 2). Add a way to set the
     number: 8.0's `bpv` menu items or an equivalent. A reset takes
     effect on the page after the break.

**Out of scope for 3b:** other embedded insets (they keep the
placeholder box), the table of contents and index, layout plans beyond
one column, and `noteview` (contrib annotations).

**Builds.**
- `atk/text` is statically linked into `runapp`. After any `.ch`
  change that adds `overrides:`, delete the affected `.o` files before
  `make install` (the phase 3a lesson).
- `contrib/mit/util` builds dynamically loaded `.do` files.
- Adding data fields to `bp.ch` changes `bp.ih`, so everything that
  includes it must be recompiled. Find every includer and say at
  Gate 1 whether a full `make Clean; make World` is needed. **Do not
  run a full rebuild yourself**; ask at a gate.
- The `runapp` relink is a step for wdc (see above).

**Tests:**
- Extend `run-printtexttest` and its fixtures under
  `revival/tests/print-tests/`. Cover:
  - footnotes, including one too long for its page, and endnote mode;
  - a header and a footer using `$page` and a date field;
  - a `bp` page-number reset.
- Keep `fnote.help` in the set.
- Text oracle and Ghostscript checks as in 3a, plus position checks:
  footnotes above the bottom margin on their own page, headers and
  footers in their margins, and page numbers following the reset.
- PNG renders for wdc.
- A round-trip check that a document with a `bp` page number survives
  being written and read back. Also check that a `bp` with **no**
  number is written exactly as before.
- Update or add an `ez` GUI test script for wdc. Launch `ez` with
  `-d`, because AUIS apps fork into the background without it, and
  keep the phase 3a script's other fixes.

All new code is ANSI C with full prototypes and no scanf family,
matching the surrounding file's style where you edit existing K&R files.
Comments must stand alone.

## Gates

**Gate 1: design only, no edits to tracked files.**
- Which parts of 8.0's `txtvps.C`, `fnotev`, `headrtv`, `bp` and `bpv`
  you will port, and their C++ constructs.
- The exact `.ch` changes and their rebuild consequences, including
  every includer of `bp.ih`.
- The Header callback's shape.
- Endnote layout.
- The `texttagv`/`textrefv` proposal.
- How a `bp` page number is set in the UI.
- Test fixtures and checks.
- A list of every file you expect to touch.

Write `revival/doc/claude-history/print-phase3b-REPORT.md`, then stop.

**Gate 2: step 4 (footnotes and endnotes).**
- Implement it, build (or stop to ask if a full rebuild is needed), and
  run the tests.
- Render PNGs for wdc.
- List the `runapp` relink as a step for wdc.

Update the report, then stop.

**Gate 3: step 5 (headers, footers and `bp` page numbers).**
- Implement it, test it including the round trip, and prepare the GUI
  script.
- Update the report, write `print-phase3b-session.diff` in the tree
  root (including new untracked files, as before), then stop.
