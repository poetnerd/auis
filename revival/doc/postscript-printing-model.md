# The AUIS 8.0 Direct-to-PostScript Printing Model

An inventory of how Andrew 8.0 (the C++ release) prints straight to
PostScript without troff. It is written to support a back-port into the
6.3.1 C/Class codeline, so it explains the design rather than translating
the code.

**Path conventions.** Unprefixed paths are relative to
`~/src/AUIS/andrew-8.0/`. Paths prefixed `631:` are relative to the 6.3.1
tree at `~/src/AUIS/postscript/src/`. `file:N` is a line number and
`file:N-M` is a range. Everything here was found by reading the source.
Nothing was built or run; see section 9.

---

## 1. End-to-end pipeline

### 1.1 Summary

```
User action                          Mode constant (print.H:37-40)
-----------                          -----------------------------
File > Print   (frame-print)    ->   print_PRINTPOSTSCRIPT  (129)
File > Preview (frame-preview)  ->   print_PREVIEWPOSTSCRIPT(128)
ezprint file [-M ps|troff] ...  ->   PRINT|PREVIEW  |  print_POSTSCRIPTMASK(128)
          |
          v
print::ProcessView(view, mode, dofork, docname, prarg)   print.C:273
          |  mode & 128 ?
          +-- no  --> view->Print(f,"troff","PostScript",1)    (legacy troff path)
          +-- yes --> #ifdef PSPRINTING_ENV
                        GeneratePS(tmpname, view)              print.C:261-271
                          print p;                     // stack context object
                          p.SetFromProperties(v,&w,&h) // paper, scale, landscape
                          v->PrintPSDoc(p.GetFILE(), w, h)  // body -> tmpfile()
                          p.WritePostScript(tmpname)   // prolog + body -> file
                      #else
                        view->Print(f,"PostScript","PostScript",1)  (old way)
          |
          v
"tofile" option set?  -> copy tmp file to the psfile option (or stdout), done
                         print.C:351-387
otherwise             -> build a shell command from pscprintcommand /
                         pscpreviewcommand, then fork+exec or popen it
                         print.C:389-588
```

### 1.2 Entry points (all callers of `print::ProcessView`)

| Caller | File:line | How it picks PS or troff |
|---|---|---|
| `frame-print` / `frame-preview` (menus `File~10,Print~22` / `Preview~21`) | `atk/frame/framecmds.C:1588-1629`, `1631-1672`; menu table `2016-2019` | An integer rock (0..255, as from a plain menu) means "use the compile-time default": PS if `PSPRINTING_ENV`, else troff (`1595-1601`). A string argument starting with `t`/`T` forces troff; any other string forces PS (`1602-1607`). |
| `ezprint` (CLI) | `atk/ezprint/ezprintapp.C:169-173` (default mechanism), `324-341` (`-M ps\|troff`), `315-319` (`-t` = troff to stdout), `503-528` (stores options on the view), `570-573` (call) | `mechanism = print_POSTSCRIPTMASK` by default under `PSPRINTING_ENV`; `-M troff` or `-t` clears it. Usage string at `150`. |
| Printer-setup dialog `printopts` | `atk/textobjects/printopts.C:428-462` (print), `483-517` (preview); its own `PrintOptions` at `161` | Same `useps` logic as frame. Menu only `#ifdef PRINTER_SETUP_DIALOG_ENV` (`framecmds.C:2011-2015`). |
| typescript | `atk/typescript/typescript.C:274-303` | `#ifdef PSPRINTING_ENV` picks the PS mode. |
| help | `atk/help/src/helpaux.C:970-978` | Same. |
| tindex (print/preview index) | `atk/text/tindex.C:153-218` | Same; `tindex::PrintIndex(view, useps)` at `tindex.H:45-46`. |
| readscr (Scribe import) | `atk/text/readscr.C:159` | Always mode `1` (troff). |
| gofig test driver | `contrib/gofig/gofigvt.C:152` | Always PS. |

### 1.3 How 8.0 chooses between troff and PostScript

There are three levels, and **no per-view capability query takes part in
choosing the path**:

1. **Compile time.** `#define PSPRINTING_ENV 1` in `config/allsys.h:64-65`
   is on by default. `INSTALL:541-547` says there is "no effective
   alternative to PostScript printing if insets are to be printed". Without
   it, PS mode falls back to `view->Print(f,"PostScript","PostScript",1)`
   (`print.C:324-329`), which is 6.3.1's behaviour.
2. **Per request.** Callers set or clear bit 128 (`print_POSTSCRIPTMASK`,
   `print.C:54`). Menus use the frame logic above, and ezprint uses `-M`
   or `-t`.
3. **Printer type check.** For `print_PRINTPOSTSCRIPT`, `ProcessView`
   returns -1 unless the printer type (from the spool directory's
   `.PrinterType` or the `printertype` config) is `psc` or `postscript`
   (`print.C:293-297`, `591-666`). This check was carried over from
   6.3.1 (`631:atk/support/print.c:235`).

Once on the PS path, the only "capability" test is **after the fact**.
If the top-level view's `PrintPSDoc` never calls `print::PSNewPage`,
then `pageordinal == 0`, and `WritePostScript` reports *"This type of
document cannot be printed."* and returns FALSE (`printp.C:1243-1247`;
the convention is documented at `view.C:730`). Inside a document,
`GetPSPrintInterface` decides how (and whether) a child is laid out
(section 2.4).

**Correction to `version-comparison.md`.** That doc says 8.0 replaced
the whole print pipeline and dropped the troff dependency. In fact 8.0
**keeps** the troff path: `texttroff.C` (1710 lines), `textview::Print`
→ `texttroff::WriteTroff` (`atk/text/textview.C:3881-3892`), `-M troff`,
and the `t` menu argument. The PS path was added beside it and made the
default.

### 1.4 The output command

After the PostScript file is written:

- If the view's `tofile` option is set (and the request is not a
  preview), the tmp file `/tmp/<doc>.n` is copied to the `psfile` option
  (`-` means stdout) and deleted (`print.C:351-387`).
- Otherwise `pscformatcommand` (default `"cat /tmp/%s.n |"`) is
  prepended, followed by `pscprintcommand` (default `" lpr"`) or
  `pscpreviewcommand` (default `"cat > /dev/null; ghostview /tmp/%s.n"`)
  (`print.C:150-176`, `405-407`, `470-506`). These can be overridden by
  the `pscprintcommand` / `pscpreviewcommand` / `pscformatcommand`
  preferences or AndrewSetup entries (`print.C:692-765`, `atk/support/printing.pr`).
- The command runs via `vfork`+`sh -c` when `dofork` is set, else `popen`
  (`print.C:515-587`).

---

## 2. Core API surface

### 2.1 New `view` methods (`atk/basics/common/view.H:210-219`, `163`)

