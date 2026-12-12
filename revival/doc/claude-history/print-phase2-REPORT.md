# print-phase2 REPORT

## 1. Status

Stopped at **Gate 3** (rebuilt by the orchestrator, tests run). Sections 10 to
12 are Gate 3; sections 6 to 9 are Gate 2. Sections 2 to 5 are the Gate 1 design, kept as written; wdc's
answers and the Gate 2 work are in sections 6 to 9, and where they differ the
later section wins (BeginJob/EndJob signatures, raster sizing, printdev
position in SUBDIRS).

## 2. What I read

`sonnet-playbook.md`, `print-phase2-prompt.md`, `pdf-printing-design.md`
(sections 2, 3, 4, 6, 8), `postscript-printing-model.md` (2.1, 2.2, 2.4,
2.7), the phase 1 report, then the current 6.3.1 sources:
`basics/common/view.ch/.c`, `support/print.ch/.c`, `supportviews/matte.*`,
`scroll.*`, `oscroll.*`, `frame/framecmd.c`, `createinset/null/nullv.*`,
`raster/cmd/rasterv.ch`, `rastvaux.c`, `lib/heximage.c`, `printdev/*`, and
8.0's `view.C`, `matte.C`, `scroll.C`, `nullview.C`, `rastvaux.C`,
`printp.C` (paper sizes).

## 3. Gate 1 design

### 3.1 `view.ch` additions

Tried for real: I copied `view.ch` to the scratchpad, added the text below
and ran `build/bin/class -s -pe` on it. It generates cleanly. The eight new
methods get dispatch slots 59 to 66; no existing slot moves (diff of the
generated `view.ih` shows only additions plus the new `view_VERSION`).

Before `class view` (after `#include <graphic.ih>`):

```c
struct printdev;                   /* forward only: no printdev headers */

struct view_printopt {
    struct atom *name, *type;
    char *label;
};
struct view_printoptlist {
    struct view_printopt *list;    /* array */
    int numoptions;
    struct view_printoptlist *parent;
};
```

At the end of `methods:` (after `WriteSelection`):

```c
    PrintDevDoc(struct printdev *d, long pagew, long pageh);
    PrintDevRect(struct printdev *d, long logw, long logh, struct rectangle *visrect);
    GetDevPrintInterface(char *type) returns void *;
    DesiredPrintSize(long w, long h, enum view_DSpass pass, long *dw, long *dh);
    GetPrintOrigin(long w, long h, long *x, long *y);
    PrintOptions() returns struct view_printoptlist *;
    GetPrintOption(struct atom *opt) returns long;
    SetPrintOption(struct view_printopt *opt, long value);
```

Defaults in `view.c` (follow 8.0's `view.C`; new includes `environ.ih`;
`atom.ih` is already there):

| Method | Default |
|---|---|
| `PrintDevDoc` | nothing (does not call `print_NewPage`, so the job counts zero pages) |
| `PrintDevRect` | nothing |
| `GetDevPrintInterface` | `NULL` |
| `DesiredPrintSize` | calls `view_DesiredSize` and returns its sizes (pixels read as points) |
| `GetPrintOrigin` | 0, 0 |
| `PrintOptions` | the static 6-entry list below, `parent` NULL |
| `GetPrintOption` | per option, below |
| `SetPrintOption` | `printer`: `environ_Put("LPDEST", s)`, or `environ_Delete` if empty. Everything else: `dataobject_Put(name, A_printoption, value)`; strings are copied and the old copy freed |

The six options (atoms interned in `InitializeClass`, as 8.0): `printer`
(string), `psfile` (file), `tofile` (boolean), `landscape` (boolean),
`scale` (int, percent), `papersize` (string). `GetPrintOption` looks first
at the dataobject property list (`dataobject_Get(dobj, opt, &A_printoption,
&v)`), then:

- `printer`: `$LPDEST`, `$PRINTER`, preference `printer`, else `""`. 6.3.1's
  `environ` has no `GetPrinter`/`PutPrinter`, so I use the same two
  variables `print.c` already reads.
- `psfile`: `<WantInformation("filename")>.ps`, else `output.ps`.
- `tofile`: preference `PrintToPSFile` (FALSE).
- `landscape`: `!GetProfileSwitch("Portrait", TRUE)`.
- `scale`: `GetProfileInt("PrintScale", 100)`.
- `papersize`: preference `PaperSize`, else `"letter"`.

String results are static and are returned as `long` (LP64 safe; the `long`
return is typed, so no truncation). `psfile` and `tofile` are kept for the
future print-to-file feature; phase 2 does not use them.

