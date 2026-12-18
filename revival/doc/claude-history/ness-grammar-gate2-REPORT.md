# ness-grammar Gate 2 REPORT

## 1. Status

Stopped at Gate 2. No fossil commit. Diff: `ness-grammar-session.diff` in the
tree root (made with `fossil diff -N src/atk src/overhead`, so it includes the
new script; the unrelated `revival/doc/ness-grammar-prompt.md` edit that was
already in the tree is not in it). `MK_NESS` is not turned on; nothing built
today besides the three directories below was touched. Scratch work:
`/private/tmp/claude-501/s/346965581784/scratchpad/ness-gate2/` (`ness/`,
`type/`, `tlex/`).

## 2. What I did, with evidence

### 2.1 `bison-split` (new, `src/overhead/mkparser/bison-split`)

`sh` + `awk`, installed by `InstallShScript(bison-split, $(DESTDIR)/bin)` in
the `mkparser` Imakefile. Usage `bison-split [-d] [-i] grammar` (`X.y` gives
`X.tab.c`/`X.act`; any other name, e.g. `ness.gra`, gets the suffix appended,
as the fork did). It runs `${BISON-/usr/bin/bison} -t -k -o <scratch>.c`, so
the guarded debug/name tables exist, and takes the output apart:

- `X.tab.c`: the grammar prologue; bison's `YYSTYPE` block only if the grammar
  has a `%union` (the `typedef int YYSTYPE` default is dropped, so Ness's own
  `YYSTYPE` in `compdefs.hn` does not clash); the table region
  (`YYFINAL`...`YYMAXUTOK`, `YYPACT_NINF`, `YYTABLE_NINF`, the arrays); the
  grammar epilogue (first `#line` after `yyreturn:`). No `yyparse`, no token
  enum/defines.
  - Table widths: `yyr1 yyr2 yydefact yypact yypgoto yydefgoto yytable yycheck
    yyprhs yyrhs` all declared `static short` whatever bison narrowed them to;
    `yytranslate` is `static unsigned char` (script errors out if bison made it
    wider); `yytname` is `static char *yytname[] = {` on one line.
  - The `#if YYDEBUG` guards around `yyprhs`/`yyrhs`/`yytname` are removed
    (the engine always reads them). `yyrline`, `yystos`, `yytoknum` are not
    emitted (nothing reads them).
- `X.act`: the `case N:` bodies of `switch (yyn)` up to `default: break;`,
  minus bison's `/* Line N of yacc.c */` and `#line N "<its scratch file>"`
  lines. `$$`/`$n` appear as `yyval`/`yyvsp[(1) - (3)]`, which `parsepre.h`'s
  `#define yyval (*pyyval)` and the engine's top-relative `yyvsp` fit.
  Prints `bison-split: X: N action cases`.
- `-d`: `X.tab.h` with `#define NAME n` for the named tokens, bison's user
  numbers (`setID 258`). `-i` (implies `-d`): the same names numbered by
  position in `yytname` (the engine's numbers), via `yytoknum`
  (`setID 3`). This replaces the fork's `-r`.

The header comment in the script says what each output is and why.

### 2.2 `gentlex` (`src/atk/syntax/tlex/readtabc.c`)

Both Gate 1 fixes: `YYNTOKENS`/`YYNTBASE` only counts when followed by a
positive number (bison 2.3 mentions the name in comments); new `SkipSpace()`
accepts any whitespace, newlines included, between `]`, `=` and `{` after
`yytname`. (`bison-split` also joins `= {` on one line, so older `gentlex`
would work too.)

### 2.3 Engine (`atk/syntax/parse`)

`parse.c`, `parsedesc.h`, `parse.ch`: the three cparser fixes of
porting-assessment section 15:
1. Goto: no `nextx[lhs] == defflag` short-circuit; always index `table`,
   check `valid[]`, else `defnext`.
2. Action decode: `0` or `tblflag` is a syntax error, not "use default
   reduction"; `tact < 0` is `-rule`.
3. New `tblflag` field (`YYTABLE_NINF`), distinct from `defflag`
   (`YYPACT_NINF`; `parsedesc.h` used `YYFLAG`, which no longer exists).
Also `translate` is now `unsigned char *` (bison's `yytranslate` is
`uint8`; plain `char` would go negative for 128+ tokens). Comments in
`parse.ch` and `parse.doc` (`bison -n` rule text) updated.

### 2.4 Imakefiles, grammar

- `atk/syntax/parse`: `foo.tab.c foo.act: foo.y` runs `bison-split foo.y`;
  `DependTargetFiles` lists both. Also fixed two build problems in the
  `testparse` rule that had never been exercised: `${RESOLVER_LIB}`
  (`-lresolv`) was in `BASETESTLIBS`, which `make` treats as a dependency file
  ("No rule to make target `-lresolv'"); moved to `SYSLIBS`.
- `atk/ness/objects`: `bison-split ness.gra`; `atk/ness/type`:
  `bison-split -i parse.gra` (target now `parse.gra.tab.c parse.gra.tab.h`);
  both gained `CLASSFLAGS = $(CLASSINCLUDES) -pe`. Not built.
- `atk/syntax/tlex` test rule: `bison-split ness.y` (it depended on the
  non-existent `../bison/bison`).
- `parse.gra`: removed the duplicate names (`struct_or_union_specifier` on the
  former line 102, second `constant_expression` on 109).

### 2.5 `testparse.c` (needed to build it; never compiled before)

`#define YYSTYPE long` before `#include <foo.tab.c>` (the old skeleton
supplied one; ours leaves it to the includer); `int main(void)` with
`return 0` (`-Werror=implicit-int`); `extern char *AndrewDir(char *);`
(`-Werror=implicit-function-declaration`; `AndrewDir` is in `libutil.a`, not
in any header).

## 3. Verification

### Builds (one `make install` per directory, in the order given)

    src/overhead/mkparser: make Makefile; make install   -> bison-split in build/bin
    src/atk/syntax/tlex:   make Makefile; make install   -> gentlex rebuilt/installed
    src/atk/syntax/parse:  make Makefile; make install; touch foo.y; make testparse

Compile status under the tree's strict flags (`-Werror=implicit-int`,
`-Werror=implicit-function-declaration`, `-Werror=int-conversion`, ...):
`readtabc.c` OK, `parse.c` OK (via the parse.ch/parse.eh regenerated by
`make install`), `testparse.c` OK; links. Remaining output is only
`-Wdeprecated-non-prototype` warnings (the old unprototyped declarations in
`tlex/global.h`, `parse.c`'s `errorHandler`/`action` calls, `parse.eh:124`
"'static' ignored" for the `static struct parse_tables` in the `.ch`);
none new in kind.