| Method | Signature | Default (view.C) | Contract |
|---|---|---|---|
| `PrintPSDoc` | `virtual void PrintPSDoc(FILE *outfile, long pagew, long pageh)` | no-op, `728-731` | Print this view as a **whole document**. It must call `print::PSNewPage(n)` at the start of every page; that call also tells the print system the view can print at top level. `pagew`/`pageh` are in points and already corrected for scale and landscape (`printp.C:1206-1236`). |
| `PrintPSRect` | `virtual void PrintPSRect(FILE *outfile, long logwidth, long logheight, struct rectangle *visrect)` | no-op, `745-747` | Draw this view as an **embedded rectangle**. The caller has moved the origin to the bottom-left of the inset's logical rectangle (y up, units in points), clipped to it, and wrapped the call in `gsave`/`grestore`. `logwidth`/`logheight` give the full logical size. `visrect` is the visible part in the same y-up frame, with **`top` as the upper y edge**, so the rectangle spans y∈[top−height, top]. A view that only partly fits (e.g. raster or table across pages) may draw just `visrect` (`rastvaux.C:1124-1143`, `psprint.C:476-486`). |
| `GetPSPrintInterface` | `virtual void *GetPSPrintInterface(char *printtype)` | returns NULL, `733-736` | A capability query keyed by a string. `"generic"` returns non-NULL (by convention `this`) if the view gives meaningful `PrintPSRect`/`DesiredPrintSize`. `"text"` returns a `struct textview_insetdata *` if the view wants special handling from a parent textview (section 2.5). |
| `DesiredPrintSize` | `virtual void DesiredPrintSize(long w, long h, enum view_DSpass pass, long *desiredwidth, long *desiredheight)` | calls `DesiredSize` and treats screen pixels as points, `738-743` | Size negotiation in points. textview always asks with 72×72 and `view_NoSet` (`txtvps.C:1173-1175`). |
| `GetPrintOrigin` | `virtual void GetPrintOrigin(long w, long h, long *originX, long *originY)` | (0,0), `view.C:325-329` | Print counterpart of `GetOrigin`. textview uses the y value to place an inline inset against the baseline (`txtvps.C:1680-1685`). Overridden by matte, scroll, AButtonv, ATextv. |
| `PrintOptions` | `virtual struct view_printoptlist *PrintOptions()` | the 6-entry base table, `755-758` | Lists the options a view understands, as a chain linked by `parent`. textview adds 6 more (`textview.C:3823-3827`, `3837-3855`). |
| `GetPrintOption` | `virtual long GetPrintOption(atom *popt)` | `761-837` | Returns the value (an integer, or a `char*` cast to `long`). Lookup order: the dataobject property list (`dobj->Get(popt, &A_printoption, &value)`), then an env var or preference, then a hard default. |
| `SetPrintOption` | `virtual void SetPrintOption(struct view_printopt *vopt, long value)` | `839-868` | Saves the value with `dobj->Put(name, A_printoption, value)`, copying strings. `printer` goes into `LPDEST`/`PRINTER` through `environ::PutPrinter`. |

Supporting structs are at `view.H:106-114`:

```c
struct view_printopt     { atom *name, *type; char *label; };
struct view_printoptlist { struct view_printopt *list; int numoptions;
                           struct view_printoptlist *parent; };
```

**Base print options** (`view.C:55-96`, values at `761-837`):

| Atom | Type | Default source |
|---|---|---|
| `printer` | string | `$LPDEST`/`$PRINTER`, then the `printer` preference |
| `psfile` | file | `<WantInformation("filename")>.ps` or `output.ps` |
| `tofile` | boolean | `PrintToPSFile` preference (FALSE) |
| `landscape` | boolean | `!Portrait` preference |
| `scale` | int (percent) | `PrintScale` preference (100) |
| `papersize` | string | `PaperSize` preference, then `"letter"` |

**textview options** (`textview.C:3837-3855`, values at `3749-3821`):
`docontents` (`PrintContents`), `doindex` (`PrintIndex`), `endnotes`
(`Endnotes`), `swapheaders` (reads the **`Duplex`** env/preference at
`3790-3800`; this looks like a bug), `enumcontents` (`AutoEnumerate` /
`InitialChapNumber`), `twocolumns` (`TwoColumns`). The legacy troff path
reads the same options (`atk/text/texttroff.C:121`, `1162`, `1705`), so
the option mechanism is shared by both paths.

### 2.2 The `print` class (`atk/support/print.H:108-174`)

In 6.3.1, `print` is a `package` with no instances. In 8.0 it is an
**instantiable context object**. One instance exists per print job,
created on the stack in `GeneratePS` (`print.C:263`). The constructor
pushes it onto a static chain, `print::current_print` (`printp.C:1157-1158`).
Every static `PSRegister*`/`PSNewPage` call works on
`current_print` (`printp.C:1562-1653`). This lets insets register
resources without being handed the print object.

| Member | Signature (print.H line) | Implementation | Purpose |
|---|---|---|---|
| `ProcessView` | `static int ProcessView(view*, int print, int dofork, char *DocumentName, char *prarg)` (115) | `print.C:273-589` | Driver (section 1). |
| `GetPrintCmd` | `static char *GetPrintCmd(int print)` (118) | `print.C:668-690` | Command lookup (also in 6.3.1). |
| `LookUpColor` | `static boolean LookUpColor(char*, double*r, double*g, double*b)` (119) | `print.C:825-933` | Color name or `#hex` to RGB via `rgb.txt` (also in 6.3.1). |
| `GetPSFontAFM` | `static struct font_afm *GetPSFontAFM(char *fontname)` (121) | `printp.C:1699-1750` | Loads and caches an AFM from `$ANDREWDIR/lib/afm/`, trying the 14-character mangled name first (`SquishAFMFileName`, `1657-1697`). |
| `EncodeISO8859` / `EncodeAdobeSymbol` / `EncodeSymbolAndy` | `static short *...()` (122-124) | `printp.C:1752-1763`; tables `115-178` | 256-entry maps from byte to "AGP" index (section 2.6). |
| `LookUpPSFont` | `static boolean LookUpPSFont(char *result, short **encoding, fontdesc *fd, char *family, long size, long style)` (125-126) | `printp.C:1330-1394`; family table `1294-1328` | Maps an Andrew family plus Bold/Italic to a PS font name and encoding. Returns FALSE if the family is unknown (Courier is the fallback). |
| `ComputePSCharWidth` | `static double ComputePSCharWidth(int chi, struct font_afm*, int size)` (127-128) | `printp.C:1424-1448` | Width in points of one AGP character, reaching into Symbol's AFM when needed. |
| `OutputPSString` | `static void OutputPSString(FILE*, char *str, int maxlen)` (129) | `printp.C:1396-1422` | Escapes a string for use inside `( )`. |
| `GeneratePSWord` | `static void GeneratePSWord(FILE*, char *buf, int len, double xpos, short *encoding, struct font_afm*, int fontsize)` (130-132) | `printp.C:1470-1560` | Emits one word at x=`xpos`, y=`tY`. Handles composite (accented) characters with `tCmp` and Symbol-font characters with an in-line font switch. Registers `tCmp`/`tW`/`tY` the first time they are used. |
| `PSRegisterFont` | `static int PSRegisterFont(char *fontname)` (133) | `printp.C:1562-1582` | Gives a font an index *n* and defines `/tF<n> /<Font> findfont def`. Callers then write `tF<n> <size> scalefont setfont` (`print_PSFontNameID "tF"`, print.H:50). |
| `PSRegisterDef` | `static void PSRegisterDef(char *procname, char *defstring)` (134) | `printp.C:1584-1596` | Adds `/<procname> <defstring> def` to the prolog dictionary. **The first registration wins**; later ones with the same name are ignored, and their copied string leaks (`printp.C:1027-1062`). |
| `PSRegisterHeader` | `static void PSRegisterHeader(char *headname, print_header_fptr, void *rock)` (135-136) | `printp.C:1598-1611` | Callback `void (*)(FILE*, void *rock)` that writes free-form prolog text, deduplicated by name. Used by image (`ips.C:291`, `302`) and gofig. |
| `PSRegisterCleanup` | `static void PSRegisterCleanup(print_cleanup_fptr, void *rock)` (137) | `printp.C:1613-1626` | Callback run when the print object is destroyed, after the file is written. Used to free temporary textviews and layout plans that the layout still points to. |
| `PSNewPage` | `static boolean PSNewPage(int pagenum)` (138) | `printp.C:1628-1653` | Ends the previous page (`endpage`) and writes `%%Page: n ord` and `beginpage`, then applies `90 rotate 0 -W translate` for landscape and `s dup scale` for scaling. `print_UsualPageNumbering` (-32767, print.H:49) means "use the ordinal". Returns FALSE only when there is no current print object. |
| `SetFromProperties` | `void SetFromProperties(view*, long *pwidth, long *pheight)` (140) | `printp.C:1206-1236` | Reads `landscape`/`papersize`/`scale` from the view. Paper is named (`pagesizelist`, `printp.C:471-490`) or numeric with inches/cm (`parse_papersize`, `1098-1137`). Returns the logical page size divided by scale and swapped for landscape. Title = buffer name. |
| `WritePostScript` | `boolean WritePostScript(char *filename, char *title)` (141) | `printp.C:1239-1291` | Writes the final file (section 2.3). |
| accessors | `GetCurrentPrint`, `GetFILE`, `Set/GetLandscape`, `Set/GetScale`, `Set/GetPaperSize`, `Set/GetFileName`, `Set/GetTitle` (143-157) | inline | |
| state | `filename, title, fontsregistered, defsregistered, headsregistered, cleanupsregistered/cleanupsptr, defsused, pageordinal, landscape, scale, papersize_w/h, bodystream, next_earlier`, static `current_print` (159-173) | | |