**Conflicts in the tree.** I grepped all of `src/` (`.c .ch .h .ih`
including `contrib`, `ams`, `atkams`) for all eight names plus
`view_printopt` and `view_printoptlist`: **no hits**. No subclass defines a
method, macromethod or data member with any of them. Near misses that are
not conflicts: `aptv_SetPrintOrigin`, `aptv_SetPrintOptions`,
`chartobj_SetPrintOptions` (different names), the `printopts` class
(different name, no such method), rasterview's `SetPrintSizeCommand`
(static).

### 3.2 `print.ch` job API, and how `print.c` reaches `printdev`

New in `print.ch` (after the existing `#define`s):

```c
struct printdev;                       /* file-scope forward declaration */
#define print_BACKENDPDF 0
#define print_BACKENDPS  1
#define print_UsualPageNumbering (-32767)
#define print_PRINTAUTO   4            /* ProcessView modes: see 3.3 */
#define print_PREVIEWAUTO 5
#define print_NOPAGES (-2)             /* ProcessView result */

classprocedures:
    BeginJob(struct view *v, int backend, char *filename, char *title) returns struct printdev *;
    NewPage(long pagenum) returns boolean;
    EndJob() returns boolean;
    GetPageSize(long *w, long *h);     /* logical page, points */
    PageCount() returns long;
    RegisterCleanup(void (*func)(void *rock), void *rock);
```

**Deviation from the prompt (question 1).** The prompt says
`BeginJob(view, backend)` and `EndJob(filename)`. Phase 1's devices take the
output path in `Open(filename, title)`, and `pdfdev` opens the file at
`Open`. So the path has to be known at `BeginJob`. I propose
`BeginJob(view, backend, filename, title)` and `EndJob()` with no argument.
The alternative (BeginJob writes to a private temp file and EndJob moves it
to `filename`) writes the file twice and adds a rename-or-copy path, for no
benefit.

One static current job: `{dev, backend, physw, physh, scale, pages, inpage,
cleanups[]}`. `BeginJob` while a job is active fails (stderr message,
NULL); 6.3.1 never prints re-entrantly.

- `BeginJob`: reads `landscape`, `papersize`, `scale` with
  `view_GetPrintOption`; paper name or `WxH[in|cm|mm|pt]` parsed with
  `strtod` (no scanf), same names as 8.0's `pagesizelist`; unknown name
  warns and uses Letter. `class_NewObject("pdfdev" | "psdev")`, then
  `printdev_Open`. NULL on any failure (device destroyed).
  `scale <= 1` or 100 means 1.0. Logical page = physical / scale.
- `NewPage(n)`: ends the open page, `BeginPage(physw, physh)`,
  `Scale(s, s)` if s != 1, counts the page, returns TRUE (FALSE only with
  no job). `n` is recorded for the later `bp` work.
- `EndJob`: ends the open page, `printdev_Close`, destroys the device, runs
  the registered cleanups in reverse order on every path (also when
  `Close` failed), clears the job, returns `Close`'s result.

**Landscape (question 4).** I propose a landscape MediaBox (width and
height swapped, no rotate), not 8.0's portrait page plus `90 rotate`. Viewers
and `lpr` then show it upright. Logical page size for the view is the
swapped physical size divided by scale. Phase 1's page 6 already proved
`BeginPage` with a landscape size renders correctly in both devices.

**Reaching `printdev` from `print.c`.** `print.c` does
`#include <printdev.ih>` and calls the typed macros (`printdev_Open`,
`printdev_BeginPage`, ...). Those are plain vtable calls through the object
the job created with `class_NewObject("pdfdev")`, so nothing needs linking:
`print` is a dynamically loaded `.do` (`print.do`; `nm` shows no
`print__*` in `runapp`), `pdfdev.do` and `psdev.do` are loaded by name at
run time from `dlib/atk`.