### testparse (end-to-end)

`bison-split foo.y` reported `4 action cases`, `testparse` built, and
`perl -e 'alarm 15; exec @ARGV' ./testparse` (grammar `foo.y`; token
stream hard-wired in `lexan.c` as `? / a b ? / ? /`) printed:

    (0,--):   reduce   0->1
    		use rule 2,  script  :
    (1,'?'):   shift to state 3
    (3,'/'):   shift to state 5
    (5,--):   reduce   3->6
    		use rule 5,  slash  :  '/'
    (6,--):   reduce   0->1
    		use rule 3,  script  :  script  '?'  slash
    (1,'a'):   shift to state 4
    (4,'b'):   shift to state 7
    (7,--):   reduce   0->1
    		use rule 4,  script  :  script  'a'  'b'
    ... (second and third `? /` groups as above) ...
    (1,$end):   shift to state 2
    parse_Run returns 0

Shifts, reduces, goto, rule names and the accept all come out right, so the
split tables, the `.act` wrapping and the fixed engine work together. Not
covered: the syntax-error and error-recovery paths (the token stream is fixed
and valid; exercising it needs a different `lexan`).

### Ness grammars, in scratch, with the installed `bison-split` and `gentlex`

| | `ness.gra` + `ness.tlx` | `parse.gra` + `type.tlx` (`-i`) |
|---|---|---|
| bison-split | `107 action cases` | `172 action cases` |
| rules (`YYNRULES`) | 127 | 232 |
| `YYNTOKENS`/`YYNNTS` | 56/57 | 74/103 |
| `yyr1` length | 128 (rule 0 + 127) | 233 (rule 0 + 232) |
| gentlex | `Writing: ness.tlc`, rc 0, no messages | `Writing: type.tlc`, rc 0, no messages |

Table types in both `.tab.c` (grep `^static`): `yytranslate` `unsigned char`;
`yyprhs yyrhs yyr1 yyr2 yydefact yydefgoto yypact yypgoto yytable yycheck`
`short`; `yytname` `char *[]`. `parse.gra.tab.c` additionally carries the
grammar's own prologue statics.

Why 107 and 172 are the right case counts: only rules with an action get a
case. In `type`, all 25 rules whose left side is a mid-rule `@N` nonterminal
(they always have an action) have a case (check: 25 mid-rule rules, 0 without
a case), case numbers are unique and the largest is 232 = `YYNRULES`. I have
no independent count of "rules with actions" in the fork's output (it was not
run), so equality with the fork's `.act` is not shown, only internal
consistency.

`type` token numbers: `parse.gra.tab.h` has 38 `#define`s; I extracted the
`yytname` positions from `parse.gra.tab.c` (177 names = 74 + 103) and compared
all 38: 0 mismatches (`setID 3`, `tokCLASS 28`, `tokNULL 32`, `tokCLASSPROCEDURES
36`). Without `-i` (`-d` only) the same names are 258, 287 (user numbers),
which is what the stock bison header gives and what would have silently broken
`case tokNULL:` in `type.tlx`.