The AFM data structures (`print.H:56-106`) are `afm_font_hashnode`,
`afm_font_hashtable`, `font_afm_dir`, `font_afm_comppart`,
`font_afm_char` (width plus `numparts` = 0 normal / `print_SymbolChar`
(32768) / N composite parts) and `font_afm` (name, bbox, cap/x height,
ascender, descender, underline position/thickness, and a
`ch[font_afm_AGPsize=321]` array).

### 2.3 Output file structure (`WritePostScript`, `printp.C:1239-1291`)

The design makes **two passes over a buffer**. While `PrintPSDoc` runs,
all page bodies go to `bodystream`, which is a `tmpfile()`
(`printp.C:1152`). Meanwhile the insets register fonts, defs and headers.
Only after that does `WritePostScript` write:

```
%!PS-Adobe-1.0
%%Title: <buffer name>
%%CreationDate: ...
%%BoundingBox: 0 0 <paper w> <paper h>
%%Pages: <pageordinal>
%%DocumentFonts: <registered fonts>
%%EndComments
/atkDict <ndefs> dict def
atkDict begin
gsave
  /pagesave 0 def  /beginpage {/pagesave save store} def
  /endpage {showpage pagesave restore} def      (registered in ctor, printp.C:1160-1163)
  /tF0 /Times-Roman findfont def ...            (fonts)
  /tL {/tY exch store} bind def ...             (other defs, in registration order)
  <each PSRegisterHeader callback's text>
grestore
%%EndProlog
<body copied from tmpfile: %%Page/beginpage ... per page>
endpage
%%Trailer
```

This is pre-DSC-3.0 conventions only. There is no `%%EOF` and no
`%%EndPage`, and `atkDict` is never `end`ed. `fopen` of the output is not
checked for failure (`printp.C:1249`).

### 2.4 How a parent hands a rectangle to a child

All three containers that print children follow the same steps: `gsave`,
translate to the child's bottom-left, clip to w×h, build a visrect,
call `child->PrintPSRect`, `grestore`.

- **textview** (inline inset "word"): `txtvps.C:2988-3007`. It
  translates to `(x, tY − (hgt − voff))`, clips, and sets
  `visrect = {left 0, top hgt, width wid, height hgt}`. The child is
  chosen only if `GetPSPrintInterface("generic")` is non-NULL
  (`txtvps.C:1169`). Size comes from `DesiredPrintSize(72, 72, view_NoSet)`
  (`1172-1182`). If the child is wider than the line, its width is
  **clipped to the line width, not scaled** (`1551-1559`).
- **figview** (inset objects inside a figure): `figview.C:2614-2634`.
  Figure space is y-down, so it translates to the inset's top-left, clips,
  then applies `1 -1 scale 0 -h translate` to give the child a y-up frame.
  It calls `PrintPSRect` **without** checking `GetPSPrintInterface`, which
  is harmless because the default does nothing.
- **spread/table** (embedded cell objects): `atk/table/psprint.C:113-134`,
  which checks `"generic"` first.

Wrapper views pass all five PS methods straight through to their single
child: `matte` (`matte.C:583-603`, plus `GetPrintOrigin` at `199-201`),
`scroll` (`scroll.C:1950-1977`) and `scroller` (`scroller.C:1832-1852`).
This matters because `frame::GetView()` usually returns a scroll that
wraps a textview, and every textview child is wrapped in a matte
(`txtvps.C:1074-1081`).

### 2.5 The textview "printing interface" (`atk/text/textview.H:98-160`)

`GetPSPrintInterface("text")` returns a `struct textview_insetdata *`.
Every implementer returns a pointer to a **function-static struct**
(e.g. `bpv.C:256-267`), except urlbutton/runbutton, which allocate one.

```c
enum textview_insettype {          /* textview.H:127-136 */
    textview_StitchText,   /* lay out u.StitchText (a textview) inline, as if part of the parent */
    textview_StitchString, /* lay out a malloc'd string (+ optional style) inline */
    textview_Layout,       /* supply a page layout plan */
    textview_NewPage,      /* page break (u.NewPage is a bpv) */
    textview_Footnote,     /* u.Footnote is an fnotev */
    textview_Header,       /* u.Header is a headrtv: header/footer change */
    textview_TextTag,      /* declared, never produced or consumed */
    textview_TextRef       /* declared, never produced or consumed */
};
struct textview_getstring { char *(*func)(void *rock, class style **); void *rock; };
struct textview_getlayout { struct textps_layout_plan *(*func)(void *rock, long pagew, long pageh); void *rock; };
struct textview_insetdata { enum textview_insettype type;
    union { textview *StitchText; textview_getstring StitchString; textview_getlayout Layout;
            bpv *NewPage; fnotev *Footnote; headrtv *Header; texttagv *TextTag; textrefv *TextRef; } u; };
```

**Page layout plans** (`textview.H:99-125`), all in points:

```c
#define textview_coltag_NewPage   1  /* column starts a new physical page */
#define textview_coltag_FootNotes 2  /* footnotes may go here */
#define textview_coltag_PageBreak 4  /* a page-break inset skips forward to such a column */
struct textps_layout_block  { long x1, x2; long height; };           /* one horizontal band */
struct textps_layout_column { short coltags; long x, y; long w, h;   /* y = TOP edge, PS coords */
                              int numparts; struct textps_layout_block *parts;
                              class view *background; };             /* PrintPSRect'd behind the page */
struct textps_layout_plan   { long planid; long numcols; struct textps_layout_column *cols;
                              long repeat;  /* 0: end after last col; N: repeat last N cols forever */
                              textps_layout_plan(); ~textps_layout_plan(); };
```

A column is a vertical stack of bands (`parts`), each with its own
horizontal extent. This lets text flow around shapes. The plan id comes
from `textview::GetUniquePlanId()` (`textview.H:210`, `textview.C:3894-3901`).

### 2.6 Fonts, encodings and metrics

- **Family mapping** (`printp.C:1312-1328`): andy/times → Times;
  andysans/helvetica → Helvetica; andytype/courier → Courier; avantgarde,
  palatino, bookman, newcenturyschlbk; symbol/andysymbol → Symbol (Adobe
  encoding); symbola → Symbol ("SymbolAndy" encoding); anything else →
  Courier. The face suffix comes from a 4-way table (Plain/Italic/Bold/
  BoldItalic) per family (`1301-1305`).
- **No font re-encoding.** Fonts are used as `/X findfont` in their
  built-in StandardEncoding. Each byte goes through an encoding map to an
  **AGP index** (0..320; 0..255 match Adobe StandardEncoding, the rest are
  extra glyphs, `print.H:92-105`). The AFM reader (`printp.C:757-950`)
  stores each glyph by AGP index, using the name table `encoded_names`
  (`239-455`). Latin-1 characters that are not in StandardEncoding become
  **composites** (base + accent drawn with `tCmp`) or **Symbol-font
  characters** (`symbolcharlist`, `457-468`), as emitted by
  `GeneratePSWord`.
- **Metrics only from AFM.** Text layout never consults X fontdesc
  metrics. Kerning is parsed as keywords but ignored (`printp.C:193-194`,
  with no `case` for them). 28 AFM files ship in `atk/support/afm/`,
  installed under mangled names, together with `afmmangle.c`.
