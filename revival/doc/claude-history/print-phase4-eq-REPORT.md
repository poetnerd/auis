# print-phase4-eq REPORT

## 1. Status

Stopped at **Gate 2** (see the Gate 2 section at the end; this section described Gate 1). No tracked file was edited. No build was
run. This report is the only file written (it is new and untracked). The
checkout is `/Users/wdc/src/AUIS/postscript/` on branch `postscript`
(`fossil status` clean apart from untracked build products).

## 2. What I did

- Read the playbook, the prompt, the design/model sections, the phase 2 and
  3c reports, `printdev.ch`, `printfont.ch`/`.c`, `pdfdev.c`/`psdev.c` (Symbol
  handling), `view.c` defaults, `nullv.c` (`PrintDevDoc`).
- Read 6.3.1's `eq.ch`, `eq.c` (`Access`, `Size`, `NextFormula`, `ReadFILE`),
  `eqv.ch`, `eqv.c`, `draweqv.c` (all 1017 lines), `symbols.c` (all of it),
  `exfont.h`, `eqparse.gra`.
- Read 8.0's `eqview.C:370-421` and `eqparse.gra` (all of the `p_*` rules,
  `ptprint`, `eq::Lex`, `eq::Parse`).
- Baseline probe (scratch HOME, no printer):
  `ANDREWDIR=.../postscript/build SOURCE_DATE_EPOCH=1700000000 HOME=<scratch>
  src/atk/printdev/printtexttest.test <scratch> revival/tests/print-tests/text/skip.ez`
  gives `INFO skip.pdf: 1 page(s), 1 inset(s) not printed`, ALL PASSED. So today
  `eqview` answers no print interface and gets the placeholder.
- Same driver on `build/help/{eq,table,zip,figure,fad}.help`: all 0 insets not
  printed (those help files hold no such insets, so they cannot serve as the
  replacement skip case; see 7).
- Counted includers/subclasses of `eq.ih`/`eqv.ih`: none outside `src/atk/eq/`.

## 3. Layout source: recommendation (c), with (a) and (b) rejected

### 3.1 What the two sources really are

**6.3.1 screen layout (`draweqv.c`, 1017 lines).** A recursive formatter over
the flat formula array. `eqview_FormatGroup` walks one group
(`{ [lpile|cpile|rpile] [x_eqstyle] item... }`), where an item is an atom plus
any number of `sup/sub/above/below` atoms; it positions scripts, spaces
neighbours by Knuth's table (`spacing[][]`, `h_space[][]`), stacks piles, and
sizes extendables (brackets, `over`, `bar`, `root`) from their neighbours.
Everything is in **integer screen pixels stored in the shared `struct
formula`** (`min`, `max`, `pos`, `sup_y`, `sub_y`, `kern`), and every metric
comes from a **window**: `fontdesc_CharSummary(font, eqview_GetDrawable(self),
...)` in `InitFont`, `FormatSimple`, `Extender`, `Extendable`. Brackets and
roots are bitmap pieces of the `ex12` font chosen by height
(`exHeightTable`, `eqstyle_min_paren`, extender strings in `f->string`).

**8.0's `'p'` mode.** Not a layout engine. It is an LALR grammar over the
same token stream that was extended with a second set of rules (`p_prog`,
`p_group`, `p_thing`, `p_scr`, `p_expr`...). Each parse node carries
`width/height/centerl/offx/offy`; every simple symbol is given **height 1000
(one em) and AFM width**, so boxes are one em tall regardless of glyph
(a fraction is `0.8 *` the two sub-boxes; scripts are `0.6 *`). Output is PS
text built by `sprintf` into node format strings, printed by `ptprint`. It
only handles what the grammar accepts: `{ pile over }`, `root group`,
`open group close`, scripts (with `above/below`), spaces. **No `bar`, no
`slash`, no accents (`x above { - }` parses as a script of a group, ok, but
`bar`/`slash` tokens are `Y_BAD`/`Y_BINOP` shapes the grammar does not
expect), no pile of more than the `over` form beyond `p_pile`**, and a parse
failure silently prints nothing (the `eq::Parse` guard is `if (!Parse(...))`
and falls through with no output). 8.0 also leans on `print::GetPSFontAFM`,
`print::EncodeISO8859`, `print::EncodeAdobeSymbol`, which do not exist in
our tree (our equivalent is `printfont`).

### 3.2 Options

**(a) Port 8.0's grammar `'p'` mode.**
- Size: the grammar grows 449 to 983 lines. Every action emitting a PS string
  must be rewritten as a node that later makes `printdev` calls (the
  `sprintf`/`gsave`/`scale` strings cannot be reused), plus `Lex` width
  lookup rewritten for `printfont`, plus a `bison` regeneration of
  `eqparse.c` (`Parser(eqparse,-d)`; `eq.do` links `libcparser.a`). I
  estimate 500 to 600 lines of new grammar action code plus 120 lines of
  lex/measure support.
- Fidelity: wrong by construction against the screen (one-em boxes, 0.6
  script factor against the screen's 12/10/8, no baseline-relative glyph
  heights, parens and root drawn by scaling Symbol glyphs non-uniformly,
  which thickens strokes). A structure the grammar rejects prints nothing.
- Drift: complete. It is a second, independent layout.
- It also depends on a parser that must accept every token sequence the
  editor can produce, and the editor produces arbitrary ones.

**(b) Reuse `draweqv.c`'s layout with AFM metrics.**
- The tables (`spacing`, `h_space`, `v_thin_space`, `v_thick_space`,
  `enscript`, `enpile`, `fonts[][]` sizes) are reusable as they stand.
- But the formatter itself is welded to a window and to bitmap fonts:
  `InitFont`, `FormatSimple`, `Extender`, `Extendable` (about 350 of the 1017
  lines) call `fontdesc_CharSummary` on `GetDrawable`, which for an
  unattached view crashes in colour-allocation code (the lazy-linking
  hazard); the extender logic picks bitmap glyph steps that mean nothing for
  vector brackets. Making those four routines metric-agnostic means
  indirecting every metric through a table and rewriting the extendable
  code anyway.