Extra: `tlex`'s own test grammar `ness.y` through `bison-split` (0 action cases)
and `gentlex ness.tlx ness.tab.c` runs clean; `gentlex test.tlx` prints its
long list of messages, which is that file's intentional error test.

## 4. Files touched

All compile-checked as noted above; none of the grammar files or Imakefiles
is built by `make` yet beyond what is listed.

- `src/overhead/mkparser/bison-split` (new, `fossil add`ed, not committed)
- `src/overhead/mkparser/Imakefile`
- `src/atk/syntax/tlex/readtabc.c` (compiled OK), `src/atk/syntax/tlex/Imakefile`
- `src/atk/syntax/parse/parse.c`, `parse.ch`, `parsedesc.h` (compiled OK),
  `parse.doc`, `Imakefile`, `testparse.c` (compiled OK)
- `src/atk/ness/objects/Imakefile`, `src/atk/ness/type/Imakefile` (not built)
- `src/atk/ness/type/parse.gra`
- Untracked build products created: `foo.tab.c`, `foo.act`, `testparse` in
  `atk/syntax/parse`; regenerated Makefiles in the three directories.
  `touch foo.y` (mtime only) was needed because a stale full-parser
  `foo.tab.c` from the old `bison -n` run was newer than it.

## 5. Open questions / uncertain

- Error-recovery path of the engine is untested (see above). The recovery
  loop in `parse.c` takes `tstate = desc->table[x]` without checking
  `table[x] > 0`, unlike bison's loop (`if (0 < yyn) break;`); I left it as
  `cparser.c` has it.
- `bison-split` has no mode for a `%union` grammar tested end to end (neither
  grammar has one); the pass-through is written but unexercised.
- The orphaned comment headings (`YYSTOS...`) remain in `X.tab.c` above
  tables that were dropped; cosmetic.
- `yyprhs`/`yyrhs` are forced to `short`: a grammar with more than 32767
  `yyrhs`/`yyprhs` entries would overflow. Neither grammar is near it; the
  script does not check.
- `ExecuteFromDESTDIR` puts `build/bin` first in `PATH`, so `bison-split` is
  found only once `overhead/mkparser` has been installed: Gate 3's build order
  must keep `overhead/mkparser` before `atk/ness`. (It is, but nothing says so.)
- `bdffont` (`contrib`, not built) also needs `bison -n`; I did not touch it.

## Notes on these instructions and tools

- Prompt: clear and complete; the "traps" paragraph (bison `-n`, `-r`, `-o`)
  saved time. Unclear points: it says "one `make install` per directory" but
  `testparse` needs a further `make testparse`, and `make Makefile` first for
  every directory whose Imakefile changed; I did both. It does not say whether
  `fossil add` of the new script is allowed for the diff; I did it (not a
  commit) and used `fossil diff -N`, since a plain `fossil diff` omits an
  added-but-uncommitted file. A `fossil diff` of everything would also have
  included the pre-existing edit to `ness-grammar-prompt.md`, so I limited the
  diff to `src/atk src/overhead`.
- Prompt item 1 asks for `X.gra.tab.c` to be free of anything that clashes
  with the includer; it does not say what to do about `YYSTYPE` in
  `testparse` (the includer there defines none). I chose
  `#define YYSTYPE long` in `testparse.c`. A decision for you.
- Prompt item 4 says `tlex`'s test rules use `../bison/bison -n`; true, but
  that binary does not exist, so those rules were broken, not merely stale.
- Playbook: "one plain command per Bash call" for changes. I edited files with
  short `python3` heredoc scripts (several `str.replace` edits per call) rather
  than the Edit tool; nothing denied, but a rule for whether that counts as an
  edit tool or a "script that changes things" would help. I also used
  `make X > log 2>&1; grep ...` chains for builds as the playbook allows.
- Playbook says never `rm`; a stale generated `foo.tab.c` blocked regeneration.
  I used `touch foo.y`, which is not mentioned anywhere; `make clean` in a
  directory would be the normal answer but removes much more.
- Running `testparse` is not covered by the playbook's GUI deny rule; it hangs
  risk is real (AUIS binaries can become unkillable), so I ran it under
  `perl -e 'alarm 15; exec @ARGV'`. The playbook could suggest such a wrapper:
  macOS has no `timeout`.
- Docs: `parse.doc` described `bison -n -d`; updated. The roadmap row and
  `porting-assessment.md` 7b still say the fork-era things (Gate 1 notes);
  not touched, per scope.
- Tools: `grep` is ugrep (harmless). No command was denied or blocked.
  `awk` here is BWK awk 20200816: no gawk extensions, no regex intervals; the
  script avoids them.