- **Line height** is a fixed heuristic and does not use AFM ascender or
  descender: ascent = size, descent = 0.1667×size
  (`txtvps.C:1709-1710`; empty lines use 1.1667×size, `1713-1714`).

### 2.7 Units and coordinates

- The API uses **points** everywhere (`pagew/pageh`, `logwidth/logheight`,
  `visrect`, `DesiredPrintSize`, layout plans). The y axis points **up**.
  The visrect "top" is the upper edge.
- textview works internally in **1/10 point** (`RESOLUTION 10`,
  `txtvps.h:40-45`; `ToPS()` converts back).
- Page origin for `PrintPSDoc`: physical bottom-left after `PSNewPage`'s
  rotate and scale. Insets that print as a top-level document
  (image/raster/figure/table/null) add their own 36-point margin and clip
  (`imagev.C:1179-1191`, `rastvaux.C:1040-1092`, `figview.C:2866-2925`,
  `psprint.C:389-455`).

---

## 3. Every class that implements PostScript printing

These are the classes overriding at least one of `PrintPSDoc`,
`PrintPSRect`, `GetPSPrintInterface`, `DesiredPrintSize`, found by
grepping the whole 8.0 tree including `contrib` and `atkams`.
**25 classes**, plus the `view` defaults. "Lines" is the approximate
size of the print-specific code. In "Methods overridden", Doc, Rect and Interface abbreviate `PrintPSDoc`, `PrintPSRect` and `GetPSPrintInterface`; every method a class overrides is listed, including the option and origin methods.

| # | Class (superclass) | File | Methods overridden | Technique | ~Lines | In 6.3.1? |
|---|---|---|---|---|---|---|
| 1 | `textview` (view) | `atk/text/txtvps.C` (+`txtvps.h`, `txtvpse.h`, options in `textview.C:3749-3855`) | Doc, Rect, Interface(`"generic"`→this; `"text"` stitching commented out, `3786-3793`), PrintOptions, GetPrintOption | Native PS: its own AFM-based line breaker, paginator, footnotes, headers, TOC/index (section 4) | 3800 + 250 + 120 | class yes, PS no |
| 2 | `matte` | `atk/supportviews/matte.C:583-603` | Doc, Rect, Interface, DesiredPrintSize, GetPrintOrigin | Delegates to child | 25 | yes |
| 3 | `scroll` | `atk/supportviews/scroll.C:1950-1977` | Doc, Rect, Interface, DesiredPrintSize, GetPrintOrigin | Delegates to scrollee | 30 | yes |
| 4 | `scroller` | `atk/supportviews/scroller.C:1832-1852` | Doc, Rect, Interface, DesiredPrintSize | Delegates to scrolleree | 25 | **no** (8.0 class) |
| 5 | `imagev` | `atk/image/imagev.C:1179-1211`; `atk/image/ips.C` | Doc, Rect, Interface, DesiredPrintSize (= base) | Bitmap: `writePS` emits `image`/`colorimage` with RLE colormap procs registered through `PSRegisterDef`/`PSRegisterHeader` (`ips.C:246-302`) | 35 + 715 | class yes; 6.3.1 `ps.c` (674 lines) is the troff-era ancestor of `ips.C` |
| 6 | `rasterview` | `atk/raster/lib/rastvaux.C:1040-1205` | Doc, Rect, Interface, DesiredPrintSize | Bitmap: 1-bit `image` with `readhexstring` through `heximage::WriteRow`. Rect prints only the visible sub-rectangle. Doc tiles across pages. | 165 | class yes, PS no |
| 7 | `figview` | `atk/figure/figview.C:2595-2967` | Doc, Rect, Interface, DesiredPrintSize | Native PS: each `figobj::PrintObject(v, f, prefix, newstyle)` draws itself. Inset objects are recursed into through `PrintPSRect`. Doc tiles. Handles landscape and print scale. | 250 + PrintObject in 9 figobj classes | class yes (`figv`), PS methods no |
| 8 | `textflowview` (figview) | `atk/figure/textflowview.C:74-198` | Doc (no-op), Interface (NULL) + `BuildPlan()` | Turns its `figoflow` rectangles into `textps_layout_column`s for a phlumph | 125 | **no** |
| 9 | `phlumphview` | `atk/figure/phlumphview.C:713-785` | Interface(`"text"`→`textview_Layout`) | Page-layout inset: builds a multi-page `textps_layout_plan` from a list of textflow pages (with repeat) | 75 | **no** |
| 10 | `eqview` | `atk/eq/eqview.C:379-409` | Interface, DesiredPrintSize, Rect | Native PS: `eq::Parse(file,'p')` runs the equation grammar in a new PS-output mode (`eqparse.gra` 983 lines vs 449 in 6.3.1). Registers `eqFr/eqFi/eqFs` at a fixed 12 pt. | 35 + ~530 grammar | class yes (`eqv`), PS no |
| 11 | `spread` (table view) | `atk/table/psprint.C` (whole file) | Doc, Interface, Rect (DesiredPrintSize inherited from base) | Native PS: grid lines (`tabVL/tabHL`), cell text measured with AFM, embedded cells through child `PrintPSRect`. Doc tiles rows and columns over pages. | 502 | class yes, file **new** |
| 12 | `pushbuttonview` | `atk/hyplink/pshbttnv.C:1394-1460` | Interface(`"text"`→StitchString of the label; `"generic"`→this), Rect | Inline string in text; centered label when generic | 70 | yes |
| 13 | `bpv` (page break) | `atk/text/bpv.C:256-267` | Interface(`"text"`→NewPage) | Signal to textview; data object gains `haspagenum/pagenum` | 12 (+bp changes) | yes (bp has no pagenum) |
| 14 | `fnotev` | `atk/text/fnotev.C:164-175` | Interface(`"text"`→Footnote) | Signal; textview lays out the footnote text | 12 | yes |
| 15 | `headrtv` | `atk/text/headrtv.C:430-468` | Interface(`"text"`→Header) + new `GetExpandedString` | Signal; textview builds the running header/footer | 40 | `631:contrib/mit/util/headrtv` |
| 16 | `nullview` | `atk/createinset/null/nullview.C:746-787` | Interface, Doc, Rect | Native PS (example inset) | 40 | yes (`nullv`) |
| 17 | `psview` (iconview) | `atk/mit/psview.C:502-565` | Doc (no-op), Interface, Rect, DesiredPrintSize | Copies the inset's literal PostScript text inside a `psDict` | 65 | `631:contrib/mit/annot/psview` |
| 18 | `t822view` (messages→textview) | `atkams/messages/lib/t822view.C:292-334` | Doc | Pre-processes, then delegates: temporarily widens margins and cuts mail headers, calls `messages::PrintPSDoc` (i.e. textview), restores | 45 | `631:text822v`, PS no |
| 19 | `urlbuttonview` (sbuttonv) | `atk/web/urlbuttonview.C:212-263` | Interface(`"text"`→StitchText) | Builds a temporary text: underlined italic label plus an `fnote` holding the URL | 50 | **no** (web/ absent) |
| 20 | `runbuttonview` (sbuttonv) | `contrib/runbtn/rbttnv.C:224-274` | Interface(`"text"`) | Same pattern as urlbutton | 50 | **no** |
| 21 | `AWidgetView` | `atk/widgets/driver/awidgetview.C:635-684` | Interface, Doc, Rect | Emits the `slot_printImage` PS string from the widget's ASlot. **Bug:** `"generic"` test is inverted (`strcmp(...) != 0`, line 639) | 50 | **no** (widgets/ absent) |
| 22 | `AWgtFigView` | `atk/widgets/driver/awgtfigview.C:341-350` | Rect | Delegates to its figview or to AWidgetView | 10 | **no** |
| 23 | `ATextv` | `atk/widgets/lib/atextv.C:537-570` | DesiredPrintSize, Interface, Rect, GetPrintOrigin | Delegates to child textview | 35 | **no** |
| 24 | `AButtonv` | `atk/widgets/lib/abuttonv.C:816-954` | DesiredPrintSize, Interface, Rect, GetPrintOrigin | Native PS, with AFM-measured label | 140 | **no** |
| 25 | `gofigview` | `contrib/gofig/gofigview.C:2075-2160`, `1916-...` | Doc, Rect, Interface, DesiredPrintSize | Native PS, with `godict` prolog through `PSRegisterHeader` | 90 + generator | **no** |

