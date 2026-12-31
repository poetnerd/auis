# PDF printing design

This document is the plan for replacing AUIS 6.3.1's troff-based printing
with direct PDF output, written in C on the Class object system. It takes
Andrew 8.0's direct-to-PostScript printing as its main source, but it is a
new design rather than a back-port: 8.0's layout engine is reused, and
its output layer is replaced.

Background inventories:

- [troff-printing-model.md](troff-printing-model.md): how 6.3.1 prints
  today (cited below as **T§n**).
- [postscript-printing-model.md](postscript-printing-model.md): how 8.0
  prints to PostScript (cited below as **P§n**).

Open work lives in `roadmap.md`, not here (see the "Doc status
tracking" convention). This document describes the design, the order
of work, and what was built.

## Implementation status

The design is implemented. Phases 0-4 were merged into trunk as
`c69a306418` and phase 5 (mail) as `2e2e65dc14`, both by 2026-12-14,
from the closed `postscript` branch.

- **Built:** `printdev` with the `pdfdev` and `psdev` backends and AFM
  fonts (phase 1); the view API and print job, with File > Print and
  Preview (phase 2); text layout ported from 8.0's `txtvps.C`, with
  pagination, footnotes, headers, contents and index (phase 3); every
  inset in sections 7.1 and 7.2 (phase 4); mail printing from
  `messages` (Print and Print All) and sendmessage preview (phase 5).
- **What each inset prints**, where the choice is not obvious, is in
  section 7.5. The differences accepted as they are, not open work, are
  decision 7.
- **Not done, by decision:** phase 6. troff printing stays, frozen
  (decision 1). The generic fallback of section 7.4 was not needed: an
  inset without print support prints a labelled placeholder and is
  reported as not printed.
- **Tests:** 192 golden PDFs (`quickstart.md`, "Print tests"). Per-phase
  reports are `claude-history/print-*-REPORT.md`.
- **Open items** (a table taller than a page, clickable PDF links, the
  remaining value-family details and others) are in `roadmap.md`,
  Projects → PDF printing.

---

## 1. Why PDF rather than PostScript

The work started as "back-port 8.0's direct-to-PostScript printing". We
changed the target to PDF for these reasons.

**The platform has moved to PDF.** On macOS 26:

- Apple has removed `pstopdf`. macOS can no longer convert PostScript
  itself, so viewing a `.ps` file needs Ghostscript (installed here only
  from Homebrew).
- The CUPS filters macOS ships are `cgpdftopdf`, `cgpdftops`,
  `cgpdftoraster` and similar. PDF is the native print format.
  `lpr file.pdf` reaches the HP LaserJet with no conversion step.
- `open file.pdf` is a working preview with no extra software.

A PostScript-only design would make both Print and Preview depend on
Ghostscript. A PDF design depends on nothing outside the OS.

**What carries over from 8.0 does not depend on the output language.**
The valuable part of 8.0 is the layout work: `txtvps.C` (3800 lines) does
line breaking, pagination, columns, footnotes, running headers, table of
contents and index, all using AFM font metrics in points (P§4). Its
PostScript output is about 36 `fprintf` calls, concentrated in
`PrintColumn` (`txtvps.C:2904-3197`): set font, show a word, underline,
box, clip, draw a rule. Each has a direct PDF equivalent.

**What does not carry over.** PDF has no procedures. A PostScript prolog
can define `tL`, `tU`, `tCmp` and call them; a PDF page is a flat list of
drawing operators inside numbered objects, with a byte-offset index
(xref) at the end. So 8.0's habit of handing each inset a raw `FILE *` to
write PostScript into (`PrintPSRect(FILE *, ...)`, P§2.1) cannot be kept.
Insets have to draw through an interface instead (section 3). That is a
better contract anyway: it is what makes a second backend possible.

**PostScript remains, as a second backend.** Once views draw through an
interface, a PostScript backend is a few hundred lines. It is worth
keeping for real PostScript printers and for the `psview` inset (raw
user PostScript).

**Small, not library-based.** Cairo or libharu would produce PDF, but
they bring large dependency trees. A hand-written PDF writer for what we
need (pages, text in the standard fonts, paths, colour, clipping, images)
is roughly 1000-1500 lines of C. We already link zlib (PNG import), which
gives compressed content streams and images at no extra cost.

**Some PDF features come free.** The 14 standard PDF fonts (Times,
Helvetica, Courier in four faces each, Symbol, ZapfDingbats) need no
embedding. `/WinAnsiEncoding` covers Latin-1 directly, which removes 8.0's
accent-compositing workaround (`tCmp`, P§2.6). Hyperlinks and an outline
built from the table of contents are later options that PostScript cannot
offer (section 9).

---

## 2. What we keep from 8.0, and what we change

| 8.0 piece | Decision |
|---|---|
| `txtvps.C` text layout engine (P§4) | **Port** to C as `txtvps.c`. It is mostly C already. Replace its emission sites with drawing-interface calls. |
| Layout plans, columns, bands (P§2.5) | **Keep** as plain C structs with create/destroy functions. |
| Inset "text" interface: StitchText, StitchString, NewPage, Footnote, Header (P§2.5) | **Keep**, with one change: Header passes expanded strings through a callback instead of a `headrtv *`, so `atk/text` does not depend on `contrib/mit/util` (P§8 item 5). |
| `view` methods `PrintPSDoc`, `PrintPSRect`, `GetPSPrintInterface`, `DesiredPrintSize`, `GetPrintOrigin`, `PrintOptions`, `GetPrintOption`, `SetPrintOption` (P§2.1) | **Keep the semantics, rename and retype.** The two drawing methods take a drawing device instead of a `FILE *`, and "PS" becomes "Dev" in the names (section 4). |
| Points, y-up, visrect conventions (P§2.7) | **Keep.** This matches PDF's native coordinate system. |
| Print options stored on the dataobject property list (P§2.1) | **Keep.** 6.3.1 already has `dataobject_Get/Put`. |
| AFM metric files and parser (`printp.C`, P§2.6) | **Keep** the parser. Ship only the AFMs for fonts we can actually use (section 5). |
| PostScript prolog registry: `PSRegisterFont/Def/Header` (P§2.2) | **Move** inside the PostScript backend. Views no longer register anything; the PDF backend tracks fonts and images itself. |
| `PSRegisterCleanup` | **Keep.** It frees temporary views created during layout, and is already C-shaped. |
| `print` turned into an instantiable class with an RAII stack object (P§6) | **Do not adopt.** `print` stays a package, with `print_BeginJob`/`print_EndJob` classprocedures and one static current job. |
| No generic fallback: unported insets vanish (P§5) | **Change.** 6.3.1 prints zip, chart, calc, fad and others through troff (T§3). Losing them would be a regression, so every inset that prints today gets a port, and a fallback is evaluated for the rest (section 7). |
| `bp` page numbers, written as a "Version 2" body (P§7) | **Keep**, but write the body only when a page number is set (section 10). |
| `printopts` dialog, phlumph/textflow page-design insets, widgets, web, gofig | **Out of scope** for now. |

---

## 3. The drawing device: `printdev`

A new abstract class, `printdev`, is the only thing a view uses to put
marks on paper. Two subclasses implement it: `pdfdev` (built first) and
`psdev`.

Units are points, origin bottom-left, y up: PDF's own space and the space
8.0 already uses.

```c
class printdev {
  methods:
    /* pages */
    BeginPage(long width, long height);
    EndPage();
    /* graphics state */
    Save();  Restore();
    Translate(double x, double y);  Scale(double sx, double sy);
    ClipRect(double x, double y, double w, double h);
    SetRGB(double r, double g, double b);      /* fill and stroke */
    SetLineWidth(double w);  SetDash(double on, double off);
    /* paths */
    MoveTo(double x, double y);  LineTo(double x, double y);
    CurveTo(double x1, double y1, double x2, double y2, double x3, double y3);
    ClosePath();  Stroke();  Fill();  FillStroke();
    Rect(double x, double y, double w, double h);
    Ellipse(double x, double y, double w, double h);
    /* text: bytes are Latin-1, metrics come from printfont */
    SetFont(struct printfont *f, double size);
    ShowText(double x, double y, char *bytes, long len);
    /* images: 8-bit gray or RGB, top row first */
    Image(double x, double y, double w, double h,
          long pixw, long pixh, int ncomp, unsigned char *pixels);
    /* raw backend-specific data: PostScript text for psdev;
       pdfdev returns FALSE (section 7.3) */
    Passthrough(char *kind, char *data, long len) returns boolean;
    /* later: Link(rect, url), OutlineEntry(level, title, page) */
};
```

`printfont` is a small companion structure (not a view): the PDF base
font name, the encoding, and the widths loaded from its AFM. It is
obtained by `printfont_Lookup(family, style)` using 8.0's family table
(`printp.C:1294-1328`), for example andy → Times and andysans → Helvetica.

**`pdfdev` internals.**

- Each page's content stream is collected in memory and compressed with
  zlib.
- A per-page resource dictionary lists the fonts and image XObjects that
  page uses.
- Objects are numbered as they are written, and their byte offsets are
  recorded.
- At `EndJob`, the writer emits the page tree, the catalog, the
  `/Info` dictionary (title = buffer name), the xref and the trailer.
- `CreationDate` honours `SOURCE_DATE_EPOCH`, so test output can be
  byte-reproducible.

**`psdev`** writes DSC-conforming PostScript (adding the `%%EOF` and
`%%EndPage` that 8.0 omitted). It carries 8.0's prolog registry
internally.

---

## 4. The `view` API

Additions to `view.ch` (all with no-op or delegating defaults, so no
existing class breaks):

| Method | Based on 8.0 | Contract |
|---|---|---|
| `PrintDevDoc(struct printdev *d, long pagew, long pageh)` | `PrintPSDoc` | Print as a whole document. Calls `print_NewPage(n)` at each page start. |
| `PrintDevRect(struct printdev *d, long logw, long logh, struct rectangle *visrect)` | `PrintPSRect` | Draw as an embedded rectangle. The caller has translated to the inset's bottom-left and clipped. |
| `GetDevPrintInterface(char *type)` returns `void *` | `GetPSPrintInterface` | `"generic"`: can draw itself with `PrintDevRect`. `"text"`: returns `struct textview_insetdata *`. |
| `DesiredPrintSize(long w, long h, enum view_DSpass pass, long *dw, long *dh)` | same | Size negotiation in points. |
| `GetPrintOrigin(long w, long h, long *x, long *y)` | same | Baseline placement of inline insets. |
| `PrintOptions()`, `GetPrintOption(atom)`, `SetPrintOption(opt, value)` | same | Options on the dataobject property list. |

The names carry "Dev" rather than "PDF" because nothing in a view is
PDF-specific: the same `PrintDevRect` code produces PDF or PostScript
depending on which `printdev` the job created. PDF syntax is written
only inside `pdfdev`. "Dev" also keeps the new path apart from the troff
path's `Print`, and a search for `PrintDev` finds all of it.

The existing `Print(file, processor, finalFormat, topLevel)` method stays
untouched (section 10).

Changing `view.ch` regenerates every installed `.eh`/`.ih` in the tree.
That requires `make Clean; make World` in this checkout, run by the
orchestrating session, not a delegated one. Per the `.ch` install
propagation rule, a partial install leaves subclasses inlining stale
macros.

---

## 5. Fonts

**Phase 1: standard 14 fonts, not embedded.** Andy, AndySans and AndyType
map to Times, Helvetica and Courier; symbol maps to Symbol. Families that
8.0 maps to Palatino, Bookman, AvantGarde or New Century Schoolbook are
not among the PDF standard 14. Map them to the nearest standard family
until embedding exists. The AFM files we need are Adobe's
freely-redistributable core-14 metrics. 8.0's `atk/support/afm/` holds
28 files, and we install only what we use, under plain names: the
14-character name mangling (`afmmangle`) existed for old filesystems and
is not needed.

**Phase 2 (optional): embedded TrueType through FreeType.** This would
make printed fonts match the screen's Xft/fontconfig fonts and lift the
Latin-1 limit. It is a separate project; nothing in phase 1 should block
it. The `printfont` structure is the seam.

---

## 6. The print job and `print_ProcessView`

`print` stays a package.

- `print_BeginJob(view, int backend)` creates the `printdev`, reads
  `papersize`, `landscape` and `scale` from the view's options (8.0's
  `SetFromProperties`, `printp.C:1206-1236`), and makes it the current
  job.
