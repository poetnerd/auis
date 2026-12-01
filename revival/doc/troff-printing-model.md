# The troff printing model in AUIS 6.3.1

This is an inventory of how printing works in this tree as it stands: who
starts a print job, what C code turns a view tree into a troff stream, which
troff macros and font maps that stream depends on, and which external
programs it is piped through. It is meant as the baseline for replacing troff
output with direct PostScript generation.

All paths are relative to `src/` unless they start with `build/` or
`revival/`. Line numbers refer to the `postscript` branch as forked from trunk
on 2026-12-01. Every claim cites a file and line; anything that has not been
checked against running code is listed in section 8.

---

## 1. End-to-end pipeline

```
 User action                       print class                         external
 -----------                       -----------                         --------
 ez  File > Print / Preview  --+
 help  Print > Print This File |                                  eqn -T$PRINTERTYPE /tmp/<doc>.n
 typescript File > Print       +--> print_ProcessView(v, mode,  ---> | troff -T$PRINTERTYPE -
 tindex Print/Preview Index    |      dofork, docname, prarg)        | lpr -n          (print)
 readscr (Scribe import)       |        |                            | preview -o <doc> (preview)
 ezprint CLI ------------------+        | writes /tmp/<doc>.n via
 messages Print --> MS_PrintMessage     |   view_Print(v, f, "troff", "PostScript", TRUE)
   --> ~/.MS.ToPrint.* --> exec ezprint |
 sendmessage Preview --> exec ezprint -p|   textview_Print -> texttroff_WriteTroff
                                        |     -> for each embedded inset:
                                        |        view_Print(child, f, "troff", "PostScript", FALSE)
```

### 1.1 Entry point: `print_ProcessView`

`print__ProcessView` (atk/support/print.c:216-420) is the only general
"print this view" routine. In order, it:

1. Calls `SetPrinterType()` (print.c:234, body at 422-511). This works out the
   printer from `LPDEST`, then `PRINTER` (environment, print.c:432-434), then the
   preferences `print.printer` or `print.spooldir` (441-443), then the compiled
   default. It looks for `<spoolpath>/<printer>/.PrinterType` (489-497); if
   that file is missing it falls back to the compiled `print_PRINTERTYPE`.
   Either way it writes the result into the `PRINTERTYPE` environment variable
   (496, 500, 503), which the shell pipeline expands later.
2. Refuses `print_PRINTPOSTSCRIPT` unless the printer type is `psc` or
   `postscript` (print.c:235-237).
3. Picks a unique temp file name `/tmp/<docname>.n`, avoiding any existing
   `.n` or `.dvi` file of the same name (print.c:238-260).
4. Writes the document as troff: `view_Print(v, outf, "troff", "PostScript", 1)`
   (print.c:264). For `print_PRINTPOSTSCRIPT` it writes
   `view_Print(v, outf, "PostScript", "PostScript", 1)` instead (print.c:262).
5. Builds a shell command from the format command plus the print or preview
   command (print.c:266-369):
   - `TroffArgs` (environment) is spliced in after the word `troff ` (267-279).
   - `IndexOnly`, or the private mode `print_INDEXTROFF` (42424, print.c:60),
     adds `troff -z` and appends
     `2>&1 | sort +0f -2 +2n | indexpro [| troff -ms -T$PRINTERTYPE]`
     (print.c:164-169, 281-303).
   - `troffpostprocessor` (environment, set as a side effect by `textrefv_Print`,
     atk/text/textrefv.c:83-86) runs a cross-reference pre-pass:
     `<ezpostprocess> /tmp/x.n "<format cmd with troff -z>"` (print.c:304-317).
   - Preview mode appends `previewcommand` (preference) or the compiled default,
     followed by `;rm "<tmpfile>"` when forking (print.c:328-339).
   - Print mode appends `printcommand`, or `pscprintcommand` for
     `PRINTPOSTSCRIPT`, plus `prarg` and `;rm` (print.c:343-367).
   - `print_PREVIEWPOSTSCRIPT` returns -1 ("unimplemented", print.c:340-342).
   - The final string goes through
     `sprintf(PrintCommand, PrintCommandFormat, dname x5)` (print.c:369), so
     every `%s` in the configured commands becomes the escaped document name.
6. Runs the command:
   - `dofork != 0`: reaps all children (`while (wait(0) > 0);`), vforks, sends
     stdio to `/dev/null`, lowers priority, then runs
     `execlp("/bin/sh","sh","-c",cmd,0)` (print.c:375-393).
   - Otherwise: `popen(cmd,"w")` followed immediately by `pclose()`, then
     `unlink(tmpname)` (print.c:394-418).

Mode constants (atk/support/print.ch:35-38): `print_PREVIEWTROFF 0`,
`print_PRINTTROFF 1`, `print_PREVIEWPOSTSCRIPT 128`, `print_PRINTPOSTSCRIPT 129`.
Callers pass the literal values 0 and 1 (section 7). No caller in the tree
passes 128 or 129.

### 1.2 Where the commands come from

These are the compiled defaults used on this build. `site.h` does not define
`CMU_ENV` or `EXPRES` (config/site.h), so the generic `#else` branch at
print.c:136-158 applies:

| Setting | Compiled default (print.c) | AndrewSetup key (`environ_GetConfiguration`) | Preference (`environ_GetProfile`) |
|---|---|---|---|
| format command | `eqn -T$PRINTERTYPE /tmp/%s.n  \| troff -T$PRINTERTYPE - \|` (139) | `formatcommand` (550) | `formatcommand`, which takes precedence (549) |
| print command | ` lpr -n` (142) | `printcommand` (537) | `printcommand` (348, 529) |
| PS print command | ` lpr` (145) | `pscprintcommand` (555) | `pscprintcommand` (348, 525) |
| preview command | ` preview -o %s` (148) | `previewcommand` (543) | `previewcommand` (330, 518) |
| spool path | `/usr/spool/` (151) | `spoolpath` (561) | `print.spoolpath` (446) |
| printer / spool dir | `lpr` (154) | `printer`, then `spooldir` (567-568) | `print.printer`, then `print.spooldir` (441-443) |
| printer type | `psc` (157) | `printertype` (574) | none; per-printer `.PrinterType` file (492-494) |

- AndrewSetup search order: `/AndrewSetup`, `/etc/AndrewSetup`,
  `/usr/vice/etc/AndrewSetup`, `$DEFAULT_ANDREWDIR/etc/AndrewSetup`,
  `/usr/andrew/etc/AndrewSetup` (overhead/util/lib/config.c:54-66). The
  current `build/etc/AndrewSetup` contains no printing keys.