Options-only classes: `printopts` (dialog; `PrintOptions`,
`printopts.C:161`). Classes that inherit implementations without
overriding: `linkview` (from pushbuttonview), `messages`/`typescript`/
`srctext` etc. (from textview), and `texttagv`/`textrefv` (from fnotev,
so they print **as footnotes**; see section 9).

**Insets with no PS support at all in 8.0** include zip, fad, chart/apt,
org, layout, lookz, the value/controller family (sliders, buttons), calc,
clock/time, lpair/bpair, and ness. Inside a text document these are
**silently dropped** (`txtvps.C:1194-1197`). Inside a figure they print
as an empty clipped box. As a top-level document they produce "cannot be
printed".

---

## 4. How textview lays out PostScript (`atk/text/txtvps.C`)

This is the largest piece: 3800 lines of C-style code in a `.C` file.
Apart from four small structs it uses no C++ beyond `this->` method
calls (section 6). It is a **separate formatter** that shares nothing
with the screen layout in `drawtxtv.C`.

### 4.1 Two entry points

- `textview::PrintPSDoc(f, w, h)` → `PrintPSText(self, f, w, h, 1, TRUE)`
  (`3299-3302`, body `3304-3718`): full document with pages, headers,
  footnotes, TOC and index.
- `textview::PrintPSRect(f, w, h, visrect)` (`3744-3782`): lays the text
  into a single w×h column (`CreateRectLayoutPlan`, `3720-3742`; cached in
  `cachedlayoutplan` by size) and prints only that column. Page breaks,
  headers and footnotes have no effect here (the `blonk == NULL` checks,
  e.g. `3014`). Headers and footers, and text inside other insets, use
  this path.

### 4.2 Pipeline inside `PrintPSText`

1. **Choose a layout plan** (`3363-3476`). If the very first object in
   the text (`FindViewreference(0,1)`) answers `"text"` with
   `textview_Layout`, its function supplies the plan. Otherwise the plan
   is one column, or two if the `twocolumns` option is set. Defaults:
   left/right margin `textps_DefaultMargin` = 90 pt (`txtvps.h:5`), top
   and bottom 72 pt. Columns are tagged NewPage|FootNotes|PageBreak.
2. **Create a `textps_layout_history`** (`3478-3484`; struct at
   `txtvps.h:8-38`, methods at `2574-2631`). It holds a *stack* of plans
   and the flat list of columns used so far. `NextColumn()` steps
   through the plan, wraps by `repeat`, and pops back to the previous
   plan when a non-repeating plan runs out. That is how a mid-document
   Layout inset changes the page design for a while.
3. **Lay out the text**: `LayoutText(self, history, &lstat)` (`2078-2522`)
   builds `self->cachedlayout`, a `textps_layout` of lines. Each line
   records which column it belongs to.
4. **Assign page numbers** in the "mash-the-potato" pass (`3494-3569`).
   It walks lines column by column, starts a page at each NewPage column,
   honours page-number resets from `bp` (page-break) insets, and stamps
   each `textps_locatag` (TOC or index entry) with its page.
5. **Build the TOC and index texts** (`3571-3584`). Contents: a new
   `text` from template `contenttab` (`atk/text/tpls/contenttab.tpl`)
   holding `name\tpage\n` lines. Index: `tindex::BuildIndexText(locatags)`
   (`tindex.C:529`).
6. **Emit pages** (`3586-3700`). For each page: `print::PSNewPage(n)`;
   then the header (skipped on page 1, `3630`); for each column, an
   optional `background` view `PrintPSRect`'d over the whole page
   (`3653-3660`) followed by `PrintColumn`; then the footer.
7. `register_text_defs` (`3199-3210`) defines `tL`, `tY`, and as needed
   `tU` (rule) and `tBox` (dotted box).
8. **Recurse for the TOC and index.** Each is printed as a further
   textview document with `allowsubs=FALSE`, numbered from 1, **after**
   the main text (`3702-3717`).

### 4.3 Word "slurping": the lexer and style stack

`struct textps_slurp` (`txtvps.h:176-198`) holds a growing array of
`textps_tmp_word`s, a letters buffer, a style stack, style runs, and a
**stack of lexers** (`textps_lexstate_text`, `204-216`). Each lexer reads
either a `text` object (`textps_lexer_Text`) or a C string
(`textps_lexer_CharArray`).

- `InitWordSlurper` (`927-977`) / `InitLexer` (`785-831`): push the root
  environment's style and the nested child environments at the current
  position.
- `SlurpWord` (`979-1293`) produces one "word" each call:
  - At an environment boundary it calls `PushStyle` or `PopStyle`
    (`1010-1046`). If the style name is a content or index level
    (`content::StyleNameContentLevel`, `tindex::StyleNameIndexLevel`),
    it records a locatag (`AddContentLabel`, `728-759`).
  - **Inset** (environment of type View, `1052-1199`). It finds or creates
    the child view with `dictionary::LookUp` / `matte::Create` (the same
    cache the screen view uses, `1069-1086`). Hidden styles skip the inset
    (`1088-1091`). Then:
    - `GetPSPrintInterface("text")` → `StitchText`/`StitchString` pushes
      a **new lexer**, so the inset's text flows inline (`1097-1121`).
      `NewPage`/`Header`/`Layout`/`Footnote` become a `wordflag_Spec`
      word carrying the `insetdata`, with breakability 4 (page) for
      NewPage. A Footnote also pushes a char-array lexer holding the
      superscript number in the "footnotetag" style (`1119-1162`;
      `MagicFootnoteStyle` at `885-925`).
    - otherwise `GetPSPrintInterface("generic")` → a `wordflag_View`
      word sized by `DesiredPrintSize(72,72,view_NoSet)` (`1169-1191`).
    - otherwise the inset is skipped.
  - A **tab** becomes a `wordflag_Tab` word (`1200-1212`).
  - A **plain word** runs until a space, tab, newline, style change or
    environment boundary. Widths are summed from AFM
    (`ComputeCharWidth`), trailing spaces are counted separately, and a
    newline gives breakable=2 (`1213-1258`).
  - When a lexer ends, its styles are popped and the parent lexer
    resumes. The end of the root lexer gives breakable=5 (EOF)
    (`1260-1283`).
  - Hidden-style words are discarded (`1286-1291`).

**Breakability codes** (`txtvps.h:77`): 0 no, 1 may break, 2 end of
line, 3 end of column, 4 end of page, 5 end of file.

### 4.4 Styles → `textps_style` (`PushStyle`, `320-614`)

`struct textps_style` (`txtvps.h:137-159`) resolves the ATK style
attributes into absolute values, in 1/10 pt:

| ATK style attribute (6.3.1 `style.ch` has all of these) | Handling |
|---|---|
| font size (absolute or relative, `GetFontSize`) | `realfontsize` can go negative; `fontsize` is clamped to ≥1 |
| family (`GetFontFamily`), faces (`AddFontFaces`/`OutFontFaces`) | on change: `LookUpPSFont` → `GetPSFontAFM` → `PSRegisterFont` |
| `miscflags` (`AddMiscFlags`/`OutMiscFlags`) | Underline, OverBar, StrikeThrough and DottedBox are drawn; Hidden suppresses output |
| justification (`GetJustification`) | Left, Right, Centered, LeftAndRight (the last line of a paragraph falls back to Left), LeftThenRight |
| left/right margin, indentation (`GetNewLeftMargin` etc.; LeftMargin- or LeftEdge-relative) | `ParseUnit` converts units (`142-160`) |
| script movement (`GetFontScript`) | `baselineoffset` |
| interline / interparagraph spacing | `linespacing`, `paraspacing` |
| tab stops (`GetTabChangeList`; AllClear/TabClear/Left/Right/Centered) | merged into a reference-counted `textps_tablist` |
| `GetAttribute("tabfill")` | leader string for tabs (dot leaders in the TOC) |