**Build-order conflict.** `print.c` (in `atk/support`) and
`rastvaux.c` (in `atk/raster`, which is in `BASICS`) need the installed
`printdev.ih`, but `printdev` is listed after both in `src/atk/Imakefile`'s
`SUBDIRS`. On a clean `make World` they would not find the header. The
`printdev` sources include only `andrewos.h`, `class.h`, `util.h` and
`zlib.h` (checked), all from `overhead`, so it can build first. Proposal:
put `printdev \` at the front of `SUBDIRS` (before `$(BASICS)`) and delete
it from where phase 1 put it. One tracked line moves. (Question 2.)
`printdevtest.test` and the new test are not part of `all`, so their
dependence on later headers does not matter.

### 3.3 PDF versus troff, and the "no pages" case

`print_ProcessView` gets a PDF branch placed after the document base name
is computed and before the troff temp file is made.

Modes: existing `print_PRINTPDF` (2) and `print_PREVIEWPDF` (3) mean "PDF
only". New `print_PRINTAUTO` (4) and `print_PREVIEWAUTO` (5) mean "choose by
the `PrintMethod` preference": `pdf`, `troff` or `auto` (default `auto`).
Modes 0, 1, 128, 129 and 42424 and every other caller (help, typescript,
tindex, ezprint, readscr) are untouched. The frame passes the AUTO modes.

PDF branch steps: `mkstemps("/tmp/<base>.XXXXXX.pdf")`; `BeginJob(v,
print_BACKENDPDF, tmp, title)`; `GetPageSize`; `view_PrintDevDoc`;
`pages = PageCount()`; `ok = EndJob()`. Then:

| Result | Action |
|---|---|
| `BeginJob` NULL, or `!ok` | unlink temp, message on stderr, return -1 |
| `pages == 0` | **unlink temp (never an empty PDF)**, return `print_NOPAGES` |
| otherwise | `print_ProcessPDF(tmp, mode, dofork, prarg, TRUE)`; print removes the file after `lpr`, preview leaves it (the viewer needs it; existing `ProcessPDF` behaviour) |

Policy by `PrintMethod`:

- `pdf` (and the PDF modes): `NOPAGES` is returned to the caller.
- `auto`: PDF first. On `NOPAGES` fall back to troff only if a `troff`
  executable is on `PATH` (a small `access()` loop); otherwise return
  `NOPAGES`. On this machine that means text documents report "cannot be
  printed as PDF yet" until phase 3, instead of running a troff pipeline
  that cannot work (troff-printing-model T§6). Where troff exists, nothing
  regresses. (Question 3.)
- `troff`: today's behaviour exactly.

`frame_PrintCmd` / `frame_PreviewCmd` in `framecmd.c` switch from modes 1/0
to `print_PRINTAUTO` / `print_PREVIEWAUTO` and read the result: 0 shows
"Print request submitted." / "Preview window should appear soon.";
`print_NOPAGES` shows "This document cannot be printed as PDF yet."; other
failures show "Print request failed." (today the message claims success
whatever happened). The menu entries (`File~10,Print~23`, `Preview~21`) and
proctable names do not change. The frame's view is normally a `scroll`
around the real view, which is why delegation (3.4) is part of this phase.

### 3.4 Delegation: `matte` and `scroll`

Both add overrides for all eight methods and forward to the single child
(`matte->child`, `scroll->scrollee`); with no child, call the `super_`
default. Written with the typed macros:

```c
void matte__PrintDevDoc(struct matte *self, struct printdev *d, long w, long h)
{
    if (self->child != NULL)
	view_PrintDevDoc(self->child, d, w, h);
}
```

and the same shape for `PrintDevRect`, `GetDevPrintInterface` (returns the
child's, else NULL), `DesiredPrintSize`, `GetPrintOrigin`, `PrintOptions`,
`GetPrintOption`, `SetPrintOption`. No border offsets (matte's screen
`GetOrigin` adds 1; the print version, like 8.0's, does not). The prompt
asks for the option methods too, which 8.0 did not delegate; it is needed so
a scroll in front of a text view reads that view's dataobject options.

Notes: 6.3.1 has no `scroller` class. `oscroll` (a `scroll` subclass) keeps
its own `scrollee` member, so inherited delegation would read the parent's
empty field; nothing in the tree uses `oscroll` (only a class-name check in
`scroll.c`), so I will leave it alone (question 6).

### 3.5 `nullview` and `rasterview`

Coordinates, as P§2.7: points, origin bottom-left, y up. For
`PrintDevRect` the caller has already translated to the inset's bottom-left
and clipped; `visrect` is in that frame and its `top` is the upper y edge,
so it spans y in [top - height, top]. A NULL `visrect` means all.

**nullview** (`nullv.ch/.c`, new overrides `PrintDevDoc`, `PrintDevRect`,
`GetDevPrintInterface`):

- `GetDevPrintInterface("generic")` returns `self`, else NULL.
- `PrintDevRect(d, w, h, visrect)`: `Save`, black, line width 0.5, diagonal
  from (w, 0) to (0, h), `Stroke`; for each dot a filled 10 x 7 rectangle
  whose upper-left corner is (x, h - y) (the 8.0 "blot": `Rect(x, h-y-7, 10,
  7)`, `Fill`); `Restore`. Dot coordinates are screen pixels read as points,
  y flipped, as in 8.0.
- `PrintDevDoc(d, pw, ph)`: `print_NewPage(print_UsualPageNumbering)`; margin
  36 pt if the page is at least 144 pt in both directions, else 0; `Save`,
  `ClipRect` to the margin box, `Translate` to its corner, `PrintDevRect`
  with the box size and a full `visrect`, `Restore`. One page.
- The existing troff `Print` is untouched.

**rasterview** (`rasterv.ch` overrides; code in `rastvaux.c`):

- Size in points: `w_pts = (width * xScale + UNITSCALE/2) / UNITSCALE` over
  `ViewSelection` (same for height). `DesiredPrintSize` returns these (0, 0
  with no image).
- `GetDevPrintInterface("generic")` returns `self`.
- `PrintDevDoc`: as 8.0: 36 pt margins when the page is at least 144 pt,
  tile the image over pages left to right, top to bottom, each tile
  `print_NewPage`, `Save`, `ClipRect(marginw, marginh, areaw, areah)`,
  `Translate(marginw - posx, marginh + posy + areah - hpts)`, `PrintDevRect`
  with `visrect = {posx, hpts - posy, areaw, areah}`, `Restore`. A small
  image prints once, top-left aligned. No image: no pages (so "cannot be
  printed" applies).
- `PrintDevRect`: convert `visrect` to raster pixels (clamped to
  `ViewSelection`), fetch rows with `pixelimage_GetRow` into a heap buffer
  sized by the row width (the troff code's `short buf[300]` limit is not
  repeated), expand 1 bit to 8-bit gray (bit set = black unless
  `raster_INVERT`, matching `heximage_WriteRow(..., !INVERT)`; MSB is the
  left pixel), and call `printdev_Image(x0, y0, vw*xd, vh*yd, vw, vh, 1,
  gray)` with `xd = xScale/UNITSCALE` and
  `x0 = (vleft-left)*xd`, `y0 = (top+height-vbottom)*yd`. Doubles, not
  8.0's truncated `long` offsets.
- Two 8.0 defects not copied: the visible-pixel conversion ignores
  `ViewSelection`'s left/top offset, and the troff `Print` writes the
  shrink-to-fit scale back into the dataobject (my `PrintDevDoc` never
  mutates it). Whether to shrink the default-scale image to fit the page
  as the troff path does, or tile as 8.0 does, is question 5; I propose
  tiling.

### 3.6 Test driver, link line, checks

New `src/atk/printdev/printjobtest.c`, built on demand like `printdevtest`:

```
TESTLIBS = (same as printdevtest: libbasics.a liberrors.a libutil.a libafs.a libclass.a)
printjobtest.test: printjobtest.c
TestingOnlyTestingRule($(TESTLIBS),$(TESTSYSLIBS))     # TESTSYSLIBS empty
```

I checked with `nm -u`: `rasterv.do`, `raster.do`, `rastimg.do`,
`nullv.do`, `null.do`, `heximage.do` and `print.do` reference only libc
beyond what the class system supplies, so no further libraries are needed.
It does `class_Init(AndrewDir("/dlib/atk"))`, then loads everything by name.
Needs `make install` in `printdev`, `support`, `raster/cmd`,
`createinset/null` first, plus the full rebuild for `view`.

Subcommand-free, one run: `printjobtest.test <outdir> [raster-file]`
(default `$ANDREWDIR/lib/rasters/cube.raster`). It runs, and prints
PASS/FAIL per item:

1. nullview with five dots, PDF and PS jobs: 1 page each; file starts
   `%PDF-` / `%!PS`.
2. rasterview from a `.raster` file (read with `class_NewObject` on the
   `\begindata{raster,id}` name, then `dataobject_Read`): PDF and PS, 1
   page.
3. Same raster with `xScale`/`yScale` raised so tiling gives a known page
   count (expected computed from the same formula): page count matches.
4. Options: `SetPrintOption` landscape + `papersize a4`: MediaBox in the
   PDF is `0 0 842 595`; `scale 50`: `GetPageSize` doubles.
5. Delegation: the nullview wrapped in a `scroll` and in a `matte`
   (`matte` child field set directly to avoid `Create`): same page count
   and the same page bytes as the bare view. If `scroll_SetView` cannot be
   used without a window, I fall back to the field and say so.
6. No pages: a plain `view` through `print_ProcessView(print_PRINTPDF)`
   returns `print_NOPAGES` and no `/tmp/<base>.*.pdf` is left.
7. `ProcessView` success path with `dofork` 0, run under a scratch `HOME`
   whose `preferences` has `PDFPrintCommand: cp %s <outdir>/via-pv.pdf`
   (never the real `~/preferences`): the copy exists, is identical in
   size to a direct job's output, and the temp file is gone.
8. **Write failure (deferred from phase 1)**: last, because it is
   process-wide. `/dev/full` is unusable (phase 1 found `fopen` fails in
   the sandbox, and macOS has none). Instead: `setrlimit(RLIMIT_FSIZE,
   1024)` with `SIGXFSZ` ignored, after the job is opened. I tried it in a
   scratch C program here: `fwrite` of 8192 bytes returns 1024, `ferror`
   is set, errno `File too large`. The driver runs a raster job, asserts
   `EndJob()` returns FALSE, and asserts a registered cleanup callback
   still ran. Same for `psdev`.

External checks, as phase 1 (scripts in `revival/tests/print-tests/`,
reusing phase 1's `xrefcheck.py` and `pngcmp.py` ideas): `gs ... nullpage`
exit 0 and empty stderr on every PDF and PS; `xrefcheck` on PDFs;
`SOURCE_DATE_EPOCH` byte-identical reruns; render to PNG. Neither
document type has text, so correctness of the raster is checked by pixels:
render the PDF page at known dpi, compare a downsampled crop against the
source bits (orientation and polarity; a flipped and an inverted
comparison must score worse), and compare the PDF render against the PS
render per page as in phase 1.

### 3.7 GUI test for wdc (prepared at Gate 3, designed now)

A script `revival/tests/print-tests/ez-print-gui-test` creates a scratch
directory with its own `HOME` containing a `preferences` file:

```
PDFPrintCommand: cp %s <scratch>/printed.pdf
PDFPreviewCommand: cp %s <scratch>/previewed.pdf
PrintMethod: pdf
```

copies a raster file into the scratch directory, and launches
`runapp ez <copy>` from Terminal.app. wdc runs File > Print, then File >
Preview; the script (run again afterward) checks both PDFs with `gs`
`nullpage`, reports page counts, renders PNGs to look at, and also checks
that opening a plain text file and choosing Print gives the "cannot be
printed as PDF yet" message and creates no file. Nothing is sent to a
printer and Preview.app is not involved.

### 3.8 Files I expect to touch

Tracked, edited:

| File | Change |
|---|---|
| `src/atk/Imakefile` | move `printdev` to the front of `SUBDIRS` |
| `src/atk/basics/common/view.ch`, `view.c` | 3.1 |
| `src/atk/support/print.ch`, `print.c` | 3.2, 3.3 |
| `src/atk/supportviews/matte.ch`, `matte.c`, `scroll.ch`, `scroll.c` | 3.4 |
| `src/atk/frame/framecmd.c` | modes and messages (3.3) |
| `src/atk/createinset/null/nullv.ch`, `nullv.c` | 3.5 |
| `src/atk/raster/cmd/rasterv.ch`, `rastvaux.c` | 3.5 (plus `#include <printdev.ih>`, `<print.ih>`) |
| `src/atk/printdev/Imakefile` | the `printjobtest.test` rule |