- Worse, `Format` writes its results into the **live `struct formula`
  array** of the dataobject (`min/max/pos/sup_y/sub_y/kern`, and `malloc`s
  `f->string` on every call, an existing leak). Printing from a running `ez`
  hands `txtvps` the same on-screen view, so a print-time Format would
  clobber the geometry the caret (`eqview_Box`) and mouse (`eqview_Find`)
  use until the next redraw. The fix is to format into a private copy,
  which is again a rewrite of the format code's data access.
- Size: touching 350 lines of `draweqv.c`, regression-testing the screen
  path I cannot run (no GUI), and a risk to on-screen eq for the benefit of
  print. Wrong risk profile.

**(c) Something else (recommended): a new print layout module,
`src/atk/eq/eqprint.c`, that mirrors the screen formatter's structure and
shares its tables, but runs on its own box tree with AFM metrics in points.**
- It walks the flat array through `eq_Access`/`eq_Size` (read-only),
  builds a private tree (group, atom, script list) with a recursive-descent
  that follows `FormatGroup` rule for rule (same group grammar, same script
  attachment, same pile/axis rules, same Knuth spacing via the very same
  `spacing[][]`/`h_space[][]` arrays, same style transitions via
  `enscript[]`/`enpile[]`, same sizes read from `fonts[][].fontsize`),
  measures each box in points (doubles), and draws with `printdev` calls.
- Never touches `struct formula`'s geometry fields, `GetDrawable`,
  `fontdesc`, `eqview_Format`, any `GetLogical*`. Headless by construction.
- Brackets, radical, vinculum, fraction rule, over/under bars are vector
  paths (they scale cleanly, unlike bitmap extenders), with the fixed-size
  Symbol glyph for the small case.
- Size estimate: **650 to 800 lines** of new C (about 100 lines of
  tables: glyph map, per-class heights; 200 measure; 250 draw; 100
  fallback, entry points, top-level page). `draweqv.c` is unchanged apart
  from a comment pointing at the print module (optional).
- No grammar, no bison, no screen-path risk.

**Recommendation: (c).** It is (b)'s idea (screen rules, AFM metrics) done on
a private structure instead of by retrofitting the window-bound formatter,
and it is about the size of (a) with none of (a)'s coverage holes.

### 3.3 Keeping screen and print from drifting

1. **Shared numeric tables, not copies.** `eqprint.c` declares `extern`
   `spacing`, `h_space`, `v_thin_space`, `v_thick_space`, `enscript`,
   `enpile`, `fonts` (all already non-static globals of `draweqv.c`, same
   `eqv.do`). A change to a table moves both paths. Font point sizes come from
   `fonts[][].fontsize`, so 12/12/10/8 follows the screen.
2. **Same structure, named alike.** Each print routine carries a one-line
   comment naming its screen counterpart (`FormatGroup`, `FormatSimple`,
   `FormatExtendable`) and `draweqv.c` gets a matching comment at those
   three routines. Cheap tripwire for the next editor.
3. **Pixels become points 1:1 at the 12 pt base** (the screen `Andy` font is
   12 px for 12 pt), scaled by `size/12` per style, so a table value of 3
   means 3 pt at 12 pt in both.
4. **A text-form layout dump** (see section 8): `printtexttest -eq` prints
   each equation's measured box and glyph positions; those numbers are
   committed with the fixtures so a rules change shows as a diff.
5. **Optional visual check:** an `xwd` capture of the same equation on screen
   if wdc offers one, compared by eye side by side, as the prompt says.

Honest limit: the screen metrics come from bitmap fonts the headless
environment cannot query, so exact pixel equality is not a goal. The goal is
the same structure, spacing and relative positions.

## 4. Constructs `eq` supports, and how each is drawn

From `symbols.c` and `draweqv.c`. Unit "em" is the current style's font size
(D/T 12 pt, S 10 pt, SS 8 pt).