- `environ_GetProfile` calls `getprofile()` (atk/basics/common/environ.c:145-150).
- The preference documentation shipped with the tree,
  atk/support/printing.pr:41-64, gives the `formatcommand` default as
  `troff  -T$PRINTERTYPE /tmp/%s.n |`, without eqn. That disagrees with the
  compiled default.
- `lpr -n` is the BSD lpd flag for "ditroff intermediate output". The
  PostScript conversion (psdit) was expected to happen in the spooler's `n`
  filter on the print server. AUIS itself never runs psdit, except in the
  contrib `ez2ps` script (section 6).

Environment variables read by the print path:

| Variable | Read at | Purpose |
|---|---|---|
| `LPDEST`, `PRINTER` | print.c:432-434; ezprinta.c:362-365 sets both from `-P`/`-S` | printer name |
| `PRINTERTYPE` | written by print.c:496-503, expanded by the shell | troff `-T` device |
| `TroffArgs` | print.c:267; set by ezprint `-T`/`-n` (ezprinta.c:229-252) | extra troff flags |
| `IndexOnly` | print.c:281, txttroff.c:1493, texttagv.c:48; set by ezprint `-i` and tindex | index-only run |
| `troffpostprocessor` | print.c:232-233 (cleared), 304; set by textrefv.c:83-86 | cross-reference pass |
| `TROFFFONTMAPFILE` | txttroff.c:327 | font map path |
| `ATKTMACGROFFFILE` | txttroff.c:875 | groff macro file |
| `Duplex`, `PrintContents`, `ContentsList`, `InlineMacros`, `Endnotes`, `AutoEnumerate`, `InitialChapNumber` | txttroff.c:951, 1454, 1448, 1460, 1480, 1435-1438, 1532 | document options; each also has a same-named preference |

---

## 2. Core API surface

### 2.1 `view_Print`

Declared at atk/basics/common/view.ch:121:

```c
Print(FILE *file, char *processor, char *finalFormat, boolean topLevel);
```

The base implementation is empty (atk/basics/common/view.c:240-242), so any
view that does not override it prints nothing.

The arguments are strings and are compared with `strcmp`. In practice the
tree uses the following combinations:

| processor | finalFormat | Meaning in practice | Examples |
|---|---|---|---|
| `"troff"` | `"PostScript"` | Normal case. Emit troff. A graphical inset wraps its PostScript in `texttroff_BeginPS`/`EndPS` and prefixes every PS line with `\!`. | print.c:264, txttroff.c:1648, ezprinta.c:394 |
| `"PostScript"` | `"troff"` | "You are inside someone else's PB/PE block." Emit bare PostScript drawing ops, each line prefixed with `\!`, with no BeginPS. | figv.c:2561 (fig calling a nested inset); handled at figv.c:2634, rastvaux.c:1021, imagev.c:1354, psview.c:442, pshbttnv.c:1101 |
| `"PostScript"` | `"PostScript"` | Standalone PostScript with no prefix. A top-level view adds `%!` and `showpage`. | print.c:262; figv.c:2529; chartv.c:636; bushv.c:1123; zipv.c:921 |

`topLevel`: when TRUE, the view is the whole document. Non-text views then
call `texttroff_BeginDoc`/`EndDoc` to get the macro preamble (for example
figv.c:2626-2629, rastvaux.c:1015-1017). `textview_Print` passes it through
as `toplevel` to `texttroff_WriteTroff` (atk/text/textv.c:3090).

The string conventions are not used consistently:

- `textview_Print` only does anything for exactly `troff`/`PostScript`
  (textv.c:3089).
- zipprint compares case-insensitively and accepts `Troff` (zipprint.c:227-247).
  A 1990s note in zipprint.c:79-80 complains about `postscript` versus
  `PostScript`.
- aptv compares with `apts_CompareStrings` (aptv.c:782-789).

### 2.2 `print` package (atk/support/print.ch:40-46, print.c)

| Procedure | Line | Notes |
|---|---|---|
| `ProcessView(view*, int print, int dofork, char *DocumentName, char *prarg) returns int` | print.c:216 | Section 1.1. Returns 0 or -1. |
| `GetPrintCmd(int print) returns char*` | print.c:513-532 | Returns the preference or the compiled command. Used by preview (preview.c:680). |
| `LookUpColor(char *name, double *r,*g,*b) returns boolean` | print.c:641-747 | Accepts `#rgb` hex in 3/6/9/12 digits (591-635), otherwise searches `XBaseDir("/lib/X11/rgb.txt")` linearly (721-731). Results are cached in a hash. Used by texttroff for colour and by six fig object types (section 5.4). |
| `InitializeClass()` | print.c:534-581 | Loads AndrewSetup overrides into static strings. |

The class doc, atk/support/print.doc, describes the package as "still under
development" and documents only `ProcessView`.

### 2.3 `texttroff` package (atk/text/txttroff.ch, txttroff.c, 1978 lines)

| Procedure | Line | Role |
|---|---|---|
| `WriteSomeTroff(view, dataobject, FILE*, int toplevel, ulong flags)` | txttroff.c:1422-1938 | Main text walker. `flags & texttroff_Revert` (txttroff.ch:33) restores the parent's state afterwards. |
| `WriteTroff(view, dataobject, FILE*, toplevel)` | 1940-1943 | Calls `WriteSomeTroff(..., texttroff_Revert)`. |
| `BeginDoc(FILE*)` | 1945-1950 | `OutputInitialTroff(f, TRUE, NULL)` plus `.br`. Gives a standalone non-text view the full macro preamble. |
| `EndDoc(FILE*)` | 1952-1959 | Only decrements `textLevel`. |
| `BeginPS(FILE*, long w, long h)` | 1961-1972 | Emits `'PB w h`, `'if \n(zT \{\`, then `\!    w troffadjust h neg translate`. |
| `EndPS(FILE*, long w, long h)` | 1974-1978 | Emits `\}` and `'PE w h`. |
| `CompileNotes(text)` | 1360 | Collects footnotes into a text object. |

The contract for BeginPS/EndPS (txttroff.ch, comment above the
`BeginPS(FILE *f, long width, long height)` declaration): BeginPS sets up a
PostScript coordinate system in points with the origin at the **lower left**,
and every line between BeginPS and EndPS must start with `\!`. In practice
most insets flip to a top-left origin with `1 -1 scale 0 -h translate`
(figv.c:2643; tmac.psatk:33).

Internal helpers worth knowing (txttroff.c):

- `OutputInitialTroff` (837-1019): emits the preamble (section 5.1).
- `InitializeStyle` (793-821): default style "printdefault". Body font comes
  from the preference `print.bodyfont`, else `bodyfont`, else Andy 12.
  `justified` defaults to TRUE.
