# ness-grammar REPORT (Gate 1)

## 1. Status

Stopped at Gate 1. No tracked file changed (`fossil status` clean at start; I
wrote only this report). Scratch work is in
`/private/tmp/claude-501/s/346965581784/scratchpad/ness-gate1/` (`ness/`, `type/`).
No `make`, no vendored-bison binary run. No `fossil diff` file written because
there is no diff.

## Verdict

**MEDIUM.** No new code generator and no grammar rewrite: system bison 2.3
accepts both grammars as they are, including the multi-character string tokens
(`"/="`, `">="`, `"<="`, `":="`, `"~:="`, `"..."`, `"||"`, ...). `parse.gra`
needs two one-word deletions. The work is the glue: the fork's `-n` has no
working equivalent in bison 2.3, so we need a small tool in the style of
`mkparser`, a few small fixes to `gentlex` and to the `parse` engine, and
Imakefile changes. Roughly 3 small tools or patches plus the Imakefiles, all
mechanical. The risk is runtime behaviour of the table engine, not grammar
acceptance.

### Proposed plan (for a later gate)

1. **`mkparsetab`** (awk/sh, modelled on `overhead/mkparser/mkparser`, put
   beside it or in `atk/syntax/parse`). Input: bison 2.3 output from
   `bison -t -k -d -o X.gra.tab.c X.gra`. Output:
   - `X.gra.tab.c`: prologue, tables, epilogue only. Remove `yyparse` and the
     skeleton; remove or neutralize the `typedef int YYSTYPE` block (see risk
     1); force the narrowed `yytype_*` tables back to `short` (the same awk
     rule as mkparser); keep `yytname`, `yyprhs`, `yyrhs` unconditionally.
   - `X.gra.act`: the `case N:` bodies between `switch (yyn)` + `{` and the
     `default: break;` that follows a `#line N "X.gra.tab.c"` line. I
     prototyped the extraction in scratch: 107 `case` bodies from `ness.gra`
     (127 rules; the others have no action), 826 lines. Modern bison uses
     `yyvsp[(1) - (3)]` and `(yyval.s)`, which fit `parsepre.h`'s
     `#define yyval (*pyyval)` and top-relative `yyvsp` exactly as mkparser
     already relies on.
   - For `type`: also emit `X.gra.tab.h` with **internal** token numbers (see
     risk 2), built from `yytname` index.
2. **`gentlex` fixes** (`atk/syntax/tlex/readtabc.c`, small): accept
   `#define YYNTOKENS n` only, not mentions in comments; accept whitespace
   (including newline) between `yytname[] =` and `{`. Alternatively have
   `mkparsetab` normalize those two spots; a `gentlex` fix is cleaner. With
   those two edits applied to a scratch copy, `gentlex` produced `ness.tlc` and
   `type.tlc` with no errors.
3. **`parse` engine** (`atk/syntax/parse/parse.c`, `parsedesc.h`, `parse.ch`):
   port the 2026-07-11 `cparser.c` fixes (porting-assessment section 15). Same
   three bugs are present (details in Q2/Q5). `parsedesc.h` uses `YYFLAG`
   (renamed `YYPACT_NINF` in bison 2.3) and needs `YYTABLE_NINF` plus a new
   `tblflag` field.
4. **Imakefiles** (`ness/objects`, `ness/type`): replace
   `bison -n ...` with `bison -t -k [-d] -o X.gra.tab.c X.gra` followed by
   `mkparsetab`; drop `-r` (in 2.3 it swallows the filename, see Q4); add
   `-pe` to `CLASSFLAGS` for the ansify step.
5. **`parse.gra`**: delete the duplicate `%type` names at lines 102
   (`struct_or_union_specifier`) and 109 (second `constant_expression`).
6. Then enable `MK_NESS`, `make Makefiles`, build, and run
   `ansify --gate report` (activating-new-subtree.md). Do the `play_notes`
   demos after that.

### Risks

1. **YYSTYPE clash.** `compdefs.hn` defines `YYSTYPE` as a typedef (no
   `%union` in `ness.gra`; `<s>` tags are fields of that struct). Bison 2.3's
   `typedef int YYSTYPE` is guarded by `#if ! defined YYSTYPE && ! defined
   YYSTYPE_IS_DECLARED` (`ness.gra.tab.c:217-221`); a typedef does not define
   the macro, so the block must be stripped or `YYSTYPE_IS_DECLARED` defined
   before the include. mkparser's `#ifndef.*YYSTYPE` range rule does not match
   2.3's `#if ! defined` form, so it cannot be reused unchanged.