New: `src/atk/printdev/printjobtest.c`;
`revival/tests/print-tests/` scripts (3.6, 3.7); this report; at Gate 3
`print-phase2-session.diff` in the tree root. Optional, if you want it:
document `PrintMethod`, `PDFPrintCommand`, `PDFPreviewCommand`, `PaperSize`
in `src/atk/support/printing.pr` (question 7).

What the Gate 2 full rebuild must produce: new `view`/`matte`/`scroll`/
`frame` in a relinked `runapp`; regenerated `.ih`/`.eh` tree-wide;
`print.do`, `nullv.do`, `rasterv.do`; `printdev` built first.

## 4. Other findings

- Compile-time check at Gate 2 will be possible for `print.c`, `nullv.c`,
  `rastvaux.c` without a full build, because the installed `printdev.ih`
  already exists in `build/include/atk/`. `view.ch` consumers cannot be
  compiled against the new `view.ih` without installing it, so I will
  check the new `.ch` files with `class` into the scratchpad only.
- Typed dispatch makes `struct printdev *` parameters appear as `void *` in
  the call macros but typed in the `.eh` prototypes; subclasses written with
  `struct printdev *` match.
- `ProcessPDF` leaves the PDF behind for Preview (only print mode removes
  it), so `/tmp` accumulates preview files. Existing behaviour; noted.