- `InitializeFonts` (306-~520) and `ComputeTroffFont` (527-568): map ATK
  font family and face to a troff font name (section 5.2).
- `ChangeFont` (570), `ChangeJustification` (588), `ChangeState` (615-779):
  emit `\f`, `.ad`, `'in`, `'ll`, `\v` (script movement), `.ti`, `.Cb`/`.cB`
  (change bars), `\s`, `.ps`, `'ta`, and colour (628-631, through
  `setcolor` at 272-277).
- `FlushBars` (1023-1046): underline, strikethrough and overbar drawn with
  `\kX ... \kY\h'|\nXu'\l'|\nYu\(ul'`.
- `handlespecialformating` (1226-1358): style names become macros —
  `footnote` → `\**`/`.FS`; `index`/`indexi` → `.ix`;
  `chapter,section,subsection,paragraph` (the default `ContentsList`,
  1113-1116) → `.HE`, `.IC` (table of contents) and `.iw`; also `.[ [ ... .]]`
  for refer.
- `PassThru` style flag (686, 697): text is copied to the troff stream
  verbatim (1682-1698). The standard templates attach it to the `formatnote`
  style (atk/text/tpls/default.tpl:133-138, be2guide.tpl:112-117). This is the
  user-visible "raw troff" escape hatch.
- `tabs_OutputTroff(sv.tabs, ...)`: a call into the tabs class
  (txttroff.c:994, 1654) that emits `'ta`.

### 2.4 aptv print stream (PostScript helper for apt-family views)

atk/apt/apt/aptv.ch:159-187 declares a small direct-PostScript graphics API
on `aptv`:

- `PrintObject(file, processor, finalFormat, topLevel, printer_fn)`
- `OpenPrintStream`, `ClosePrintStream`
- `PrintBox`, `PrintRoundBox`, `PrintLine`, `PrintCircle`, `PrintSlice`,
  `PrintPath`, `PrintString`, `SetPrintFont`, `SetPrintGrayLevel`, and others.

How it works:

- `aptv__PrintObject` (aptv.c:658-678) opens the stream, draws border and
  enclosures, calls the subclass's `printer` callback, and closes the stream.
- `OpenPrintStream` (774-841): under troff, calls `texttroff_BeginDoc` if top
  level, then `BeginPS`, and uses the `\!` prefix. Under PostScript it uses no
  prefix. It always writes `%!PS-Adobe-2.0 EPSF-1.2` plus a prelude of about
  65 lines (aptv.c:700-767), with landscape/portrait handling for an
  8.5x11 page.
- `ClosePrintStream` (843-857): `showpage` when top-level PostScript, `EndPS`
  under troff.

Users: chartobj (chartobj.c:674-686), calcv (calcv.c:446-451), treev
(treev.c:1732-1749), and orgv through treev. bushv and suite subclass aptv but
do not override `Print`.

### 2.5 zipprint (contrib/zip/lib/zipprint.c, 525 lines; zipvr00.c, 753 lines)

zip has its own print class:

- `zipview__Print` (zipv.c:667-698) sets processor, language, level, file and
  dimensions on a `zipprint` object, then calls `zipprint_Print_Pane`.
- `zipprint_Write_Print_Datastream_Header` (zipvr00.c:~190-275) writes the
  PostScript header. For a top-level troff job it first emits
  `texttroff_BeginDoc` plus `.pl 12i\n.rm NP\n.sp -0.5i\n.po 0` (zipvr00.c:207-209),
  which removes the page-header trap. Then `BeginPS` with the `\!` prefix, or
  `%!` for a pure PostScript job (210-219).
- Each of the 14 figure-type classes (`zipo*.c`) implements a `Print_Object`
  method that emits PostScript.
- The `Print` symbol in all 15 `zipo*.ch` files is a macro for
  `self->header.zipobject.print_object` (for example zipoarc.ch:49). It is
  not a `view_Print` override.

### 2.6 Troff macro files (installed to `$ANDREWDIR/lib/tmac`)

Installed by atk/text/Imakefile:143-147. `build/lib/tmac/` currently contains
`PrintFontMap tmac.acc tmac.arf tmac.atk tmac.psatk helpmac.an tmac.m`.

| File | Lines | Role | Loaded by |
|---|---|---|---|
| atk/text/tmac.atk | 444 | Main ATK macro package: page traps, headers and footers, footnotes, table of contents, index, change bars, PB/PE PostScript macros. Section 5.1. | `.so` or inline at txttroff.c:868-871 (preference/AndrewSetup `tmacfile`, default `$ANDREWDIR/lib/tmac/tmac.atk`, 246-251) |
| atk/text/tmac.acc | 145 | Accent strings | txttroff.c:864-866 (`tmacaccentsfile`) |
| atk/text/tmac.psatk | 83 | groff/grops version of PB/PE, using `ps: mdef`, `\Y`, `\!ps: exec` | txttroff.c:872-881, inside `.if "\*(.T"ps"`, so only under groff -Tps (`tmacgrofffile` / `ATKTMACGROFFFILE`) |
| atk/text/tmac.arf | 20 | `.iy`/`.iw` macros for cross-references (texttag/textref) | prepended by the ezpostprocess script (atk/text/ezpostprocess) |
| atk/text/tmac.telmat.* | 482-502 | Telmat site variants: troff, groff, psatk, fullpage, fprod | not installed by default |
| atk/text/PrintFontMap.{eroff,troff,telmat,telmat_groff} | 7-16 | Font-family to troff font table. Section 5.2. | Imakefile:132-147 picks `.eroff` unless `TROFF_FONTS_ENV`, or uses `../../site/PrintFontMap` if present |
| atk/rofftext/tmac.{an,mm} | — | Used by the rofftext *input* filter (roff to ATK), not by printing | — |

`InlineMacros` (environment, AndrewSetup or preference; txttroff.c:1460-1469)
copies the macro files into the troff stream instead of emitting `.so`
(`handlemac`, 826-835).

---

## 3. Every `Print` override

Method: grep for `Print(` in every `.ch` file (59 hits) and for `__Print(` in
every `.c` file (41 files) under `src/`. Hits that are not `view_Print`
overrides were then removed:

- the 15 `zipo*.ch` hits are a macro (section 2.5);
- `atk/ness/type/type.c:1707` is a debug dump to stdout on a non-view class
  (`type`), used only by `chtest.c`;
- `view.c` is the empty base.

That leaves **39 overriding view classes: 29 in ATK core, 10 in contrib, 0 in
atkams.** The "Built?" column means a `.do` exists in `build/dlib/atk` or the
symbol is in runapp (`nm` shows `_textview__Print` and `_matte__Print`
statically linked).