Defaults come from `DefaultStyle` (`219-276`): `print.bodyfont`, else
`bodyfont`, else Andy 12; justified unless the `justified` preference is
off; a tab every 36 pt.

### 4.5 Line breaking (`LayoutOneLine`, `1414-1868`)

The breaker is greedy and first-fit:

1. Measure words left-flush, placing tabs by alignment
   (`1467-1545`). Tabs are measured from the start of the line,
   including margin and indent, following a 1993 drawtxtv fix noted at
   `1467`.
2. Choose the break. Break after the last breakable word that fits.
   A word that fits nowhere is **split by characters** (`SplitSlurped`,
   `1295-1341`). A generic view wider than the line is clipped to the
   line width (`1551-1559`). There is **no hyphenation and no kerning**.
3. Adjust right and centered tab fields (`1601-1643`), then justify
   (`1645-1667`). Full justification spreads the extra space over the
   gaps after the last tab.
4. Compute line height and baseline (`1669-1711`). Views use
   `desheight` and `GetPrintOrigin` (`voff`). Text uses the fixed
   heuristic from section 2.6. The largest `linespacing` is added, plus
   `paraspacing` on the last line of a paragraph.
5. Copy the words into a `textps_line` (`txtvps.h:89-99`). For a
   Footnote word (`1801-1838`) it builds a temporary textview on the
   `fnote`, lays it out at the column width into the shared footnote
   area (`SimpleLayoutText`, `1915-2048`, with the footnote number as a
   prepended string), and registers a cleanup to destroy the textview.

### 4.6 Pagination, columns and footnotes (`LayoutText`, `2078-2522`)

The page-making loop takes one line at a time:

- **Parts.** If the line overflows the current band (part), the loop
  checks whether it fits the next band(s), both vertically and
  horizontally (the x-range is the intersection of the bands). If not,
  it retries the line narrower, using the intersection of more bands
  (`2209-2270`). The first line of a column is always placed, even if it
  overflows; it is then clipped (`clipline`).
- **Footnotes.** Footnote lines go into `stat->footnotes`. Their height
  plus an 18-point gap (`textps_FootnoteGap`) is reserved at the bottom
  of every column tagged FootNotes. When text and footnotes collide, one
  of two "grace" rules (3 in or 1 in) truncates the footnote run, and the
  rest **carries over** to the next column (`2272-2338`). At the end of
  each column the lines are copied in after a separator `lineflag_Footnote`
  line, drawn as a 72-point rule (`2369-2394`, `2964-2971`). The
  `endnotes` option turns off per-page placement. Leftover notes are
  flushed into extra columns after the text (`2459-2497`).
- **Column, page and file ends.** breakable 3 → next column; 4 → keep
  advancing to a PageBreak-tagged column; 5 → done. Running out of plan
  also stops layout (`2396-2452`).
- **Layout inset mid-document.** `ResolveLocatags` (`694-726`) sees a
  `textview_Layout` word as the line is accepted. It calls the plan
  function, pushes the plan onto the history, and registers its cleanup.
- Each accepted line also fixes the line number of every locatag whose
  style run starts in it.

### 4.7 Emitting a column (`PrintColumn`, `2904-3197`)

For each line, `tL` sets `tY` (baseline y). Fonts are switched only when
needed (`tF<n> size scalefont setfont`). For each word:

- text → `print::GeneratePSWord`;
- view → gsave/translate/clip, then `v->PrintPSRect` (`2988-3007`);
- Spec words act on the page state: NewPage sets the next page number
  (`3011-3021`); Header replaces the left/center/right strings for header
  or footer through `headrtv::GetExpandedString` (`3032-3054`).

Underline, overbar and strikethrough runs are drawn with `tU` using AFM
underline metrics. Dotted boxes use `tBox`. Tab leaders repeat the
`tabfill` string across the tab gap (`3071-3192`).

### 4.8 Headers, footers, page numbers

`struct textps_header` (`txtvps.h:224-230`) holds three strings, a
scratch `text` and a scratch `textview`. `rebuild_header` (`3232-3264`)
writes `left \t center \t right` into the scratch text with a global
style that has a center tab at w/2 and a right tab at w. Even pages swap
left and right when `swapheaders` is set. The sequence `\\n%` is replaced
by the page number (`insert_header_line`, `3212-3230`). The result is
printed with `PrintPSRect` into a 36-point band at the top (`3631-3638`)
or bottom (`3674-3681`). The default header is centered `- N -`
(`3616-3617`), not shown on page 1. There is a compile-time
`RCH_ENV` classification footer hack (`3266-3296`).

### 4.9 Table of contents and index

- During slurping, any style whose name is a content level or index
  level creates a `textps_locatag {type, name, linenum, pagenum, next}`
  (`txtvpse.h:5-14`). The name is the text the style covers, cut at the
  first newline.
- After pagination the TOC text is built from template `contenttab`.
  The index is built by `tindex::BuildIndexText`.
- Both are printed **after** the document as separate textview documents.

### 4.10 Per-textview state added for printing (`textview.H:407-410`)

`cachedlayout`, `cachedlayoutplan`, `cachedplanwid`, `cachedplanhgt`.
They are freed by `textview_DestroyPrintingLayout{,Plan}` in the
destructor (`textview.C:395-396`). `textview_InitializePS()` interns the
option atoms and is called from `InitializeClass` (`textview.C:3866`).

---

## 5. Generic fallback vs. hand-written PostScript

**8.0 has no generic fallback.** No class implements the `graphic`
drawing primitives in PostScript; the only `graphic` subclass is
`xgraphic` (`atk/basics/x/xgraphic.H`). A grep for psgraphic, printgraphic
or similar finds nothing. Every printable inset writes its own PS by
hand. The work goes into four kinds of code:

| Kind | Classes |
|---|---|
| Hand-written vector PS | textview, figview + figobj family, eqview (grammar-driven), spread, nullview, pushbuttonview, AButtonv, gofigview |
| Bitmap dump | imagev (`ips.C`), rasterview (`heximage`) |
| Pass-through of stored PS | psview, AWidgetView (`slot_printImage`) |
| Delegation / "text" signals | matte, scroll, scroller, ATextv, AWgtFigView, t822view; bpv, fnotev, headrtv, phlumphview, urlbuttonview, runbuttonview |

A comment in figview says the authors meant to write a "print-diddle
wrapper" view for rotation and scaling one day (`figview.C:2591`).
Separately, `Gifify` (`view.H:221`) reuses the PS machinery for HTML
export (`psview.C:567-600`; `htmltext.C:3805-3835`, `#if PRINTXXX`).
That is not part of printing.

**Back-port consequence.** A PostScript `graphic` subclass, in which a
view's `FullUpdate` draws into a PS drawable, would give every
un-ported inset a fallback. That would be a new design, not a port of
8.0. Its weak points are fonts and the many views that cache X-specific
state.

---

## 6. C++ dependencies and how each maps onto Class

The print path is mostly C written in `.C` files. The C++ it does use:

