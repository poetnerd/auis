# AUIS Revival: What Was Done and Why

Last updated: 2026-12-31

This document is a narrative account of reviving Carnegie Mellon's Andrew
User Interface System (AUIS) on a modern Mac, for readers who already know
ATK and readers encountering it for the first time.

For the complete technical record this document summarizes, see:

| Doc | Description |
|---|---|
| `roadmap.md` | Current status, active projects, and open issues |
| `porting-changelog.md` | Dated log of every fix |
| `porting-assessment.md` | Bug-class analysis and the full ANSI C conversion plan |
| `version-comparison.md` | Why 6.3.1 (the last C release) was chosen over the later, unfinished C++ rewrite |
| `quickstart.md` | Build and run instructions |

## What AUIS is

AUIS is the latest name for the user-interface toolkit work that came out
of the IBM-funded Information Technology Center at Carnegie Mellon
University in the 1980s and 1990s. It was originally the "Andrew Base
Editor," then a second version, "Base Editor II" (BE2 for short), then the
"Andrew Toolkit" (ATK for short). As the project began to be shown outside
CMU and adopted by others, the more ambitious name "Andrew User Interface
System" (AUIS) was adopted.

The applications from AUIS of primary interest now are `ez` and
`messages`. `ez` is a word processor capable of embedding spreadsheets,
equations, drawings, and animations directly inside a document.
`messages` is a mail and bulletin-board client with the same rich
embedding, which in the revival also displays HTML mail. Both print,
now directly to PDF. In addition, AUIS is the basis for a dozen smaller
applications, including `bush`, a filesystem browser.

The version being revived, 6.3.1 (August 1994), is the last release CMU
shipped as plain C before the project moved to C++. (See
`version-comparison.md` for the reasoning behind reviving 6.3.1 rather
than the later, never-finished C++ line.) The target platform is macOS on
Apple Silicon, using XQuartz to provide the X11 display server this
software was originally written against.

ATK's central idea is the *inset*: a self-contained, interactive object — a
spreadsheet cell, an equation, a drawing, an animation, a footnote, a
scripted widget — embedded inside a document, able to embed further insets
inside itself, recursively and without a fixed limit. A single `ez`
document can contain a spreadsheet nested inside a drawing nested inside a
footnote. Each inset reads and writes its own portion of the file format,
draws itself, and handles its own input, independent of what it's embedded
in. The model predates the industry's later attempts at the same idea —
Microsoft's OLE and Apple's OpenDoc, both later in the 1990s, OpenDoc
discontinued in 1997 — built in portable C on a small object system called
"Class," contemporary with Objective-C. The application framework —
windows, menus, dialogs, scrolling, printing — is shared across every
ATK program, so `ez`, `messages`, and `help` are entry points onto the same
document-and-inset substrate rather than separate applications.

This code hadn't been compiled in roughly thirty years. Restoring it
required addressing two things: the environment around the code had
changed (new compilers, a new processor architecture, deprecated
operating-system interfaces), and the code itself contained real defects
that had never been exercised in three decades of use. The rest of this
document covers both, along with the strategy used to manage them.

## Modernizing

Some of what changed was required just to make 1994 code run in a 2026
environment. A smaller
amount was optional: bringing part of the software's appearance up to a
standard users now expect, even though the original approach still worked.
Both count as modernization, for different reasons.

### Required to run at all

- **Deleting a character from the middle of a string was commonly done by
  copying the remainder a few bytes to the left, within the same
  buffer** — technically undefined behavior by the letter of the C
  standard, but a pattern that produced correct results on essentially
  every C library for decades. Apple's runtime-hardened library now
  detects that overlapping copy and aborts the program outright. Fifteen
  call sites across eight files used this idiom, and it crashed three
  applications (a file browser, an outliner, and an HTML viewer) under
  ordinary use. Each site needed only a one-line fix — a function
  explicitly defined for overlapping ranges — but locating all fifteen
  required a deliberate, tree-wide search.
- **`dlopen()`/`dlsym()`**, the standard POSIX dynamic-library interface,
  replaced AUIS's own hand-built, per-platform dynamic code loader — the
  component responsible for loading an inset's code on demand. The
  original loader had to understand the executable file format of every
  target platform individually and had no notion of the current one; the
  standard library call accomplishes the same task in roughly seventy
  lines of code rather than the original's five hundred, and is what
  actually loads insets in the revived system.
- **A compiler-leniency strategy**, as the default response to the volume
  of errors modern, stricter compilers raise against 1990s C. Rather than
  rewriting the source wholesale, the build disables a small, specific set
  of modern strictness checks corresponding to conventions this code
  relied on, reserving actual rewriting for places that genuinely require
  it. (Discussed further below.)
- **A display-lock hang introduced by a newer X library.** Every so
  often, every open ATK window froze at the same moment. All the stuck
  processes were waiting for the X display lock inside
  `XRefreshKeyboardMapping`, which `xim.c` calls when the keyboard or
  modifier map changes. On a modifier change the X library takes the
  lock and then recomputes any keys a program has rebound, and that
  recomputation takes the same lock again. AUIS has rebound keys for
  Caps Lock and Num Lock since the early 1990s. The double lock did no
  harm until libX11 1.8 turned thread locking on by default. `xim.c` now
  skips the call for modifier changes when XKB, the X keyboard
  extension, is active, since the library then follows the new map on
  its own.

### Bison and flex