### 3.1 ATK core (29)

| Class | File:lines (body) | Emits | Size | Built? |
|---|---|---|---|---|
| textview | atk/text/textv.c:3080-3091 | Pure troff through `texttroff_WriteTroff`, **only** when processor is `troff` and final format is `PostScript` | 12 lines, plus txttroff.c 1978 | static |
| fnotev | atk/text/fnotev.c:87-183 | troff `\**` + `.FS`/`.FE`, with the footnote text inline or through `WriteSomeTroff`; endnote mode emits only `\**` | 97 | yes |
| bpv (page break) | atk/text/bpv.c:56-59 | `.OC\n.bp` | 4 | yes |
| textrefv | atk/text/textrefv.c:75-87 | `XXX  \"TEXTREF <ref>` placeholder; sets `troffpostprocessor` to run ezpostprocess | 13 | yes |
| texttagv | atk/text/texttagv.c:44-52 | `.iy "TEXTTAG <tag>"`, skipped when `IndexOnly` | 9 | yes |
| matte | atk/supportviews/matte.c:99-103 | Delegates to its child with the same arguments | 5 | static |
| celview | atk/adew/celv.c:202-206 | Delegates to `truechild` | 5 | yes |
| lsetview | atk/adew/lsetv.c:1231-1242 | Delegates to its child, or to both lpair halves in sequence (no side-by-side layout) | 12 | yes |
| pagev | atk/adew/pagev.c:515-539 | Prints every page's view, with `.bp` between them under troff | 25 | yes |
| eqview | atk/eq/eqv.c:318-326 | **eqn** source: `eq_Parse(eq, file, 'e')`, which writes `.EQ delim ## ...` (atk/eq/eqparse.gra:163-165), then `.EQ\ndelim off\n.EN`. Nothing under the other processors. | 9 (+ grammar) | yes |
| spread (table) | atk/table/spread.c:331-337 → atk/table/print.c:342-420 | Pure troff, written by hand rather than through **tbl**: `.ta`, `\D'l'` rules, `.mk`/`.rt`, diversions; child cells through `view_Print(child, ..., 0)` (print.c:282) | 7 + 420 | yes |
| fadview | atk/fad/fadv.c:1234-1243 (+ BeginTroff 1331-1357, PrintVec 1292-1310, EndTroff 1387-1405) | Pure troff `\D'l'` line drawings and text labels; icons are skipped | ~90 | yes |
| figview | atk/figure/figv.c:2580-2660 (+ PrintSplot 2537-2578, 8 `figo*__PrintObject` methods) | PostScript inside PB/PE; nested insets get `view_Print(v, "PostScript", "troff", FALSE)`; also a "Write PostScript" command (2503-2535) | 81 + objects | yes |
| rasterview | atk/raster/cmd/rastvaux.c:975-1052 | Bitmap as PostScript: a 1-bit `image` operator with `readhexstring` (PSheader at 963-973), inside PB/PE | 78 | yes |
| imagev | atk/image/imagev.c:1336-1369 (+ atk/image/ps.c, 674 lines) | Bitmap as PostScript EPSF (ps.c:195-243), written to a `tmpnam()` file and copied with a `\!` prefix; also "Write Postscript" (imagev.c:1450-1470) | 34 + 674 | yes |
| nullview | atk/createinset/null/nullv.c:656-732 | Sample PostScript code, but the whole body is inside `#ifdef texttroff_HASPBPE`, which nothing defines, so it compiles to **nothing** | 77 (dead) | no |
| pushbuttonview | atk/hyplink/pshbttnv.c:1075-1146 | troff: defines `.bx` (box) and prints the label. Under PostScript: `findfont`/`show` with an Andy-to-Times/Courier/Helvetica mapping | 72 | yes |
| sbuttonv | atk/supportviews/sbuttonv.c:1419-1462 | troff `.bx` box with `[label]` list. Under PostScript, a bare `(...) show` with no font or position. Warns when top level. | 44 | yes |
| compressv | atk/srctext/compressv.c:86-90 | troff box drawn with `\(br`, `\l`, `\(rn`, `\(ul` | 5 | yes |
| boxview | atk/layout/boxview.c:417-454 | troff `\D'l'` box plus indented child | 38 | yes |
| layoutview | atk/layout/layoutv.c:1242-1306 (+ PrintComponents 1207-1240) | troff absolute placement with `.mk`/`.rt`, `.sp`, `.in`, `.ll`; saves state in numbered macros | 65 + 34 | yes |
| treev | atk/apt/tree/treev.c:1732-1749 (+ Printer 1588-1595, Print_Tree onward) | PostScript through the aptv stream | 18 + ~150 | yes |
| orgv | atk/org/orgv.c:686-691 | Delegates to treev | 6 | yes |
| chartv | atk/chart/chartv.c:511-517 | Delegates to chartobj | 7 | yes |
| chartobj | atk/chart/chartobj.c:674-686 (+ Printer 654-663, per-type `PrintChart` in 7 chart*.c files) | PostScript through aptv; landscape and fill-page when top level | 13 + types | yes |
| lookzview | atk/lookz/lookzv.c:1628-1631 | Stub: "never print anything" | 4 | yes |
| labelview | atk/supportviews/labelv.c:268-271 | Stub (`/* XXX sigh */`) | 4 | yes |
| strtblview | atk/supportviews/strtblv.c:425-428 | Stub | 4 | yes |
| nessview | atk/ness/objects/nessv.c:1633-1641 | Stub (debug message only). K&R definition declares `register FILE file`, a struct rather than a pointer. | 9 | no |

### 3.2 contrib (10)