2. **Token numbers in `type.tlx`.** The fork's `-r` makes the `.h` define
   `tokNULL`, `setID`, etc. as internal indices (`reader.c:1934`:
   `translations && !rawtoknumflag ? user_token_number : value`).
   `type.tlx` does `case tokNULL:` against `tlex_GetTokenNumber()`, which is an
   internal index. Bison 2.3's `.h` has user numbers (`setID = 258`,
   `tokNULL = 287`). Using the stock `.h` would compile and silently never
   match reserved words. The generated `.h` must carry internal numbers.
3. **Engine behaviour.** Nothing exercises `parse.c` yet. After the section 15
   port, the first real test is parsing a Ness script (`happybday.d`) and
   `chtest` on a `.ch` file. Both tables are small, so a debug trace
   (`parse_SetDebug`) is practical.
4. **`yytname` / debug tables are `#if`-guarded** in 2.3 (`YYDEBUG ||
   YYERROR_VERBOSE || YYTOKEN_TABLE`; `yyprhs`/`yyrhs`/`yyrline` under
   `YYDEBUG`). `-t -k` plus the unconditional-keep rule above handle it;
   relying on the Imakefile's `-DYYDEBUG` would not (only `ness/objects` has
   it).
5. Parser behaviour differences with 2.3 are not expected (no conflicts
   reported for either grammar), but mid-rule actions get generated `$@N`
   nonterminals instead of the fork's `@N`; harmless to the engine.

## 2. What I did, with evidence

### Q1. What `-n` does in the fork

`src/overhead/bison/getargs.c:34` `int noparserflag`; `:55` long option
`--no-parser`; `:131-133` `case 'n': noparserflag = 1`. Effects, all
"tables only, actions to a side file":

- `files.c:202`: the skeleton (`bison.simple`) is not opened.
- `files.c:232-236`: the actions go to a **permanent** file
  `<name_base>.act` (`ness.gra.act`) instead of a deleted temp file
  (`files.c:252, 265, 399-409`: temp action file and its unlink skipped).
- `output.c:208` `output_headers`: returns before writing the
  `ACTSTR_SIMPLE` header (`\n  switch (yyn) {\n`, `output.c:199`), and
  `output_trailers` (`:239`) returns before the closing braces. So the `.act`
  holds only `case N:` bodies; `parsepre.h`/`parsepost.h` supply the
  `reduceActions` frame.
- `output.c:285`: `#include <stdio.h>` omitted. `output.c:345, 395`: with `-n`,
  `yyprhs`/`yyrhs` are written without the `#if YYDEBUG != 0` guard
  ("With the noparser option, all tables are generated"). `output.c:458`: the
  `YYNTOKENS/YYNNTS/YYNRULES/YYNSTATES/YYMAXUTOK` defines are emitted.
  `output.c:467, 533`: `yytname` not wrapped in `#if YYDEBUG`.
  `output.c:268`: `output_parser()` (the skeleton copy) skipped.
- `reader.c:195`: header comment says "Bison-generated parse tables".
  `reader.c:1864`: `output_token_defines(ftable)` skipped (tokens go only to
  the `-d` header).
- `-r` is `--raw` (`getargs.c:128`, `reader.c:1934`): token defines use
  internal numbers (risk 2). The fork has `%thong` (`reader.c:283, 524-542`);
  neither grammar uses it.

### Q2. How `ness` and `type` consume the output; what `gentlex` reads

`ness/objects/compile.c:90-93`:

    #include <ness.gra.tab.c>   /* parse tables */
    #include <parsedesc.h>      /* declare parse_description */
    #include <parsepre.h>       /* begin function 'action' */
    #include <ness.gra.act>     /* body of function 'action' */
    #include <parsepost.h>      /* end of function 'action' */
    ...
    #include <ness.tlc>

`ness/type/type.c:142-150` is the same, plus `#include <parse.gra.tab.h>`
first (token defines) and `<type.tlc>` last; type.c then calls
`parse_Create(&parse_description, lex, reduceActions, ...)` (line 1119) and
the epilogue's `yyparse_init()`.

`parsedesc.h` (atk/syntax/parse) builds `struct parse_tables parse_description`
from: `YYNTOKENS, YYNNTS, YYMAXUTOK, YYNRULES, YYNSTATES, YYFINAL, YYFLAG,
YYLAST, yytname, yytranslate, yyr1, yyprhs, yyr2, yyrhs, yytable, yycheck,
yydefact, yypact, yydefgoto, yypgoto`. `parsepre.h` declares
`reduceActions(i, pyyval, yyvsp, parse_ROCK)` with `#define yyval (*pyyval)`.
Actions use `parse_ERROR` returns (ness.gra:182-220; parse.gra:203-432), and
`parse_TokenNumberFromName` (parse.gra:1060-1081).