The project's vendored bison fork hangs outright on current processor
architecture, so the build now uses the system's installed bison instead;
flex was already the system tool, but 1990s wrapper code around both
generators still assumed specific behavior of the versions in use at the
time. An early fix — passing bison's output filename explicitly, since
modern bison's default naming convention had changed — flagged that risk
directly, since the original code already carried its own accommodations
for 1990s bison behavior. That prompted a closer look for other places
where old assumptions about generator output might no longer hold, and
turned up the first two below. The third came to light later, in mail:

- A shared code generator assumed every parser lookup table was a fixed
  storage width, matching 1994 bison's output. Modern bison narrows some
  tables to a smaller type when the data range allows it; reading a
  narrowed table through the old, fixed-width assumption merged adjacent
  entries into garbage — surfacing as a date parser that failed on every
  input, for reasons unrelated to dates.
- A hand-written reset routine poked an internal flex flag whose meaning
  had reversed between old and new flex — nonzero used to mean
  "reinitialize on next call," modern flex treats it as "already
  initialized." The first call in a process skipped its own setup and
  wrote through an unset pointer, crashing a mail-address parser on the
  first address it ever processed.
- The mail address parser copied comments and quoted names into
  `yytext`, which in the original `lex` was an array of its own. `flex`,
  which replaced `lex` long ago, makes `yytext` a pointer into its input
  buffer unless told otherwise. An address written the old way,
  `jdoe@example.com (Jane Doe)`, came back with the name reduced to a
  lone `(`. One line, `%array`, restores `lex`'s behavior.

### Adopted by choice: anti-aliased text

X11's original design placed font rendering on the server: the X server
itself rasterized glyphs from bitmap font files and returned pre-rendered
pixels on request, a scheme known as the core font protocol. This was the
normal way to draw text throughout the 1990s, and it is what AUIS was
built against — every text-rendering call in the codebase assumes it.
Modern desktop environments instead render text on the client side, using
libraries such as Xft and fontconfig, which support anti-aliasing, scalable
outline fonts, and subpixel hinting — the smooth, high-resolution text
users now consider normal.

The old, server-side bitmap path still works: XQuartz, the X server used
here, still implements the core font protocol, so nothing required this
change. It was made anyway, because 1990s bitmap fonts, while entirely
serviceable on 1990s monitors, look noticeably coarse next to the
anti-aliased text every other current application renders, and that
difference was judged worth correcting. The revival adopted a hybrid:
ordinary document text now renders through Xft, while the small set of
custom CMU symbol and cursor glyphs (bullets, math marks, cursor shapes)
that have no modern equivalent still render through the original
bitmap path — replacing only the parts that had a clean modern substitute.

This was a comparatively small amount of new code, but being new code it
introduced new defects rather than exposing old ones. The calculator
inset "erased" text by redrawing it in the background color, which
cancels only the opaque center of an anti-aliased character, so the
partly transparent edges accumulated into a ghost. The X server also
sometimes wrote correct pixels into a window without showing them until
something else forced a redraw. Other defects came from moving only part
of the text machinery to the new fonts. Drawing used the new character
widths while sizing and centering still used the old ones, which cut
text off at its right end. Clipping used only the bounding box of the
visible area, so text in an overlapped part of a layout showed through
the part in front. And a step that copies text onto itself to make
XQuartz show it used whatever drawing mode was current, leaving white
patches behind some button labels. All are fixed.

### Adopted by choice: a current JPEG library

AUIS shipped its own copy of the Independent JPEG Group's library,
version 4 from December 1992. Progressive JPEGs, common on the web
today, arrived with version 6 in 1995, so the old code rejected them.
It also could not read CMYK JPEGs, and it predates cameras that record
rotation instead of rotating pixels. The codec now comes from the
system's libjpeg-turbo, and a sideways-stored photo turns upright on
load.

The project's own infrastructure was modernized in a smaller way as well:
source control runs under Fossil, a self-contained modern system, in place
of whatever distribution mechanism carried the source in the 1990s.

## Finding ATK lessons in modern implementations

Not every observation from this project is about a defect. A few times,
working through thirty-year-old code turned up a design decision that
still holds up, validated later by a standard that didn't exist yet when
ATK was written.

- **Raster insets and PNG converged on the same bitmap encoding.** Adding
  image support to `ez2md` (the tool that converts `.ez` documents to
  Markdown) meant first decoding ATK's `raster` inset format: a
  one-bit-per-pixel bitmap, packed eight pixels to a byte, most-significant
  bit first, one bit value meaning "black." PNG's one-bit grayscale mode —
  standardized in 1996, years after this raster format was written
  (`rasterio.c` carries an IBM copyright of 1988) — packs pixels exactly
  the same way: MSB-first, one bit each, a bit value mapping straight to
  black or white. The only real work in the conversion was undoing ATK's
  own run-length encoding (a compact ASCII scheme that made sense when
  screen bitmaps had to move over modems and fit on small disks) back into
  raw packed bits, then flipping which bit value means black, since the two
  formats picked opposite conventions for that one detail. No resampling,
  no color-model translation, no coordinate reconciliation — two systems,
  designed for unrelated reasons the better part of a decade apart, landed
  on the same underlying representation for a scanline bitmap.