| Class | File:lines | Emits | Size | Built? |
|---|---|---|---|---|
| zipview | contrib/zip/lib/zipv.c:667-698 (+ zipprint.c 525, zipvr00.c 753, 14 `Print_Object` methods) | PostScript inside PB/PE, or pure PostScript; nested imbeds through `view_Print` (zipoimbd.c:536-544) | 32 + ~1300 + objects | yes |
| calcv | contrib/calc/calcv.c:446-451 (+ Printer 411-444) | PostScript through aptv | 6 + 34 | yes |
| psview (annot) | contrib/mit/annot/psview.c:405-464 | **Passes user-supplied PostScript through**: the inset's text, each line prefixed with `\!`, inside PB/PE, after a clip path and `/showpage {} def` | 60 | yes |
| noteview (annot) | contrib/mit/annot/noteview.c:145-162 | Prints the note body as a troff footnote `\**.FS ... .FE` | 18 | yes |
| stroffetview (annot) | contrib/mit/annot/stroffetv.c:147-196 | **Passes raw troff through**: the inset's text is copied verbatim, but only when it is not top level and the processor is troff | 50 | yes |
| headrtv (header/footer) | contrib/mit/util/headrtv.c:385-402 | `.ds LT/CT/RT` or `.ds LB/CB/RB` (strs at 79-82), which feed the tmac.atk header and footer macros | 18 | yes |
| clockview | contrib/time/clockv.c:529-535 | Plain text `ctime(time(0))`: the *print* time, not the displayed clock face | 7 | yes |
| timeodayview | contrib/time/timeodayv.c:190-203 | Plain text: the formatted time string | 14 | yes |
| chompview (champ) | contrib/champ/chompv.c:137-145 | Delegates to its textview | 9 | no `.do` named chompv |
| printopts | contrib/mit/util/popts.c:568-571 | Stub: "never print anything". This is the Printer Setup dialog itself. | 4 | yes |

### 3.3 atkams (0)

No class in `src/atkams` overrides `Print`. Mail prints through text822,
which is a text subclass, so `textview_Print` and texttroff handle it, run
under ezprint (section 7.2). The HTML renderer classes added during the
revival (htmlimgv, htmllinkv, lsetscrlv and others) inherit the no-op base or
a parent's override. Whether their content appears in printed output is
unverified.

### 3.4 By output kind

