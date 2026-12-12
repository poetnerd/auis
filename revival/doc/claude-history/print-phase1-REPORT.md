# print-phase1 REPORT

## 1. Status

Stopped at **Gate 3** (psdev, PostScript validity, PDF-vs-PS comparison,
session diff). Phase 1 is complete as scoped. Sections 2 to 9 are the Gate 1
text, kept as written; sections 10 and 11 record the approved answers and
the Gate 2 results; section 12 is Gate 3. Where they differ, the later
section wins (ErrorCount gone; Core 14 AFMs, not 8.0's; FlushCache gone).

## 2. Permission check (done first)

- Compiled and ran a trivial C program from the scratchpad: printed `ok`.
- `gs -version`: `GPL Ghostscript 10.08.0 (2026-09-08)`.

Neither was refused, so the later gates can run things.

## 3. Proposed layout

New directory `src/atk/printdev/`, dynamically loaded `.do` objects, not
statically linked into `runapp`. Nothing in phase 1 is reached from the
running apps yet, and `runapp` relinking is needed only when a later phase
wires `print.c` to it.

```
src/atk/printdev/
  Imakefile
  printfont.ch  printfont.c   package: AFM loading, family table, widths
  winansi.h                   WinAnsi code -> Adobe glyph name table
  printdev.ch   printdev.c    abstract class (default no-op methods)
  pdfdev.ch     pdfdev.c      PDF writer
  psdev.ch      psdev.c       PostScript writer (Gate 3)
  printdevtest.c              standalone driver, built as printdevtest.test
  afm/                        14 .afm files, plain names (see section 5)
```

Imakefile pattern (modelled on `atk/rofftext` and `atk/basics/common`'s
`png.do`):

```
DOBJS = printfont.do printdev.do pdfdev.do psdev.do
IHFILES = printfont.ih printdev.ih pdfdev.ih psdev.ih
CLASSFLAGS = $(CLASSINCLUDES) -pe
NormalObjectRule()
NormalATKRule()
DynamicObject(printfont,,)
DynamicObject(printdev,,)
DynamicMultiObject(pdfdev.do, pdfdev.o,,-L/usr/lib -lz)
DynamicObject(psdev,,)
InstallClassFiles($(DOBJS),$(IHFILES))
InstallFile(afm/*.afm ...) into ${DESTDIR}/lib/afm
```

The `-L/usr/lib` ahead of `-lz` is the same workaround `png.do` uses for the
stray `/usr/local/lib/libz.a`.

**Narrowest way to add the directory.** Edit one line, adding `printdev` to
`SUBDIRS` in `src/atk/Imakefile` (hard-coded, like `image`; no `MK_` gate, since
it is always needed). Then, with no full `make Makefiles`:

```
cd src/atk && make Makefile                      # Imakefile changed, rule regenerates it
make subdirMakefiles NEWTOP=../ MAKE_SUBDIR=printdev
cd printdev && make dependInstall                # or make install
```

`subdirMakefiles` is the same rule the top-level `Makefiles` target loops
over, so it generates exactly what a full run would, for this one directory.
I did not run it (Gate 1 forbids edits).

## 4. Interfaces

All new code is ANSI C with prototypes. Classes use the Class system's usual
`.ch` syntax; `-pe` typed dispatch is on (the tree-wide default).

### 4.1 `printfont` (a package, not a view)

```c
struct printfont {
    char *basefont;          /* PDF/PS name, e.g. "Times-Roman" */
    char *family;            /* "Times", "Helvetica", "Courier", "Symbol", ... */
    int   face;              /* 0 plain, 1 italic, 2 bold, 3 bold italic */
    boolean symbolic;        /* Symbol, ZapfDingbats: built-in encoding, no /Encoding */
    boolean fallback;        /* AFM missing: Courier metrics in use */
    short  widths[256];      /* 1/1000 em, indexed by byte (WinAnsi, or font's own) */
    short  ascender, descender, capheight, xheight;
    short  underlinepos, underlinethick;   /* underlinepos is negative */
    int    resid;            /* small unique id, used by devices for /F<n> names */
};

package printfont {
  classprocedures:
    Lookup(char *family, long style) returns struct printfont *;
    LookupByName(char *basefont) returns struct printfont *;
    CharWidth(struct printfont *f, int ch, double size) returns double;
    StringWidth(struct printfont *f, char *bytes, long len, double size) returns double;
    Ascent(struct printfont *f, double size) returns double;
    Descent(struct printfont *f, double size) returns double;     /* positive */
    UnderlinePosition(struct printfont *f, double size) returns double;
    UnderlineThickness(struct printfont *f, double size) returns double;
    FlushCache();
};
```

- `Lookup` takes the Andrew family name (case-insensitive) and the
  `fontdesc_Bold|Italic` style bits. It never returns NULL: unknown families
  map to Courier, as in 8.0.
- Returned structs are cached for the life of the process, so devices can
  compare `struct printfont *` by pointer and key their resource tables on it.
- **Family table** (8.0's `fontfamilylist`, with Palatino, Bookman, AvantGarde
  and NewCenturySchlbk redirected to standard-14 families):

| Andrew family | PDF family | Notes |
|---|---|---|
| andy, times | Times | Roman, Italic, Bold, BoldItalic |
| andysans, helvetica | Helvetica | Oblique faces |
| andytype, courier | Courier | Oblique faces |
| palatino, bookman, newcenturyschlbk, new century schoolbook | Times | serif neighbour |
| avantgarde | Helvetica | sans neighbour |
| symbol, andysymbol | Symbol | symbolic, own encoding |
| symbola | Symbol | see question 3 |
| anything else | Courier | `Lookup` returns it silently, like 8.0 |

- **AFM parsing without scanf.** Read each line with `fgets`, split off the
  keyword with `strchr`/`strtol`/`strtod` on the line buffer. Keep only
  `FontName`, `Ascender`, `Descender`, `CapHeight`, `XHeight`,
  `UnderlinePosition`, `UnderlineThickness` and the `C n ; WX w ; N name ;`
  lines. Kerning and composite sections are skipped, as 8.0 does.
- **Encoding.** 8.0 maps bytes to an internal "AGP" index and composes accents.
  With `/WinAnsiEncoding` that machinery is not needed. `winansi.h` has a
  256-entry table of glyph names; the parser stores widths by glyph name, then
  fills `widths[byte]` for each WinAnsi code. For Symbol and ZapfDingbats the
  AFM's own `C <code>` column indexes `widths[]` directly.
- **8.0's AFMs do list the Latin-1 accented glyphs** (`C -1 ; ... N Aacute`),
  so no composite handling is needed. WinAnsi codes whose glyph is not in the
  AFM (for example Euro at 128) get the width of `space`.
- **Missing AFM.** Fall back to the Courier table (all widths 600, standard
  Courier ascender/descender). Print one line to stderr per missing file, once
  per file name per process. If Courier's own AFM is also missing, use built-in
  constants (600 width, 629/-157) so a bare tree still works.
- AFM search path: `AndrewDir("/lib/afm/")` (the `$ANDREWDIR/lib/afm/` the
  prompt names). The test program accepts `PRINTFONT_AFMDIR` in the environment
  to point at a different directory, so it can run before install.

### 4.2 `printdev`

The design's method list, in the design's order, plus the job-level methods the
design implicitly needs. `Link` and `OutlineEntry` are left out as instructed.

```c
class printdev {
  methods:
    /* job */
    Open(char *filename, char *title) returns boolean;
    Close() returns boolean;
    /* pages */
    BeginPage(long width, long height);
    EndPage();
    /* graphics state */
    Save();
    Restore();
    Translate(double x, double y);
    Scale(double sx, double sy);
    Rotate(double degrees);
    ClipRect(double x, double y, double w, double h);
    SetRGB(double r, double g, double b);
    SetLineWidth(double w);
    SetDash(double on, double off);
    /* paths */
    MoveTo(double x, double y);
    LineTo(double x, double y);
    CurveTo(double x1, double y1, double x2, double y2, double x3, double y3);
    ClosePath();
    Stroke();
    Fill();
    FillStroke();
    Rect(double x, double y, double w, double h);
    Ellipse(double x, double y, double w, double h);
    /* text */
    SetFont(struct printfont *f, double size);
    ShowText(double x, double y, char *bytes, long len);
    /* images */
    Image(double x, double y, double w, double h,
          long pixw, long pixh, int ncomp, unsigned char *pixels);
    Passthrough(char *kind, char *data, long len) returns boolean;
  classprocedures:
    ErrorCount();     /* optional, see below */
};
```

- `printdev.c` implements every method as a no-op (`Passthrough` returns
  FALSE, `Open`/`Close` return FALSE). The `class` preprocessor has no pure
  virtual methods, so the base is a usable null device.
- `Open` records the output path and title; `Close` writes the trailer/xref and
  closes the file. The design assigns this to `print_BeginJob`/`EndJob`, which
  do not exist yet; the device needs some call for it. Each device is created
  with `class_NewObject("pdfdev")` (or `"psdev"`).
- `Rect` and `Ellipse` only add a subpath, like `MoveTo`/`LineTo`; the caller
  then calls `Stroke`, `Fill` or `FillStroke`. `Ellipse` is four Bezier arcs
  (kappa 0.5523), identical in both backends.
- `SetDash(on, off)`: both zero means solid.
- `Image` data is `ncomp` 1 (gray) or 3 (RGB), 8 bits, top row first. 8.0 and
  this tree's `image` object both hold RGB; `ncomp` 4 is not accepted.
- Colour is one RGB for fill and stroke, as in the design. Text is filled with
  the current colour.
- `ErrorCount` is my addition so the test program can assert on write failures
  without checking every call. Drop it if you would rather keep the class to the
  design's list.

### 4.3 `pdfdev` and `psdev`

```c
class pdfdev : printdev {
  overrides:
    <every printdev method>;
  classprocedures:
    Create() returns struct pdfdev *;
};
class psdev : printdev { overrides: <every method>; classprocedures: Create() ...; };
```

`pdfdev` internals (as design section 3), concretely:

- Output is written once to the file, with a growing `long offsets[]` table.
  Header `%PDF-1.4` plus a comment line of four high bytes.
- Per page: content bytes accumulate in a growable memory buffer, are
  compressed with `compress2()` (level 6, `/FlateDecode`) at `EndPage`, and
  written as one stream object. Page objects, resource dictionaries and image
  XObjects are written as the page ends, so the page tree (`/Kids` list of
  numbers only) is the one forward reference; it gets a reserved object number
  (2) at the start.
- Fonts: one object per used `printfont`, `/Type /Font /Subtype /Type1
  /BaseFont /X /Encoding /WinAnsiEncoding` (no `/Encoding` for Symbol and
  ZapfDingbats), written once per file and shared; each page's resource
  dictionary lists only the fonts that page used.
- Images: `/Subtype /Image /ColorSpace /DeviceGray|DeviceRGB /BitsPerComponent
  8 /Filter /FlateDecode`, written once per `Image` call and referenced in that
  page's `/XObject` resources.
- Text goes out as `BT /F<n> <size> Tf <x> <y> Td (...) Tj ET`, with `\`, `(`,
  `)` escaped and bytes above 126 as three-digit octal.
- Transforms are written as `cm` operators; `Rotate` is a `cm` with sin/cos.
- Numbers are written with `%.4f`-style trimmed formatting from a small helper,
  never locale-dependent formats, so output is deterministic.
- `/Info`: `/Title`, `/Producer (AUIS printdev)`, `/CreationDate (D:YYYYMMDDHHMMSSZ)`.
  `SOURCE_DATE_EPOCH` is converted with `gmtime`; if unset, the current time is
  used. The `/ID` array is omitted (it is optional in PDF 1.4 for unencrypted
  files and would otherwise need a hash).
- `Passthrough` returns FALSE.

`psdev` (Gate 3): DSC 3.0 header (`%!PS-Adobe-3.0`, `%%Title`,
`%%CreationDate`, `%%BoundingBox`, `%%Pages: (atend)`, `%%DocumentFonts:
(atend)`, `%%EndComments`, a small prolog of procedures), `%%Page: n n` /
`%%EndPage` per page, and `%%Trailer` / `%%Pages: n` / `%%DocumentFonts` /
`%%EOF`. Pages are buffered, so `(atend)` is not strictly needed, but the file
stays valid if a future change streams them. Latin-1 text is written with an
`/ISOLatin1Encoding` re-encoded font per face. `Passthrough("PostScript", ...)`
copies the bytes inside a `save`/`restore` pair.

**Linking.** The `.do` files get ATK symbols (class system) from the host
program at load time; pdfdev also needs `-lz`.

### 4.4 Test program `printdevtest.c`

Built with the `.test` suffix rule exactly as `htmlatktest.test` is:

```
TESTLIBS = $(BASEDIR)/lib/atk/libbasics.a $(BASEDIR)/lib/liberrors.a \
           $(BASEDIR)/lib/libutil.a $(BASEDIR)/lib/libafs.a $(BASEDIR)/lib/libclass.a
TESTSYSLIBS = -L/opt/X11/lib -lX11 -ldl
printdevtest.test: printdevtest.c
TestingOnlyTestingRule($(TESTLIBS),$(TESTSYSLIBS))
```

It calls `class_Init(AndrewDir("/dlib/atk"))` and creates the devices by name, so
the test needs the `.do` files installed first (`make install` in
`src/atk/printdev`). `printdevtest.test <out.pdf> [out.ps]` writes the PDF and,
from Gate 3, the PostScript. Pages: (1) lines, curves, dashes, line widths;
(2) filled/stroked/fill+stroke shapes, rect/ellipse, colour; (3) clipping,
save/restore, translate/scale/rotate; (4) text in every standard family and
face, plus a Latin-1 accented line (all of 0xA0-0xFF) and a Symbol/Zapf line;
(5) 4x4 gray and 8x8 RGB images, at two sizes; (6) a page-size change.

## 5. Fonts

**Locally available AFMs** (searched the whole disk):

| Source | What | Licence | Verdict |
|---|---|---|---|
| `andrew-8.0/atk/support/afm/` (this machine) | Adobe, 28 files, 1984-86 vintage. **All 14 standard fonts are present**, under mangled names (e.g. `TimeskRoman` = Times-Roman, `clmeskBoldItal` = Times-BoldItalic, `wgxEvOncakBold` = Helvetica-BoldOblique). Latin-1 accents are present as `C -1` glyphs. 210 glyphs each. | Header: "Copyright (c) 1984 Adobe Systems Incorporated. All Rights Reserved." No permission text in the files. | Usable and exactly what 8.0 shipped. Licence is unclear on its own. |
| Ghostscript fonts, `/opt/homebrew/share/ghostscript/fonts/*.afm` | URW Nimbus (NimbusRomNo9L, NimbusSanL, NimbusMonL, StandardSymL, Dingbats), 561 glyphs for Times-class. Metric-compatible clones, not Adobe's. | GPL with the "can be embedded in non-GPL documents" exception (README, COPYING). | Clean licence and more glyphs (has Euro), but the `FontName`s differ, and widths are only "compatible", not identical. Not a drop-in for names the PDF will use. |
| `/opt/X11/share/fonts/Type1/cour*.afm` | IBM Courier (4 faces) | IBM, "US Gov't Restricted Rights" notice | Courier only. Not useful. |
| Adobe "Core 14 AFM" package | The same 14 fonts, v4.1, with explicit permission to use/copy/distribute. | Permissive, stated in the package. | **Best licence match, but not on this machine.** Needs a download (not done). |

**Recommendation.** Install the 14 matching files from 8.0 under plain names for
now, because they work and match 8.0's behaviour. If wdc wants a clean licence
before this is published, swap in Adobe's Core 14 AFM files later; the file names
and the parser do not change (the Core 14 files list the same glyph names, plus
more). I can fetch them at Gate 2 if you approve a download.

Files to install in `$ANDREWDIR/lib/afm/`, sourced from `afm/` in the new
directory:

```
Times-Roman  Times-Italic  Times-Bold  Times-BoldItalic
Helvetica  Helvetica-Oblique  Helvetica-Bold  Helvetica-BoldOblique
Courier  Courier-Oblique  Courier-Bold  Courier-BoldOblique
Symbol  ZapfDingbats           (each with the .afm suffix)
```

The other 14 (Bookman, AvantGarde, Palatino, NewCenturySchlbk) are not
installed; the family table redirects them (section 4.1).

## 6. Verification plan

Run on every output, all from the scratchpad:

1. **Validity:** `gs -dNOPAUSE -dBATCH -dQUIET -sDEVICE=nullpage out.pdf` must
   exit 0 with empty stderr. Same for the `.ps` at Gate 3. (Without `-dQUIET`
   gs prints `Page N`; the check is on exit code and on stderr being empty.)
2. **Text:** `gs -dNOPAUSE -dBATCH -sDEVICE=txtwrite -sOutputFile=out.txt out.pdf`,
   then compare with the strings the test program wrote (it also writes them to
   a side file, `out.expected.txt`), checking the accented line byte for byte
   in UTF-8.
3. **Rendering:** `gs -dNOPAUSE -dBATCH -dQUIET -sDEVICE=png16m -r100
   -sOutputFile=page%d.png out.pdf`, kept in the scratchpad; then eyeball each
   page. At Gate 3, the same for the PS and a per-page pixel diff (a small
   Python script with the standard library only, since PNG decoding without
   Pillow needs zlib; I will check whether Pillow is installed first).
4. **Reproducibility:** run twice with `SOURCE_DATE_EPOCH=1700000000`, then
   `cmp` the two files; also `cmp` after changing nothing else but the working
   directory, to catch embedded paths.
5. **Hard-failure paths:** run once with `PRINTFONT_AFMDIR` pointing at an empty
   directory. Expect Courier fallback, one stderr line per missing file, still
   a valid PDF.

Extra mechanical check (cheap, catches xref bugs gs tolerates): a small script
that reads the xref table and confirms each offset points at `N 0 obj`.

## 7. Risks noticed

- **Ghostscript repairs bad PDFs quietly.** It will fix a wrong xref offset and
  print a warning on stderr; the "empty stderr" check is the one that matters,
  so the xref script above is a backstop.
- **`Euro` and a few WinAnsi codes (0x80-0x9F)** are absent from the 1984 AFMs.
  Widths fall back to `space`; text in those slots would be mis-spaced. Latin-1
  text (the stated scope) is unaffected. Core 14 AFMs would close this.
- **Typed dispatch with `double` arguments** goes through the per-class
  prototypes in the generated `.ih`; I expect no trouble, but this is the first
  class in the tree where almost every method takes doubles, so Gate 2 will
  start with a two-method build to confirm before writing the rest.
- **`-ldl` / X11 in the test link line** is carried over from `htmlatktest`; the
  test never opens a display.

## 8. Files touched

None (Gate 1). At Gate 2 the tracked edit is one line in `src/atk/Imakefile`;
everything else is new files under `src/atk/printdev/`.

## 9. Questions for wdc

1. **AFM source.** Install 8.0's Adobe 1984 AFMs (works now, licence text
   unclear), or approve downloading Adobe's Core 14 AFM package (clean licence,
   has Euro)?
2. **Extra methods.** OK to add `Rotate(degrees)` (landscape needs it, design
   section 6) and the job-level `Open`/`Close` to `printdev`? And keep my
   optional `ErrorCount`, or drop it?
3. **`symbola`** (8.0's "SymbolAndy" encoding). It needs a different byte map
   from Adobe Symbol. Should phase 1 treat it as plain Symbol (my plan), or
   skip it?
4. **Palatino/Bookman/NewCentury/AvantGarde mapping.** Serif ones to Times,
   AvantGarde to Helvetica. Any preference otherwise?
5. **Directory.** `src/atk/printdev/` with one `SUBDIRS` line in `src/atk/Imakefile`
   as in section 3, fine? (Alternative: put it in `src/atk/support/` beside
   `print.c`, which would make it part of a statically linked library and mean
   relinking `runapp` for every change; I advise against.)

## 10. Decisions after Gate 1 (from wdc)

1. AFMs: Adobe's Core 14 AFM package, not 8.0's files (provenance in 11.2).
2. `printdev` gets `Rotate` and `Open`/`Close`. `ErrorCount` is dropped;
   `Close` returns FALSE if any write failed (sticky flag in the device,
   set on a short `fwrite`, failed `fflush` or failed `fclose`).
3. `symbola` is treated as plain Symbol. 4. Palatino/Bookman/NewCentury map
   to Times, AvantGarde to Helvetica. 5. `src/atk/printdev/` as dynamic
   `.do`, with the one-line `SUBDIRS` edit.

## 11. Gate 2 report

### 11.1 What was built

Tracked edit: `src/atk/Imakefile`, one line (`printdev \` after `image \` in
`SUBDIRS`). New files in `src/atk/printdev/` (all untracked until the Gate 3
diff): `Imakefile`, `printfont.ch/.c`, `winansi.h`, `printdev.ch/.c`,
`pdfdev.ch/.c`, `printdevtest.c`, and `afm/` (14 `.afm` plus `MustRead.html`).
`psdev` is not started.

Makefile generation, exactly as proposed, no full `make Makefiles`:

```
cd src/atk && make Makefile
make subdirMakefiles NEWTOP=../ MAKE_SUBDIR=printdev
cd printdev && make install      # rc 0; log in the scratchpad (pd-make.log)
```

`make install` put `printfont.do`, `printdev.do`, `pdfdev.do` in
`build/dlib/atk/`, the `.ih` files in `build/include/atk/`, and the 14 AFMs plus
`MustRead.html` in `build/lib/afm/`. No `runapp` relink is needed (nothing
static changed). No full build was run. Compiler output for the new files
under the tree's `-Werror` flags: no errors; the only warnings are the
tree-wide ones (generated `.eh` prototypes, `allsys.h` comment, and the
`class_Lookup`/`class_Init` unprototyped-call warnings in the test's compile).
`class` also prints "long class names should use name keys" for `printfont`;
other 9-letter classes in the tree (`htmllinkv`) do the same and ship without.

Interfaces are as in section 4 with these changes: no `ErrorCount`; `Close`
reports write failures; `printfont` has the extra constants `printfont_PLAIN`,
`printfont_BOLD`, `printfont_ITALIC` (same values as `fontdesc_*`, so
`printfont` need not include `fontdesc.ih`). Implementation notes:

- AFM parsing uses `fgets`, `strtol`, `strtod`, `strstr` only. Widths are
  stored by glyph name, then mapped through `winansi.h` (generated from the
  PDF WinAnsi table: 0x7F, 0x81, 0x8D, 0x8F, 0x90, 0x9D are bullet, as the
  PDF specification says). Codes whose glyph is absent get the width of
  `space`. Symbol and ZapfDingbats use the AFM's own `C <code>` column.
- Core 14 AFMs list Euro (`C -1`, width 500 in Times-Roman), so WinAnsi 0x80
  gets a real width.
- A missing or empty AFM directory: Courier metrics, one stderr line per font,
  valid PDF still written (11.4).
- `pdfdev` writes `%PDF-1.4`; objects 1/2/3 (catalog, page tree, info) are
  reserved and written at `Close`; fonts are written at `Close`, shared across
  pages, and each page's `/Resources` lists only the fonts and images it uses.
  Content streams and images use `compress2` (level 6, FlateDecode). The xref
  table uses exact 20-byte entries. No `/ID` (optional in 1.4).
- Numbers are formatted with `%.4f` and trimmed, so output does not depend on
  the process (AUIS never calls `setlocale`).
- `Open` fails (returns FALSE) when `fopen` fails. Drawing methods outside a
  page are ignored.

### 11.2 AFM provenance and licence

Source used: copy A, extracted by wdc from
`http://download.macromedia.com/pub/developer/opentype/tech-notes/Core14_AFMs.tar`
(tar sha256 `fb0736bab04daf130998f5e5b09c61307fd0e48c778bff1a24bf23591a56467a`;
`.afm` files dated 10 Nov 1999, `MustRead.html` dated 12 May 2000). The host is
Adobe's former Macromedia site; control by Adobe is established only
circumstantially (shared registrar and name servers with adobe.com). I did not
download anything myself.

Cross-check, copy B: wdc's clone of `https://github.com/tecnickcom/tc-font-core14-afms`
at commit `4b21e9d4bbded5a7dbd422222a94ac7e7da1b79e`, a mirror of Adobe's
`Core14_AFMs.zip`. I ran `cmp` on all 14 files: **byte-identical**, no
differences. Only the data files were touched; nothing in either directory was
executed.

Installed unmodified in `src/atk/printdev/afm/` and to `$ANDREWDIR/lib/afm/`:
the 14 files under plain names (`Times-Roman.afm` and so on) plus
`MustRead.html` (sha256
`b226bfc00e1b8b8a80c7b3cfbbc322d13b4b0401f94cdeafdd93b2210ad802eb`). The
`Imakefile` installs `MustRead.html` with them. Licence, quoted from
`MustRead.html`:

> This file and the 14 PostScript(R) AFM files it accompanies may be used,
> copied, and distributed for any purpose and without charge, with or without
> modification, provided that all copyright notices are retained; that the AFM
> files are not distributed without this file; that all modifications to this
> file or any of the AFM files are prominently noted in the modified file(s);
> and that this paragraph is not modified. Adobe Systems has no responsibility
> or obligation to support the use of the AFM files.

The AFM headers keep their Adobe copyright comments (1985-1997, v4.1,
315 glyphs for the Times/Helvetica/Courier faces). The files must never be
distributed without `MustRead.html`.

Sanity comparison with 8.0's 1986 files (not installed): Times-Roman,
Helvetica, Helvetica-Bold, Times-Italic and Courier. Every glyph name present
in both has an identical width (0 differences over 210 common glyphs each,
198 for Courier). The Core 14 files add about 105 glyphs each (Euro, Zcaron,
Lslash, and so on, which cover WinAnsi 0x80-0x9F).

### 11.3 Acceptance results

All outputs are in `/private/tmp/claude-501/-Users-wdc-src-AUIS/375ea01f-e71c-415c-b64b-1631062793a8/scratchpad/p1/`.
Command for every run: `ANDREWDIR=<postscript>/build SOURCE_DATE_EPOCH=1700000000
printdevtest.test <path>.pdf`.

| Check | Command | Result |
|---|---|---|
| Validity | `gs -dNOPAUSE -dBATCH -dQUIET -sDEVICE=nullpage a.pdf` | exit 0, stdout and stderr both empty (0 bytes) |
| Text | `gs ... -sDEVICE=txtwrite -sOutputFile=a.txt a.pdf`, then `cmp_text.py a.pdf.expected.txt a.txt` | 26 of 26 expected lines recovered, including all of 0xC0-0xFF, 0xA1-0xBF and `caf\u00e9 na\u00efve \u00c9cole \u00fcber`. One tolerated difference: WinAnsi 0xAD is a plain hyphen, so the soft hyphen in the Latin-1 test row extracts as `-`. Symbol and ZapfDingbats lines are excluded from the check (extraction gives Greek and dingbat Unicode, as drawn). |
| Renders | `gs ... -sDEVICE=png16m -r100 -sOutputFile=png/page%d.png a.pdf` | six pages, below |
| Reproducible | two runs, same epoch, same directory; and one run from another working directory | `cmp`: byte-identical both times. A different epoch changes the file, as expected. sha256 of `a.pdf`: `6e2a89797dbfc73c0ed46d524a12006cb25339efca840233a853805056d4571b` |
| xref | `xrefcheck.py a.pdf` (checks `startxref`, 20-byte entries, every offset lands on `N 0 obj`, `/Size`) | 34 objects, 0 bad |

**PNG renders for wdc:** `.../scratchpad/p1/png/page1.png` to `page6.png`
(100 dpi, 850x1100 pixels, page 6 landscape). I looked at pages 1 to 5. Page 1
lines, six widths, four dash patterns, two Bezier shapes. Page 2 filled,
stroked and filled-and-stroked rectangles and ellipses, a triangle, colour
ramps. Page 3 the clipped hatching stops at the clip and the red square after
`Restore` is unclipped; four rotated and scaled copies; nested clips give the
expected intersection. Page 4 all twelve faces render in their own styles, the
accent rows are right, rotated text and an AFM-measured underline fit the text
width, Symbol and ZapfDingbats draw their own glyphs. Page 5 gray and RGB
images at two sizes and one rotated, gray ramp dark at the left and RGB
orientation correct (top row first). Page 6 not viewed individually (the
landscape page-size change; `gs` accepted the file, and the box and text are
the same code as other pages). Test fix made while checking: page 4's first
text line overlapped the title; moved down.

### 11.4 AFM-missing fallback

`PRINTFONT_AFMDIR` pointed at an empty directory: exit 0, 14 stderr lines (one
per font, each naming the file and "using Courier metrics"), a PDF that `gs
nullpage` accepts with exit 0 and `xrefcheck.py` passes (34 objects).

### 11.5 Not exercised

- `Close` returning FALSE on a write failure is implemented (sticky flag on
  every `fwrite`, `fflush`, `fclose`) but no test provokes it: `fopen` on
  `/dev/full` failed at `Open` in this sandbox, so the driver reported that
  path instead. `Open` failure is tested (`/nonexistent/x.pdf`: exit 1).
- Output was not checked in Preview (needs wdc). Only Ghostscript has read it.
- Pixel-level comparison against reference renders is left for Gate 3, where
  the PostScript renders are compared with these.

### 11.6 Files touched

| File | Status |
|---|---|
| `src/atk/Imakefile` | edited (one line); regenerated `src/atk/Makefile` is untracked/generated |
| `src/atk/printdev/Imakefile`, `printfont.ch`, `printfont.c`, `winansi.h`, `printdev.ch`, `printdev.c`, `pdfdev.ch`, `pdfdev.c`, `printdevtest.c` | new; each compiled clean under the tree flags (`-Werror=implicit-function-declaration` etc.) |
| `src/atk/printdev/afm/*.afm`, `MustRead.html` | new, unmodified Adobe files |

Nothing is added to Fossil. The generated files in the directory (`Makefile`,
`.eh`, `.ih`, `.o`, `.do`, `printdevtest.test`) are build products.

### 11.7 Open questions

1. `printfont_FlushCache` frees the cached structs, so any device still holding
   a `printfont *` would dangle. Nothing calls it today; keep it only if a later
   phase needs it, or drop it?
2. The test links `-lX11 -ldl` only because `htmlatktest` does; the driver
   never opens a display. Worth trying without X11 libs later; harmless now.

## 12. Gate 3 report

### 12.1 Changes since Gate 2

- `printfont_FlushCache` removed from `printfont.ch` and `printfont.c`
  (wdc's decision).
- Test link line: `-lX11 -ldl` **removed** (`TESTSYSLIBS` is now empty). The
  test links and runs without them, so they were never needed. They stay out.
- `psdev.ch`, `psdev.c` added; `Imakefile` lists `psdev.do`/`psdev.ih` and
  `DynamicObject(psdev,,$(MATHLIB))`. Rebuilt with `make install` in
  `src/atk/printdev` (rc 0, no compile errors).
- `printdevtest.c` gains page 7 (raw PostScript passthrough) and prints each
  device's `Passthrough` results. With a second argument it writes the `.ps`
  after the `.pdf`; the expected-text file still comes from the PDF run.
- The PDF produced is unchanged for pages 1 to 6 (verified byte for byte
  before page 7 was added: the Gate 2 `a.pdf` and the new run were identical).

### 12.2 psdev as implemented

- DSC 3.0, language level 2. Header: `%!PS-Adobe-3.0`, `%%Title`, `%%Creator`,
  `%%CreationDate` (from `SOURCE_DATE_EPOCH`, formatted `YYYY-MM-DD hh:mm:ss
  UTC`), `%%BoundingBox` (union of the page sizes: 0 0 792 792 for the test),
  `%%Pages: 6`-style exact count, `%%LanguageLevel: 2`, `%%DocumentFonts`,
  `%%EndComments`, a prolog, then pages, then `%%Trailer`, `%%Pages`, `%%EOF`.
- The whole job is buffered in memory and written at `Close`, so the header
  and font list are exact and `(atend)` is not used.
- Each page: `%%Page: n n`, `%%PageBoundingBox`, a page setup block with
  `<< /PageSize [w h] >> setpagedevice` and `save`, the drawing, `showpage`,
  `restore`, then `%%PageTrailer` and `%%EndPage`. `%%EndPage` is requested by
  the task but is not a standard DSC comment; Ghostscript ignores it.
- Fonts: the prolog builds one 256-name `/WinAnsi` encoding array from the same
  `winansi.h` table pdfdev depends on, and defines `/F<n>` as a re-encoded
  copy of each non-symbolic font used. Symbol and ZapfDingbats are selected by
  their own names. This is why the glyphs match PDF's exactly, including the
  bytes where WinAnsi differs from `ISOLatin1Encoding`.
- Operators map directly (`moveto`, `curveto`, `rectclip`, `setrgbcolor`,
  `setdash`, `translate`/`scale`/`rotate`). `FillStroke` is `gsave fill
  grestore stroke`. `Rect` is moveto/rlineto/closepath, closed like PDF's `re`.
  Text is `gsave newpath ... selectfont x y moveto (...) show grestore` so a
  half-built path is not disturbed. Images use `colorimage`/`image` with
  `currentfile /ASCIIHexDecode filter`, top row first.
- `Passthrough("PostScript", data, len)` copies the bytes into the current page
  inside `gsave`/`grestore` and returns TRUE; any other kind, or a call outside
  a page, returns FALSE. Raw data that calls `showpage` is the caller's
  problem; nothing filters it.

### 12.3 Acceptance results

Directory: `/private/tmp/claude-501/-Users-wdc-src-AUIS/375ea01f-e71c-415c-b64b-1631062793a8/scratchpad/p3/`.
Command: `ANDREWDIR=<postscript>/build SOURCE_DATE_EPOCH=1700000000
printdevtest.test a.pdf a.ps`.

| Check | Result |
|---|---|
| `gs -dNOPAUSE -dBATCH -dQUIET -sDEVICE=nullpage a.ps` | exit 0, stdout and stderr empty |
| `nullpage` on `a.pdf` (7 pages now) | exit 0, stdout and stderr empty |
| `xrefcheck.py a.pdf` | 36 objects, 0 bad |
| txtwrite of `a.pdf` and of `a.ps` against `a.pdf.expected.txt` | 27 of 27 lines recovered from each, accents included (same 0xAD-to-hyphen tolerance as Gate 2) |
| Reproducibility | two runs, same epoch: `a.pdf` and `a.ps` both byte-identical; a run from another working directory also identical |
| `Passthrough` | pdfdev: PostScript=0, troff=0; psdev: PostScript=1, troff=0 |

sha256 (epoch 1700000000): `a.pdf` `66ee87f92cff3cf87005c5b90b0cd0159f532e49c4d42018a46f4e28cb2e1487`,
`a.ps` `85950ad7922b4996cdda309a478598eea0264fee97dbdb83aa0c2f4f5c9e5edd`.

### 12.4 PDF versus PostScript renders

Both rendered with `gs -sDEVICE=png16m -r100`; PNGs in `p3/png-pdf/page1..7.png`
and `p3/png-ps/page1..7.png`. Compared page by page with a standard-library
Python script (`scratchpad/pngcmp.py`: PNG decode, then per pixel the largest
channel difference; "differing" means more than 48 of 255; a differing pixel is
"explained by a 1 px shift" if some pixel in its 3x3 neighbourhood in the other
image matches within 48).

| Page | Size | Pixels differing | Not explained by 1 px shift | Max channel diff | Mean abs diff / channel |
|---|---|---|---|---|---|
| 1 lines, curves | 850x1100 | 0 | 0 | 0 | 0.0000 |
| 2 shapes, colour | 850x1100 | 0 | 0 | 0 | 0.0000 |
| 3 clip, transforms | 850x1100 | 2 (0.000%) | 0 | 230 | 0.0004 |
| 4 text | 850x1100 | 0 | 0 | 0 | 0.0000 |
| 5 images | 850x1100 | 15 (0.002%) | 0 | 255 | 0.0016 |
| 6 landscape | 1100x850 | 0 | 0 | 0 | 0.0000 |
| 7 passthrough | 850x1100 | 39060 (4.18%) | 38226 | 255 | 5.68 |

Pages 1, 2, 4 and 6 are pixel-identical. Pages 3 and 5 differ in 2 and 15
pixels total, all explained by a one-pixel antialiasing or edge-rounding shift
(rotated edges in page 3, the rotated image's border in page 5). Page 7 differs
by design: psdev draws the 200x100 pt blue box (about 38,600 pixels at 100 dpi)
and pdfdev, which declines raw PostScript, does not. No other differences. I
looked at PS page 5 directly; it matches the PDF page. Page size changes
(portrait to landscape) render at the right size in both.

### 12.5 Deferred and not covered

- **Deferred to phase 2 (wdc's decision):** a test that provokes `Close()`
  returning FALSE on a write failure. The sticky error flag is implemented in
  both devices (set on short `fwrite`, failed `fflush`, failed `fclose`) but is
  not exercised.
- Not checked in Preview or on a real PostScript printer; only Ghostscript has
  read the files.
- Images in psdev are written as ASCIIHex (about 2.2x the raw size); fine for
  now, a later phase can switch to Flate or ASCII85 if image-heavy documents
  get large.
- No `view.ch`, `print_ProcessView` or `txtvps` changes, as scoped.

### 12.6 Session diff and files

`/Users/wdc/src/AUIS/postscript/print-phase1-session.diff` (2400 lines): the
`fossil diff` of tracked changes (only `src/atk/Imakefile`, one line), then
`diff -uN` against /dev/null for the 11 new source files:
`src/atk/printdev/{Imakefile, printfont.ch, printfont.c, winansi.h, printdev.ch,
printdev.c, pdfdev.ch, pdfdev.c, psdev.ch, psdev.c, printdevtest.c}`. The
`afm/` directory (14 `.afm` and `MustRead.html`, unmodified Adobe files) is
listed in the diff by sha256 with contents omitted. Build products in the
directory are not in the diff. Nothing was added to Fossil or committed.
To add for a commit: the 11 source files, `afm/*` (all 15, `MustRead.html`
included), and nothing generated.

### 12.7 Open questions

None blocking. For phase 2: the `psdev` page-size handling uses
`setpagedevice`, a level 2 operator; a level 1 printer would need a different
approach, which does not matter for the Ghostscript and CUPS paths in use.