- `print_NewPage(n)` ends the previous page and begins the next,
  applying landscape and scale.
- `print_EndJob(filename)` finishes the file and runs the registered
  cleanups.

`print_ProcessView` gains a PDF mode that calls `view_PrintDevDoc` and then
hands the file to a command:

| Action | Default command | Preference |
|---|---|---|
| Print | `lpr [-P printer] %s` | `PDFPrintCommand` |
| Preview | `open %s` | `PDFPreviewCommand` |
| Print to file | none; writes the chosen path | |

The PDF mode becomes the default for the File menu, help, typescript and
tindex callers (T§7.1). The existing `print_PRINTPOSTSCRIPT` mode, which
nothing calls today (T§1, print.c:261), becomes the `psdev` route.

While rewriting `print.c`, fix the hazards found in T§6:

- `execlp(..., 0)`: the bare int sentinel must be `(char *)NULL`;
- the `wait(0)` loop before forking, which likely hangs typescript
  printing;
- user command strings used as `sprintf` formats into fixed buffers;
- `tmpnam` uses.

Do not print to fixed `/tmp` names; use `mkstemp`.

---

## 7. Inset coverage

### 7.1 Ported from 8.0 (8.0 has a PostScript implementation)

| Inset | 8.0 source | Notes |
|---|---|---|
| textview | `txtvps.C` | the core (section 8, phase 3) |
| matte, scroll | delegating, ~25 lines each | |
| bpv, fnotev | "text" interface signals | |
| headrtv | "text" Header | uses the callback form (section 2) |
| rasterview | `rastvaux.C:1040-1205` | becomes `printdev_Image` with 1-bit data expanded to gray |
| imagev | `ips.C` | not ported: 6.3.1 image already decodes to pixels, so one `printdev_Image` call replaces 700 lines of PS image procedures |
| eqview | eq grammar's PS mode (449 → 983 lines) | the grammar's PS actions become `printdev` calls; the largest per-inset job |
| spread (table) | `table/psprint.C` (502 lines) | 6.3.1 has the internals it uses (`writingFont`, `grayPix` in `spread.c`) |
| figview + 8 figobj classes | `figview.C:2595-2967` | 6.3.1's figobjs already write PostScript inside PB/PE, so this is a rewrite of each `PrintObject` onto `printdev`. Add a new method rather than changing `PrintObject`'s signature, to avoid the typed-dispatch fallout (P§6). |
| pushbuttonview | `pshbttnv.C:1394-1460` | StitchString of the label |
| nullview | example inset | useful as the first test inset |
| psview | passthrough | section 7.3 |