| Construct (tokens) | Meaning in the data model | How it is drawn |
|---|---|---|
| `{ ... }` `{ord` `{op` `{bin` `{rel` `{open` `{close` `{punct` `{inner` | a group; the suffix sets the spacing genre of the group as a unit | recursive box; hlist: children left to right, gap = Knuth `h_space` for the (left genre, right genre) pair at the group's style |
| `lpile` `cpile` `rpile` | pile: children stacked, left/centre/right aligned; shifts the style down one step (`enpile`) | rows stacked, row gap `v_thick_space` (or `v_thin_space` next to an extendable), aligned by alignment; the pile is centred on the math axis (the screen's `group_axis_y - pile_axis_y`) |
| `d_eqstyle` `t_eqstyle` `s_eqstyle` `ss_eqstyle` | style of the group | picks size 12/12/10/8 and spacing column |
| `sup` `sub` | script atom attached to the previous atom | script box in `enscript` style: sup raised, sub lowered, placed after the base's right edge plus 1 pt; both stack when both present |
| `above` `below` | script centred over or under the base | centred over/under the base with `v_thin_space` clearance; for a big operator this is the limits position |
| `over` inside a `cpile` | fraction | horizontal rule at the axis, width = widest of numerator and denominator, each centred above/below with clearance, rule 0.04 em thick |
| `bar` | overbar/underbar | rule across the base's width (used as `above bar`) |
| `root` | radical | vector radical (short tick, down stroke, long up stroke) plus vinculum over the radicand; height from the radicand; drawn with path calls, no glyph |
| `( ) [ ] lbrace rbrace langle rangle slash` | growing brackets | content up to about 1.15 em: the Symbol glyph at the style size; taller: vector path sized to the content (arcs by `CurveTo` for parentheses, three strokes for square, curves for braces, two strokes for angles, one stroke for slash) |
| `thin med thick cthin cmed cthick` | spaces | advance only (`h_space[...][style]`) |
| ITALIC simple `a..z A..Z` | variables | Times-Italic |
| ROMAN simple `0..9 ! , .` and `log lim sin cos tan sinh cosh tanh` | numbers, function names | Times-Roman |
| BOLD simple (`bold-a`) | bold letter | Times-Bold |
| SYMBOL (Greek, `all exists st dot`) and SYMBOLA (`<> approx and or`) | Greek and logic | Symbol font, one byte each (table below) |
| SYM `+ - * / < = > <= >= +- -+ ->  <- up down inf ' int cint sum product union_op inter_op or_op and_op zilch` | operators, relations, arrows, big operators | Symbol font; big operators at 1.4 em, with limits (see above/below) or corner scripts; `zilch` prints nothing (zero width, as on screen) |

**Not drawn exactly like the screen, and the fallback.**
- `cint` (circular integral): Symbol has no glyph. Draw the integral glyph
  plus a small stroked ellipse across the middle. Readable, never blank.
- `-+` (minus or plus): Symbol has no glyph. Draw minus with a plus
  directly above, scaled 0.8. Readable.
- Style markers with no string (`--`, `bold-`, `roman-`): zero-width, as on
  screen.
- Malformed data (unbalanced braces, a script with nothing after it, a NULL
  symbol, an `Access` past the end): the layout returns a **text fallback
  box**, the token names joined by spaces in one Times-Roman line (for
  example `x sup 2`), with the same width/height accounting. Never a crash
  and never a silent gap. An empty equation (fewer than two formulas) gives
  size 0 x 0, which `txtvps` treats as an empty word.
- Nothing from the construct list is deferred. The one thing intentionally
  not replicated is the screen's discrete bitmap bracket sizes: print
  brackets scale continuously.

## 5. Fonts, sizes, Symbol glyph choice

- **Fonts**, via `printfont_LookupByName`: `Times-Roman` (numbers, function
  names, punctuation), `Times-Italic` (variables), `Times-Bold` (bold
  letters, 8.0 omitted it), `Symbol` (Greek, operators, brackets). Set with
  `printdev_SetFont(d, f, size)`; widths from `printfont_StringWidth`.
  Symbol is written with raw Symbol codes and no `/WinAnsiEncoding`
  (`printfont.symbolic`, `pdfdev.c:417`), exactly what the table below
  produces.
- **Sizes:** the surrounding text's size is **not available** to a view: the
  caller's rectangle carries only a size, and `DesiredPrintSize(w, h, pass,
  ...)` carries no font. Proposal: **12 pt for D and T, 10 pt for S, 8 pt for
  SS**, the same as the screen's `fonts[][]`. That matches 8.0's 12 pt and
  the on-screen equation exactly. Follow-up outside this task: a per-eq
  print option for size, if wdc wants it.
- **Symbol glyph choice:** a static table keyed by `(symbol->what, string[0])`
  to `{font, bytes}`; the strings are the screen font's character codes, so
  they must be translated, not passed through. From `symbols.c` and the
  Symbol AFM (all codes checked against `Symbol.afm`):

  | Symbol token | Symbol code | AFM name |
  |---|---|---|
  | Greek `alpha`..`omega` | same letter (`a`=alpha, `q`=theta, `x`=xi, `w`=omega, ...) | alpha, theta... |
  | `vartheta` | `J` (74) | theta1 |
  | `varsigma` | `V` (86) | sigma1 |
  | `phi` / `varphi` | `j` / `f` as in `symbols.c` (106/102): **needs a visual check**, see 9 | phi1 / phi |
  | `varomega` | `v` (118) | omega1 |
  | `sum` `product` `int` | 0xE5, 0xD5, 0xF2 | summation, product, integral |
  | `union_op` `inter_op` | 0xC8, 0xC7 | union, intersection |
  | `or_op` `and_op` | 0xDA, 0xD9 (8.0 printed the words "or"/"and") | logicalor, logicaland |
  | `inf` | 0xA5 | infinity |
  | `+-` | 0xB1 | plusminus |
  | `*` | 0xB4 | multiply |
  | `<= >= <>` `approx` | 0xA3, 0xB3, 0xB9, 0xBB | lessequal, greaterequal, notequal, approxequal |
  | `-> <- up down` | 0xAE, 0xAC, 0xAD, 0xAF | arrowright... |
  | `and` `or` (SYMBOLA) | 0xD9, 0xDA | |
  | `all` `exists` `st` | 0x22, 0x24, 0x27 | universal, existential, suchthat |
  | `'` (prime) | 0xA2 | minute |
  | `dot` | 0xD7 | dotmath |
  | `+ - = < > /` | 0x2B, 0x2D, 0x3D, 0x3C, 0x3E, 0x2F | same |
  | `zilch` | nothing | |