| Feature | Where | Mapping to 6.3.1 Class | Difficulty |
|---|---|---|---|
| Virtual methods on `view` (8 new) | `view.H:163`, `210-219` | ordinary `methods:` in `view.ch`. Every subclass that overrides them needs `overrides:` entries. | Easy, but it touches `view.ch`, the root of every view. That forces a full rebuild and fresh installed `.ih/.eh` across the tree (see `.ch` Install Propagation in memory). |
| Explicit base calls `this->view::DesiredPrintSize(...)`, `messages::PrintPSDoc(...)`, `AWidgetView::PrintPSRect(...)` | `imagev.C:1209`, `t822view.C:325`, `textview.C:3819`, `3825` | `super_DesiredPrintSize(self, ...)` etc. | Easy |
| Static class procedures (`print::PSRegisterFont`, `textview::GetUniquePlanId`, `tindex::BuildIndexText`, `content::StyleNameContentLevel`) | various | `classprocedures:` | Easy |
| **`print` becomes instantiable; stack instance with constructor/destructor (RAII)**: `print p;` in `GeneratePS` (`print.C:263`) and `psview::Gifify`; ctor pushes and dtor pops `current_print`, runs cleanups, frees tables (`printp.C:1139-1201`) | | Turn `package print` into `class print` (6.3.1 `print.ch` is a `package`, `631:atk/support/print.ch`). Use explicit `print_New()` / `print_Destroy()` with `InitializeObject`/`FinalizeObject`. Destroy explicitly on **every** return path; `GeneratePS` has only one. | Moderate. Changing package→class changes how all callers name it. Dynamic loading of `print` (`ATK::LoadClass("print")`, `framecmds.C:1615`) maps to `class_Load`. |
| Inline accessors in `print.H:143-157` | | `macromethods:` | Easy |
| Structs with constructors, destructors and member functions: `textps_layout_plan` (ctor/dtor, `textview.H:123-124`, `txtvps.C:2648-2668`), `textps_layout` (`txtvps.h:114-115`), `textps_layout_history` (ctor/dtor/`PushNewPlan`/`NextColumn`/inline `getcurplan`, `txtvps.h:28-37`) created with `new`/`delete` | txtvps.C, phlumphview, textflowview | Plain C structs plus `xxx_Create`/`xxx_Destroy`/`history_NextColumn(h)` functions. The plan constructor must be **exported** (a classprocedure on textview, or a small C helper library), because phlumphview and textflowview build plans. | Easy, but it is cross-module API |
| Default arguments: `eq::Parse(FILE*, long, long *w=NULL, long *h=NULL)` (`eq.H:95`) | eqview | Give the method all four parameters, or add `ParsePS`. In 6.3.1 `eq_Parse(self, file, w)` has two parameters (`631:atk/eq/eq.ch:73`). | Easy |
| `new textview` / `new text` / `new style` temporaries inside the layout | `txtvps.C:1828`, `3610-3612`, `3574`, `3238` etc. | `textview_New()` / `text_New()` / `style_New()` | Easy |
| `class X *` pointers in `textview_insetdata`'s union (bpv, fnotev, headrtv, texttagv, textrefv) declared in `textview.H` | | Use `struct bpv *` forward declarations in `textview.ch`. **Do not** include their headers. | Easy, apart from the `header` location (section 8) |
| Signature change on an existing virtual: `figobj::PrintObject(v, f, prefix)` → `(v, f, prefix, boolean newstyle)` in 9 classes | `figobj.H:97` and subclasses; `631:atk/figure/figobj.ch:99` | Under typed dispatch (M1) every override's signature must match. Either change all 9 `figo*.ch` and any contrib subclasses together, or add a separate `PrintObjectPS` method that defaults to `PrintObject`. | Moderate: mechanical but wide |
| ASlot/AFormula operator overloading and function-call slots (`(*pimage)(this)`, `imagePS = *pimage`) | `awidgetview.C:660-664` | n/a: the widgets framework does not exist in 6.3.1 | Out of scope |
| Static/global constructors | none in the print path. Init is the lazy `ATKinit` (`print.C:275`, `print_EnsureClassInitialized` at `936-939`) | Class `InitializeClass` already runs on load | Easy |
| Templates, exceptions, multiple inheritance, references | **none in the print path** (grep of print.*, printp.C, txtvps.*) | | |

**Structurally hard items:**

1. **Package → class for `print`, with a global "current job" chain.**
   This is a real change to the shape of the API. A simpler C design is
   one static `struct printjob *current` inside `print.c`, with
   `print_BeginJob(view)` / `print_EndJob(filename)` classprocedures.
   No instance objects would be needed, and nothing in 8.0 really needs
   nested jobs.
2. **Adding methods to `view`.** Every class's installed `.eh/.ih` must
   be regenerated. The change is wide but mechanical, and it is the kind
   of change the M1–M4 rollouts already handled.
3. **The ownership web of temporary views.** Footnote textviews, header
   textviews, textflow page views and layout plans are created during
   layout, pointed to by the layout, and freed by `PSRegisterCleanup`
   callbacks after the file is written. In C nothing frees them
   automatically. Keep the cleanup-callback design as it is; it is
   already C-shaped.
4. **LP64 hazards to watch.** These are not C++ issues, but they bite in
   the revival:
   - `frame_PrintCmd`/`printopts`/`tindex` do `pmode = (int)usepsstr`
     (pointer truncated to int) to tell an integer rock from a string
     (`framecmds.C:1594`).
   - `GetPrintOption` returns strings as `long`. That is fine on LP64,
     but needs real prototypes.
   - `printp.C`'s AFM reader uses `sscanf`/`fscanf` with `%d` into `int`,
     which is fine. Audit for `%d` into `long`; see the LP64 scanf note.

---

## 7. Diff against 6.3.1

| Area | 6.3.1 | 8.0 | Back-port change |
|---|---|---|---|
| `view` | `Print(file, processor, finalFormat, topLevel)` only (`631:atk/basics/common/view.ch:121`); no `GetPrintOrigin` | adds `GetPrintOrigin`, `GetPSPrintInterface`, `DesiredPrintSize`, `PrintPSDoc`, `PrintPSRect`, `PrintOptions`, `GetPrintOption`, `SetPrintOption`, plus `view_printopt{,list}` | 8 methods, 2 structs, option table init (`view.C:53-97`) |
| `dataobject` Get/Put property list | **present** (`631:atk/basics/common/dataobj.ch:58-59`) | same | none |
| `environ` printer helpers | none | `GetPrinter/PutPrinter/DeletePrinter` (`environ.H:45-47`, `environ.C:92-103`) | trivial; inline as `environ_Get("LPDEST")` |
| `print` | `package`: `ProcessView`, `InitializeClass`, `GetPrintCmd`, `LookUpColor` (`631:atk/support/print.ch`); PS mode just calls `view_Print(v,f,"PostScript","PostScript",1)` (`631:atk/support/print.c:261-264`); no preview-PS check, no tofile | class with instances; 13 new procedures; `printp.C` (1763 lines) **new file**; tofile/psfile handling; `SetPrinterType(…, view)` reads the `printer` option | largest support change |
| AFM data | none | `atk/support/afm/` (28 AFMs + `afmmangle.c` + Imakefile) **new dir**, installed to `$ANDREWDIR/lib/afm` | copy and install |
| `textview` | troff only (`txttroff.c`) | `txtvps.C` (3800), `txtvps.h` (237), `txtvpse.h` (16) **new files**; layout-plan structs and `textview_insetdata` in `textview.H`; 4 cache fields; option code; `GetUniquePlanId` | port txtvps as C (it is mostly C already) |
| `texttroff` | `txttroff.c` (1978 lines) | `texttroff.C` (1710 lines); reads options through `GetPrintOption` | optional |
| `bp`/`bpv` | no page number, no Read/Write | `haspagenum/pagenum`, datastream "Version 2" (`bp.C:55-95`), menus (`bpv.C:45-185`) | needed for page-number resets; compatible body addition (see section 8 item 6) |
| `header`/`headrtv` | in `631:contrib/mit/util/` | moved into `atk/text/`; new `GetExpandedString` (`headrtv.C:443-468`); `PrintLine` now writes to a buffer, not a FILE (`headrtv.C:333`) | see section 8 |
| `fnote`/`fnotev` | present (`CloseAll` exists) | + `GetPSPrintInterface` | small |
| `content` / `tindex` | style-name lookups are file-static or per-instance (`631:atk/text/content.c:635`, `tindex.c:282`) | public statics `StyleNameContentLevel`, `StyleNameIndexLevel`, `BuildIndexText`; `PrintIndex(view, useps)` | expose 3 procedures, write `BuildIndexText` |
| template `contenttab.tpl` | absent | `atk/text/tpls/contenttab.tpl` | copy |
| `figure` | `figobj_PrintObject(v,f,prefix)`; `ToPrintPix*`, `SetPrintRect` exist (`631:atk/figure/figv.ch:131-148`) | `newstyle` parameter; `FromPrintPix*`; figview PS methods; new classes `figoflow`, `textflow`, `textflowview`, `phlumph`, `phlumphview` | PS methods plus signature; phlumph/textflow optional |
| `eq` | `eqparse.gra` 449 lines, troff only | 983 lines with PS mode `'p'` | port the grammar additions |
| `image` | `ps.c` `writePS` (674 lines), troff passthrough | `ips.C` (715 lines) with `imagev_REGISTERED_POSTSCRIPT` mode | diff and merge |
| `raster` | `heximage_WriteRow` exists (`631:atk/raster/lib/heximage.ch:53`) | rasterview PS methods | small |
| `table` | `print.c` (troff) | `psprint.C` **new** | port |
| `matte`, `scroll` | present | delegating PS methods | small |
| `frame` | Print/Preview call `print_ProcessView(v, 1\|0, …)` (`631:atk/frame/framecmd.c:1608`, `1629`) | useps argument, PS default | small |
| `ezprint` | `631:atk/ezprint/ezprinta.c` (troff modes) | `-M`, `-L`, `-%`, `-g`, `-o/-f`, `-c`, `-E`, `-F`, `-P` options mapped to `SetPrintOption` | moderate |
| `printopts` dialog | absent | `atk/textobjects/printopts.C` (763 lines), behind `PRINTER_SETUP_DIALOG_ENV` | optional |
| style flags OverBar/StrikeThrough/DottedBox, `GetAttribute`, `GetTabChangeList` | **present** (`631:atk/support/style.ch:189-196`, `272`, `278`) | same | none |
| `nestedmark` `GetChild`/`GetNextChild`/`Eval`, `text_FindViewreference`, `ReadTemplate`, `SetGlobalStyle` | **present** | same | none |

