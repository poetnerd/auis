# Task: audit untyped file-local functions for arm64 call hazards (trunk)

Work in `/Users/wdc/src/AUIS/trunk/`. Hard rules
(`revival/doc/sonnet-playbook.md`): no fossil commits; no `rm -rf`; no
`rm` on a shell-variable path; one action per Bash call; file edits
through the file-editing tool; stop and report any permission refusal
without retrying another way; never run two builds at once. Build log:
`/Users/wdc/src/AUIS/trunk/dependInstall.log`.

Lean in process (grep and scripts, output through `tail`/`grep`, short
replies), **complete in coverage**: every hazardous site in `src/` must
be found and fixed, not a sample.

## Background

Trunk commit `e98a6d4f4a`: `ziposym.c` declared `static int
Draw_Symbol();` (untyped) for an 11-argument function. On arm64, stack
arguments (the 9th onward) of an unprototyped call are laid out by the
types the caller passes; the callee reads them by its declared types. A
caller passing `int` literals where the callee declares `long` read the
wrong slot; a `boolean` came up true and `ez` crashed. See
`revival/doc/revival.md` ("Word size issues") and
`revival/doc/porting-changelog.md` ("LP64 bug classes fixed": variants
#2 stack spill and #5 dispatch int/long). The earlier strict-prototypes
census (see `revival.md`, "Migrating to ANSI C") covered extern
functions and class dispatch; file-local `static` functions declared
`static T f();` and called before or without a prototype were not
covered. There are about 403 such forward declarations in `src/`.

## What is a hazard

For every call to a function with no prototype in scope at the call
(untyped forward declaration, K&R definition later in the file, or no
declaration), it is a bug on arm64 when either:
1. the call passes more than 8 integer/pointer arguments and any
   argument from the 9th on differs in size from the parameter (e.g.
   `int` literal or `int` variable or `boolean`/`char` to `long` or a
   pointer), or
2. any argument is an `int`/`short`/`char`/`boolean` expression that can
   be negative (or a `-1`-style constant) passed to a `long` or pointer
   parameter (variant #5: upper 32 bits wrong), or
3. a `float` argument meets a `float` parameter in a K&R definition, or
   the function is variadic but declared untyped (see
   `project_variadic_caller_abi_hazard` in the revival docs if present).

Use the compiler rather than eyeballing where possible: e.g. compile
each affected file with `-Wdeprecated-non-prototype` (clang reports
"passing arguments to 'f' without a prototype") and match each reported
call against the definition's parameter list. Write any helper script in
the scratchpad
(`/private/tmp/claude-501/-Users-wdc-src-AUIS/375ea01f-e71c-415c-b64b-1631062793a8/scratchpad/`),
not the tree.

## Fix

The simplest safe fix everywhere: replace each untyped `static T f();`
with a full prototype matching the definition (and convert the K&R
definition to ANSI if needed for the prototype to match), so every call
is checked by the compiler. Do this for **all** untyped static forward
declarations in files where any hazard exists, and for every hazardous
function elsewhere. Where a full prototype exposes a real type mismatch
at a call site, fix the call. Keep each change minimal; don't reformat.

Rebuild what you touch (`make dependInstall` per directory; note which
directories are statically linked into `runapp`: `atk/text`, `support`,
`supportviews`, `basics`, `frame` and others; list a `runapp` relink as a
step for wdc, don't attempt it). No `.ch` changes expected; if one is
needed, stop and ask. When done, a full `make World` is wdc's call: say
whether you recommend one.

## Stop points

- **Gate 1 (stop):** the method, the list of hazardous call sites found
  (file:line, function, which rule, the argument/parameter mismatch),
  and which of them are reachable in normal use. No edits yet.
- **Gate 2 (stop):** after the fixes and builds: what changed (counts,
  directories), any real call-site bug found beyond the declaration,
  build results, and draft entries for `revival.md` and
  `porting-changelog.md` (in the report, not the files). Write
  `/Users/wdc/src/AUIS/trunk/static-prototype-audit-session.diff` and a
  short `revival/doc/claude-history/static-prototype-audit-REPORT.md`.