### 7.2 Insets 8.0 never handled (troff only in 6.3.1; now ported)

These would have regressed had we followed 8.0; all are now ported
(phase 4). The table is the plan as written. Each needs a new `PrintDevRect`.
Their current troff/PS code (T§3) is the specification.

| Inset | Today's output (T§3) | Approach |
|---|---|---|
| zipview + 14 zip objects | PostScript via zipprint | rewrite `zipprint.c` onto `printdev`; it is the closest to a drawing API already |
| treev/orgv, chartobj/chartv, calcv (aptv stream) | PostScript via aptv | rewrite the aptv print stream onto `printdev` once, and all four follow |
| fadview | troff `\D'l'` lines and labels | small: lines and text |
| layoutview, boxview | troff placement and boxes | child placement through `PrintDevRect` |
| lsetview, celview, pagev | delegation | delegates (lset should place both halves side by side, which troff never did) |
| sbuttonv, compressv | troff boxes | small |
| clockview, timeodayview | plain text | StitchString |
| noteview | troff footnote | Footnote interface |
| text822 / messages | textview | trim headers and widen margins before delegating, as 8.0's `t822view` did (P§3 row 18) |

### 7.3 Insets with no PDF equivalent

- **psview** holds raw user PostScript. With `psdev` it passes straight
  through. With `pdfdev`, run Ghostscript at print time if it is present
  (`gs -sDEVICE=pdfwrite` on an EPS wrapper, then embed the result as a
  form XObject). Otherwise draw a labelled box. This is the only place
  Ghostscript would ever be used, and it is optional.