**Classes and files with no 6.3.1 counterpart:** `printp.C`, `txtvps.C`,
`txtvps.h`, `txtvpse.h`, `table/psprint.C`, `figoflow`, `textflow`,
`textflowview`, `phlumph`, `phlumphview`, `scroller`, `printopts`, all of
`atk/widgets` (AWidgetView, AWgtFigView, AButtonv, ATextv), `atk/web`
(urlbuttonview, htmltext), `contrib/gofig`, `contrib/runbtn`, and
`atk/support/afm`.

---

## 8. Other 8.0 changes a back-port would drag in

Grouped by how unavoidable they are.

**Required for any working PS path:**

1. `view` API additions (section 2.1), including `GetPrintOrigin`.
2. `print` rebuilt as a job context, plus the whole of `printp.C`: AFM
   parser, encodings, prolog and registry. It depends only on `fontdesc`
   getters (`GetFontFamily/Size/Style`, present in
   `631:atk/basics/common/fontdesc.ch:83`) and `environ`.
3. The AFM files, the `afmmangle` naming scheme, and an install rule.
4. `txtvps` plus the textview header additions. It relies only on
   existing 6.3.1 text, style, environment, dictionary and matte APIs,
   which were checked above. It needs `fnote::CloseAll` (present).

**Required for full text features:**

5. **`header`/`headrtv` location.** txtvps includes `header`/`headrtv`.
   In 6.3.1 they live in `contrib/mit/util`, so `atk/text` would depend
   on `contrib`. Options: move them into `atk/text` as 8.0 did, or make
   the Header case optional or loaded by name. headrtv also needs
   `GetExpandedString` and the `PrintLine` refactor.
6. `bp` page-number data, written as a `Version 2` line plus a flag
   line inside the `bp` body. Despite the name this is not a format
   break: 6.3.1's `bp` inherits `dataobject__Read`
   (`631:atk/basics/common/dataobj.c:54`), which skips everything up to
   `\enddata`, so older readers ignore the page number. 8.0 writes the
   body into every page break, even with no page number set.
7. `content`/`tindex` procedures, `BuildIndexText`, and
   `contenttab.tpl`.

**Per-inset, needed only for each inset you want printable:**

8. figure: the `PrintObject` signature change (wide) and `FromPrintPix*`
   inlines.
9. eq: the PS grammar mode and the `Parse` width/height outputs.
10. image: the `ips.C` registered-PS changes.
11. table: `psprint.C`, which uses spread internals (`spread_Width/Height`,
    `ComputeRowSizes`, `writingFont`, `grayPix`). Check that these exist
    under the same names in 6.3.1's `spread.c`.
12. matte, scroll and pushbutton delegates (small).

**Optional:** printopts dialog; phlumph/textflow page-design insets;
ezprint option flags; `t822view`-style mail preprocessing for messages.

**Not needed:** widgets, web, gofig, runbtn, the color manager, and
`Gifify`.

---

## 9. Unknowns and things not verified

- **Nothing was compiled or run.** I have not checked that 8.0's output
  renders correctly in Ghostscript, or how good the output is.
- **Inset vertical placement.** With the default `GetPrintOrigin` (0,0),
  txtvps computes `voff=0`, so the inset hangs entirely *below* the
  baseline (`txtvps.C:1680-1685`, `2996`). That matches the screen
  meaning of `GetOrigin` as I read it, but I have not checked it against
  real output. txtvps also passes `GetPrintOrigin` a width and height in
  1/10-pt units while treating the returned y as points. This looks
  inconsistent, and possibly buggy for views that override it.
- **`texttagv`/`textrefv`** inherit `fnotev::GetPSPrintInterface`, so
  they would presumably print as numbered footnotes. The
  `textview_TextTag/TextRef` enum values are never used. Not confirmed
  at runtime.
- **`AWidgetView::GetPSPrintInterface`** has an inverted `strcmp` test
  (`awidgetview.C:639`). Irrelevant for a back-port, but it shows this
  code is lightly tested. 8.0 itself says "not extensively tested".
- **`swapheaders`** reads the `Duplex` env and preference
  (`textview.C:3790-3800`); probably a copy-paste bug.
- **`PSRegisterDef` first-wins.** eqview registers `eqFr` and friends at
  a fixed 12 pt, so equations at other sizes may be wrong. I have not
  checked whether `eqparse.gra` scales around this.
- **Header text in txtvps** (`3266-3296`) and the use of
  `GetExpandedString`: I did not trace `headrtv`'s `PrintLine`/`%`
  expansion grammar in detail.
- **`ips.C` vs 6.3.1 `ps.c`.** The files were compared only by size and
  entry points, not diffed line by line.
- **spread internals.** I did not check that `psprint.C`'s use of
  spread internals (`spread_Width/Height`, `ComputeRowSizes`,
  `InitializeGraphic`, `writingFont`) matches 6.3.1's `spread.c`.
- **`eqparse.gra`.** I did not check how the 8.0 grammar's parser object
  (`eqp->Parse(eq::Lex, eqp)`) differs from 6.3.1's `eqparse_New()`
  parser glue.
- **AFM coverage.** 28 of the standard 35 LaserWriter fonts ship. I did
  not check which families' Bold/Italic variants are missing (e.g.
  Helvetica-BoldOblique, the Narrow faces, ZapfChancery). A missing AFM
  makes `GetPSFontAFM` return NULL, and **txtvps does not check for
  NULL** before dereferencing `afm` (e.g. `ComputeCharWidth`), so a
  missing AFM probably crashes.
- **Line counts** in section 3 are approximate, taken from function
  boundaries.
- I did not look at how `print::ProcessView`'s `SetPrinterType` behaves
  without a spool directory on macOS. It probably falls back to the
  `printertype` config default `psc`, which passes the PS check.