`gentlex` (`atk/syntax/tlex/gentlex.c`, `readtabc.c`) reads **only** the
`.tab.c` (and the `.tlx`):
- `YYNTOKENS` or `YYNTBASE` (`readtabc.c:~250`): scans for a `Y`, a token
  `YNTOKENS`, then `atoi` of the next alphanumeric token.
- `yytname` (`readtabc.c:~257-300`): literal layout `yytname[] = {` (exact
  chars `] = {`), then `YYNTOKENS` quoted strings, with C escapes. Names are
  used as `'x'`, `"xx"` (thongs; `CharAndThongTokens`), `setXXX` token
  classes, `tokXXX` reserved words, and index = token number.
Nothing else (no `yytranslate`, no `YYMAXUTOK`).

### Q3. Fork-only grammar features in the two grammars

Searched for `%thong`, `%semantic_parser`, `%pure`, `%raw`, `%union`:
none present. The only feature beyond classic yacc is the **multi-character
string token** used as a literal in rules, with no declaration:
- `ness.gra:63` `"/="`, `:64` `">="` `"<="`; rules at `:238, 386, 423`
  (`":="`), `:396` (`"~:="`), `:556-560` (`"/="`, `"<="`, `">="`).
- `parse.gra:550` `"..."`; `:655` `"||"`; `:661` `"&&"`; `:685` `"=="`;
  `:687` `"!="`; `:697` `"<="`; `:699` `">="`; `:705` `"<<"`; `:707` `">>"`.
Also: `ness.gra` has no `%union` (YYSTYPE comes from `compdefs.hn:101`);
`parse.gra` is the same (type.h/parse.h).

### Q4. System bison 2.3 on the grammars

    $ bison -n ness.gra                  (scratch ness/)
    (no output; wrote ness.tab.gra, 2655 lines, a FULL parser)
    $ bison -n -d -r parse.gra           (scratch type/)
    bison: invalid argument `parse.gra' for `--report'

- `-r` takes an argument in 2.3 and swallowed the filename. Without it:
- `bison -n -d -o parse.gra.tab.c parse.gra` fails with real errors:

      parse.gra:102.7-12: %type redeclaration for struct_or_union_specifier
      parse.gra:98.7-12: first declaration
      parse.gra:109.7-11: %type redeclaration for constant_expression
      parse.gra:109.7-11: first declaration

  Deleting the duplicate names (line 102 `struct_or_union_specifier`, line 109
  second `constant_expression`) in a scratch copy: clean run, no conflict
  warnings, `parse.gra.tab.c` and `.tab.h` produced.
- `bison -n -o ness.gra.tab.c ness.gra`: clean, no warnings. The string
  tokens work: `yytname` contains `"\"/=\""`, `"\">=\""` etc.
- **`-n` is accepted but ignored.** `--help` says "generate the tables only"
  but the output includes `yyparse` (`ness.gra.tab.c:1349`, 2650 lines), the
  actions inline in `switch (yyn)` (`:1610`), and no `.act` file. So a
  missing `ness.gra.act` is the immediate failure.
- Naming: the fork wrote `ness.gra.tab.c` by appending; bison 2.3 writes
  `ness.tab.gra` unless given `-o ness.gra.tab.c`.
- What 2.3 provides, per Q1/Q2: `YYFINAL, YYLAST, YYNTOKENS, YYNNTS,
  YYNRULES, YYNSTATES, YYMAXUTOK` (ness:442-458), `yytranslate, yyprhs,
  yyrhs, yyrline, yytname, yytoknum, yyr1, yyr2, yydefact, yydefgoto, yypact,
  yypgoto, yytable, yycheck, yystos`. **Missing/changed:** `YYFLAG` is now
  `YYPACT_NINF` (+ separate `YYTABLE_NINF`).
- **Table widths** (narrowing), both grammars: `yytranslate`, `yyr1`, `yyr2`,
  `yydefact` are `yytype_uint8`; `yyprhs`, `yyrline` `uint16`; `yyrhs` is
  `int8` in ness and `int16` in parse; `yypact, yypgoto, yydefgoto, yytable,
  yycheck` `int16`. The engine reads them all through `short *`, so a `uint8`
  or `int8` table is mis-read in pairs (the section 15 bug). `translate` is
  `char *` in the engine, which matches `uint8` (OK as is).