- **stroffetview** holds raw troff. It has no meaning without troff, and
  prints nothing at all (wdc, 2026-12-11: troff commands must not reach
  the PDF or PostScript output): it offers the text printer an invisible
  anchor (`textview_TextTag`) and is not counted as an inset that could
  not be printed.

### 7.4 A generic fallback (evaluated; not needed)

*Outcome (phase 4):* hand ports covered every built inset, so neither
option below was built. An inset with no print support prints a labelled
placeholder and is counted as not printed.

For any inset with no `PrintDevRect`, one of these could be used instead of
dropping it:

- **A `graphic` subclass that draws into a `printdev`**, so the view's
  ordinary `FullUpdate` code paints onto paper. This gives vector output,
  but views that cache X-specific state or fonts will misbehave. It is a
  substantial design of its own (P§5).
- **A bitmap of the view's screen rendering**, printed with
  `printdev_Image`. This is simpler and works for anything visible, but
  it needs an offscreen drawable path in `xgraphic`, and the output is
  low resolution.

Decide after phase 4, when the remaining list is known. It may be short
enough that hand ports are cheaper.

### 7.5 What individual insets print (phase 4, 2026-12-07 to 12-11)

Choices that are not obvious from "print what the screen shows".
`stroffetview` is in 7.3; scroll positions and scroll bars are decision
6.