- **AMS's 1988 client-server interface anticipates several modern IMAP
  extensions.** AMS, the Andrew Message System (AUIS's mail
  system), and IMAP were contemporaries — Crispin's first IMAP
  drafts and Borenstein's message server were designed in the same few
  years, for the same problem, at different institutions. Both settled on
  durable per-message identifiers that survive reconnection (AMS's
  18-character unique ids; IMAP's UIDVALIDITY plus UID). Both retrieve
  message bodies by offset with a bytes-remaining count — AMS's
  `MS_GetPartialBody` has essentially the signature of IMAP's partial
  `FETCH BODY[]<offset.size>`. Both use a two-phase delete: mark, then
  purge (`AMS_ATT_DELETED` and `MS_PurgeDeletedMessages`; `\Deleted` and
  `EXPUNGE`). Both maintain a per-user subscription list over a shared
  folder space. Both send fixed-size summary records in place of messages
  (AMS snapshots; IMAP's ENVELOPE/FLAGS/INTERNALDATE items). The AMS
  spec's engineering doctrine — every call idempotent, a server that "can
  die at any moment, with the client automatically reconnecting and
  continuing its work without any loss of context" — is the same
  discipline a modern IMAP client's reconnect logic depends on. The
  parallels reach past core IMAP, too: AMS computed reply-chain threading
  server-side in 1988 (the snapshot's chain field), which IMAP added as
  the THREAD extension years later; its "master update file" answering
  *what changed since I last looked* cheaply is CONDSTORE's job
  description; its 168 user-defined per-folder attributes are IMAP
  keywords. In one respect AMS is still ahead: the server computes each
  message's one-line caption once, for every client — a summary IMAP
  clients still each rebuild for themselves from ENVELOPE, four decades
  on. The revival's IMAP work relied on this directly: mapping the
  store's operations onto IMAP was mostly transcription, because the two
  designs had already agreed on what a mail store is.

- **`lset`, a split-pane inset, took on HTML table layout.** It was
  written to divide a window into panels. New saved fields, a few view
  methods and a second view that scrolls were enough to lay out the
  tables that HTML mail is built from, and old documents still read. The
  account is in `html-mail-rendering-design.md`, "How lset grew to carry
  HTML layout".

## Old bugs never found till now

Bringing 1994 code onto a 2026 machine also surfaced defects that had
been in the source, untriggered, for decades. A stricter C library
refuses unsafe patterns it once permitted. A build that type-checks
function calls sees what the original toolchain never looked at. A
64-bit processor gives different sizes to values the code treated as
interchangeable. And new use, such as real mail from today's servers,
takes paths that nothing had taken before. What follows are the defects
of this kind that were in the original code, grouped by what went
wrong. Every fix is also logged by date in `porting-changelog.md`.

Most of them stayed hidden because the code path was never run, because
nothing checked a declared interface against its use, or because an
earlier C library was more permissive. No test suite came with the
source. They were found by a stricter compiler, by real use, and by
weeks of manual work: searching for a suspect pattern, rebuilding to
surface every case at once, then reading each by hand. That work was
done by Claude Code, mostly with a Sonnet model managing delegated
sessions that followed an evolving playbook, and with the Fable model
occasionally for reviews and difficult problems. The date after each
title is when the defect was found.

### Declarations nothing ever checked

Pre-standard C let a declaration disagree with the code it described,
and said nothing.

**Figure method declared with its arguments swapped (2026-07-09).** The
class-definition file for the figure-drawing inset declared one method
as `Build(action, view, ...)`, while every implementation and every call
used `(view, action, ...)`. Nothing had ever compared the declaration
with the code, so it had no effect for the life of the program. The ANSI
C conversion described below was the first thing to compare them, and
the interface was corrected.

**A debugging macro rewrote the declaration of open() (2026-07-17).** A
debugging header renames `open` to `dbg_open` so that file leaks can be
traced. A file that included it before the system's `fcntl.h` had the C
library's own declaration of `open` rewritten, and with it the way the
arguments were declared. Old compilers passed them the same way either
way. Apple Silicon passes the variable arguments of a function like
`open` on the stack and fixed ones in registers, so files were created
with garbage permissions and could not be reopened. The header now reads
`fcntl.h` itself before renaming anything.

**Mail filters called the wrong regular-expression library
(2026-07-26).** Three search primitives in the mail system's filtering
language called `regcomp` and `regexec`. The regular-expression engine
shipped with AUIS names its functions `reg_comp` and `reg_exec`.
Pre-standard C did not check that a called function was declared, and
the linker found the misspelled names in the operating system, which has
functions with those names and different arguments. Every call ran the
wrong function with the wrong argument. It was found while reading the
file to fix other compile errors.

**Interface files that disagreed with their implementations
(2026-07-10).** Class-definition files declared the wrong type for an
object passed to its own constructor or destructor, in form widgets, a
diagram framework, mail display views and two figure classes, apparently
copied from a neighboring class. A drawing base class also dropped an
argument that all fifteen of its subclasses supplied, and two
destructors were misspelled "Finialize" and never connected to anything.
The implementations were right in each case. Typed interfaces gave the
compiler something to check the declarations against.

**Empty forward declarations hid type errors (2026-08-07).** Dragging a
figure in the zip drawing editor moved it vertically but not
horizontally. The function computing each drag step wrote two `long`
results, but forward declarations above its callers listed no arguments,
which is legal C and tells the compiler nothing. The drag handler passed
4-byte variables, so each mouse motion overwrote their neighbors. A
census then found about 6,700 such declarations across the tree.
Retyping them let the compiler separate harmless ones from further bugs,
among them a file handle declared as an integer and an AMS output value
declared half as wide as its callers expected.

### Memory and pointers

Reads and writes outside what was allocated, and pointers to things that
were not there.

**Raster crop read past the end of the image (2026-08-08).** A raster
format converter's crop option did not compare its rectangle with the
size of the source image, and the bitmap routines beneath it assume the
caller has. A crop larger than the image read past the end of the buffer
and wrote an 18-megabyte file of memory contents. Such a crop is now
rejected.

**Zooming a truecolor image used an unset pointer (2026-08-19).** The
image class's zoom routine builds a working copy for grayscale and
palette images, then falls through to the truecolor case, which asks
whether that copy is already the right kind. A truecolor source arrives
there with no copy built, so the question was asked of an uninitialized
pointer. Nothing had zoomed a truecolor image until the HTML renderer
scaled a PNG, which drew as a black box.

**An empty layout cell crashed ez (2026-12-07).** An `lset`, the inset
that divides a space into cells, can be a split holding other `lset`s or
a deliberately empty cell, neither of which has a child view. A request
to change size put every cell into update mode, and the update called
through the missing child. The "Layout" page of the tour that comes with
AUIS has 13 empty cells and 48 splits and crashed `ez` as it opened.
Splits and empty cells are now ignored.

**Calculator buffer overflow on large numbers (2026-12-08).** The
calculator inset keeps the number being typed in a 25-byte buffer. A
value above about 10^17, loaded from a document or computed, needed more
room when printed in full and ran off the end. Its operator keys also
formatted the display text into the buffer it was being read from, which
modern libraries treat as an error. Test documents for PDF printing
exposed both, and both now use bounded copies.

**Notes without text crashed ez (2026-12-08).** A note, ATK's annotation
inset, can hold any kind of object, but it sent a text method to
whatever it held. A note holding a table crashed `ez` as the document
was read. A note holding nothing, which the file format allows, crashed
when drawn. Notes were nearly always made from a menu with text inside,
so neither case had come up until test documents were written for
printing.

**Hidden labels in a fad drawing; array overruns in its reader
(2026-12-09).** `fad` is ATK's animation inset. A survey of every
drawing in the tree for marks outside its frame found two labels in a
diagram of the mail system's architecture that the screen had always
clipped out of sight, left from an earlier draft. The same pass found
that the reader could write past its tables on a drawing with a
sixteenth icon font, long font names, or more than two hundred icon
points. No file in the tree does so. The reader now stops at each limit.

**createinset allocated one byte too few (2026-12-11).** `createinset`
starts a new inset by copying a template and renaming it. It copied the
user's name into a buffer one byte short, used the new inset's name as a
`printf` format, dated the log line with a year of "126", and held path
names in fixed buffers of 50 and 100 bytes. It had never been built in
this tree, so the ANSI conversion had not seen it.

**Home directory paths cut at 100 characters (2026-12-12).** `gethome()`
keeps a copy of `$HOME` in 100 bytes, filled without a terminator. A
home directory of 100 characters or more came back cut short on every
call after the first, and the preferences read through it were lost. A
mail printing test with a long temporary home found it, when a job meant
for a copy command was sent to the printer command instead. The copy now
fits the path.

**Three faults behind the piano demo in mail (2026-12-17).** Making the
piano play again meant building two directories for the first time. The
piano's controller looked for the speaker device of IBM's RT workstation
before doing anything, so elsewhere a key press recorded nothing as well
as playing nothing. The help controller passed a 4-byte variable where 8
bytes are written. And the piano message in the mail demo crashed
`messages` when its Go button was clicked, because a view walked a plain
object as if it were the kind that holds a chain of children, and read
past its end.

**The GIF loader closed its caller's file (2026-11-14).** The GIF loader
closed a file that its caller had opened, and the caller then closed it
again. A second close of an ordinary file usually fails quietly. The
HTML renderer reads fetched images from memory, and some senders label
JPEG images as GIFs: the GIF loader failed and closed the stream, the
renderer closed it again, and memory was freed twice. The loader now
closes only files it opened.

**timeoday's formatter overflowed its buffer (2026-12-08).** The
`timeoday` inset formats the date and time from a format string. It
sized its buffer from half the length of that string, so `%r`, which
needs 11 characters, overran the 10 allowed, and a lone `%` at the end
of a format was read past. Both turned up while the inset was being made
to print.

**Two faults in the launcher (2026-12-18).** `launch`, a panel of
buttons that start programs, was built for the first time in the
revival. Closing its window freed the button count, an integer, as if it
were memory. When a button's program could not be started, the new
process did not exit and carried on as a second launcher.

**RTF converters copied buffers onto themselves (2026-12-19).** `2rtf`
and `rtf2` were written by MIT interns reporting to Bill Cattey so that Andrew
documents could reach Microsoft Word, whose own format was then
undocumented. Built again, they aborted on their own sample file: about
28 places copied a buffer onto itself, which the C libraries of 1994
tolerated. `rtf2` also compared a string with `==`, so lowered text
never worked, and every parse loop ran forever on a truncated file.

### Word size

Defects from the difference between 32 and 64 bits, explained under
"Word size issues" below.

**A cast overflowed the stack when measuring text (2026-07-24).** A font
routine that measures a string passed the address of an `int` to a
sibling routine through an explicit `(long *)` cast. Where both types
were 4 bytes this changed nothing. Here the call wrote 8 bytes into 4,
corrupting a neighboring variable and garbling figure labels. The
conversion's search for mismatched pointers could not find it, because a
cast is how a programmer tells the compiler not to complain.

**A 16-bit height made the piano demo invisible (2026-08-21).** A sample
mail message embeds an on-screen piano keyboard, and it drew as nothing
at all. Its layout asked for a height of about 33,000 pixels, and the
text view kept each embedded height in a 16-bit number from 1988, so the
value became negative and no space was reserved. A limit elsewhere had
long been choosing the wrong size for this layout, and raising that
limit for HTML tables let the true size through. Widening the field made
the piano appear, but too large. An empty spacer cell was also echoing
back whatever height it was offered, which was fixed. The rest came from
the old data, whose proportions assumed the earlier layout behavior, and
one edit to the demo document corrected it.

**`.ezinit` error messages truncated pointers (2026-12-07).** The
routine that reports mistakes in a user's `.ezinit` startup file was
declared as taking four `int`s, and callers passed it strings. On a
32-bit machine a pointer fits in an `int`; here every file or command
name in such a message was cut in half. It is now a true
variable-argument function. It was found when the function was given a
real declaration.

**Ness could not compile or run scripts on 64-bit (2026-12-17).** Ness,
ATK's scripting language, had not been built in the revival, so none of
the 64-bit fixes had reached it. Compiled code kept the address of a
called function in 32 bits, so every call would have crashed. An access
level declared `unsigned long` was compared with -1, so no script could
compile. A run-time error crashed instead of being reported. Passing a
real number to C had been disabled, because the method split a double
into two 32-bit words. And a function's local variables were limited to
255 bytes, room for only five strings at 64-bit sizes.

**The Meta key typed an accented letter (2026-12-31).** With XQuartz
set to send Alt for the Option key, Option-f inserted `ê` and then `f`
instead of moving forward a word. The window code marks a Meta key by
queuing the value -22 ahead of the character, through a function
pointer declared with no parameter types. The -22 went as a 32-bit
`int` to a routine expecting a 64-bit `long`, arrived as 0xFFFFFFEA,
never matched, and its low byte is `ê` in Latin-1. A cast to `long`
at the call fixed it. The pointer, and its two siblings for mouse and
menu events, still have no parameter types.

### Files and data formats

Readers and writers that lost or mangled part of a document.

**A failed inset read corrupted the rest of the document (2026-07-04).**
`ez`'s text object read each embedded inset without checking whether the
read succeeded. When a figure's reader failed partway, on an attribute
the older reader did not know, parsing resumed from wherever it had
stopped. The figure's internal data appeared on screen as text and
nothing after it was shown. A failed read now falls back to a generic
reader that finds the matching end marker.

**Zip dropped the halo flag when saving (2026-08-06).** The zip drawing
editor stores three one-letter flags on a line. It built all three but
wrote only two, losing "halo" on every save. Fixing that exposed a
second fault beside it: the flag buffers were initialized once with a
`?` and never cleared when a flag was off. With the third now written,
nearly every figure gained a stray `?`, which broke the reading of
everything after it. A save and reopen test caught this the same day.

**Unnamed cels crashed; empty layout parts did not reload
(2026-12-11).** A cel is a named or unnamed container in ATK's
application builder, and an empty box is a cel. A document holding two
unnamed ones crashed `ez`, because three lookups compared names without
allowing for none. Separately, the layout inset wrote an empty component
in a form its own reader rejected, so such a layout reopened as "not
supported". Test documents for printing found both.

**GIF local colormaps were ignored (2026-11-16).** A GIF can give one
image its own palette in place of the file's. On finding one, the
decoder copied the file's palette a second time, so such images have
drawn in the wrong colors since the code was written. A product picture
in a shipping notice showed it.

### Screen layout and scrolling

Most of these needed a view much taller than the window, or a
configuration nobody had tried.

**Page-up did nothing inside a tall inset (2026-08-18).** The backward
page command had a shortcut that judged how far to move from the height
of the first line on screen. For a line of text it almost never applied.
For a single line taller than the window, partly scrolled, it absorbed
every request, so page-up did nothing. A large picture showed it as well
as an HTML table. Nothing embedded had been taller than a screen before.
The shortcut was removed.

**"Go to end" did nothing in a tall document (2026-08-18).** To decide
whether a position is on screen, the text view checked that it fell
within the text of a displayed line, not that the line's bottom was
inside the window. The answers differ only when one line is many screens
tall. The end of such a document counted as visible, so "go to end" did
not scroll. The check now includes the line's bottom edge.

**"Go to end" jumped to the start (2026-08-18).** Once "go to end" did
try to scroll, the search for how far to move back counted only the
lines before the target's line. In a document that is one line there are
none, so it concluded that it could not move far enough and went to the
top. It now counts the target's own line.

**Paging past the end blanked the window (2026-08-18).** Paging forward
by more than what was left of the last line set the top of the window
just past the end of the document, where there is nothing to draw. This
can happen in any document that runs out exactly, but tall tables made
it ordinary. It is the suspected cause of a complaint that started the
scrolling work: pressing space skipped the end of a message. Paging now
stops with the end at the bottom of the window.

**A held click on the scrollbar end blanked the window (2026-08-18).**
The button at the bottom of the scrollbar repeats if held for a tenth of
a second, which an ordinary click can exceed. The second request used a
shortcut whose own comment said it applied to the current top line, but
the code applied it to any position. It returned the target unmoved, at
the very end of the document, and the window drew blank. The shortcut
now checks its own condition.

**Paging skipped text inside a line taller than the window
(2026-11-15).** When paging forward within one line taller than the
window, the text view added the amount already scrolled a second time.
Each press jumped farther than the last and skipped what lay between.
Typed documents rarely have such a line. In HTML mail a tall table row
is one, and a whole block of a newsletter could go past unseen.

**A partly visible layout cell drew as an empty box (2026-11-15).** On
its first draw, an `lset` cell sized its contents by the part of the
cell then visible. A button that first appeared partly clipped had no
room for its label and showed an empty outline until something redrew
it. The first draw now uses the cell's full size.

**Scrolling a partly visible inset copied the wrong pixels
(2026-12-23).** A text view scrolls by copying what it already shows and
drawing only the new strip, assuming all of it is on screen. A text
inset partly scrolled out of its document copied whatever lay over the
hidden part, such as the menu bar. In a demonstration calculator this
made buttons look like thin bars that could not be clicked. A partly
visible view is now redrawn.

**Zoomed images lost a row or column (2026-08-20).** The zoom routine
converted the scaled width and height to whole numbers by truncating, so
a 31-pixel icon scaled to 30 came out at 29. The HTML renderer's zoom
percentage was also truncated, which made the loss common. The size is
now rounded, and the source position is kept inside the image.

**Tree node width and height were ignored (2026-12-08).** The tree view
declares `NodeWidth` and `NodeHeight` attributes and its layout reads
them, but the routines that set and report attributes had no case for
either. Setting one printed "Unrecognized Attribute". Nothing in the
tree ever set them, so it went unseen until printing was tested on every
tree style.

**Buttons with an unknown style or color did not show (2026-12-08).** A
pushbutton with a style number the view did not know fell back to the
plain style for drawing but not for sizing, so it was given no height
and drew nothing. One with a color name the window system could not
parse came out black on black, because the button offered black as the
substitute for both text and background. Unknown styles are now plain,
and a bad background name gives white.

**One-letter buttons sized from uninitialized memory (2026-12-11).**
`sbutton` sizes a one-letter button from the letter's height, and on
that path never fetched the font measurements that every style then
uses. The button took its height from whatever the stack held, so a page
of such buttons lost captions and differed between builds. A lost style
on saving, a button pushed off a short last row, and black-on-black text
for an unknown color were fixed with it.

**An annotation's contents stayed behind when the text scrolled
(2027-01-01).** When text scrolls, it tells each inset it has moved, and
an inset holding other views must place them again so they learn their
new position on the screen. The annotation inset's base class passed
the message on without doing so. Its scroll bar and text kept drawing
where the annotation had been, a click in its text put the caret there,
and the stray pieces stayed until a full redraw. Found when scroll-wheel
support made such scrolling frequent; the elevator drag had always done
it.

**Insets scrolled into view came up blank (2027-01-01).** When text
scrolls, the text view copies the pixels of the lines that stay on
screen and moves each inset's position to match, trusting the copied
picture. In HTML mail, tables scrolled in from outside the window stayed
blank: the copied picture was empty, and the inset, told only that it
had moved, never drew again. Lines holding an inset are now redrawn
after a scroll. The 1988 code already distrusted copying the last line
when it held an inset, and redrew that one.

### Printing

Found while printing was being rebuilt to write PDF.

**A missing `break` in ezprint's options (2026-12-08).** The
command-line printing tool handled `-F`, for endnotes, and ran on into
the code for `-c`, so any `-F` setting also overwrote the table of
contents option. The two were evidently not used together.

**Empty charts divided by zero (2026-12-08).** The chart's printed scale
divided by the tick spacing, which is zero for an empty chart, and the
screen scale read an unset value in the same case. A pie chart whose
values summed to zero divided by zero for every slice. Its print code
also used a variable and changed it in two arguments of one call, an
order C does not define. Empty charts were too rare for any of it to
show.

**A print child that flushed its parent's buffers (2026-12-08).** To run
the print command, `ez` starts a second process. If the command could
not be run, that process ended in a way that also wrote out the output
buffers it had inherited, so pending output could appear twice. A
related call passed a plain `0` where a pointer is required, which is
unsafe on Apple Silicon. Both are corrected.

**An accented superscript crashed printing (2026-12-08).** Printing
through `troff` asked each equation to rewrite itself in the language of
`eqn`. A letter with an accent and then a superscript was rejected by
the equation parser. The error handler then searched past the end of the
equation, and a stray semicolon let the caller print the failed result
anyway, so `ez` exited. One equation in the tree's own test document did
this.

**A line's justification depended on uninitialized memory
(2026-12-08).** The PDF text layout, ported from the later AUIS 8.0,
sometimes left a full line unjustified. It asked whether the next word
was an inset before reading that word, and so examined whatever memory
held. A test page matched its reference in about one run in three.
Filling freed memory with a fixed pattern made the fault repeat every
time. 8.0 probably has it too.

**Printing waited on every child process (2026-12-08).** Before a print
job, `ez` waited for all of its child processes to finish, discarding
results other code was waiting for. Its temporary files had predictable
names, user print commands were used as format strings in fixed buffers,
and one path never removed its temporary file. The job now runs
detached, with safely created files and bounded commands.

### Mail and messages

Mail from modern servers, and a modern filesystem, gave old code input
it had not seen.

**Message ids assume case-sensitive filenames (2026-07-18).** The mail
store names each message's file after an 18-character id in which upper
and lower case are different characters. Macs by default treat such
names as the same file. The store's own ids differ in many places at
once, so this had not happened in practice. The revival's mail mirror (the
local copy of an IMAP account; see `roadmap.md`, AMS over IMAP/SMTP)
used sequential ids that differed only in case, and a new message found
its file already holding another. The mirror now uses an alphabet
without case pairs. The store's own ids keep a very small risk.

**Two header parsers did not accept CRLF (2026-07-21).** A blank line
ends a mail message's headers. The Andrew mail reader and the bundled
`metamail` program both recognized only the Unix line ending, which was
all that Andrew had ever stored. Mail fetched from a current server ends
lines with a carriage return and line feed. The reader treated the whole
body as headers, and `metamail` reported that the headers never ended.
The reader also left the carriage return on every header line, which
showed as double spacing.

**Subscribe crashed on freed folder names (2026-07-22).** Clicking a
mail folder offers a menu of actions, and other events keep being
handled while it waits. The function held pointers to the folder's names
inside a cache that those events could discard, so choosing "Subscribe"
could read freed memory. The path for reading messages already copied
the names first. The mirror's frequent cache updates made a rare race
from 1994 happen on the first try, and the other paths now copy the
names too.

**A name collision deleted an existing message (2026-07-18).** When the
store writes a new message file it refuses to overwrite one, and on
failure it deleted the file it had tried to create. If the failure was
that the file already existed, this deleted an earlier message. A
duplicate check usually caught such cases first. The line above reads
`/* Bogus -- what if not overwrite? */`. The mirror, with a message that
slipped past the check, watched a file vanish. The fix removed one line.

**Mail headers used as printf format strings (2026-07-24).** Two
routines in `metamail` passed text taken from the message itself, an
attachment's name and an encoded header word, as the format string of
`printf`. A sender could place format codes there and have them act on
the reader's memory. The compiler's warning about non-constant format
strings found both, in a sweep for that pattern. The text is now passed
as data.

**Error output sent to a garbage network address (2026-12-03).** `ez`
could forward its error messages over the network to a log server, on by
default. To find its own address it read the system's list of network
interfaces as fixed-size records, which on BSD systems such as macOS
vary in length. The "address" it read was 16.2.0.0, and error output
went there until a firewall asked why. The lookup now uses the standard
call, and forwarding is off by default.

**A folded From line lost the host name (2026-11-15).** Long mail
headers continue onto a second line. The address parser knew a newline
followed by a space, but current mail puts a carriage return before the
newline. The parser treated it as an error, returned what it had read so
far as the whole address, and reported success, so a sender showed as
`Kohl's@???`. It now treats a carriage return as space.

### The build

Defects in how the tree was built, not in the programs.

**A build step overwrote a source document (2026-08-12).** One
directory's build wrote a launcher script named `arb` next to a tracked
document named `Arb`. On a Mac's usual filesystem those are one file, so
an early build replaced the document, and the change was committed
unnoticed. The original author then wrote asking whether an old copy
still existed, having lost his own the same way. The untouched import
still had it. The script is now built under a different name.

**A generated header kept another tree's path (2026-08-31).** The header
giving the default installation directory was rebuilt only when one of
its several inputs changed. A change to the site configuration left it
stale, so a new working tree loaded parts of the program from another
tree. It invalidated a session's testing before the list of open files
showed the cause. The header now depends on the Makefile, which depends
on all the inputs.

**A class that was built but never installed (2026-12-03).** Three help
files are stored as a text subclass whose code was built since 1994 but
left out of the list to install, in both 6.3 and 6.3.1. Nothing noticed
because `help` chooses a class by file name. `ezprint` takes it from the
file's contents, could not load it, and crashed. The class is now
installed, and `ezprint` falls back to plain text.

## Word size issues

The largest, most systemic category of defect came from a single
architectural fact: this code was written when a C `int` and a C `long`
were the same size, 32 bits. On today's 64-bit Apple Silicon, `long` is
64 bits while `int` remains 32. Code that quietly assumed the two were
interchangeable now loses or corrupts data wherever they are confused.
This section describes the classes of bug; several individual cases are
under "Word size" in "Old bugs never found till now".

This is most acute in AUIS's object system, which implements polymorphism
(one class of object overriding a method defined by another) in plain C,
using function pointers stored in a dispatch table. Historically, every
method call went through generated code that cast that function pointer to
a completely generic, typeless signature, so the compiler, seeing no
argument types at the call site, could not widen a 32-bit value to 64 bits
or preserve its sign. Five recurring failure patterns followed:

1. **A function returning a pointer, or any other 64-bit value, called
   with no declaration in scope.** Pre-standard C assumes an undeclared
   function returns a 32-bit `int`, so the upper half is discarded. This
   was the single most common defect in the codebase: more than twenty
   sites were found once the pattern was recognized in one core function
   that locates files on disk, and the later tree-wide sweep (M2 of the
   ANSI C migration, below)
   found it by the hundreds.
2. **More arguments than the processor's registers hold.** Apple Silicon
   passes the first eight integer or pointer arguments in registers and
   the rest on the stack, but only if the compiler knows at the call site
   what is being passed. Through the typeless dispatch it did not, and
   the ninth and later arguments were lost.
3. **A sentinel value corrupted by zero-extension.** The value `-1` often
   marks "unset" or "everything". Passed as a 32-bit constant through the
   typeless dispatch, it arrived in a 64-bit field as 4,294,967,295. This
   is what made a help browser's list open scrolled to the bottom.
4. **A 64-bit number read with a 32-bit format.** Numbers stored as text
   in document files were read with `%d` into 64-bit variables, leaving
   the upper half as whatever was on the stack. A drawing's position came
   out wrong by exactly 4,294,967,296, so the figure was drawn correctly
   four billion pixels off screen.
5. **A 64-bit parameter fed a 32-bit argument.** The same mechanism as
   pattern 3, with ordinary negative numbers such as scroll positions,
   indentation and margins.

Related defects involved a disagreement over the same kind of boundary
without being strictly about width:

- **Signed against unsigned.** An interface declared a method as
  returning a signed character where the code returned an unsigned one.
  With optimization on, the compiler produced a comparison that could
  never succeed, so "no line width set" read as "maximum width" and a
  figure was painted solid black.
- **A pointer stored in a number.** Two font style fields had been given
  the text `"fontdesc_Plain"` instead of the constant of that name,
  harmless while a pointer fit in an `int`. A widget class similarly
  declared a parameter too narrow for the address passed to it.
- **A file header declared with `long` fields.** A raster converter
  described a fixed 14-byte header with `long`, which matched only where
  `long` was 4 bytes. Reading such a file fed stray memory into a resize
  that consumed gigabytes. Its color inversion loop likewise stepped
  through memory 8 bytes at a time where it meant 4.

A fixed width chosen long ago can also simply be outgrown. The screen
color cache shared by every image counted its observers in a 16-bit field.
A run of photo-heavy HTML mail passed 32,767 colors and crashed. The field
is now an `int`. A message's colors are still never released, which is
listed in `roadmap.md`.

The stack problem is not confined to class dispatch. A plain C function
declared without its arguments and called with more than eight has the
same hazard. In zip, an 11-argument symbol drawing routine read its last
argument from the wrong place, took its printing branch while drawing on
screen, and crashed `ez` on any drawing with a symbol. A full declaration
fixed it.

The table-width problem in "Bison and flex" looks similar, although the
width there was the code generator's choice rather than the processor's.
The lesson is the same: code that assumes a fixed width is fragile against
a later choice by a compiler, processor or generator.

The `createinset/null` inset template, which programmers are told to copy
when writing a new inset, read and wrote its coordinates with `%d` against
`long` variables. It was not part of the build, so no compiler had looked
at it. It is fixed, so a new inset copied from it starts out correct.

## Migrating to ANSI C

The oldest parts of this codebase predate the C language standard
itself — functions are defined in the pre-standard "K&R" style, with no
declared argument types anywhere. An early attempt to correct this
wholesale, by running an automated tool across the entire source tree in
one pass, made matters considerably worse: the tool's pattern-matching
approach to inferring argument types mishandled enough edge cases that a
single mass conversion took the build from roughly zero errors to over two
thousand, with no way to distinguish genuine bugs from the tool's own
mistakes. That attempt was reverted in full.

The approach that ultimately worked rests on one observation: this
codebase's class-definition files already describe every method's real
argument types in full, for an unrelated reason — they are the input to
the code generator that builds the object system's dispatch tables — and
that generator had simply been discarding the type information once it
parsed it. Teaching the generator to emit what it already knows turns the
compiler itself into the auditor: any place where a real implementation
disagrees with its own declared interface becomes an immediate, located
compile error, rather than a bug waiting to be found by accident at
runtime.

The resulting plan runs in four stages:

- **M1 — teach the class-definition compiler to emit typed code.**
  Completed tree-wide in July 2026. This alone eliminated the
  sentinel-corruption and too-many-arguments bug families by construction,
  and caught dozens of decades-old interface mistakes — including the
  backwards `Build()` arguments described above — simply by enabling real
  type checking at every method call site. The rollout itself proceeded
  one subdirectory at a time, verified by a clean full rebuild and a
  runtime check after every step — the discipline the failed mass-attempt
  had lacked.
- **M2 — sweep for missing function declarations** throughout the rest of
  the tree, not just class methods, closing the undeclared-function
  pointer-truncation pattern for good. The sweep surfaced two
  complications of its own along the way: `malloc`/`free`/`realloc`/
  `calloc` are compiler built-ins, so a call to one with no declaration in
  scope anywhere never triggers the diagnostic being swept for — invisible
  to the compiler-driven pass, closed only by a second, deliberate search
  across every file regardless of how clean a directory's compile already
  looked; and one class's method-dispatch macro, an optimization that
  calls its internal implementation directly instead of through the usual
  indirect table, turned out to declare that implementation inside a
  header guard whose actual purpose was unrelated — avoiding duplicate
  method tables across a multi-file loadable module — which had the side
  effect of hiding a real, correctly-typed declaration from the one
  caller that needed it, harmlessly, for over thirty years.
- **M3 — convert the function definitions themselves** from pre-standard
  to standard C, one subsystem at a time, using a purpose-built tool that
  looks up each function's real signature from the class-definition files
  rather than inferring it — the safer approach the original mass-
  conversion attempt should have taken. Completed tree-wide August 2026,
  15 sessions across all 91 active directories. Consistent with M1's
  experience, real type/arity checking surfaced numerous decades-old
  interface bugs along the way — several are recounted above — and the
  conversion tool itself needed two rounds of fixes for K&R declaration
  shapes its own parser had missed.
- **M4 — enable full compiler strictness** tree-wide, once every subsystem
  has been converted, which closes the remaining scanf-format-code bug
  family as a side effect. Completed August 2026, directory by directory,
  seven waves plus an initial pilot batch.

M1 through M4 are complete across the entire active codebase. A follow-on
census retyped the empty forward declarations that the four milestones
could not see (see "Empty forward declarations hid type errors" above),
and a December 2026 pass converted the old-style functions that census had
left alone, about 400 of them in 45 directories.

## Where things stand today

`ez`, `help` and `messages` run, with most embedded inset types. Two
things go beyond restoring 1994 behavior: `messages` now displays HTML
mail, and printing writes PDF or PostScript directly, since nothing on a
modern Mac runs the `troff` the old code wrote. What works, what is still
rough, what was deliberately left out and what remains open are all kept
in `roadmap.md`, and only there.

## Further reading

- `porting-changelog.md` — the complete, dated history of every fix, in
  the order it happened
- `porting-assessment.md` — the underlying bug-class analysis, strategy
  decisions, and the full ANSI C conversion plan
- `roadmap.md` — current status, open issues, and near-term plans
- `version-comparison.md` — why 6.3.1 (the last C release) was chosen over
  the later, unfinished C++ rewrite
- `quickstart.md` — how to build and run this on a Mac
- `html-mail-rendering-design.md`, `pdf-printing-design.md` and
  `play-sound-design.md` — the designs of the three largest additions