## 5. Questions for wdc

1. `BeginJob(view, backend, filename, title)` and `EndJob()` instead of
   `BeginJob(view, backend)` and `EndJob(filename)`, because the devices
   open the file at `Open`. Agreed?
2. Move `printdev` to the front of `src/atk/Imakefile`'s `SUBDIRS` (needed
   by `print.c` and `rastvaux.c` on a clean build). Agreed?
3. Menu policy: `PrintMethod` preference (`pdf`/`troff`/`auto`, default
   `auto`); `auto` tries PDF and falls back to troff only when a `troff`
   exists on `PATH`. Agreed, or should `auto` never fall back?
4. Landscape as a swapped MediaBox with no rotation (8.0 rotated a portrait
   page). Agreed?
5. Raster top-level print: tile at the stored scale as 8.0 does (my plan),
   or shrink the default-scale image to fit one page as the troff path does?
6. Leave `oscroll` alone (unused, shadows `scrollee`)?
7. Add the PDF/paper preferences to `support/printing.pr` now, or leave docs
   for a later phase?

## 6. Decisions after Gate 1 (from wdc)

1. `BeginJob(view, backend, filename, title)` and `EndJob()`: done as in 3.2.
2. `printdev` moved to the **front** of `SUBDIRS` in `src/atk/Imakefile`
   (before `$(BASICS)`). Verified first: `printfont.c`, `printdev.c`,
   `pdfdev.c`, `psdev.c` include only `andrewos.h`, `class.h`, `util.h`,
   `winansi.h`, `zlib.h` and each other's `.ih`, so no `atk/basics` header
   is needed.