- **compress** prints its "n compressed lines" box, never the hidden
  text. A document that is only a compress prints its text, though the
  screen shows a box (wdc).
- **lset** as a whole document prints at its content height, sliced over
  pages when taller (wdc).
- **page** stacks print every page, as troff did.
- **tree, org** print the open part as the window shows it, folding
  sibling groups into the space the page offers by the window's own
  rule.
- **charts** print gray bars, 6.3.1's own print choice.
- **note** prints as a footnote (or endnote) numbered with `fnote`s:
  bold title, then its text. A non-text note prints a stand-in line and
  counts as not printed.
- **clock, timeoday** show the print time (`SOURCE_DATE_EPOCH` when
  set); **writestamp** shows its stored time. Printing leaves the data
  untouched.
- **link** prints as its button. A clickable PDF link is a later
  feature.
- **fad** prints its first frame, clipped to the picture frame as on
  screen; a frame wider than the column is scaled whole.
- **image, table, layout** are scaled down when too big to fit; images
  at 1 px = 1 pt.
- **psview** that cannot be rendered prints a placeholder saying why
  (Ghostscript not installed, or could not render).
- **figure:** the format has no arrow or dash attributes, so
  zip-imported arrowheads become polylines.
- **value family:** `entrstrV`, `mentstrV` and `clicklistV` opt out of
  the common routine, since child text views draw their text.

---

## 8. Phases

Each phase ends with something runnable that can be checked by eye in
Preview and mechanically with Ghostscript (section 9).

