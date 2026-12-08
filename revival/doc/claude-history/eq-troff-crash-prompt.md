# Task: eq's troff conversion fails and then crashes (trunk)

Work in `/Users/wdc/src/AUIS/trunk/`. Hard rules
(`revival/doc/sonnet-playbook.md`): no fossil commits; no `fossil
revert`; no `rm`; ONE plain command per Bash call, no parallel builds;
file edits through the file-editing tool; stop and report any permission
refusal; never send anything to a printer. Build log:
`/Users/wdc/src/AUIS/trunk/dependInstall-eq.log`. Note:
`src/atk/support/print.c` has uncommitted hardening edits from another
session; don't touch it. Lean in process; short replies.

## What happened

wdc printed `revival/testing.ez` from trunk's `ez` through the troff
path (scratch HOME, `formatcommand: cat /tmp/%s.n |`, a printcommand that
only logs). stderr showed `eqparse *** Syntax error::Syntax error` and
`ez` then died.

## Two problems

1. **The crash.** `src/atk/eq/eqparse.gra`, `eqparse_ErrorGuts`:
   `for (i=posn-1; !eq_Access(eqptr, i)->has_hot_spot; i++);` has no
   bound, so with no hot spot ahead it walks off the formula array. Fix
   it so a syntax error is reported and the conversion fails cleanly
   (and the print continues: the equation is left out or printed as its
   source text, whichever the troff path's conventions suggest).
2. **The syntax error.** `eq_Parse(file, 'e')` (troff mode) rejects an
   equation in `testing.ez`. Find which one, and why:
   - Check whether it predates trunk `6cb617e998` (the K&R prototype
     pass, which changed `eqparse.gra`'s `is_node`, `print` and `yylex`
     declarations): build the parent revision's `eqparse` in the
     scratchpad
     (`/private/tmp/claude-501/-Users-wdc-src-AUIS/375ea01f-e71c-415c-b64b-1631062793a8/scratchpad/eqtroff/`)
     or reason from `overhead/mkparser/cparser.c`'s call to the lexer
     (argument order and types against `yylex(void *rock, YYSTYPE
     *pyylval)`).
   - Then find the real cause (an eq construct the troff grammar lacks,
     a lexer bug, or a regression) and fix it if it's a bug. If the
     equation uses something eqn mode never supported, say so.

Reproduce headlessly if you can (a small driver that reads the eq data
from `testing.ez` and calls `eq_Parse(file, 'e')` into a scratch file),
rather than through ez's GUI. `atk/eq` is dynamic: `make dependInstall`
there.

## Stop once, at the end

Reply in under 20 lines: which equation, the cause of the syntax error,
whether it predates the K&R pass, both fixes (file:line), how confirmed,
draft `revival.md`/`porting-changelog.md` entries, and the exact command
for wdc to re-run his print check. Write
`/Users/wdc/src/AUIS/trunk/eq-troff-crash-session.diff`.