3. `PrintMethod`: done (`print.c`, `ProcessView`).
4. Landscape: swapped MediaBox, no rotation (also `psdev`, via `BeginPage`'s
   page size).
5. Raster sizing: the printed region is `ViewSelection`. At the default scale
   (`xScale == yScale == raster_UNITSCALE/2`, the troff test) the image is
   shrunk proportionally to fit (page minus 36 pt margins), never enlarged.
   An explicit scale is honoured exactly and tiled over pages if it does not
   fit. No scale is ever written back. `PrintDevRect` fills the rectangle the
   parent gives (points per pixel = `logw/width`). `DesiredPrintSize` reports
   the natural size, and at the default scale caps it to the troff 6 x 9 inch
   limit (proportionally).
6. `oscroll` left alone; a comment in `oscroll.ch` says it does not delegate.
7. Preferences documented in `support/printing.pr`.

## 7. Gate 2: what was done

Tracked files edited (all compile-checked, see 8):

| File | Change |
|---|---|
| `src/atk/Imakefile` | `printdev` first in `SUBDIRS`, with a comment |
| `src/atk/basics/common/view.ch`, `view.c` | the eight methods, option structs and defaults (3.1); `environ.ih` included |
| `src/atk/support/print.ch`, `print.c` | job API, paper sizes (`strtod`, no scanf), PDF branch of `ProcessView`, AUTO modes, troff-on-PATH check; includes `atom.ih`, `printdev.ih` |
| `src/atk/supportviews/matte.ch/.c`, `scroll.ch/.c` | delegation of all eight methods (`child`, `scrollee`); `super_` default when there is no child |
| `src/atk/supportviews/oscroll.ch` | comment only |
| `src/atk/frame/framecmd.c` | `frame_PrintCmd`/`frame_PreviewCmd` use `print_PRINTAUTO`/`print_PREVIEWAUTO` and report the result |
| `src/atk/createinset/null/nullv.ch/.c` | `PrintDevDoc`, `PrintDevRect`, `GetDevPrintInterface` |
| `src/atk/raster/cmd/rasterv.ch`, `rastvaux.c` | `PrintDevDoc`, `PrintDevRect`, `GetDevPrintInterface`, `DesiredPrintSize` |
| `src/atk/support/printing.pr` | `PDFPrintCommand`, `PDFPreviewCommand`, `PaperSize`, `PrintMethod` |
| `src/atk/printdev/Imakefile` | `printjobtest.test` rule |

New files: `src/atk/printdev/printjobtest.c`,
`revival/tests/print-tests/run-printjobtest`.

**Correction to Gate 1.** I wrote that `nm -u` on `nullv.do` and `null.do`
showed only libc. Those files do not exist: `src/atk/createinset/null/` is a
template that `createinset/Imakefile` only copies to `lib/null`; it is not
built by `make World` (and `createinset` itself is gated by `MK_CREATEINSET`
or `MK_AUTHORING`, both off here). The raster and print `.do` checks stand.
Consequences handled in this gate:

- The template had never been compiled under the tree's `-Werror` flags. I
  fixed the existing errors so it builds: `null.c` read and wrote dots with
  `%d` against `long` (scanf variant of the LP64 bug, now `%ld`) and lacked
  `string.h`/`stdlib.h`; `null.ch`'s `AddDot` takes `long`; `nulla.c/.ch`
  (`FinalizeObject` signature, `%lx` casts); `nullv.c/.ch` (`DEBUG` was a
  live `printf` with mismatched formats and is now a no-op, `static void
  RedrawView`, `ObservedChanged` takes `struct observable *`); `nullvt.c`
  (`int main`, `AndrewDir` prototype). All four now compile clean in scratch.
- I generated `src/atk/createinset/Makefile` and `.../null/Makefile` with
  `make subdirMakefiles` (build products, untracked). The null inset needs
  a manual step after the rebuild (section 9).

**Files not touched but worth knowing:** `rastvaux.c`'s existing troff
`Print` still has the `short buf[300]` limit and the scale write-back; per
instructions it is untouched. `matte`'s `DesiredPrintSize` reaches the
child's `DesiredSize` when the child has no print override, which is guarded
elsewhere only for on-screen use (lazy-linking invariant); nothing in this
phase's two insets does that.

## 8. Compile checks (scratchpad only, nothing installed)