**Phase 0: groundwork.**
- Rewrite the job-control parts of `print.c` (the hazards listed at the end of this
  document's section 6).
- Add the PDF print and preview commands and preferences.
- Enable building `ezprint` (`MK_EZPRINT`), which messages printing
  needs (T§7.2).

**Phase 1: `printdev`, `pdfdev`, `psdev`, `printfont`.**
- AFM parser ported from `printp.C`, core-14 AFMs installed under
  `$ANDREWDIR/lib/afm`.
- A standalone test program (no views) that draws every primitive and
  writes PDF and PS.

Done when Ghostscript accepts both outputs without warnings and Preview
shows the same page.

**Phase 2: the view API and the print job.**
- `view.ch` additions (full `make Clean; make World`).
- `print_BeginJob/NewPage/EndJob`, `print_ProcessView` PDF mode, File >
  Print and Preview wired, matte and scroll delegates.

Done when nullview and rasterview print as top-level documents from ez.

**Phase 3: text.** Port `txtvps.C` to `txtvps.c` and the textview header
additions. Steps, each a checkpoint:
1. plain paragraphs in one font;
2. styles: fonts, sizes, indents, justification, underline, overbar and
   strikethrough;
3. pagination and page breaks (bpv);
4. footnotes and endnotes;
5. running headers and footers;
6. inline insets through `PrintDevRect`;
7. table of contents and index (`content`/`tindex` procedures,
   `BuildIndexText`, `contenttab.tpl`).

Done when the ATK help files and a real multi-page `.ez` document print
correctly.

**Phase 4: insets.** Section 7.1, then section 7.2. Each inset is a
self-contained task suited to a delegated session under the playbook's
gate rules. Rough order: image, table, fig, eq, zip, the aptv family,
then the small ones.

**Phase 5: mail.**
- messages "Print" and "Print All" through the PDF `ezprint`;
- sendmessage preview;
- the text822 header trimming.

Decided 2026-12-12 (wdc; survey in
`claude-history/print-phase5-mail-SURVEY.md`):
1. messages Print goes where ez's File > Print goes (the `PrintMethod`
   preference: PDF to the print command, troff fallback).
2. Key headers in the body. *Changed 2026-12-13 (wdc):* mail carries
   dozens of headers, so by default only the key headers
   (`messages.keyheaders`) show and print. `printminorheaders` now
   defaults to no (no minor headers, no footnote), a new
   `hideminorheaders` (default yes) does the same for the screen (off
   gives the classic scrolled-out-of-view headers), both on the
   messages options screen as `ams.*` keys, and
   `ams.PrintMinorHeaders: yes` brings back the footnote form. The
   Printed-For/From/Date lines are minor headers and go with them.
   Documented in messages' help (msgs.help).
3. Printing marked messages is one job, each message from a new page.
4. sendmessage Preview opens a PDF of the formatted message; the
   unformatted choice stays. `ezprint -z` deletes only the source file,
   after the PDF is written, so there is no race with the viewer; the
   PDF's own cleanup is the open preview temp-file item.
5. HTML mail's rounded corners and border lines print for real
   (`printdev` gains what they need).

**Phase 6: retire troff.** See section 10.

---

## 9. Testing

The tools on hand are Ghostscript (Homebrew) and Preview. `qpdf`,
`pdftotext` and `mutool` are not installed, and are not required.

- **Validity:** `gs -dNOPAUSE -dBATCH -sDEVICE=nullpage file.pdf` must
  exit 0 with no warnings.
- **Text content:** `gs -sDEVICE=txtwrite` extracts the text for
  comparison with the source document.
- **Rendering:** `gs -sDEVICE=png16m -r100` produces page images for
  pixel comparison against reviewed baselines. The tree's existing render
  test harnesses (`revival/tests/`) are the model.
- **Reproducibility:** with `SOURCE_DATE_EPOCH` set, the same input must
  give byte-identical PDF, so golden-file tests work.

One option, if a reference for "what the troff path printed" is wanted:
`brew install groff` and try the existing pipeline with `PRINTERTYPE=ps`
(T§6 describes what it would need). That is an experiment, not a
dependency. Skip it unless a phase-3 layout question needs an oracle.

---

## 10. Decisions

1. **Keep or remove the troff path.** *Decided 2026-12-01: keep it,
   frozen, during phases 0-5.* *Decided 2026-12-13 (wdc): keep it for
   good; phase 6 is out of scope.* Every other AUIS line kept troff
   too. The notes below on removal stay as a record, not a plan.
   - Today it works for no one on this platform: troff, eqn, `lpr -n`
     and ezprint are all missing (T§6). So keeping it costs nothing at
     runtime.
   - It is also the specification for every inset in section 7.2: what
     each one prints, and how styles map to formatting (`txttroff.c`'s
     `WriteSomeTroff`). That is useful until the PDF ports exist.
   - Coexistence is proven: 8.0 shipped both paths side by side (P§1.3).
     The new methods do not touch `view_Print`.
   - Do not invest in it: no groff fixes, no LP64 fixes beyond what a
     tree-wide sweep happens to touch.
   - After phase 5, when every inset in section 7 prints to PDF, remove
     it in one sweep: the 39 `Print` overrides (T§3), `txttroff.c`,
     the tmac files, the troff modes in `print.c` and `ezprint`, and the
     `preview` app. Remove `stroffetview`, or reduce it to an
     edit-only inset.