- **gentlex on the raw bison 2.3 output fails:**

      line 0 - Missing YYNTBASE and YYNTOKENS in .tab.c file
      line 0 - Missing "[] = {" after 'yytname' in .tab.c file
      line 77 - Not a valid token representation: 'setID' ...

  Causes (both verified): (a) the comment lines `/* YYNTOKENS -- Number of
  terminals. */` (447) and `starting at YYNTOKENS, nonterminals.` (578) each
  re-trigger the scan and `atoi("")` resets `numtokens` to 0 just before
  `yytname`; (b) 2.3 writes `yytname[] =` newline `{`, but gentlex checks the
  exact bytes `] = {`. After renaming `YYNTOKENS` in those two comments and
  joining the `=`/`{` lines in a scratch copy, `gentlex ness.tlx t.tab.c` and
  `gentlex type.tlx t.tab.c` both print `Writing: ness.tlc` / `type.tlc` with
  no errors (so the token-name set, including thongs, is accepted).
- Token numbers (`type`): `parse.gra.tab.h` has `setID = 258`,
  `tokNULL = 287`, `tokCLASS = 283`; see risk 2.

### Q5. How `mkparser` was adapted; can ness/type follow?

`fossil finfo src/overhead/mkparser/mkparser`:
`6d1cd1e72c` (2026-06-30) "Fix mkparser for modern bison: YYFLAG->YYPACT_NINF,
unclosed reduceActions/switch braces, dead YYDEBUG-stripping heuristic";
`abdc97546c` (2026-07-11) "mkparser/cparser.c: fix fixed-width table assumption
vs modern bison's per-table narrowing, plus goto/action-table sentinel bugs";
docs: porting-assessment.md section 15 (lines ~1719-1850), porting-changelog.md
lines 81 and 514. `0abb3a82fb` made `atk/syntax/parse/Imakefile` use system
bison (its `testparse` still runs `bison -n foo.y`, which, per Q4, is
silently a full parser).

mkparser is an awk post-processor of **full** bison output: it deletes
`yyparse` and wraps the `switch (yyn)` as `reduceActions`, appends a
`struct parser_tables` for the **cparser** engine (`overhead/mkparser/
cparser.c`), emitting one merged `prefix.c`/`prefix.h`.

- **Pattern: yes.** The same awk techniques (end of `switch` marked by
  `default: break;`, delete from `#ifdef YYPARSE_PARAM`, force table types to
  `short`) are exactly what is needed.
- **mkparser itself: no.** Ness uses the `parse` class (`atk/syntax/parse`),
  fed by `tlex` token streams and returning `parse_ERROR`/`parse_ACCEPT`
  codes, with the tables supplied through `parsedesc.h`; mkparser emits a
  `cparser`-engine table struct and `$prefix_New()`, and writes one file, not
  `.tab.c` plus `.act`. Switching ness to cparser would mean replacing its
  lexer interface.
- **The `parse` engine has the same three bugs as cparser had**
  (`atk/syntax/parse/parse.c`): `:422` `if (x == desc->defflag)` short-circuit
  on the goto table (collides with real `yypgoto` values); `:364-368` treats
  a table entry of `0` as "use default reduction" and `defflag` as the error
  marker, where bison 2.3 treats `0` and `YYTABLE_NINF` as errors; and
  `parse_tables` has no `YYTABLE_NINF` field. Not exercised since it is only
  used by ness/type/bdffont/testparse.
- **Side finding:** porting-assessment 7b says `contrib/bdffont`'s
  `bdfparse.act` "does not exist anywhere ... no generating rule". It is
  generated by the fork's `-n` (`files.c:232`). `mkparsetab` would fix
  `bdffont` and `atk/syntax/parse/testparse` too; the two "same broken
  convention" notes in 7b and the changelog line 265 can be updated then.

### Q6. Verdict

See top: MEDIUM, with plan and risks above.

### Q7. `ansify --dry-run --dir src/atk/ness`

Command and result (abridged): 27 files, 0 compile failures, 1 DRIFT.

    src/atk/ness/objects/call.c:
        skipped callFunc: unparseable K&R declarations
        would convert: 0 methods, 0 classprocs, 22 helpers, 0 forward declarations
    ...  (ness.c: 24 methods, 6 classprocs, 9 helpers, 2 forward declarations)
    src/atk/ness/objects/gen.c:
        skipped uniqueinscope: unparseable K&R declarations
    src/atk/ness/type/type.c:
        typed   appendfields: no return type, given int   (13 such lines)
        DRIFT   type__GetDeclaration: .c has 2 params, .ch has 0+1  << check for a real .ch-vs-.c bug
    27 file(s); 0 compile failure(s); 1 DRIFT finding(s)