For each changed class I ran `build/bin/class -s -pe` with the new
`view.ih` first on the include path, into
`.../scratchpad/g2v g2p g2_matte g2_scroll g2f g2n g2r g2t`, then compiled
with the tree's flags (`cc.sh` in the scratchpad):

| File | Result |
|---|---|
| `view.c` | compiles; only the tree-wide warnings |
| `print.c` | compiles; the new code has no warnings of its own |
| `matte.c`, `scroll.c` | compile; pre-existing warnings only |
| `framecmd.c` | compiles; pre-existing warnings only |
| `null.c`, `nulla.c`, `nullv.c`, `nullvt.c` | compile clean (after the fixes above) |
| `rastvaux.c` | compiles; two warnings are pre-existing (lines 213, 1047) |
| `printjobtest.c` | compiles clean |

The `class` run on every changed `.ch` succeeded (`oscroll.ch` is a comment
change and was not run: it needs the new `scroll.ih` installed).

## 9. What the full rebuild must produce, and what must follow

Orchestrator: `cd /Users/wdc/src/AUIS/postscript/src && make Clean && make
World >& ../dependInstall.log`. Expected:

- `printdev` builds first; `build/include/atk/printdev.ih` exists before
  `support` and `raster` compile.
- Every `.ih`/`.eh` regenerated from the new `view.ih` (view slots 59 to 66).
- `libbasics.a`, `libsupviews.a` (matte, scroll), `libframe.a` relinked into
  a new `build/bin/runapp` (all four are static).
- `print.do`, `rasterv.do`, `scroll.do`, `matte.do`, `oscroll.do` rebuilt and
  installed to `build/dlib/atk/`.
- `pdfdev.do`, `psdev.do`, `printfont.do`, `printdev.do` as before.

**Not produced by World** (needs two commands afterwards, from the tree
root):

```
cd src/atk/createinset/null && make install      # null.do, nullv.do, nulla.do, null.ih, nullv.ih
cd src/atk/printdev && make printjobtest.test
```

If `make install` in `createinset/null` reports a missing `Makefile` after
the `Clean`, regenerate it with `cd src/atk/createinset && make
subdirMakefiles NEWTOP=../../ MAKE_SUBDIR=null` (after the same for
`createinset` from `src/atk`). Open question: add `null` to a `SUBDIRS` so
World builds it permanently? That would need `createinset` enabled
(`MK_CREATEINSET`), which is a site decision.

Then Gate 3 runs `revival/tests/print-tests/run-printjobtest`.

## 10. Gate 3: build and test setup

The orchestrator's `make Clean; make World` exited 0 with no real errors
(`dependInstall.log`). Then, by hand, as wdc directed:

```
cd src/atk/createinset/null && make install     # Makefile already present
cd src/atk/printdev && make install && make printjobtest.test
```

**Test-only artifact:** `make install` in `createinset/null` put `null.do`,
`nullv.do`, `nulla.do`, `null.ih`, `nullv.ih`, `nulla.ih`, the `.ch` files and
`null.help` into `postscript/build/dlib/atk`, `build/include/atk` and
`build/help`. `null` stays a template; it is not in any `SUBDIRS` and
`MK_CREATEINSET` stays off, so a later `make Clean; make World` removes these
and the null checks need the same two commands again.

Run: `revival/tests/print-tests/run-printjobtest /private/tmp/claude-501/-Users-wdc-src-AUIS/375ea01f-e71c-415c-b64b-1631062793a8/scratchpad/p2`. It uses a
scratch `HOME` whose `preferences` holds only
`PDFPrintCommand: cp %s <outdir>/via-pv.pdf` (the real `~/preferences` and
any printer are never touched), `SOURCE_DATE_EPOCH=1700000000`.

## 11. Gate 3 results

`ALL PASSED: 0 failures` (58 checks). First run had 4 failures, all in the
driver, not the product: my text search used `strstr`, which stops at the NUL
bytes of compressed streams (the MediaBox and `/Type /Page` checks failed for
files with an earlier NUL); replaced by a NUL-safe `Find`. The wrapper also
no longer runs Ghostscript on `cleanup.pdf` (a deliberate zero-page job) or the
`fail*.out` files (deliberately truncated).