2. **`bp` page numbers.** *Resolved: not a compatibility problem.* 8.0
   lets a page break reset the page number, stored as a `Version 2`
   line plus a flag line inside the `bp` body (8.0 `bp.C:59-95`). This
   does not change the datastream format. 6.3.1's `bp` has no reader of
   its own and inherits `dataobject__Read` (`dataobj.c:54`), which skips
   everything up to the matching `\enddata`, so an older reader just
   ignores the page number. 8.0's reader also accepts the old empty
   body. The `Version 2` line is only a marker telling the new reader
   that a body follows. One change from 8.0: write the body only when a
   page number is set, so existing documents don't gain two lines per
   page break when re-saved.
3. **Keep `psdev`.** *Decided 2026-12-01: yes.* It is small once
   `printdev` exists, and it serves PostScript printers and `psview`.
4. **Default paper size.** *Decided 2026-12-01: Letter, overridable by
   a `PaperSize` preference* (8.0's option and paper-name table,
   `printp.C:471-490`, `1098-1137`). Following the locale was
   considered and dropped: AUIS has no locale handling at all (no
   `setlocale`, `LANG` or `LC_PAPER` anywhere in `src/`), and adding it
   for this one setting isn't worth it. A4 users set the preference.
5. **Preview command.** *Decided 2026-12-01:* `open` on macOS,
   `xdg-open` elsewhere, both behind the `PDFPreviewCommand` preference.
6. **Document state, not window state.** *Decided 2026-12-11.* Print
   shows what the document holds, never where a window happens to be.
   - What is saved in the file prints: a value view's current value,
     a button's state.
   - What belongs to one window does not: scroll positions print at
     the start. The same document prints the same from File > Print and
     from the command line, and the goldens can test it.
   - A scroll view inside a panel (a cel or lset cell) prints its bar
     as the screen draws it, with the elevator at the top; the
     document's own scroll view prints no bar.
   - Troff printing agrees on the point that matters: it ignored the
     window too, pouring a panel's text out whole and printing nothing
     for value views.
   - If a log-like inset (the piano's score) should show its latest
     lines, that is a per-inset choice for later, still reproducible.
7. **Accepted as they are.** *Decided 2026-12-13 (wdc).* These known
   differences stay; they are not open work:
   - a mail message's header footnote prints at body size;
   - an empty `CC:` prints as a bare header;
   - a table much wider than the column is scaled whole, so its text
     can be small (no landscape or overflow pages);
   - a tall lset can cut a row at a page break;
   - bordered HTML labels print a heavier shadow edge than the screen.

---

## 11. Risks and known issues carried in from 8.0

- **Missing AFM metrics:** 8.0's `txtvps` does not check that a font's
  AFM loaded (P§9). Guard every lookup, falling back to Courier metrics
  rather than crashing.
- **Footnote insets:** `texttagv`/`textrefv` inherit fnotev's interface
  in 8.0 and print as footnotes (P§9). Give them explicit null
  interfaces.
- **Line height:** *decided 2026-12-03: keep 8.0's heuristic* (ascent =
  size, descent = size/6, about 1.17x the type size) plus the style's
  interline and interparagraph spacing, as 8.0 does. AFM ascender plus
  descender measures the glyphs, not the leading, and would print
  cramped and vary by family.
- **LP64:** watch for `(int)` casts of the option "rock" pointer
  (8.0's `framecmds.C:1594`), `%d` with long arguments in any ported
  `printf`/`scanf`, and any pointer-returning helper called without a
  prototype. All new code has full prototypes from the start.
- **Ownership of temporary views:** footnote, header and stitched
  textviews created during layout are freed by cleanup callbacks after
  `EndJob`. Every return path out of a job must run them.
