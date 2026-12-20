# Task: tidy wrong `self` types in `.ch` files

Read `revival/doc/sonnet-playbook.md` first. This is a **debug
session** in `/Users/wdc/src/AUIS/trunk`. Task name for the report:
`self-types`.

## Background

In a class's `.ch` file, `InitializeObject` and `FinalizeObject` take
`self`, which must be the class's own struct. Some `.ch` files give
them a placeholder (`struct thisobject *`) or another class's struct,
copied in by the 2026-06-24 header edits or by the original authors.
While the `.c` body declares the right type, nothing goes wrong at run
time, and a class built without `-pe` never compiles the `.ch`
prototype against the `.c` definition. With `-pe` the mismatch is a
compile error, as the `prefed` activation found
(`claude-history/prefed-activation-REPORT.md`, bug 3, and its
reviewer's correction). `revival/doc/activating-new-subtree.md`
step 5.7 describes the check. The roadmap's "Programs not yet built"
next step lists this cleanup.

## The list

A scan on 2026-12-20 (class name from the `.ch`'s `class` line, against
the struct in `(Initialize|Finalize)Object(struct X *self`) found these
`.ch` files, with the wrong type in brackets:

- `atk/adew/arbiter.ch` (thisobject)
- `atk/basics/wm/wim.ch` (im, for class wmim)
- `atk/preview/previewa.ch` (ezprintapp)
- `atk/supportviews/sbttnav.ch` (thisobject)
- `atk/utils/strinput.ch` (thisobject)
- `atk/value/fourwayv.ch`, `mbuttonv.ch`, `onoffv.ch` (thisobject)
- `contrib/mit/annot/`: `dpstextv.ch`, `icon.ch`, `iconview.ch`,
  `note.ch`, `noteview.ch`, `ps.ch`, `psview.ch`, `stroffet.ch`,
  `stroffetv.ch` (thisobject)
- `contrib/mit/util/`: `header.ch`, `headrtv.ch`, `popts.ch`
  (thisobject)
- `contrib/mit/neos/`: `eosapp.ch`, `gradeapp.ch`, `papers.ch`,
  `pickup.ch`, `turnin.ch` (thisobject)
- `contrib/atkbook/`: 15 files (buttview, copied between the book's
  examples)
- `contrib/bdffont/bdffont.ch` (bdffong, a typo)
- `rdemo/hide/tm19.ch` (typetext)

Rerun the scan yourself first (all `.ch` under `src`) and work from
your own result; report any difference from this list. Note that the
`class` line can carry a bracketed short name (`class wmim[wim] : im`)
and a superclass.

## Work

1. **Sort them**: for each directory, say whether it is built today
   (follow the `SUBDIRS` and `MK_*`/`*_ENV` switches from `src/Imakefile`
   down, as `ansify`'s `build_gates` does, and check for `.o` files).
2. **Check each against its `.c`**: find the class's
   `InitializeObject`/`FinalizeObject` definitions and confirm the type
   they declare. If the `.c` body is itself wrong (it uses the struct
   it declares at the wrong offsets), that is a real bug: report it and
   fix it, don't just align the header.
3. **Fix the `.ch`**: `self` becomes the class's own struct, for every
   file on the list, built or not (the header edit is safe either way).
4. **Built directories**: regenerate and rebuild. A `.ch` change needs
   `make install` in that directory (it installs the `.ch` and the
   generated `.eh`/`.ih`; see the playbook). Where the directory's
   Imakefile has no `-pe` in `CLASSFLAGS`, do not add it in this
   session; just report which ones lack it. Check that the generated
   `.eh` now carries the right type (grep it), that each built
   directory compiles under the strict flags with no new errors or
   warnings, and that nothing that includes these headers elsewhere
   breaks (grep for `#include` of each changed `.ih`/`.eh` outside its
   directory and rebuild those directories' affected objects).
5. **Statically linked classes**: some ATK classes are linked into
   `runapp` (`nm -g build/bin/runapp | grep <class>__` from the tree
   root, relative path). If any changed class is, say so and **stop
   before relinking `runapp`**: list it for wdc instead.

## Verify

- The scan finds nothing left.
- Built directories compile and install cleanly; list them.
- No `.c` behaviour changed unless step 2 found a real bug.
- Do not launch GUI apps. List for wdc a short runtime check for each
  built, changed class (for example: open a document that uses an
  `arbiter`, a `value` button, a `strinput` dialog, a `header` inset),
  with exact commands, or say if a class has no practical check.

## Constraints

- Scratch work only in
  `/private/tmp/claude-501/s/346965581784/scratchpad/self-types/`
  (create it).
- Edit files with the Edit tool, one change per call.
- No full build (`make World`, `make dependInstall` at the top), no
  `runapp` relink.

## STOP

Write `revival/doc/claude-history/self-types-REPORT.md` in the
playbook's report format and `self-types-session.diff` in the tree root
(`fossil diff -N`). Include a **"Notes on these instructions and
tools"** section and the playbook's "Suggested runtime checks for wdc".
Then stop and say you have stopped.