| Area | Result |
|---|---|
| null inset, PDF and PS | 1 page each; letter; MediaBox 612 x 792 |
| options | landscape A4: logical 842 x 595, MediaBox 842 x 595 (swapped); scale 50: logical 1224 x 1584, MediaBox stays 612 x 792; `21x29.7cm` gives 595 x 842 |
| job rules | second `BeginJob` refused while one is open (stderr line "a print job is already in progress" is expected); both cleanups run at `EndJob` |
| #5 default-scale raster larger than the page (3x3 inch paper) | 1 page, fitted |
| #5 explicit-scale raster larger than the page | 2 pages (expected 2 by the same formula), 2 page objects in the PDF |
| #5 scale unchanged | `xScale`/`yScale` identical after every print (default, fitted, explicit, tiled) |
| `DesiredPrintSize` | natural size at default scale under 6 x 9 in; full size at an explicit scale |
| delegation | scroll and matte around the null view: same page count, same file size as the bare view, `GetDevPrintInterface`, `DesiredPrintSize`, `GetPrintOption` pass through; an option set through a scroll lands on the child's dataobject |
| no pages | plain `view`: `print_ProcessView` returns `print_NOPAGES`, no `/tmp/printjobtest-nopages.*.pdf` left; AUTO mode also NOPAGES (no `troff` on PATH here) |
| `ProcessView` success | returns 0, the copy command received a 1-page PDF, the temp PDF was removed |
| write failure (deferred from phase 1) | `RLIMIT_FSIZE` 1024 with `SIGXFSZ` ignored: `EndJob()` returns FALSE for both `pdfdev` and `psdev`, and the registered cleanup still ran |

Ghostscript (`nullpage`, exit 0 and empty stderr): every PDF and PS passes
(null, raster, raster-default-fit, raster-tiled, landscape-a4, scale50, cm,
deleg-*, via-pv). `xrefcheck.py`: 0 bad objects on six PDFs. Reproducibility:
a second full run gave byte-identical `null.pdf`, `raster.pdf`,
`raster-tiled.pdf`, `raster.ps`, `null.ps`.

**Pixels.** Rendered at 100 dpi: `/private/tmp/claude-501/-Users-wdc-src-AUIS/375ea01f-e71c-415c-b64b-1631062793a8/scratchpad/png/` has
`null-pdf-1.png`, `null-ps-1.png`, `raster-pdf-1.png`, `raster-ps-1.png`,
`raster-default-fit-pdf-1.png`, `raster-tiled-pdf-1/2.png`,
`raster-tiled-ps-1/2.png`. I looked at `null-pdf-1` (diagonal from top-left
region to lower right, five dots, y flipped correctly) and `raster-pdf-1`
(cube raster, upper left at the margin, light cube on a dark field as in the
file). Orientation and polarity were confirmed with a second raster,
`rtfm.raster` (`run-printjobtest <dir> build/lib/rasters/rtfm.raster`, render
`png/rtfm-1.png`): upright, black text on white, left edge correct. That run
tiles to 16 pages because the file's own scale is 65536, and three driver
checks that assume a small raster fail for it by design (fits one page; natural
size); the default file `cube.raster` is the supported fixture. I did not
write a PDF-versus-PS pixel comparison for these pages; both render from the
same job and I compared the raster pages by eye only.

## 12. GUI test for wdc

`revival/tests/print-tests/ez-print-gui-test` (from Terminal.app with XQuartz
up):

```
revival/tests/print-tests/ez-print-gui-test run     # sets up, runs ez twice
revival/tests/print-tests/ez-print-gui-test check   # afterwards
```

It makes `$TMPDIR/auis-print-gui-test/` with its own `HOME` and a
`preferences` file containing `PDFPrintCommand: cp %s .../out/printed-$$.pdf`,
`PDFPreviewCommand: cp %s .../out/previewed-$$.pdf` and `PrintMethod: auto`,
copies `build/lib/rasters/cube.raster` and writes a two-line `plain.txt`.
`run` starts `build/bin/ez` on the raster (File > Print, File > Preview, quit),
then on the text file (File > Print should say "This document cannot be
printed as PDF yet."; same wording for Preview). `check` lists `out/`, the page
count and `gs` stderr of each PDF, and any leftover `/tmp` temporary PDFs
(print mode removes its own; preview mode leaves the file the viewer needs).
Expected: one printed and one previewed PDF, 1 page each, empty `gs` stderr,
nothing for the text file. If a `troff` is on `PATH`, `auto` falls back to
troff for the text file instead; set `PrintMethod: pdf` in the generated
preferences to see the message regardless. I did not run ez or the GUI.

## 13. Files and diff

`print-phase2-session.diff` (tree root): `fossil diff` of the 22 tracked
files listed in section 7 (the null template fixes included), then the new
`printjobtest.c`, `run-printjobtest` and `ez-print-gui-test`. Nothing was
committed. To add for a commit: those three new files and this report.
Build products (`createinset/Makefile`, `null/Makefile`, `*.test`, `.ih`,
`.do`) are not part of it.

## 14. Open items

- `null` is a test-only build (section 10); decide later whether the template
  should stay unbuilt.
- No PDF-vs-PS pixel diff for the raster pages (section 11).
- `ProcessPDF` leaves preview PDFs in `/tmp` (existing behaviour).
- Real printing (`lpr`) and Preview.app were not exercised.
