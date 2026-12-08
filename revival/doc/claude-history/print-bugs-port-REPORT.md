# Print bugs port: report

Diff: `/Users/wdc/src/AUIS/trunk/print-bugs-port-session.diff`. Nothing committed.

## Inventory

| Bug | File | Category |
|---|---|---|
| NodeWidth/NodeHeight never handled (Unrecognized Attribute) | atk/apt/tree/treev.c | trunk, ported |
| Print_Left_Scale divides by ScaleTick (0 on empty chart); missing last tick; screen path reads uninitialised `value` when ScaleTick is 0 | atk/chart/chartobj.c | trunk, ported (print and screen) |
| chartpie zero-sum: NaN slice angles/percent; `height` uninitialised; PrintSlice args `current_degree, current_degree += degrees` unordered side effects | atk/chart/chartpie.c | trunk, ported |
| chartdot/chartlin PrintChart ignores negative-value offsets | atk/chart/chartdot.c, chartlin.c | trunk code, NOT ported (see below) |
| chartpie SetFont/SetTransferMode with no window crashes | chartpie.c | print-only (headless) |
| ezprint `-F` falls through into `-c` (missing break) | atk/ezprint/ezprinta.c | trunk, ported |
| ezprint `sprintf(buff[128], "-n%s")` unbounded | ezprinta.c | trunk, ported |
| ezprint NULL deref when `class_NewObject` fails (hlptext.help, rawtext.help, srctext.help segfault under `ezprint -t`) | ezprinta.c | trunk, ported |
| `ezprintapp__Run` without return type (hard error under -Werror=implicit-int) | ezprinta.c | trunk, ported |
| execlp sentinel `0` (variadic ABI) and `exit(0)` from forked child | atk/support/print.c | trunk, ported |
| rgb.txt only searched under $XBASEDIR (every named colour black on XQuartz) | print.c print_LookUpColor | trunk, ported |
| `wait(0)` loop steals other children's statuses; format strings from user commands; fixed buffers (PrintCommand, tname, fbuf, pbuf, dname/normalize); predictable /tmp names (TOCTOU); SetPrinterType fscanf/strcat/leak; `;rm` only for default commands | print.c | trunk, NOT ported (see below) |
| null template: scanf/printf `%d` with long (LP64), `AddDot` int, FinalizeObject/ObservedChanged signatures, live `DEBUG` printf with mismatched formats, ComputeArea trusts a NULL IM | atk/createinset/null/* | trunk (unbuilt template), ported |
| hlptext.do missing from srctext DOBJS | atk/srctext/Imakefile | already on trunk (line 46) |
| calc operand_1 overflow, Operator overlapping sprintf, zip Draw_Symbol, lset, ErrorMsg, K&R | | already on trunk |
| uninitialised `struct atom *type` before dataobject_Get | figv.c, table/print.c, zipoimbd.c, ziposym.c | print-only (the dataobject_Get code is new; trunk files have none) |
| figure text width, DesiredPrintSize rounding, table row heights/BORDER, skipped counts, zip arrow/symbol set names | figotext, figv, table/print.c, zip | print-only |
| SlurpWord recursion, hidden last word, signed char index, 1/10 pt widths, MagicFootnoteStyle NULL | txtvps.c | print-only (8.0 code, never in 6.3.1) |
| stale .o after overrides change, `.ez` newline rule | | process lessons, not bugs |
| eq Format writes into live formula array / leaks f->string | atk/eq/draweqv.c | in trunk code, but the report only describes it and did not fix it; not ported |

## Not ported, and why

- chartdot/chartlin: the branch fix uses the chart shadows (ItemX/ItemY) laid out by `Layout_Chart`, a refactor of FullUpdate plus a headless layout. Trunk's old PrintObject path never runs Generate_Shadows/Set_Shadows, so the shadows are empty there; the fix cannot be separated from the print layout. Reporting rather than guessing.
- print.c hardening beyond the two small items: ExpandFormat, size-checked shove/insert, mkstemps, SetPrinterType rewrite, RunShell double-fork and the `rm` suffix are one rewrite of ProcessView interleaved with the new PDF job API (ProcessPDF, GetPDFCmd). Porting means a new session on its own; recommended as a separate task. The `wait(0)` loop is left because removing it alone leaves zombies.
- Print-only items in chart (grid lines, Layout_Chart factoring) skipped: the dotted grid is commented out on trunk by design.

## Built

`make dependInstall` clean (rc 0, only pre-existing warnings) in: atk/apt/tree, atk/chart, atk/support. atk/ezprint has no Makefile (not in the build): ezprinta.c was syntax-checked in the scratchpad with the tree flags (clean). atk/createinset/null is likewise unbuilt: null.c, nulla.c, nullv.c compile clean in scratch (nullvt.c, the test driver, has unrelated pre-existing errors; only the AndrewDir prototype and `int main` were added).

## wdc must run

Nothing static changed (print is dynamic: `nm -g runapp` has no print__ symbols; tree, chart are .do). No runapp relink. Optional: `make dependInstall` in atk/ezprint after `make subdirMakefiles`, then `ezprint -t build/help/hlptext.help`.

## Draft revival.md entries

Under "Old bugs never found till now":

**Printing: the missing -F break (December 2026)**
`ezprint`'s option parser handled `-F` (endnotes) with an inner switch and no `break` after it, so every `-F...` fell into the `-c` case and overwrote `PrintContents` with the endnotes argument. Nobody printed with `-F` and `-c` together, so nothing ever looked wrong.

**Printing: ezprint on a class it cannot load (December 2026)**
`ezprint` created the document's data object with `class_NewObject` and used it without checking. `hlptext.help`, `rawtext.help` and `srctext.help` begin with `\begindata{hlptext`, a class that was not installed, so printing them segfaulted. It now says so on stderr and prints the file as text; the view lookup falls back to a text view the same way. The same pass bounded the `-n` argument buffer and gave `ezprintapp__Run` a return type, which the tree's flags require.

**Tree: NodeWidth and NodeHeight (December 2026)**
The tree view declared `NodeWidth` and `NodeHeight` attributes, and its layout code read them, but the attribute setter and getter had no cases for them, so setting either printed "Unrecognized Attribute" and was ignored. Nothing in the tree set them.

**Chart: zero ticks and zero sums (December 2026)**
The printed left scale divided by `ScaleTick`, which is 0 for an empty chart, and stopped one tick short of the screen's last label. On the screen the same scale read an uninitialised `value` when `ScaleTick` was 0. A pie whose values summed to zero divided by zero for its angles and percents, and the print path passed `current_degree` and `current_degree += degrees` as two arguments of one call, whose evaluation order C leaves undefined. Empty and all-zero charts were rare enough that none of it showed.

**Printing: the child that exit(0) flushed (December 2026)**
`print.c` ended its `execlp` argument list with a plain `0` where a pointer is required, which on arm64 is a variadic-argument hazard, and its forked child called `exit(0)` on failure, flushing the parent's copy of stdio buffers. It now passes `(char *) NULL` and calls `_exit(127)`. It also looked for `rgb.txt` only under the X base directory, so on XQuartz every named print colour came out black; it now tries the usual system locations.

Under "Word size issues":

**The null inset template (December 2026)**
The `createinset/null` template read and wrote its dot coordinates with `%d` against `long`, a scanf/printf variant of the LP64 bug, and had never been compiled under the tree's `-Werror` flags (it is not part of the build). Its `ComputeArea` also trusted a NULL interaction manager. All now fixed; the template compiles.

## Draft porting-changelog.md entry

**Print-work bug ports (December 2026)**
- `atk/apt/tree/treev.c`: `treev__SetTreeAttribute` and `treev__TreeAttribute` handle `treev_nodewidth`, `treev_nodeheight`.
- `atk/chart/chartobj.c`: `Print_Left_Scale` guards `ScaleTick > 0`, initialises `value`, last tick loop uses `half_y_increment`; `Draw_Left_Scale` initialises `value`.
- `atk/chart/chartpie.c`: `Show_Pie_Chart` (`height = 12`, ordered `start_degree`, whole-degree rounding, zero-sum guard), `Compute_Pie_Points` zero-sum guard.
- `atk/ezprint/ezprinta.c`: `-F` break; `snprintf` for `-n`; NULL-checked `class_NewObject` for data object and view; `int ezprintapp__Run`.
- `atk/support/print.c`: `print__ProcessView` execlp `(char *) NULL`, `_exit(127)`; `print__LookUpColor` rgb.txt search paths.
- `atk/createinset/null/`: `null.c` (`%ld`, includes), `null.ch` (`AddDot` long), `nulla.c`/`nulla.ch` (format casts, `FinalizeObject` prototype), `nullv.c`/`nullv.ch` (`ObservedChanged` type, `RedrawView` void, `DEBUG` no-op, `ComputeArea` NULL-IM guard), `nullvt.c` (prototype).