| Output kind | Classes |
|---|---|
| Pure troff (text, layout, rules) | textview, fnotev, bpv, textrefv, texttagv, spread, fadview, compressv, boxview, layoutview, sbuttonv (troff branch), pushbuttonview (troff branch), noteview, headrtv, clockview, timeodayview |
| eqn | eqview |
| tbl | none |
| PostScript vectors inside PB/PE | figview, treev/orgv, chartobj/chartv, calcv, zipview, pushbuttonview (PS branch) |
| Bitmap as PostScript | rasterview, imagev |
| Raw user passthrough | psview (PostScript), stroffetview (troff), and the text `PassThru`/`formatnote` style |
| Pure delegation | matte, celview, lsetview, pagev, orgv, chartv, chompview |
| Stub or nothing | lookzview, labelview, strtblview, nessview, printopts, nullview (ifdef'd out), view base |

---

## 4. How embedded insets print inside text

1. `WriteSomeTroff` walks the text's environment tree. When it reaches an
   environment of type `environment_View` (txttroff.c:1595), it finds the live
   child view in the textview's dictionary. If there is none, it creates one
   with `matte_Create(vr, view)` (1598-1605), so insets print even if they have
   never been displayed.
2. Spacing before the inset:
   - `fnotev` flushes pending spacing without a newline (1610-1617).
   - `bpv` discards pending newlines (1618-1625).
   - Everything else flushes spacing and forces a newline first, so **every
     inset other than a footnote starts on a new troff input line**
     (1626-1633).
3. It calls `view_Print(sv.CurView, f, "troff", "PostScript", 0)` (1648).
4. Afterwards it re-emits the tab stops "as table is want to mess them up"
   (1649-1655).
5. **No size negotiation reaches the inset.** The code that would have passed
   the viewref's desired width and height as troff registers `vw`/`vh`/`ds` is
   behind `#ifdef VIEWREF_DESIREDSIZE_SET`, never defined (1634-1646). It
   would not compile as written, since it calls `fprintf` without a FILE
   argument. Insets therefore pick their own size:
   - figview uses `GetLogicalWidth`/`Height`, which are zero when never laid
     out, then falls back to its overall bounds, clamped to 540x648 points
     (figv.c:2599-2620);
   - rasterview uses its scale, clamped to 6x9 inches (rastvaux.c:1000-1009);
   - imagev uses ps.c;
   - zip uses `DesiredWidth`/80 dpi (zipv.c:679-694);
   - aptv uses its `Outer` rectangle at the screen resolution
     (aptv.c:791-841).
6. The PostScript wrapping protocol, emitted by the inset:
   ```
   'PB w h                      <- tmac.atk:396 (or tmac.psatk:45)
   'if \n(zT \{\
   \!    w troffadjust h neg translate
   \!  ...PostScript, every line prefixed with "\!" ...
   \}
   'PE w h                      <- tmac.atk:425 (or tmac.psatk:50)
   ```
   - tmac.atk's `PB` (396-424) does `'ne`. It works out from `\n(.k` whether
     the picture fits on the current line, uses `\x` to reserve vertical
     space, and emits `\!%`, `\!%!`, `\!  PB` and a `troffadjust` definition
     that depends on the adjust mode (`.j`), so centred or right-adjusted
     pictures shift. The `\!` lines go to the device output as `x X`/passthrough,
     which the device's PostScript prologue (psdit's or the printer's)
     is assumed to define as `PB`/`PE` save/restore.
   - Under non-PostScript devices (`zT`=0), `PE` draws a box outline with
     `\D'l'` in place of the picture (tmac.atk:432-442).
   - Under groff -Tps, tmac.psatk redefines `PB`/`PE` to divert the `\!`
     lines into a macro, emit them through `\Y`, and define `PB`, `PE` and
     `troffadjust` in the grops prologue with `ps: mdef` (tmac.psatk:28-83).
     `troffadjust` is reduced to `pop 0` there (41-43).
7. Nested insets inside graphical insets: figview translates and flips to the
   object's bounding box, then calls the child with `("PostScript","troff")`
   (figv.c:2557-2562). Children that obey that convention (raster, image,
   fig, pushbutton, psview) emit prefixed PostScript. A **text inset inside a
   fig prints nothing**, because `textview_Print` requires `troff`/`PostScript`
   (textv.c:3089). zip imbeds go the other way: under troff they pass
   `("troff","PostScript")` (zipoimbd.c:536-544), so a text imbed would emit
   troff from inside a `\!` PostScript region (unverified, section 8).
8. Colour is the only `\X` use in C code: `COLORPTN` emits
   `'if \n(zT \{\ \X'r g b setrgbcolor' \}` (txttroff.c:268-277), using
   `print_LookUpColor`. There are no `.PS` (pic), psfig or `\X'ps: import'`
   uses anywhere in the printing code. The only `.PS` hits are file names
   such as `/tmp/bush_print.PS`.

---

## 5. What lives in troff macros and preamble rather than in C

### 5.1 Page model (tmac.atk plus OutputInitialTroff)

`OutputInitialTroff(f, toplevel=TRUE, ...)` (txttroff.c:837-1019) emits:

- `.so` lines for tmac.acc and tmac.atk; the groff block
  `.if "\*(.T"ps" \{ .nr zT 1  .so tmac.psatk \}` (872-881); then `.IZ`.
- Page geometry, fixed in C:
  - `PageOffset = 54p` (0.75in), `LineLength = 468p` (6.5in), `NegOffset = 36p`
    (893-907).
  - With `GROFF_ENV` defined, a `tmacgrofffile` whose name ends in
    `.fullpage` switches to 18/558/18 (890-901).
  - Output: `.nr IN 36p` (the "zero" indent, which lets headings outdent),
    `.nr LT`, `.nr PO`, then font, `.nr PS`, `.ps`, `.nr VS` (size+2, or
    size*14/12), `.vs`, `.nr EN` (tab width).
- `.sp 0.5i` and `.nr DP 0|1` for duplex (947-958).
- `.ds Fn` (footnote font), `.ds HF`, `.ds FF`, `.RS`, then margins, tabs,
  indent and `.hy`/`.nh` (960-1018).
- **Paper size is never set.** troff's default page length (11in) applies,
  and tmac.atk places the footer trap at `-\n(FMu` from the page bottom
  (tmac.atk:46-59). The only C code that assumes a paper size is aptv
  (8.5x11, aptv.c:794-797), zip (7.5x10.5 or 10.5x7.5, zipv.c:682-687) and
  chartobj (8.5x11, chartobj.c:680-681).

tmac.atk macros (all line numbers in atk/text/tmac.atk):

| Macro | Line | Purpose |
|---|---|---|
| `IZ` | 37 | Default registers: `HM`/`FM` 1in header and footer margins, traps `NP` at 0, `FO`/`Fx` footer and footnote overflow, `BT` bottom title |
| `RS` | 68 | Reset ps/vs/ll/lt/in/po; environment 1 for footnotes (ps-2), environment 2 for the table of contents |
| `TA` | 63 | Tab stops every `EN` |
| `NP` | 192 | Page-top trap: header at HM/2, no header on page 1, carries over footnote overflow |
| `PT`/`BT`/`pT`/`bT` | 106/119/160/168 | Page header and footer; page number kept in `PN` so `.af` works |
| `OH`/`EH`/`OB`/`EB` | 152/156/176/180 | `.tl` with strings `LT CT RT` / `LB CB RB`; left and right swap on even pages when `DP=0` (duplex) |
| default `CT` | 184 | `- \n(PN -` page number, centred at the top |
| `Si`/`Du` | 143/148 | `.Simplex`/`.Duplex` |
| `FS`/`FP`/`FE`/`FO`/`Fx`/`Fz`/`FM` | 244/253/259/211/234/280/274 | Footnotes: diversion `FN`, moving `FO` trap, overflow into the next page, 1in separator rule |
| `*` string | 93 | `\**`: superscript auto-incremented footnote number in font `Fn` |
| `HE`/`OC` | 293/297 | Heading widow control (`.ne 3.1v`). bpv emits `.OC` before `.bp`. |
| `IC`/`xx`/`TC`/`EM` | 305/321/337/329 | Table of contents: collect into diversion `Tc`; the end macro `.em EM` (363) triggers `TC` on a new page with roman page numbers |
| `ix` | 373 | Index entry: written to stderr with `.tm`, collected by `troff -z 2>&1 \| sort \| indexpro` |
| `Cb`/`cB` | 378/383 | Change bars with `.mc \(br` (nestable) |
| `PB`/`PE` | 396/425 | PostScript picture embedding (section 4). `zT` is set to 1 only for `.T` = `post`, `postscript` or `psc` (391-395). |

tmac.arf: `.iy`/`.iw` (tag and section markers through `.tm`), used by the
textref cross-reference pass in atk/text/ezpostprocess.

### 5.2 Font mapping

- Table: `PrintFontMap` from `TROFFFONTMAPFILE` (environment), the
  `TroffFontMapFile` preference or AndrewSetup key, or
  `$ANDREWDIR/lib/tmac/PrintFontMap` (txttroff.c:326-334). Compiled fallback:
  `default_fonttable` (txttroff.c:209-227).
- Format (atk/text/PrintFontMap.eroff): a count, then rows of family name plus
  9 codes in the order plain, italic, bold, bolditalic, fixed-plain,
  fixed-italic, fixed-bold, fixed-bolditalic, shadow (txttroff.c:199-204).
  Families: timesroman, helvetica, andy, andysans, andytype, gacha.
- On this build `TROFF_FONTS_ENV` is not defined anywhere outside
  atk/text/Imakefile and txttroff.c, so the **eroff** table is used. It names
  `R I B BI H HO HB HD C CO CB CD`. `HO`/`HD`/`CO`/`CD` are not standard
  groff -Tps font names (groff uses `HI HBI CI CBI`).
- `ComputeTroffFont` (527-568): matches the family case-insensitively. An
  unknown family falls to the row-0 default codes (R/I/B...). `symbol` and
  `andysymbol` select symbol table 1, and `symbola` selects table 2
  (229-237). Symbol characters are translated through
  `symtran`/`symatran[128]` to `\(xx` troff special characters (91-115,
  279-296). Italic+bold+fixed are combined as bit flags; shadow overrides
  everything with code 8.
- `ChangeFont` (570-586) emits `\f X`, `\f(XX` or `\f[XXX]` depending on name
  length. Point sizes are passed as integer `\sN`/`.ps N` (ChangeState).
- The PostScript-emitting insets choose their own fonts and never consult
  PrintFontMap: pushbutton (pshbttnv.c:1115-1140), figotext (figotext.c:845-880),
  aptv `SetPrintFont` (aptv.c:998-1012), zip.

### 5.3 Headers and footers

The header and footer strings are `LT CT RT` and `LB CB RB`. The only
producer in C is the contrib `headrtv` inset (headrtv.c:385-402). Without it
the footer is empty and the header is the page number from page 2 onwards
(tmac.atk:160-166, 184).

### 5.4 Colour

- Text colour: style colour → `setcolor` → `\X'r g b setrgbcolor'`, guarded
  by `zT` (txttroff.c:268-277). It has an effect only if the device passes
  `\X` through to PostScript.
- Fig objects call `print_LookUpColor` and emit `setrgbcolor` or gray
  directly: figoell.c:198, figoplin.c:1087, figorect.c:475, figorrec.c:219,
  figospli.c:508, figotext.c:857.
- aptv uses gray only (`setgray`, aptv.c:990). Raster is 1-bit. image's ps.c
  emits colour or gray image data.

### 5.5 Table of contents, index and cross-references

- Table of contents: style names → `.IC` → tmac.atk `TC`, gated by
  `PrintContents` (txttroff.c:1454-1459, 1330-1352).
- Auto-enumeration of headings through the `content` class when
  `AutoEnumerate` or `InitialChapNumber` is set (txttroff.c:1531-1541).
- Index: `.ix` → stderr → `sort +0f -2 +2n | indexpro`. indexpro is built in
  atk/text (Imakefile:127-128) and installed at `build/bin/indexpro`.
- Cross-references: textref and texttag → ezpostprocess two-pass awk script
  (atk/text/ezpostprocess, installed at `build/bin/ezpostprocess`; Imakefile:130).

### 5.6 Endnotes and footnotes

Footnotes are printed as true troff footnotes (`.FS`/`.FE`) unless
`Endnotes` is set or `ENDNOTESONLY` is compiled in (txttroff.c:117,
1478-1485). In endnote mode the notes are gathered by `fnote_CopyAll` into a
temporary text and printed after a `.bp` (1549-1570, 1920-1931).

---

## 6. External dependencies on this Mac

`which` results, 2026-12-01:

| Tool | Present? | Needed by |
|---|---|---|
| `troff`, `nroff`, `groff`, `grops` | **no** | format command (print.c:139). Without them every Print and Preview fails at the shell. |
| `eqn` | **no** | format command, eqview |
| `tbl`, `pic` | no | not used |
| `psdit`, `ditroff` | no | only the contrib `ez2ps` csh script (contrib/mit/util/ez2ps:81,84: `ezprint -q -t ... \| eqn \| ditroff -Tpsc \| psdit`), installed at `build/bin/ez2ps` |
| `lpr`, `lp`, `lpstat` | yes (CUPS); default destination is set | print command ` lpr -n`. CUPS lpr(1) does not document `-n` and has no ditroff filter. |
| `preview` | **no**; atk/preview is built only with `MK_PREVIEW`+`DITROFF_ENV` (atk/Imakefile:127, 141), and `MK_BASIC_UTILS` is commented out (config/allsys.h:151) | preview command. The preview app reads ditroff intermediate output, not DVI despite the "dvi" names (preview.c:713 writes `x trailer\nx stop`; dvi2disp.c:699). |
| `ezprint` | **no**: not built (`MK_EZPRINT`/`MK_BASIC_UTILS` unset, atk/Imakefile:121-139). `print.do` and `txttroff.do` *are* built. | messages printing (msprint.c:207), sendmessage preview (sendaux.c:494-496), papers.c:506, ez2ps |
| `indexpro`, `ezpostprocess` | yes (`build/bin`) | index and cross-reference passes |
| `sort +0f -2 +2n` | macOS sort does not accept the obsolete `+pos` syntax | index pipeline (print.c:165, 168) |
| `print -Tnative` | no (CMU-only) | hard-coded in chartv.c:638, bushv.c:1125, ltv.c:1379 |
| `gs`, `ps2pdf`, `cupsfilter` | yes (Homebrew gs and ps2pdf; system cupsfilter) | not referenced by AUIS; available for a PostScript or PDF back end |
| `rgb.txt` | `XBaseDir("/lib/X11/rgb.txt")` (print.c:721), not checked on XQuartz | colour names |

A working troff pipeline on this Mac would need groff installed (Homebrew)
and a format command along the lines of
`eqn -Tps /tmp/%s.n | groff -Tps -Z ... | grops`, or simply `groff -e -Tps`.
It would also need `PRINTERTYPE` to resolve to `ps`, either through the
AndrewSetup `printertype` key or a `.PrinterType` file, because only
`.T`=`ps` activates tmac.psatk (txttroff.c:872). Fonts `HO HD CO CD` would
need remapping through a site PrintFontMap (Imakefile:141).

### LP64 and portability hazards seen in passing (not investigated)

- print.c:390 `execlp("/bin/sh","sh","-c",PrintCommand,0)`: a bare int `0`
  as the variadic sentinel. This is the arm64 variadic-sentinel bug class.
- print.c:376 `while (wait(0) > 0);` in the parent before forking reaps *all*
  children and blocks until they exit. For typescript (tscript.c:272,
  `dofork=1`), whose child shell is still running, this would likely hang.
- print.c:369 uses a user-configurable command string as a `sprintf` format
  with 5 `%s` arguments into `char[600]`. print.c:306 does the same with
  `fbuf[1024]`.
- print.c:494 `fscanf("%s")` into `pt[128]`. print.c:492 `strcat` onto
  `currentprinter[100]` or `TempSpoolDir`.
- txttroff.c:407 `fscanf` with 10 unbounded `%s` into `char[256]`s.
- txttroff.c:887-888 (only with `GROFF_ENV`, defined only for telmat in
  config/telmat_svr4/system.mcr:24): `strlen(macfile)` where `macfile` is
  NULL in the default branch.
- `%d` with `long` arguments: rastvaux.c:965 (PSheader width/height),
  psview.c:409, nullv.c:697 and 721 (dead code).
- rastvaux.c:981 `short buf[300]` holds one raster row, which caps rows at
  4800 pixels.
- imagev.c:1340 `tmpnam()`; chartv.c:633 `tmpnam`; bushv.c:1122 fixed
  `/tmp/bush_print.PS`.
- ezprinta.c:178-197: `case 'F'` falls through into `case 'c'` (missing
  `break`).

---

## 7. Callers: everything that starts a print

### 7.1 Calls to `print_ProcessView`

| Caller | Line | Mode | dofork | Trigger |
|---|---|---|---|---|
| `frame_PrintCmd` | atk/frame/framecmd.c:1608 | 1 (print) | 1 | proctable `frame-print`, menu "File~10,Print~23" (framecmd.c:1959-1960) |
| `frame_PreviewCmd` | atk/frame/framecmd.c:1629 | 0 (preview) | 1 | `frame-preview`, "File~10,Preview~21" (1957-1958) |
| `help_aux_Print` | atk/help/src/helpaux.c:962 | 1 | 0 | help "Print~6,Print This File~22" (help.c:1933-1935) |
| typescript `doprint` | atk/typescript/tscript.c:272 | 0/1 | 1 | `typescript-Print`/`-Preview`, "File~30,Print~21" (tscript.c:362-365) |
| `tindex__PrintIndex` / `PreviewIndex` | atk/text/tindex.c:141, 151 | 1/0, with `IndexOnly` set | 1 | `tindex-print` (sample .ezinit: overhead/util/lib/samples/mcinerny.ezinit:94) |
| readscr | atk/text/readscr.c:142 | 1 | 0 | Scribe-format print path |
| ezprint | atk/ezprint/ezprinta.c:391, 408, 411 | 0/1/INDEXTROFF | 0 | command line; `-t` writes troff to stdout or `-o` instead (394) |

Indirect callers:

- contentv (table-of-contents window) calls the `frame-print`/`frame-preview`
  proctable entries (atk/textaux/contentv.c:291-298, menu at 307).
- preview's own "Print"/"Print Page" re-spools the ditroff output through
  `print_GetPrintCmd(print_PRINTTROFF)` (preview.c:348-350, 680-715).

### 7.2 messages and sendmessage

- "This Message,Print" (`messages-print-current`, messages.c:271) →
  `captions__PrintVisibleMessage` (capaux.c:176-196) →
  `ams_CUI_PrintBodyFromCUIDWithFlags` (ROT13/fixed-width flags) →
  `MS_PrintMessage` (ams/libs/ms/msprint.c:71-128). This wraps the raw message
  body as `\begindata{text822,...}` with `Printed-For`/`Printed-From`/`Printed-Date`
  headers in `~/.MS.ToPrint.<pid>.<n>[_printer]` (msprint.c:63, 85-115).
- `PrintPendingRequests` (msprint.c:191-282) vforks
  `$ANDREWDIR/bin/ezprint -o Messages_You_Wanted_To_Print -z [-S printer] file ...`
  (207-269). `-z` means lock and delete after printing (ezprinta.c:307-309,
  423-447).
- "Marked Messages,Print All" (messages.c:294) and `MARKACTION_PRINT`
  (captions.c:1721) take the same path.
- Print-subscribed folders: `CUI_PrintUpdates` (folders.c:496, capaux.c:575).
- "Set Printer" (messages.c:270) → `CUI_SetPrinter` (cuilib.c:705-737).
- sendmessage preview: `ezprint -p -z <tmpfile>` (sendaux.c:456, 494-516).
- In the base `ams` class these CUI calls are `ReportMissing` stubs
  (atkams/messages/lib/ams.c:293-301, 373-375). The real versions are in
  `amss` (amss.c:253-265) and in the nosnap/IMAP path. Since **ezprint is not
  built**, the exec would fail and report "Could not exec ezprint!"
  (msprint.c:270).

### 7.3 Direct PostScript writers that bypass `print`

| Caller | Line | Output |
|---|---|---|
| fig "Write PostScript" (`WritePSProc`) | atk/figure/figv.c:2503-2535 | `%!PS-Adobe`, `36 36 translate`, `figview_Print(...,"PostScript","PostScript",TRUE)`, `showpage` to a user-chosen file |
| image "Write Postscript" | atk/image/imagev.c:1450-1470 | EPSF through `writePS(..., PURE_POSTSCRIPT)` |
| zip "Printing,To File ..." | contrib/zip/lib/zipv.c:905-930 (menu at 1194) | `zipview_Print(...,"PostScript","PostScript",true)` |
| zip ltv "Print" | contrib/zip/utility/ltv.c:1362-1387 | `tmp_print`, then `system("print -Tnative tmp_print")` |
| chart "Print" | atk/chart/chartv.c:625-648 (menu at 159) | `tmpnam` file, then `system("print -Tnative ...")` |
| bush print | atk/bush/bushv.c:1110-1130 | `treev_Print(...,"PostScript","PostScript",1)`, then `print -Tnative` |
| eq "File,TROFF/DVI" | atk/eq/eqvcmds.c:120-134 (menu at 1156-1157) | `popen("eqn")` / `popen("eqn \| troff")` to stdout |
| neos papers "Print" | contrib/mit/neos/papers.c:483-525 | `popen("ezprint -s -o <name>")` per paper |

### 7.4 Printer selection UI

- `frame-set-printer` sets the `PRINTER` environment variable
  (framecmd.c:1634-1666). It is bound to a menu only with
  `SET_PRINTER_COMMAND_ENV` (1942-1951).
- "File,Printer Setup" loads `printopts` (framecmd.c:1952-1956, with
  `PRINTER_SETUP_DIALOG_ENV` defined at framecmd.c:125). The dialog sets the
  environment variables `PrintContents`, `AutoEnumerate`, `Endnotes`, `Duplex`
  and `LPDEST`/`PRINTER` (contrib/mit/util/popts.c:110-132, 682-696).
- help: "Print~6,Printer Setup~12", using printopts under `CONTRIB_ENV`
  (help.c:1922-1931).

No `.ezinit` or `.atkinit` file in the tree binds a print key or menu. The
menus come from the C bind tables above. The only init-file references are
in user sample files (overhead/util/lib/samples/ghoti.atkinit:18,35;
mcinerny.ezinit:94; bobg.ezinit:91).

---

## 8. Unknowns and things not verified

- **No pipeline has been run.** There is no troff or groff on this machine,
  so nothing in this document has been checked against real troff output.
  The descriptions of macro behaviour come from reading tmac.atk and
  tmac.psatk.
- Whether `print.do` and `txttroff.do` actually load and produce a
  well-formed `/tmp/*.n` on arm64 has not been tested. The obvious test is
  `ezprint -t`, but ezprint is not built. File > Print from ez is the other
  route; it currently fails at the shell stage.
- Whether CUPS `lpr` rejects `-n` or ignores it.
- Whether the tmac.atk `PB`/`PE` path (`\!` passthrough and a device prologue
  defining `PB`/`PE`) works with any surviving troff. psdit's prologue is not
  in this tree. tmac.psatk targets groff/grops and is the likely working
  path. Neither has been checked.
- The behaviour of zip imbeds under troff: text emitted from inside a `\!`
  region (zipoimbd.c:536-544). Also whether zip, when nested in fig with
  language `troff` (zipprint.c:227-232), emits anything at all, since
  zipvr00.c:199 writes its header only for PostScript language.
- Whether the htmlatk-era classes in atkams print anything meaningful
  through their parent's `Print` (text with lset/table children).
- The behaviour of `textview_Print` for subclasses that override drawing but
  not printing (text822v, typescript, srctext views). They inherit texttroff,
  but their display-only decorations will not appear.
- `ComputeTroffFont` and the PrintFontMap parser (txttroff.c:306-~520) were
  read only in part. The exact fallback when the map file is missing (line
  340 and following) was not traced.
- Size figures in section 3 are from the brace-matching line counts of each
  `__Print` body plus named helpers. Helper code reached indirectly (each
  chart type's `PrintChart`, fig's `PrintObject` methods, zip's
  `Print_Object` methods) was not measured line by line.
- The colour-name lookup path (`XBaseDir("/lib/X11/rgb.txt")`) was not
  checked on XQuartz. If it fails, every named colour prints black
  (print.c:727-731).
- The possible typescript hang from `wait(0)` (section 6) is inferred from
  the code, not observed.
