# Task: K&R prototype pass, one batch (trunk)

Work in `/Users/wdc/src/AUIS/trunk/`. The batch to do is named in the
message that launched you; its directories are listed in
`revival/doc/claude-history/kr-prototype-batches.md`.

## Hard rules

From `revival/doc/sonnet-playbook.md`, plus:
- No fossil commits. **No `fossil revert` of any kind, not even one
  file.** If a directory goes wrong, stop and ask.
- No `rm -rf`; no `rm` on a shell-variable path. One action per Bash
  call. Never two builds at once (check `ps aux | grep -E '[m]ake'`).
- A script may make the mechanical declaration/definition edits for
  **one directory at a time**; hand fixes go through the file-editing
  tool. Never run a script across more than one directory.
- Stop and report any permission refusal; don't retry another way.
- Build log: `/Users/wdc/src/AUIS/trunk/dependInstall.log`.
- Lean in process (grep, line ranges, `tail`), complete in coverage.

## History (read first, briefly)

- `revival/doc/claude-history/strict-prototypes-retype-REPORT.md`: the
  August pass retyped ~4,600 stale forward declarations, but by design
  left **KR_ONLY** sites alone: forward declarations whose real
  definition was itself still K&R. That remainder is this task. Its
  section 4d lists findings "flagged as-is"; fix any that fall in your
  batch's directories.
- Trunk `e98a6d4f4a`: `ziposym.c`'s `Draw_Symbol` was one of them (11
  arguments, untyped, crashed `ez` on arm64). `revival/doc/revival.md`
  "Word size issues" explains the hazard.
- A first attempt (2026-12-07) ran one script over 196 files and broke
  the build; it was reverted. Its known script bugs: writing `(void)`
  twice (`voidvoid`); taking a function-pointer array declaration
  (`static int (*(sigProcs[NSIG]))();` in `im.c`) for a function;
  placing prototypes above the typedefs they use; touching code that
  isn't built. Avoid all four.

**Leftovers of the first attempt in untracked generated files** (a
`fossil revert` can't restore them): `src/overhead/eli/lib/elil.c` and
`src/overhead/mail/lib/parsel.c` were edited at 12:01 on 2026-12-07 and
are newer than their `.l` sources, so `make` won't regenerate them.
Before working on `overhead/eli/lib` or `overhead/mail/lib`, regenerate
each from its source (move the stale `.c` aside with `mv` to the
scratchpad, then let `make` rebuild it), and do the prototype work in the
`.l` file, not the generated `.c`. (Batch A already regenerated
`prsdate.c` and `eqparse.c`.)

## Per directory

1. Baseline: `make` the directory as it stands and save the warning and
   error list (so new diagnostics can be told from old ones).
2. For every untyped `static T f();` (including comma lists
   `static T a(), b();`) whose function is defined in that file: convert
   the K&R definition to ANSI with the same parameter types, and replace
   the forward declaration with the matching prototype, placed where
   every type it names is already declared. Leave real function-pointer
   declarations, extern declarations and generic dispatch alone.
3. `make dependInstall` in that directory. Every new error or warning at
   a call site is a **finding**: fix the call if the fix is clear and
   local; otherwise stop and ask. Record each finding (file:line, what
   was wrong, the fix).
4. Tick the directory in `kr-prototype-batches.md`.

The six statically linked directories (end of batch C) are built the
same way; list the `runapp` relink for wdc
(`cd /Users/wdc/src/AUIS/trunk/src/atk/apps && make dependInstall`);
don't attempt it.

## Stop once, at the end of the batch

Reply in under 30 lines: directories done, files and functions changed
(counts), every finding (with the three noticed in the first attempt,
`qmail.c:486`, `qmail.c:237` and `suite.c`'s `long *`/`short *` calls,
confirmed or refuted if in your batch), anything skipped and why, build
results, and what wdc must run. Append a section for your batch to
`revival/doc/claude-history/kr-prototype-REPORT.md` (create it if
missing; under 60 lines per batch), and write
`/Users/wdc/src/AUIS/trunk/kr-prototype-batch-<A|B|C>.diff`.