`--gate report` with `--dry-run` printed the same thing.

Assessment: the per-file lines and the DRIFT marker are clear. But it **gave
no warnings at all**, so it did not tell a first-time user anything about
setup, contrary to the prompt's expectation:
- `prepare_dirs` (`ansify:586-588`) `continue`s silently when the directory
  has no `Makefile`, so the missing-`-pe` check never runs. Neither ness
  `Imakefile` sets `CLASSFLAGS` with `-pe`, and there is no Makefile, so
  neither fact was reported. The "no Makefile -- compile gate skipped" line
  (`ansify:689`) is only printed on the non-dry-run `report` path.
- No warning that the subtree is not built (`MK_NESS` off), that the `.eh/.ih`
  headers could not be generated (so class methods were converted from a
  stale/possibly missing DB), or that `typed ... given int` for non-static
  helpers (`main`, `type__GetDeclaration`-like cases) is a guess.
- Missing and useful: a final line like "N directories have no Makefile: the
  compile gate and the -pe check were skipped; see activating-new-subtree.md".
- "skipped ...: unparseable K&R declarations" (call.c, gen.c) does not say
  which declaration or what to do by hand.

## 3. Findings summary

See Q1-Q7 above. The roadmap row ("grammar needs porting ... as mkparser
was") is only partly right: grammar acceptance is a non-issue; the fork's
`-n` split-output convention and `-r` raw token numbers are what disappear.

## 4. Files touched

None tracked. Created: this report; scratch dir (above, outside the tree).

## 5. Open questions

- Should `mkparsetab` live in `overhead/mkparser` (shared by `bdffont`) or in
  `atk/syntax/parse`? I lean `overhead/mkparser`, installed to `build/bin`.
- `-t` makes bison's skeleton enable trace code; irrelevant once `yyparse` is
  stripped. Confirm that `YYDEBUG`-guarded tables are kept regardless.
- Does anything else consume `ness.gra.tab.h`/`parse.gra.tab.h`? I only
  checked `type.c` and `compile.c`.

## Notes on these instructions and tools

- **Prompt Q4** ("with and without the other options") works, but `-r` in
  the Imakefile is a trap in 2.3 (swallows the filename); the prompt could
  say so. It also says nothing about `-o` being needed for the
  `X.gra.tab.c` name; I had to discover it.
- **Prompt "What is known"**: "needs the grammar ported to system bison, as
  `mkparser` was" and the roadmap's "bison grammar extension" framing
  mislead. The grammars need no real port; the work is the missing `-n`
  (tables + `.act`) and `-r` (raw numbers). `--help` of bison 2.3 advertises
  `-n` as "generate the tables only", which it does not do; easy to
  misread as supported.
- **Prompt Q7** said "expect warnings; say whether they told you what to do".
  There were none (see Q7), so the question could not be answered as
  written; ansify's silent skip of Makefile-less directories is the cause.
  Also, `ansify` printed nothing about the DB (`build/desc`) being used or
  current.
- **Playbook "one plain command per Bash call"** applies to commands that
  change something; I used `;`, `&&`-free but compound read-only commands and
  a combined `mkdir -p ...; cd ...; ...` once (the mkdir is a change). No
  denial occurred, but the rule's boundary (scratch-dir writes, shell
  redirects of `sed`/`awk` output into scratch, `sed -e ... > file` as a
  "change") is unclear for investigation sessions that must write scratch
  files.
- **Playbook hard rule** says to write `<task>-session.diff` at session end;
  the prompt says the report is the only file written. With no tracked
  changes there is nothing to diff, so I wrote none. Say explicitly for
  investigation tasks.
- **Playbook** contains a long project-checkout section that does not apply
  to debug sessions; the "check which one you are" opener handled it, but a
  fresh instance spends time on it. The report-format item 6 (rollout
  batches) was also not applicable.
- **Tools:** `grep` is ugrep; a missing-file warning appeared as
  `ugrep: warning: ...` (harmless). `gentlex` binary in `build/bin` was
  usable for the scratch test; I ran it on scratch copies only (permitted,
  not a build). No command was denied.
- **Docs:** porting-assessment.md 7b ("`bdfparse.act` has no generator")
  is wrong; `-n` of the fork writes it (see Q5). The line numbers in the
  prompt's "What is known" are accurate.