- **Glyph heights.** `printfont` exposes only advance widths and font-wide
  ascent/descent, not per-glyph bounding boxes. Adding a method would change
  `printfont.ch`, whose users include the statically linked `text` (txtvps),
  forcing runapp relinks and a broader rebuild. I recommend **not** changing
  `printfont`: `eqprint.c` carries a small table of height classes taken
  from the AFMs (Times: cap/digit 0.662/0.676, x-height 0.450, ascender
  0.683, descender 0.217; per-glyph box for the 35 or so Symbol glyphs used,
  hard-coded from `Symbol.afm`'s `B` fields). The cost is a little less
  exact vertical fit than real per-glyph boxes.

## 6. Headless safety of `DesiredPrintSize`

- `eqview__DesiredPrintSize` calls only `eq_Size`/`eq_Access` on
  `Eq(self)` (the dataobject pointer set by `SetDataObject`, available the
  moment the view is created for the dictionary), `printfont_LookupByName`
  (reads `$ANDREWDIR/lib/afm/*.afm` with `fopen`, as `pdfdev` already does
  without a display) and `printfont_StringWidth`.
- It never calls `eqview_GetDrawable`, `GetLogical*`, `fontdesc_*`,
  `eqview_Format`, `eqview_DesiredSize`, or anything that reaches
  `graphic`/`im`. The only entry point that did (`eqview__DesiredSize`, which
  calls `eqview_Format`) is not on the print path because
  `eqview__DesiredPrintSize` overrides the `view__DesiredPrintSize` default
  that would have called it. `txtvps` asks only
  `GetDevPrintInterface` then `DesiredPrintSize`/`GetPrintOrigin`/
  `PrintDevRect` on a view that answered `"generic"` (phase 3c section 4.2).
- No write to the dataobject: the layout is a private tree freed before
  return, so print cannot disturb a live on-screen equation.
- A NULL dataobject (view created but never given data) returns 0 x 0.
- Evidence to produce at Gate 2: the driver gets an `-eq` mode that loads a
  `.ez`, finds the first `eqview`, calls `DesiredPrintSize` and
  `GetPrintOrigin` with no `im` ever created, and prints them; run under the
  scratch `HOME`. (The existing driver already runs `-rect` the same way and
  `nullview` headless, so the shape is proven.) I did not write a probe at
  Gate 1 because there is no `eq` print code yet to probe; the baseline
  above shows the placeholder path is what runs today.

## 7. `.ch` changes and rebuild consequences

- **`src/atk/eq/eqv.ch`: overrides only.** Add five existing `view`
  methods to `overrides:`: `GetDevPrintInterface`, `DesiredPrintSize`,
  `GetPrintOrigin`, `PrintDevRect`, `PrintDevDoc`. No new methods,
  classprocedures or data fields. `eq.ch` is not changed.
- **Includers/subclasses:** `grep` over `src/` finds none outside
  `src/atk/eq/` (`eq.ih`: `eqparse.c`, `eqvcmds.c`; `eqv.ih`: its own
  files). No subclass of `eqview`.
- **Static or dynamic:** the Imakefile builds `eq.do`/`eqv.do` with
  `DynamicMultiObject`, `src/atk/apps/Imakefile` has no `eq` in `ATKLIBS`,
  and `build/dlib/atk/` holds `eq.do` and `eqv.do`. So `eq`/`eqv` are
  dynamic. **I could not confirm with `nm -g build/bin/runapp`: the
  permission system refused that command**, and per the rules I did not
  retry it another way. wdc can run `nm -g build/bin/runapp | grep -ci
  eqview` (expect 0).
- **Rebuild:** `rm` the stale `.o` files (`eqv.o draweqv.o eqvcmds.o` plus
  `eqv.eh eqv.ih`), `cd src/atk/eq && make dependInstall`. The Imakefile
  gains `eqprint.o` in the `eqv.do` object list, so run `make Makefile`
  there (imake) first. **No full `make Clean; make World` is needed**, and
  **no `runapp` relink** is needed for the library change. Nothing else
  includes `eqv.ih`.
- **Not changed:** `printfont.ch`, `printdev.ch`, `view.ch`, `eq.ch`,
  `eqparse.gra`. So no bison step.
- **Class loading:** `eqprint.c` includes `printdev.ih`, `printfont.ih`,
  `print.ih` (for `print_NewPage` in `PrintDevDoc`). These resolve through
  the class system like `rasterview`'s; since `.do` builds use `-undefined
  dynamic_lookup`, a missing symbol would show only at run time, so the
  tests must exercise every entry point (they do).

## 8. Fixtures and checks

**Fixtures** (`revival/tests/print-tests/text/`):
- `eq-inline.ez`: a paragraph with `x sup 2` inline in the middle of a
  sentence, followed by a second sentence, to test baseline and line
  containment.
- `eq-all.ez`: one inset per construct from section 4, in separate
  paragraphs: sup, sub, sup+sub, fraction, nested fraction (fraction in
  a fraction), root, tall parentheses around a fraction, square bracket,
  brace, angle, slash, sum with `above`/`below` limits, int with limits,
  product, `lim` with `below`, overbar (`above { - }` and `above bar`), `lpile`,
  `cpile`, `rpile`, spaces, Greek letters, relations and arrows, `dot`,
  prime, bold letter, `cint`, `-+`. Data is taken from real equations
  (`circpi.help`, `revival/testing.ez`) where it exists.
- `eq-bottom.ez`: filler text so that an equation (a tall fraction) falls
  at the page bottom: checks it moves to the next page or fits above the
  bottom margin and is never cut.
- `eq-doc.ez`: a file whose top-level object is an `eq`
  (`\begindata{eq,..}` only), for `PrintDevDoc` (Gate 3).
- **`skip.ez`:** replace its eq with a `zip` inset (its datastream copied
  from `revival/testing.ez`), which stays unprintable until `zip`'s own
  turn in the phase 4 order (after eq). Placeholder name check changes
  from `eq` to `zip`. **`inset-mixed.ez`** has the same eq placeholder in
  its text and its checks assert it (`check-text.py:378`); it gets the
  same swap so that file keeps one placeholder.
  (Probing `table.help`, `zip.help`, `figure.help`, `fad.help` found no
  placeholders: those help files contain no such insets.)

**Checks** (`check-text.py`, `run-printtexttest`):
- Ghostscript accepts every new PDF and PS (stderr empty, exit 0).
- The driver's `inset(s) not printed` is `0` for all four eq fixtures.
- Text oracle: add `eq-inline`, `eq-all`, `eq-bottom` to `INNER` with the
  glyph strings an equation emits (the expected-text file holds only
  document characters), compared by squeezed text as today. For Symbol
  glyphs, expect the raw code bytes in the PS and PDF text (extracted by
  Ghostscript's `txtwrite`; I will check what it emits for Symbol and fall
  back to reading the `Tj` operands from the decompressed content stream,
  as the existing helpers do for images).
- Geometry from the content stream: the first glyph `x` of `eq-inline`
  sits at the text line's baseline (within 0.6 pt, existing `near` helper
  tolerance); the eq's box lies within the line band; sup is above and sub
  below the base; the fraction's rule is between numerator and denominator
  (y order) and as wide as the wider one; the root's rule lies above its
  radicand's top; parentheses around a fraction are taller than the
  fraction; `eq-bottom` glyphs lie above y = 36 and the page count agrees
  between PDF and PS.
- Reproducibility: `SOURCE_DATE_EPOCH` already exported in
  `run-printtexttest`; add a second run of `eq-all` and compare byte for
  byte (or compare checksums of the two PDFs).
- `build/help/eq.help` stays in the runner and must still pass (it holds
  no eq inset today; it is a regression canary only).
- Earlier checks stay green: no change to any other stem apart from
  `skip` and `inset-mixed`.
- **Renders for wdc (Gate 2):** `gs -sDEVICE=png16m -r100` of each new
  fixture, plus a `-r300` crop of the equations of `eq-all`, written under
  the scratch outdir. No GUI driven by me; a side-by-side with an `xwd`
  screen capture only if wdc supplies one.
- **Driver:** `printtexttest.c` gets an `-eq` mode (headless size/origin
  report, section 6) and, for `eq-doc.ez` at Gate 3, must pick the top-level
  view by data class instead of assuming a text document (its current
  `PrintDevDoc` path is `textview`; I have not yet checked how it opens a
  non-text file and will at Gate 3).
- **GUI script:** `ez-print-text-gui-test`: keep `-d`, the scratch HOME and
  the earlier fixes; its line 62 (`skip.ez ... one equation inset`)
  becomes a `zip` inset; add `eq-inline` and `eq-all` to `DOCS` and its
  grep patterns; update the messages.

**Top-level eq document (Gate 3).** `eqview__PrintDevDoc`: one page via
`print_NewPage(print_UsualPageNumbering)`, 36 pt margins (0 below 144 pt as
`nullview`), `Save`, `ClipRect` to the margin box, `Translate` to the
top-left so the box's top edge sits at the top margin, `PrintDevRect`,
`Restore`. No pages if the equation is empty. An equation wider than the
area is scaled down to fit (top level only; inline, `txtvps` already cuts
at the margin without scaling).

## 9. Files I expect to touch

New:
- `src/atk/eq/eqprint.c` (the print layout and the five view methods).
- `revival/tests/print-tests/text/eq-inline.ez`, `eq-all.ez`,
  `eq-bottom.ez`, `eq-doc.ez`.
- `revival/doc/claude-history/print-phase4-eq-session.diff` (Gate 3).

Edited:
- `src/atk/eq/eqv.ch` (overrides).
- `src/atk/eq/Imakefile` (add `eqprint.o` to the `eqv.do` list).
- `src/atk/eq/draweqv.c` (comments only, pointing at the print module;
  optional).
- `src/atk/printdev/printtexttest.c` (`-eq` mode; top-level view choice).
- `revival/tests/print-tests/run-printtexttest` (new stems, a second run
  for reproducibility).
- `revival/tests/print-tests/check-text.py` (INNER, new stems, `skip` and
  `inset-mixed` expectations, geometry checks).
- `revival/tests/print-tests/text/skip.ez`, `inset-mixed.ez` (eq to zip).
- `revival/tests/print-tests/ez-print-text-gui-test`.

Not touched: `eq.ch`, `eqparse.gra`, `printfont.ch`, `printdev.ch`,
`view.ch`, `txtvps.c`, anything in `trunk/`.

wdc steps expected: none at Gate 2 beyond reading the PNGs (no `runapp`
relink: `eq` is dynamic); GUI script at Gate 3 from native Terminal.app.

## 10. Open questions for wdc

1. **Approve (c)** (new `eqprint.c`, shared tables, private box tree), over
   porting 8.0's grammar (a) or retrofitting the screen formatter (b)?
2. **Sizes:** 12 pt for D/T, 10 for S, 8 for SS (the screen's table),
   independent of surrounding text size, since the view cannot see it?
   (8.0 scripts at 0.6; I would follow the screen.)
3. **`or_op`/`and_op`:** big logical-or/and glyphs (8.0 used the words
   "or"/"and"). OK?
4. **Greek `phi`/`varphi`:** `symbols.c` maps `phi` to `j` and `varphi` to
   `f` for the Andy symbol font, while Adobe Symbol's `f` is phi and `j` is
   phi1 (their names are the reverse of what a reader might expect). I
   will use the codes as written and look at the render; if the glyphs read
   swapped against the screen, say so and I will swap.
5. **`cint` and `-+`** drawn from parts (no Symbol glyph): acceptable?
6. **Replacement skip inset:** `zip`, as it is last in the phase 4 order
   after eq. Fine, or prefer `table`/`fad`/other?
7. **Top-level equation wider than the page:** scale down to fit (my
   proposal) or clip?
8. I could not run `nm` (refused). Please confirm `eq` is not in `runapp`
   (`nm -g build/bin/runapp | grep -ci eqview`, expect 0), or tell me the
   permission rule that allows it.

---

# Gate 2 (inline equations): implemented, built, tested

## G2.1 Status

Stopped at **Gate 2**. wdc approved Gate 1 with all eight answers as
proposed (layout (c); fixed sizes 12/12/10/8; big logical-or/and glyphs;
`symbols.c` codes as written for `phi`/`varphi`, report if reversed; parts
fallbacks for `cint` and `-+`; `zip` as the replacement skip inset;
over-wide top-level equation scales down at Gate 3; `eq` confirmed dynamic).
Scope items 1 to 3 are done. Item 4 (top-level `PrintDevDoc`) is Gate 3.

## G2.2 What I did

1. Wrote `src/atk/eq/eqprint.c` (about 800 lines, ANSI C): AFM glyph
   extents loaded at first use from `$ANDREWDIR/lib/afm` (or
   `PRINTFONT_AFMDIR`); a box tree per equation with a display list
   (text, line, bracket, radical, ellipse); `LayoutGroup`/`LayoutItem`/
   `ApplyScripts`/`ResolveExt` mirror `eqview_FormatGroup`/`FormatSimple`/
   `FormatExtendable`; the four view methods `GetDevPrintInterface`,
   `DesiredPrintSize`, `GetPrintOrigin`, `PrintDevRect`.
2. `eqv.ch`: four `overrides:` lines. `Imakefile`: `eqprint.o` in the
   `eqv.do` list.
3. Build: `rm eqv.o draweqv.o eqvcmds.o eqv.eh eqv.ih`, `make Makefile`,
   `make dependInstall` in `src/atk/eq` (log:
   `/Users/wdc/src/AUIS/postscript/dependInstall.log`, rc 0). Only
   compiler messages for the new file are the usual `class_Lookup`
   non-prototype deprecation notes seen across the tree, and makedepend
   not finding system headers. No relink of `runapp`.
4. Fixtures `eq-inline.ez`, `eq-all.ez`, `eq-bottom.ez`; `skip.ez` and
   `inset-mixed.ez` now carry a `zip` inset; checks in `check-text.py`;
   runner and GUI script updated.
5. Full run: `sh revival/tests/print-tests/run-printtexttest
   <scratch>/full` gives **980 PASS, 0 FAIL, rc 0** (the earlier checks all
   still pass; `skip` and `inset-mixed` now see a `zip` placeholder, driver
   `1 inset(s) not printed` each; `eq.help` passes; the sweep documents
   `testing.ez` and `circpi.help`, which contain real equations, now print
   them and stay valid).

## G2.3 Deviations from the Gate 1 design

- **Glyph extents come from the AFM files at run time** (the `B` boxes of
  all four faces, a 50-line loader inside `eqprint.c`) rather than a
  hard-coded table of height classes. Same effect, less data to get wrong;
  no change to `printfont`.
- **No `H_EXTRA` (1 px between all boxes).** The screen needed it because
  its boxes were tight ink boxes; AFM advance widths already include side
  bearings and the extra point loosened digit runs.
- **Brackets:** Symbol glyph up to a cover height of 1.3 em, vector path
  above that (Gate 1 said 1.15 em; 1.3 keeps `( x )` and `( x sup 2 )` as
  glyphs where they fit).
- `over`/`bar` in a pile: the rule is 0.1 em wider than the wider row on
  each side.
- `PrintDevDoc` is not written yet (Gate 3), so `eqv.ch` has four
  overrides now and gains the fifth at Gate 3 (overrides only; another
  `src/atk/eq` rebuild, no relink).

## G2.4 Tests added

`check-text.py` (stems `eq-inline`, `eq-all`, `eq-bottom`, `eq-repeat`),
by reading the decompressed PDF content stream (`eq_parse`):
- driver says 0 insets not printed for PDF and PS;
- no placeholder text;
- each equation's drawn glyph string equals the expected one (20 in
  `eq-all`, Symbol bytes included);
- every glyph origin and stroke lies in the equation's clip box;
- each equation's baseline equals the text baseline of its line (within
  0.6 pt);
- construct geometry: script/sub sizes and sides, fraction rule level and
  width, nested rule shorter than outer, root vinculum clears and spans the
  radicand, grown parentheses taller than the fraction and either side of
  it, sum limits spread, `lim` condition below, overbar above `x`, pile
  alignment for `lpile`/`cpile`/`rpile`;
- `eq-bottom`: two pages, the tall equation whole above the bottom margin;
- the document text outside equations equals the expected text (the
  oracle reads non-equation `Tj` strings, so the eq glyphs cannot disturb
  it);
- `eq-repeat`: a second run into a separate directory gives byte-identical
  `eq-all.pdf` and `eq-all.ps` (`SOURCE_DATE_EPOCH` set).

## G2.5 PNG renders for wdc (all under the scratchpad)

100 dpi pages:
- `/private/tmp/claude-501/-Users-wdc-src-AUIS/375ea01f-e71c-415c-b64b-1631062793a8/scratchpad/png/eq-inline-1.png`
- `/private/tmp/claude-501/-Users-wdc-src-AUIS/375ea01f-e71c-415c-b64b-1631062793a8/scratchpad/png/eq-all-1.png`
- `/private/tmp/claude-501/-Users-wdc-src-AUIS/375ea01f-e71c-415c-b64b-1631062793a8/scratchpad/png/eq-bottom-1.png`
- `/private/tmp/claude-501/-Users-wdc-src-AUIS/375ea01f-e71c-415c-b64b-1631062793a8/scratchpad/png/eq-bottom-2.png`
- `/private/tmp/claude-501/-Users-wdc-src-AUIS/375ea01f-e71c-415c-b64b-1631062793a8/scratchpad/png/circpi-1.png` (real equations from `circpi.help`; also `circpi-2.png`, `circpi-3.png`)

300 dpi:
- `/private/tmp/claude-501/-Users-wdc-src-AUIS/375ea01f-e71c-415c-b64b-1631062793a8/scratchpad/png/eq-all-300.png` (full page)
- `/private/tmp/claude-501/-Users-wdc-src-AUIS/375ea01f-e71c-415c-b64b-1631062793a8/scratchpad/png/eq-all-300-crop-top.png` (scripts through overbar)
- `/private/tmp/claude-501/-Users-wdc-src-AUIS/375ea01f-e71c-415c-b64b-1631062793a8/scratchpad/png/eq-all-300-crop-bottom.png` (piles through the mixed set)

PDFs and PostScript of every run are in
`/private/tmp/claude-501/-Users-wdc-src-AUIS/375ea01f-e71c-415c-b64b-1631062793a8/scratchpad/full/`.

## G2.6 Findings and things to look at

- (Superseded by the review below: wdc confirmed the screen also shows the curly form first for `phi`, so the print matches and the codes stay as written.) **`phi`/`varphi` read backwards against your TeX expectation** in
  Ghostscript's Symbol substitute. With the `symbols.c` codes as written
  (`phi` = `j`, `varphi` = `f`), `phi` draws the curly form and `varphi`
  the straight-barred form (this is the Adobe Symbol naming: code `f` is
  the barred glyph, code `j` the curly one). I left the codes as written,
  as you asked. To match TeX, swap the two codes in `SymbolCode` (in
  practice: map name `phi` to `f` and `varphi` to `j`), a two-line change.
  Check it in Preview, since Preview may substitute a different Symbol.
- Piles at the top level are tall by design (the screen's 10 px row gap in
  display style); with zero leading between lines, a two-row pile line
  sits close to its neighbours. That is the screen's spacing, kept.
- `x sup { dot }` draws the Symbol dot as a small raised dot at the corner,
  which is faint at 12 pt; it is the screen's construct.
- Not yet compared with an on-screen `xwd` capture (none offered).

## G2.7 Files touched (compile status)

New: `src/atk/eq/eqprint.c` (compiles, installed in `eqv.do`);
`revival/tests/print-tests/text/eq-inline.ez`, `eq-all.ez`, `eq-bottom.ez`.
Edited: `src/atk/eq/eqv.ch`, `src/atk/eq/Imakefile` (both built);
`revival/tests/print-tests/run-printtexttest`, `check-text.py`,
`ez-print-text-gui-test`, `text/skip.ez`, `text/inset-mixed.ez`.
Not yet touched (Gate 3): `printtexttest.c`, `draweqv.c` comment,
`eq-doc.ez`.

## G2.8 What wdc must run

Nothing for the build (no `runapp` relink; `eq` is dynamic and already
installed). To see the equations in a live app, optionally run
`revival/tests/print-tests/ez-print-text-gui-test` (setup/run/check) from
native Terminal.app; it now includes `eq-inline` and `eq-all` (expected PDF
count 24). Otherwise just read the PNGs.

---

# Gate 2 review fixes

## R.1 Root cause of the colliding lines

Measured from the content stream and the AFM glyph boxes, the reported box
was **not** smaller than the drawn ink: every equation's ink lay inside the
clip box it was given (that is why the old check passed). The collision came
from two other things:

1. **No leading.** `txtvps.c` (lines 1675-1689) sizes a line holding an
   inset as exactly the inset's box (above = voff, below = height - voff,
   plus the paragraph's line spacing, which is 0). Ordinary text lines get
   slack from the font's nominal ascent (= size) and descent (= size/6),
   which exceed the real glyph extents by 2 to 4 pt. My box was the tight
   ink box, so two-row equations on neighbouring lines had ink 0.2 pt apart
   (lpile over cpile: ink bands 465.2..489.0 and 441.2..465.0), nested
   fraction over root 0.8 pt, `script` against the title line -0.4 pt
   (overlap). `txtvps.c` is not wrong and is untouched.
2. **Boxes were not ink-tight where they should have been.** Every box
   always included its own baseline, so a glyph floating above the baseline
   (the minus used as an accent) was placed 2.3 pt too high (see R.2).

## R.2 Changes (all in `src/atk/eq/eqprint.c`)

- A box's ascent and descent now describe the ink only (new `set` flag on
  `struct ebox`; a box with no ink keeps 0/0); previously every box was
  stretched to include its baseline. This fixes the overbar: `y above { - }`
  put the accent's baseline, not its ink bottom, a gap above `y`, so it sat
  2.3 pt higher than the bar drawn for `x above bar`. Now both clear their
  glyphs by 2.36 pt.
- `FinishBox`: the reported box (`DesiredPrintSize`, `GetPrintOrigin`,
  `PrintDevRect` all share it) is the ink extents widened to the baseline
  plus 0.15 em (1.8 pt) of room above and below. `GetPrintOrigin` and the
  translation in `PrintDevRect` come from the same padded box, so the
  baseline still matches the text's.
- Rebuild: `make dependInstall` in `src/atk/eq` (rc 0), no relink.

## R.3 Checks changed (`check-text.py`)

- The old "glyph origins inside the box" check is now **ink inside the
  box**: each equation's drawn ink (AFM glyph boxes plus stroke ends,
  read from the PDF's own font objects) against the clip rectangle the
  text layout handed it.
- New **line-band check**: the ink band of every text line on the page
  (text words by their glyph boxes, equations by their ink, merged onto the
  line with the same baseline) must be at least 1 pt from the next line's
  band. Run against the pre-fix outputs it fails (`eq-all` closest -0.42
  pt, `eq-bottom` -0.61 pt); on the fixed build it passes (`eq-inline` 4.28
  pt, `eq-all` 1.58 pt, `eq-bottom` 1.39 pt).
- New **overbar check**: the gap between the accent's ink bottom and the top
  of `y`, and between the `x` bar and the top of `x`, are equal within 0.3
  pt. Pre-fix 4.69 vs 2.36 pt (fails); fixed 2.36 vs 2.36 pt.

## R.4 Results

Full `run-printtexttest`: **984 PASS, 0 FAIL, rc 0** (output in
`/private/tmp/claude-501/-Users-wdc-src-AUIS/375ea01f-e71c-415c-b64b-1631062793a8/scratchpad/full2/`).
PNGs re-rendered over the same names in
`/private/tmp/claude-501/-Users-wdc-src-AUIS/375ea01f-e71c-415c-b64b-1631062793a8/scratchpad/png/`:
`eq-inline-1.png`, `eq-all-1.png`, `eq-bottom-1.png`, `eq-bottom-2.png`,
`circpi-1.png` (also -2, -3), `eq-all-300.png`, `eq-all-300-crop-top.png`,
`eq-all-300-crop-bottom.png`.

## R.5 Unchanged by instruction

`symbols.c` codes for `phi`/`varphi` (screen agrees with the print), the
superscript dot, and the pile row gap (both follow the screen).

---

# Gate 3 (top-level eq documents, GUI script, wrap-up)

## G3.1 Status

Stopped at **Gate 3**. Scope item 4 is done. The session diff is
`/Users/wdc/src/AUIS/postscript/print-phase4-eq-session.diff` (tracked changes
plus the new untracked source, fixtures and this report; no build products,
no `__pycache__`).

## G3.2 What changed

- `src/atk/eq/eqv.ch`: fifth override, `PrintDevDoc`. Overrides only, no new
  methods or data. Rebuild: `rm eqv.o draweqv.o eqvcmds.o eqprint.o eqv.eh
  eqv.ih`, `make dependInstall` in `src/atk/eq` (rc 0, log
  `/Users/wdc/src/AUIS/postscript/dependInstall.log`). **No `runapp` relink**
  (eq is dynamic, confirmed by wdc's `nm`), **no full World**.
- `src/atk/eq/eqprint.c`: `eqview__PrintDevDoc`: margins 36 pt (0 on a page
  under 144 pt, as `nullview`), one page through
  `print_NewPage(print_UsualPageNumbering)`, `ClipRect` to the margin box,
  the equation's top edge on the top margin and its left edge on the left
  margin, `Scale` down by `min(areaw/w, areah/h)` when it is larger than the
  box (never clipped, never scaled up), then the same `PrintDevRect` as
  inline. An empty equation starts no page. `DesiredPrintSize` and
  `PrintDevDoc` now share one `EqSize` helper.
- `src/atk/printdev/printtexttest.c`:
  - `PrintOne` now chooses the view from the data object
    (`dataobject_ViewName`) instead of assuming `textview`, and writes an
    empty `.expected` for a non-text document. This is what lets a top-level
    `eq` file print through the real `print_BeginJob` + `view_PrintDevDoc` path.
  - New `-eq outdir file...` mode: reads an equation file, creates an
    `eqview`, checks it answers `"generic"` (and not `"text"`), asks
    `view_DesiredPrintSize` and `view_GetPrintOrigin`, and prints `EQ <stem>:
    size W x H origin X Y`. No `im` and no window exist anywhere in that
    process, so this is the headless proof for section 6 of Gate 1. Built
    with `rm printtexttest.test; make printtexttest.test` in
    `src/atk/printdev`.
- Fixtures `text/eq-doc.ez` (two-line `lpile` with a sum, a fraction and a
  root) and `text/eq-wide.ez` (24 subscripted terms, 639 pt wide against a
  540 pt text area).
- `check-text.py`: `eq_parse` now tracks the full translate and scale of
  `cm`, so scaled output reads correctly; new stems `eq-doc`, `eq-wide`
  (`eq_doc_layout`) and `eq-headless`.
- `run-printtexttest`: the two documents, the `-eq` run, the new stems.
- `ez-print-text-gui-test`: documents 13 (`eq-doc`) and 14 (`eq-wide`),
  expected 28 PDFs, page counts `... 1, 1, 1, 1`. Kept: `-d`, the scratch
  `HOME`, `cp`-only print and preview commands, the earlier fixes.
- Not done: the optional comment in `draweqv.c` pointing at the print
  module (a comment only; skipped to avoid touching the screen path).

## G3.3 How File > Print reaches a top-level eq document

`frame_PrintCmd` (`src/atk/frame/framecmd.c:1617`) calls
`print_ProcessView(frame_GetView(self), print_PRINTAUTO, ...)`;
`print__ProcessView` (`src/atk/support/print.c`) takes the PDF branch for
`PRINTPDF`, `PREVIEWPDF`, `PRINTAUTO` and `PREVIEWAUTO`: unless the
`PrintMethod` preference is `troff`, it calls `ProcessViewPDF`, which does
`print_BeginJob`, `view_PrintDevDoc(v, dev, pagew, pageh)`, `print_PageCount`,
`print_EndJob`. Only when no page was started does it return
`print_NOPAGES`, and then falls back to troff in `auto` mode if `troff` is on
`PATH` (otherwise the frame says "This document cannot be printed as PDF yet.").
For an equation file the frame's view is the `eqview` itself
(`eqview__GetApplicationLayer` returns `self`, no scroll wrapper), so the new
`PrintDevDoc` is what runs, starts a page, and the message is the normal
"Print request submitted". The test driver exercises exactly the
`ProcessViewPDF` sequence (`print_BeginJob`, `view_PrintDevDoc`,
`print_EndJob`) for both backends; I did not drive the real frame (no GUI).

## G3.4 Check results

Full `run-printtexttest`: **1040 PASS, 0 FAIL, rc 0** (output in
`/private/tmp/claude-501/-Users-wdc-src-AUIS/375ea01f-e71c-415c-b64b-1631062793a8/scratchpad/full3/`).
New checks:
- `eq-doc`, `eq-wide`: valid PDF and PS under Ghostscript; one page; one
  equation and no other text; driver reports 1 page and 0 skipped insets for
  PDF and PS; the expected glyph string; ink inside the 36 pt margins
  (`eq-doc` x 36.0..135.3, y 702.5..753.4; `eq-wide` x 36.0..574.5, y
  746.5..753.8); the equation at the top left (left edge 36.0, 2.6 and 2.2
  pt below the top margin); `eq-doc` at full size (12, 10 and 16.8 pt text),
  `eq-wide` scaled by 0.845 (largest text 10.14 pt, right edge 574.5 of 576,
  not clipped).
- `eq-headless`: both files get a size (`eq-doc` 101 x 55, origin 31;
  `eq-wide` 639 x 14, origin 9) with no window, and `eqview` answers
  `"generic"` only.
- Everything from Gates 1 and 2 stays green (`eq-inline`, `eq-all`,
  `eq-bottom`, `eq-repeat`, `skip`, `inset-mixed`, `eq.help`, the sweep).

## G3.5 PNG renders (scratchpad)

All under
`/private/tmp/claude-501/-Users-wdc-src-AUIS/375ea01f-e71c-415c-b64b-1631062793a8/scratchpad/png/`:
- 100 dpi: `eq-doc-1.png`, `eq-wide-1.png` (new); `eq-inline-1.png`,
  `eq-all-1.png`, `eq-bottom-1.png`, `eq-bottom-2.png` (re-rendered).
- 300 dpi: `eq-doc-300.png`, `eq-doc-300-crop.png` (new).

## G3.6 What wdc must run

Nothing to rebuild or relink. Optional live check from native
Terminal.app (not an IDE terminal):

    cd /Users/wdc/src/AUIS/postscript
    revival/tests/print-tests/ez-print-text-gui-test setup
    revival/tests/print-tests/ez-print-text-gui-test run
    revival/tests/print-tests/ez-print-text-gui-test check

For documents 13 (`eq-doc`) and 14 (`eq-wide`), choose File > Print and then
Preview in the equation window: the messages must be "Print request
submitted." and "Preview window should appear soon." (not "cannot be
printed as PDF yet"); `check` expects 28 PDFs, page counts 2, 4, 1, 6, 4, 4,
5, 1, 1, 8, 1, 1, 1, 1 and empty Ghostscript stderr. Nothing goes to a
printer.

## G3.7 Open points

- The real frame path was not driven (no GUI); the GUI script is how to
  confirm it.
- `phi`/`varphi`, the superscript dot and the pile row gap are as the
  screen has them (wdc's review).

## Review change (orchestrator, after Gate 3)

At wdc's request the margins of a top-level eq document changed from 36 pt
to 72 pt (0 on a page under 288 pt), matching the text layout's margins, so
an equation printed on its own sits where the same equation would in a text
document. `check-text.py`'s margin and placement checks follow (72..540 x,
top margin 720). The 36 pt figures above describe the Gate 3 build. With
72 pt: `eq-doc` ink x 72.0..171.3, y 666.5..717.4; `eq-wide` scaled to a
largest size of 8.79 pt, right edge 538.7. Full `run-printtexttest` green;
wdc's GUI run (28 PDFs, page counts as expected) passed before the change.
