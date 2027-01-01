# AUIS Revival: What Was Done and Why

Last updated: 2026-08-08

This document is a narrative account of reviving Carnegie Mellon's Andrew
User Interface System (AUIS) on a modern Mac, for readers who already know
ATK and readers encountering it for the first time.

For the complete technical record this document summarizes, see:

| Doc | Description |
|---|---|
| `roadmap.md` | Current status, active projects, and open issues |
| `porting-changelog.md` | Chronological log of every fix |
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
embedding. In addition to `ez` and `messages`, AUIS is the basis for a
dozen smaller applications, including `bush`, a filesystem browser.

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
  call sites across nine files used this idiom, and it crashed three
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
turned up two:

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

This was a comparatively small amount of new code, and the visual
improvement was judged worth the effort — but, being new code rather than
old code regaining exercise, it introduced its own new defects rather than
exposing dormant ones. The calculator inset's display, once it received
real interactive testing under the new rendering path, showed two: text
was being "erased" by redrawing it in the background color, which exactly
cancels only the fully opaque center of each anti-aliased character, so the
partially transparent edge pixels accumulated into a visible ghost after
repeated use; and, separately, the X display server sometimes wrote the
correct pixels into a window's buffer without promptly making them
visible, requiring an incidental redraw — a window focus change, for
instance — before the correct text actually appeared. Both were resolved,
but both took debugging effort disproportionate to the size of the
feature, which is the general cost of this kind of optional modernization:
low volume of new code, comparatively high difficulty per defect.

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
  extensions.** AMS and IMAP were contemporaries — Crispin's first IMAP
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

## Old bugs never found till now

Bringing 1994 code onto a 2026 machine did more than require accommodating
a changed environment — it also surfaced defects that had existed in the
source for decades without ever manifesting. Two changes in particular
turned latent mistakes into visible ones: stricter runtime checks in
Apple's C library, which refuses certain unsafe patterns outright rather
than silently permitting them, and, later in the project, a build
configuration that type-checks function calls the original toolchain never
checked. Neither change introduced a defect; both exposed defects that had
been present, and untriggered, since the code was written. A sample of the
most illustrative follows. The fuller catalog — several dozen more of the
same species — is not yet consolidated in one place: some are in
`porting-assessment.md`'s bug-class writeups, some only in
`porting-changelog.md`'s dated log or in `claude-history/roadmap-old.md`'s retired detail,
and a few live only in fossil's commit history. Bringing them all into
`porting-assessment.md` as the single technical reference is a natural
next step, not yet done:

- **A core interface's arguments were declared in the wrong order for
  roughly 35 years.** The class-definition file for the figure-drawing inset declared
  one method as `Build(action, view, ...)`; every implementation, and every
  call site, used `(view, action, ...)`. This had no runtime effect for the
  entire life of the code, because nothing had ever cross-checked the
  declaration against actual usage — until the ANSI C conversion effort,
  described below, began doing exactly that.

- **A parser that never checked whether an embedded inset loaded.** `ez`'s
  plain-text container read each inset via a success-or-failure code it
  never checked. When a figure's reader failed partway through — on a
  document with an attribute this older reader didn't recognize — the
  container kept parsing from wherever the failed read had abandoned the
  file: the figure's raw internal data appeared on screen as literal text,
  and nothing after it in the document rendered at all. Fixed by falling
  back to a generic reader that resynchronizes by counting nested begin/end
  markers instead of assuming every read succeeds.

- **A debug-tracing macro that could corrupt the C library's own
  declarations.** A debugging header renames `open` to `dbg_open` with a
  preprocessor macro, so that file-descriptor leaks can be traced through a
  wrapper. In source files that happened to include this header before the
  system's `fcntl.h`, the macro rewrote the C library's *own declaration*
  of `open()` — producing a declaration of `dbg_open` with `open`'s
  variadic signature, which the wrapper's fixed three-argument definition
  does not have. For the code's whole prior life this was harmless twice
  over: K&R compilation had no prototypes to mismatch, and the calling
  conventions of the era passed fixed and variadic arguments identically
  anyway. On Apple Silicon they differ — variadic arguments travel on the
  stack, fixed arguments in registers — so caller and wrapper disagreed
  about where the file-permission argument was. Files were silently
  created with garbage permission bits, and code that had just written a
  temporary file found itself unable to reopen it, an "impossible"
  permission error that traced back, through the disassembly, to a macro
  and an include order. Fixed at the root: the debugging header now parses
  `fcntl.h` itself before performing the rename, making the poisoning
  impossible in any include order.

- **The message store's id scheme assumed case-sensitive filenames.** The
  message store names each message's body file after its unique id — an
  18-character string over a base-64 alphabet in which uppercase and
  lowercase letters are distinct values. That scheme silently assumes
  filenames are case-sensitive. In 1988 this looked like a safe
  assumption: the case-insensitive filesystems were the *older*
  systems — TOPS-10, VMS, CP/M, DOS — and UNIX, the newer one,
  distinguished case. The filesystems that ended up dominant on the
  desktop — HFS+, then APFS, and NTFS as Windows uses it — are
  case-insensitive (case-*preserving*, which makes the trap quieter
  still: names display exactly as written, they just refuse to be
  distinct). On a Mac, two AMS ids differing only in letter
  case are different strings and the same file. For thirty-five years
  nothing noticed, because native ids derive from host and timestamp and
  differ in many character positions at once. The revival's IMAP mirror
  found it in an afternoon: it synthesized ids from dense sequential
  message numbers, adjacent ids collided as filenames every time the
  encoding walked the alphabet across a case pair, and a "new" message's
  body file turned out to already exist — containing a different
  message. The mirror's fix is an id alphabet with no case pairs; the
  store's native ids remain a documented, if astronomically unlikely,
  hazard on this platform.

- **Adew's build silently destroyed its own sample document, and stayed
  that way for weeks.** `src/atk/adew/Imakefile` builds a launcher
  script from `genarb` and writes it to a file named `arb` in the same
  directory as `Arb`, the tracked `.ez` arbiter document the launcher is
  meant to open — a real ATK datastream, not source code, so a build
  silently overwriting it produces no compiler warning and no diff
  anyone would think to check. On this checkout's case-insensitive
  APFS volume, `arb` and `Arb` are the same directory entry: an early
  build run replaced the datastream with the generated script, and that
  change rode into a commit alongside unrelated work, unnoticed. The
  loss surfaced independently and from outside the project entirely —
  Adew's original author emailed asking whether an old copy of `Arb`
  still existed anywhere, having hit the same collision in his own
  history and concluded it might be unrecoverable. It wasn't: the
  revival's `trunk` branch had never rebuilt `adew/` and still carried
  the file untouched from the original import, byte-identical to what
  he was describing. Restored from that copy on both branches; the
  Imakefile now builds the launcher under a name (`arb-launcher`) that
  can't collide with tracked source and renames it to `arb` only at
  install time, in `$(DESTDIR)/bin`, where nothing tracked shares the
  name.

- **Two independent header parsers, written decades apart, made the same
  assumption about where a message's headers end.** RFC822 says a blank
  line separates headers from body; both AMS's own mail reader
  (`text822.c`'s `GetHeader`) and the vendored `metamail` program
  (`Read822Prefix`) implemented that check by testing for a bare `'\n'`.
  That is correct for every message the code had ever seen — the Andrew
  mail system generated and stored its own messages internally with LF
  line endings — until this project's IMAP mirror started handing it real
  wire-format mail from Fastmail/Gmail/Outlook, whose blank line is
  `"\r\n\r\n"`. Neither check ever fires on that input, with two different
  failure shapes: `text822.c`'s header loop never terminates, so it reads
  straight through the "blank line" and treats the entire message body as
  a run of unrecognized headers (displayed in a tiny font, un-decoded,
  every colon making the text before it bold — see `porting-changelog.md`'s
  2026-07-21 entry for the full symptom list this produced); `metamail`'s
  version reads to EOF looking for a separator that never arrives and
  exits with "Could not find end of mail headers", which is what actually
  blocked `cui`'s `type` command on the very first message in a real
  mirrored inbox. Both are the same one-line fix — stop letting a bare
  `'\r'` reset the "did we just see a newline" state — applied
  independently in each file, since neither parser shares code with the
  other. A third site in the same `text822.c` function turned up a day
  later: finding the blank line correctly doesn't mean the lines
  *before* it are clean — `GetHeader` still handed back each header's
  raw `"...\r\n"` verbatim, and every one of those trailing `\r` bytes
  got inserted as a literal, visible character in the ATK `text`
  object, one per header line — "double spaced" was the visible result.
  Same root cause, one level deeper in code this project had already
  touched once.

- **An explicit cast was correct on 32-bit hosts and wrong on 64-bit
  ones.** The font toolkit's bounding-box
  routine measured a string's width by calling its own sibling method
  through an explicit `(long *) &w` cast, where `w` was a plain `int`
  local. On the 32-bit hosts this was written for, `int` and `long`
  were both four bytes, so the cast changed nothing — a stylistic
  choice, not a mistake. On this LP64 port `long` is eight bytes, and
  the same cast became a real four-byte stack overflow on every call,
  silently corrupting whatever local variable happened to sit next to
  it in the frame — every time a figure-inset text label recomputed
  its size. It produced no crash, just gradually garbled label text,
  and it evaded the ANSI conversion's own compiler-warning-driven
  audit for a specific reason: that audit worked by grepping for
  `-Wincompatible-pointer-types` warnings, and an explicit cast is
  exactly what that warning exists to suppress. A census built
  entirely from compiler diagnostics could not, by construction, see
  a mismatch the programmer had already cast into silence; only
  reading the function by hand, then checking the original 1990s
  source to confirm the cast predated this project, found it.

- **A folder-action dialog held pointers into a cache that could be freed
  while it waited.** Clicking a folder in the
  mail overview brings up a "What do you want to do with 'X'?" menu —
  implemented not as a native modal but as ordinary event dispatch, so
  background timers and callbacks kept running while the mouse waited over
  the choices. The function held onto the folder's name strings as raw
  pointers straight out of the directory cache; if anything freed that
  cache entry during the wait — another window's rename/remove
  notification, a periodic refresh — the strings went stale in place, and
  clicking "Subscribe" afterward walked the freed memory character-by-
  character and crashed. One sibling path in the very same function,
  reached by "see the messages," already defended against exactly this by
  duplicating the strings before doing anything that could invalidate
  them — a comment even says so — but the defense was never extended to
  subscribe/unsubscribe or "alter subscription status." For decades this
  raced against, at most, an occasional slow local change and rarely lost.
  The revival's IMAP mirror gave the directory cache far more frequent
  invalidation traffic than the original single-user model ever produced,
  turning a latent race from 1994 into a reproducible crash the first time
  someone tried to subscribe to INBOX. Fixed by giving the affected paths
  the same heap-copy discipline the "see the messages" path already had.

- **An error-cleanup path deleted the wrong file on a name collision.**
  When the store
  writes a message's body file, it opens with `O_CREAT|O_EXCL` — and if
  the open *fails*, the error path does `unlink(File)` before returning.
  That unlink is meant to remove a partially-written file, which is the
  right cleanup everywhere later in the function, after the open has
  succeeded. On the open-failure path there is no partial file — and in
  the one failure mode where the target *does* exist, `EEXIST`, the file
  belongs to an earlier message. So for thirty-five years, any append
  that collided with an existing message file quietly deleted the
  existing message. The author suspected something: the line above the
  open reads `/* Bogus -- what if not overwrite? */`. It never fired
  because the store's duplicate check (which keys on the RFC-822
  Message-ID header) almost always intercepted true duplicates before
  the filesystem could, and id collisions otherwise didn't happen. The
  IMAP mirror lined up the holes: a message with no Message-ID slipped
  the duplicate check, an RFC 3501 `n:*` range quirk re-presented an
  already-mirrored message as new, and the mirror watched a message
  file vanish from a directory nothing was supposed to delete from.
  Fixed by deleting the one erroneous line.

- **Misspelled function names linked silently to the wrong library for
  thirty-five years.** Three mail-filtering primitives — regular-
  expression search and decomposition operations available to the mail
  system's rule-based filtering language — called functions named
  `regcomp` and `regexec` to compile and run a pattern. No function by
  either name has ever existed anywhere in this codebase; the regular-
  expression engine actually built and shipped with the software, a few
  directories over, is named `reg_comp` and `reg_exec`, with an
  underscore neither call site had. Pre-standard C never checked that a
  called function actually existed before compiling the call, so the
  compiler raised no objection, and the linker simply resolved the
  misspelled names against whatever else provided them — in this case,
  the operating system's own built-in `regcomp`/`regexec`, a wholly
  different regular-expression implementation expecting a different
  kind of first argument than the plain string these call sites
  actually pass. Every call, for the software's entire life, therefore
  invoked the wrong function with the wrong argument shape — a defect
  invisible to any compiler or linker, on this platform or any other,
  because both misspelled names happened to already mean something.
  It came to light not through an automated check (nothing about it
  would trip one) but during a close reading of the file while fixing
  unrelated compile errors as part of the ANSI C conversion effort.
  Corrected to call the codebase's own, correctly named and typed,
  `reg_comp`/`reg_exec`.

- **The same declaration mismatch, independently, in five unrelated parts
  of the codebase.** An interface file declaring
  a wrong-but-plausible type for a constructor or destructor's own
  object parameter — invisible because K&R never checked it — turned up
  on its own in form widgets and a diagram-editing framework (six
  instances), the mail reader's own message-display view classes (three
  more), and the drawing library's arrow and polyline figure classes
  (two more). Every real implementation was already correct in all
  eleven cases; only the paperwork was wrong, apparently copy-pasted
  from a neighboring class's declaration each time. A related mistake
  in the same family ran the other direction — a drawing-library base
  class silently dropped an argument all fifteen of its real subclasses
  supplied — and a dead-end variant turned up too: two destructor
  methods misspelled by one transposed letter pair ("Finialize" for
  "Finalize"), never wired to anything and never missed, caught before
  they could do damage rather than after. None of it needed a runtime
  symptom to find; it surfaced by the same method every time, once the
  ANSI C conversion's typed interfaces finally gave the compiler
  something to check these old declarations against.

- **Attacker-controlled mail headers, used as a format string.** Two
  routines in the metamail viewer — one saving a MIME attachment under a
  name derived from its `Content-Type` parameters, one decoding an RFC
  2047 encoded word from a message header — each pass text taken
  directly from the *message itself* as the format argument to
  `printf`/`fprintf`, rather than as an ordinary data argument. Any
  percent-conversion sequence a message's author places in a filename or
  an encoded-word payload is interpreted as a format directive against
  whatever the stack happens to hold at that call, not displayed
  literally — a live format-string vulnerability sitting in
  header-parsing code that has processed arbitrary, untrusted mail for
  over thirty years. It surfaced not from a security review but from the
  same mechanical format-string sweep that found every other bug of this
  shape in this project — the compiler's own diagnostic for a
  non-literal format argument flags this pattern regardless of whether
  anyone was looking for a vulnerability. Corrected by passing each
  string as an ordinary `"%s"` argument at both sites.

- **A stale, argument-less forward declaration shadowed a correctly typed
  real definition.** Dragging a
  figure in the drawing editor worked vertically but froze horizontally
  after the first motion event. The function that computes each drag
  step's constrained coordinates was, at its real definition, already
  correctly typed to write a `long` through each of its two output
  pointers — but two duplicate copies of its forward declaration,
  sitting above every call site in the same file, still used the old
  argument-less style (`static int Set_Constraints();`), which is legal
  ANSI C and gives the compiler no parameter information at all. The one
  call site that mattered — the continuous drag-motion handler — held
  its output variables in ordinary 4-byte `int`s, so every motion event
  wrote 8 bytes through a pointer to a 4-byte stack slot, silently
  corrupting whatever sat next to it. Retyping the file's forward
  declarations to match their real definitions closed the hole and
  immediately surfaced a second bug of the same shape in the same file.
  Neither was reachable by any warning this project had enabled up to
  that point — `-Werror=int-conversion` and its siblings only fire when
  a real prototype is in scope to compare against, and an argument-less
  old-style declaration is, by definition, not one. That gap raised an
  obvious question — how many other stale, argument-less forward
  declarations were sitting above correctly-typed real definitions
  elsewhere in the tree? — and a tree-wide census answered it: roughly
  6,700 such declarations, across nearly every active directory. A
  mechanical pass retyped each one to match its real definition and let
  the compiler itself separate harmless old style from genuine bugs,
  turning up a short, specific list of further defects — an AMS API
  call whose byte-count out-parameter had been declared half the width
  every caller expected, a file handle typed as a plain integer where
  every caller and the function's own body treated it as `FILE *`,
  and nine ordinary argument-count/type drifts — all fixed, none of it
  needing its own rollout milestone the way M1–M4 did.

- **A crop rectangle was never checked against the image it was
  cropping.** A raster-format converter's crop option never validated its
  rectangle against the source image's actual dimensions before reading
  it — the underlying bitmap routines don't bounds-check either, by
  design, on the assumption that callers already have. A crop rectangle
  larger than the source image read straight past the end of the
  allocated buffer and kept going, producing an 18-megabyte file of heap
  garbage instead of an error, for an operation that should have been
  rejected outright. Fixed with an explicit bounds check ahead of the
  crop.

- **Backward scrolling silently no-op'd through any embedded view taller
  than one screen — including plain raster images, not just HTML mail.**
  `textview`'s backward-page command (`BackSpace` in `atk/text/textv.c`)
  had a fast-path shortcut that computed how far to move back from a
  cached line's `y`-coordinate plus its full height. For an ordinary short
  line this arithmetic was essentially inert — a real page-up request is
  always bigger than one line's height, so the shortcut almost never
  fired — but for a single line taller than the screen, partially
  scrolled into, the same arithmetic swallowed the entire backward-move
  request every time, so `Escape-v`/prior-screen did nothing at all
  while inside such a view. Confirmed live (2026-08-18) against the HTML
  mail renderer's table layouts, but the bug is generic to `textview`
  itself, not specific to HTML content — a plain `raster` inset larger
  than the window hits the identical code path and was independently
  observed with the same symptom. Effectively dead code for 30-some
  years because nothing embedded had ever been taller than a screen
  before. Fixed by removing the erroneous shortcut and relying on the
  (already correct) shortcut beside it, based on how many pixels of the
  current line are actually scrolled off-screen rather than the line's
  total height.

- **`textview_Visible` treated text-position containment as proof of
  pixel-level visibility.** `textview__Visible` answers "is this position
  currently on screen," but for a position sitting exactly at the end of
  the last laid-out line it only checked whether that position fell
  within the line's text range — never whether the line's own bottom
  edge actually fit inside the viewport. For ordinary short lines the two
  questions have the same answer, but for a document whose entire
  content is a single embedded view many screens tall, only partway
  scrolled into view, they diverge: the position is trivially "contained"
  while almost none of the line is actually visible. This made
  "go to end" (`Escape >`, via `textview_FrameDot`) silently no-op,
  because the framing logic saw `Visible()` return true and skipped
  re-scrolling. Fixed by also requiring the last line's bottom edge fit
  within the viewport, mirroring a check the scrollbar code (`getinfo`)
  already made in the same file.

- **Backward-move-to-a-position always failed to land inside the very
  first, tallest line of the document.** Once `Visible()` correctly
  detected "not on screen" and asked `BackSpace` to scroll a target
  position into view, `BackSpace`'s own pixel-budget search only ever
  credited the height of lines strictly *before* the one containing the
  target position — correct when the target sits at its own line's top
  edge (the normal case, since the search is normally driven off the
  current top-of-screen mark), but wrong when the target sits at the
  line's *end*, as happens when the target is the very end of a document
  whose entire content is one line. With no preceding lines to credit,
  the search always concluded there wasn't enough room and fell through
  to "can't go any farther," clamping to absolute position 0 — so
  `Escape >` reset the scroll to the very top instead of leaving the
  target framed near the bottom. Fixed by also checking whether the
  line's own height (not just its predecessors') covers the remaining
  budget, landing partway into it when so.

- **Forward-paging past the end of a document landed the scroll-top on a
  position with no line of its own, blanking the screen.**
  `textview__MoveForward`'s pixel-based branch, when a forward page
  (`^v`, `textview_NextScreenCmd`) consumed the entire remaining height of
  the document's last line, unconditionally advanced the scroll-top to
  `text_GetLength()` — one past all real content. The layout code has no
  fallback for that: it formats one empty line there and whites out the
  rest of the view. This isn't specific to the one-giant-embedded-view
  case that exposed it — it's latent for any document where forward-
  paging exactly exhausts the last line — it just took a document like
  this project's HTML tables to trigger it in ordinary use. This is
  suspected to be the actual mechanism behind the project's original
  motivating complaint, that repeatedly pressing `<space>` while reading
  a message skips its last chunk and jumps straight to the next message.
  Fixed by refusing to advance past the last line; instead reveal further
  into it, capped so its bottom never scrolls past the viewport's bottom
  edge — once reached, further forward-paging is a no-op instead of a
  blank screen.

- **The scrollbar bottom-endzone click blanked the screen, but only on a
  held click.** A single quick tap already worked. Targeted `write(2)`
  tracing in both `scroll.c` and `textv.c` showed that `scroll.c`'s
  auto-repeat timer for the endzone buttons (~100ms, easy for an ordinary
  click to exceed) fires a second "jump to end" request identically to
  the first, before the mouse button is released. The second request's
  backward pixel-offset step hit `BackSpace`'s "stay within the current
  line" fast-path shortcut — a shortcut whose own comment already stated
  its precondition as operating on the current top line, but which was
  applied unconditionally to whatever position was passed in. The
  endzone jump's target is never the current top; it's a freshly
  computed line near the end of the document. Because the first
  (correct) landing had already set the view's "how far scrolled into
  this line" state to approximately the same distance being requested
  again, the second call's shortcut fired against that unrelated
  leftover value and returned the target completely unmoved — landing
  the scroll-top exactly at end-of-document, the same no-line-of-its-own
  position the forward-paging bug above already established renders as a
  blank screen. Fixed by only taking the shortcut when the position
  passed in actually is the current top position, matching the
  precondition the shortcut's own comment already claimed.

- **A decades-old include trick in `messages.c` silently disabled a whole
  class's dispatch macros — until new code finally needed one.**
  Implementing a "trust this sender's images" feature needed `messages.c`
  to read a value `text822.c` already tracked internally. The obvious
  approach — a hand-written `extern` C function declared in one file and
  called from the other — compiled and linked cleanly, then crashed the
  running program the first time that code path actually executed:
  `EXC_BAD_ACCESS` at address zero, a call through a symbol that was
  never really resolved. Darwin's dynamic-object loader (`-undefined
  dynamic_lookup`, used to build every ATK `.do` plugin) defers all
  cross-plugin symbol resolution to load time and never fails the build
  over a missing one; `messages.do` had already bound the symbol to
  nothing before `text822.do`, the plugin that actually defines it, was
  even loaded. The fix that suggested itself — expose the value as a
  proper ATK classprocedure, the mechanism every other cross-file call in
  the toolkit already uses, which forces the right plugin to load on
  first use — compiled without error and then simply didn't work: the new
  dispatch macro never expanded inside `messages.c`. The cause was a
  second, much older trap: `messages.c` wraps its own `#include
  <text822.ih>` in `#define dontDefineRoutinesFor_text822` / `#undef`, a
  bracket that has suppressed text822's entire classprocedure-macro block
  in that one file since long before this project, for a reason no
  longer recorded (the same file does the identical thing for `tree`).
  Nobody had ever collided with it, because nobody had ever added a
  text822 classprocedure that `messages.c` needed to call. The actual fix
  routes the value through `amsutil` instead — a class `messages.c`
  already calls successfully, unsuppressed — rather than disturbing
  either decades-old mechanism.

- **Every embedded `image` bevels its whole allocated rectangle, not
  just the picture — invisible for ordinary use, glaring for a decorative
  image next to a much taller sibling.** `imagev`'s `DrawBorder()`
  unconditionally draws a 5px "window pane" frame (a legitimate
  affordance for a normal, editable, user-embedded `ez` image) across
  the *entire* view rectangle it's given — including any blank space
  left over when a surrounding `lset`/`lpair` split stretches a short
  cell to match a taller side-by-side sibling. A real fixture's thin
  350×16px divider image, sitting beside a much taller 5-icon row,
  rendered as a large bevelled box instead of a thin line. Fixed with a
  new per-instance `noBorder` flag on `image`, set by the HTML renderer
  on every image it inserts; normal image usage elsewhere is unaffected
  since the flag defaults off.

- **`<img width=/height=>` was silently ignored — every image displayed
  at its raw decoded pixel size.** Nothing in the HTML-mail renderer
  ever read these attributes for display sizing (only for a heuristic
  tracking-pixel check, a separate concern). Real mail relies on the
  browser to scale images down; a real fixture's 5 social icons all
  declared `width="30"`, but 3 of the 5 source PNGs happen to be
  100×100px native assets (the other 2 are already small files) —
  ordinary real-world asset reuse, not malformed markup. The 3 oversized
  icons rendered at roughly 3× the intended size, and because a
  side-by-side split correctly reports the taller side's height for its
  free dimension, the oversized icons dragged the *entire row's* height
  up to match. Fixed by scaling any image whose decoded size differs
  from its declared `width=`/`height=` before inserting it, via
  `image`'s existing (but previously never exercised on a plain
  truecolor image) `Zoom()` method.

- **`image`'s `Zoom()` method read an uninitialized pointer for
  truecolor images — a 40-year-latent bug, triggered for the first time
  by the fix directly above.** `image__Zoom` handles four source pixel
  formats in one `switch`; two of them (`IGREYSCALE`/`IRGB`) build a
  fresh working image and then deliberately *fall through* into the
  truecolor (`ITRUE`) case, which checks whether that image is already
  the right kind before deciding whether to reuse it. But a genuine
  truecolor source — the ordinary case for a decoded PNG, and
  apparently the first time anything in this codebase had ever called
  `Zoom()` on one — enters that same check with nothing built yet: an
  uninitialized stack pointer, read and dereferenced. Confirmed live:
  scaled icons rendered as solid black boxes instead of shrunk
  pictures, not a crash, exactly the kind of silent corruption
  undefined behavior produces rather than a clean failure. Fixed by
  initializing the pointer to `NULL` and checking for that alongside
  the existing type check.

- **`image`'s `Zoom()` method truncated its output pixel count instead
  of rounding, clipping a scaled image's right/bottom edge by a
  column or row.** `buildZoomIndex` (the same function `Zoom()` calls
  to build its resampling index, right next to the uninitialized-
  pointer bug above) computed the scaled output width as a plain
  `float`-to-`unsigned int` assignment — `fzoom * width`, no rounding
  — so any ratio landing just under a whole pixel came out one short:
  a 31px-native icon scaled to a declared `width="30"` computed
  `floor(0.96 * 31) = 29`. Combined with the HTML-mail renderer's own
  zoom-percentage calculation (also a truncating integer division, a
  separate and much younger piece of code, not itself a bug — the
  percentage-based `Zoom()` interface just amplified it), this was a
  double truncation, systematically landing short rather than
  occasionally. Confirmed live: several of a real newsletter's scaled
  icons visibly missing their rightmost column of pixels. Fixed by
  rounding instead of truncating, plus a defensive clamp on the
  resulting per-pixel source index (a rounded-up output size means the
  highest index this loop computes is correspondingly larger, so it's
  clamped into range rather than trusted not to ever read one pixel
  past the source buffer).

- **An interactive demo's own display size was a `short` for 35 years,
  and the clamp that happened to protect it got raised out from under
  it.** One of ATK's original arb-object demos — an on-screen piano
  keyboard, embedded via `arbiter`/`arbiterview` in a sample mail
  message — rendered as nothing: no box, no error, just zero space
  reserved where it should have appeared. Its layout tree, queried for
  its real desired height, genuinely comes out around 33,000 pixels
  tall (a nested `textview` showing the tune as 68 lines of raw note
  data explodes once squeezed into a narrow column). `struct viewitem`
  in `txtvinfo.h` — the struct a line of text uses to remember how much
  space an embedded view was given — still declared that height as a
  plain 1988 `short`, so 32991 silently wrapped to -32545, and that
  negative height is what actually got reserved: nothing. The reason
  this had never surfaced before is almost more interesting than the
  bug itself — a size-clamp in `lpair.c`, raised from 2048 to 1,000,000
  a few days earlier to fix an unrelated, legitimate problem (tall HTML
  table content under-reporting its height), had for decades been
  silently *mis-sizing* this same piano a different way: the clamp's
  old, lower threshold made it pick the wrong sibling's height instead
  of erroring, so the tune display had presumably never been fully
  visible on any machine this demo ever ran on. Fixing the real bug
  (widening the `short` to `long`, matching every other size
  computation in the same call chain) reopened the question the old,
  buggy clamp had been accidentally answering: with the clamp no longer
  silently rescuing it, the piano rendered but came out noticeably
  larger than trunk's version, plus a one-time "settle" resize on first
  interaction.

  A second real bug turned up alongside it: an empty `lset` spacer leaf
  (a childless cell used purely for layout padding) was echoing back
  whatever height `drawtxtv.c`'s embedded-view query happened to offer
  it — typically an effectively unconstrained 16,382 pixels — instead of
  reporting its own, honestly small, desired height. Fixed in `lpair.c`
  (committed 2026-09-01): a true leaf with no children at all now clamps
  to `STARTHEIGHT` rather than echoing the offered headroom.

  What remained after both of those — genuinely too-tall overall sizing
  and the settle-transition — turned out not to be a bug at all, but an
  architectural mismatch. The 1988 arb data's percentage splits were
  authored for the *old* engine, which never genuinely summed stacked
  children's real content height: a stacked split queried the way
  `drawtxtv.c` queries embedded views used to short-circuit to a single
  flat placeholder (`STARTHEIGHT`) for the *entire* subtree beneath it,
  regardless of how many rows were inside. The 2026-08-18 fix (needed
  for real HTML-table content elsewhere) made stacked splits genuinely
  sum their children's real heights instead — correct, and necessary
  elsewhere, but it means this old data's percentages, tuned around the
  old flat-placeholder shortcut, no longer reproduce the original visual
  proportions once real per-leaf sizes are actually being summed.

  Two attempts to fix this by tuning a shared constant were tried and
  rejected: lowering `valueview__DesiredSize`'s shared `75×75` fallback
  (used by every button/slider/key-octave across *all* of AUIS that
  doesn't define its own size) brought the piano close to trunk's
  proportions but broke `GSC.ez`'s cookie-order sliders, which depend on
  that same default staying `75×75`. Giving `pianoV` its own
  `DesiredSize` override made the *total* worse, not better (traced
  live: ~331px to 577px), because a bigger, more honest number for one
  leaf still feeds directly into the same sum that inflates everything
  else. Both were reverted.

  The actual fix was a single, correctly-targeted data edit, not a code
  change — but finding the right field took real archaeology. The
  arbiter widget's *own* `cel` dataobject carries an `application did
  script desw desh mode` trailer (`cel.c`'s `cel__Write`/`cel__Read`),
  distinct from the *enclosing `lset` slot's* own `type pct nobar
  vcenter autoheight application did lid rid` trailer — two different
  structs, two different trailer formats, sitting a few lines apart in
  the datastream and easy to conflate. An earlier attempt this session
  to bound the arbiter's height by setting `desh` had edited the
  *enclosing lset slot's* trailer line (which has no `desh` field at
  all), not the arbiter's own — which is why it measurably had zero
  effect no matter what value was tried, and why the trace evidence at
  the time looked like `celview__DesiredSize` was never being reached
  for this object (a red herring: the arbiter's own `cel.refname` field
  turned out to hold `ab2`, not the `ab1` being searched for — `ab1` is
  the *lset slot's* separate refname field, a different piece of data
  entirely; the trace was filtering on the wrong string the whole
  time). Once the correct trailer line was found
  (`revival/piano_isolated.ez`, the `1 539486728 0 0 0 0` line
  immediately following the arbiter's nested content) and its `desh`
  field set to `150`, the fix worked immediately and completely:
  `celview__DesiredSize`'s existing `self->desh != UNSET` short-circuit
  (already correctly implemented, never the problem) now returns right
  away without depending on child-linking timing, which fixed the
  settle-transition as a side effect along with the oversized rendering.
  Committed 2026-09-03. The result renders slightly *better* than
  trunk's legacy piano, purely because of this branch's independently
  improved font selection.

**A real, separate build bug turned up along the way and is now fixed.**
`andrdir.h` (generated from `site.h`'s `DEFAULT_ANDREWDIR_ENV`, the
fallback `AndrewDir()` uses when no `ANDREWDIR` env var or
`AndrewSetup` file overrides it) was found stale, still pointing at a
different checkout's `build/` tree — silently loading every
dynamically-loaded class's `.do` files from the wrong place while
statically-linked code correctly reflected this checkout, a confusing
hybrid that invalidated a chunk of this session's early live-testing
before `lsof` on the running process exposed it. The generating rule
(`src/overhead/util/hdrs/Imakefile`) only depended on `system.h`, but
the recipe (`GENHDR_CMD`) actually bakes in values from `site.h`
transitively via `andyenv.h`, `allsys.h`, `allsys.mcr`, `site.rls`,
`site.mcr`, and the per-platform `$(SYSTEM_H_FILE)` — none of which
were listed, so a `site.h`-only change (exactly what happens when
setting up a new branch) never triggered regeneration. Fixed by making
`andrdir.h` depend on `Makefile` itself instead of enumerating each
upstream input individually: `Makefile`'s own self-rebuild rule already
depends on all of them, so this one edge transitively covers the known
bug and any future one in the same family, at the cost of occasionally
rebuilding `andrdir.h` on a config change that doesn't actually touch
`DEFAULT_ANDREWDIR_ENV` — cheap and harmless. Committed 2026-09-03.

None of these are new mistakes. Each was introduced once, decades ago, and
never triggered — because the exercising code path was never run, because
nothing had checked a declared interface against its actual usage, or
because an earlier C library was more permissive. There was no test suite
to find them: what did was a stricter compiler, real use, and weeks of
manual, heuristic-driven work — grepping for a suspect pattern, rebuilding
with `make -k` to surface every hit at once, then reading each one by
hand. This development and repeated toil was done by Claude Code,
primarily with the Sonnet model managing delegated sessions following an
evolving `sonnet-playbook.md`, with the Fable model occasionally used for
reviews and for difficult problems.

**One exception, caught the same day it was made.** A drawing editor's
on-disk format for a figure's "mode" attributes packs three single-
character flags onto one line; the code that writes that line built all
three characters but only ever wrote two, silently dropping the third —
"halo" — on every save, a plain thirty-year-old bug fixed like the rest
above. Fixing it exposed a second, previously dormant bug in the very
same function: the three flag buffers were declared
`static char foo[2] = "?"`, scratch space seeded with a literal `?` and
only ever overwritten when their flag was on, never reset when it was
off. Because `halo` had never actually appeared in the output before,
its stale `?` sentinel was invisible; the moment the fix started
printing it, every figure with the halo flag off — effectively all of
them — got a literal `?` appended to its Mode line, desynchronizing the
reader for the rest of the document. Caught within hours by manual
round-trip testing (open, edit, save, reopen), not by any compiler
warning — nothing about a string that compiles cleanly but holds the
wrong content trips a diagnostic. Fixed by dropping `static` and letting
the buffers default to empty, which is arguably a second correction to
the same original mistake: true K&R C never allowed a stack variable to
carry an initializer at all, so the 1988 author most likely reached for
`static` only to make the `= "?"` syntax legal, not because persistence
across calls was ever wanted.

**Forward paging through a long HTML mail message stopped well short of
the true end (2026-09-13) — not an ancient bug, a self-inflicted one.**
The buggy code (`textview__MoveForward`'s "last line" cap branch,
`textv.c`) didn't exist in the original ATK; it was added by *this*
project on 2026-08-18 (`de73971e25`, item h. in `porting-assessment.md`)
to fix a different bug — `^v` blanking the screen at end-of-document.
That fix introduced this one, caught 3.5 weeks later. Long open as a
partial diagnosis (previous theory: the total content-height query
might under-report — it doesn't; see `porting-assessment.md` item r.
for the full superseded trace). Root-caused via a live `lldb` session
driven directly against an
`htmlatktest.test writeds` output — no live `messages`/mbox needed. The
bug: `textview__MoveForward`'s "last line" cap branch (`textv.c`)
computed `newOffTop = self->pixelsComingOffTop + (units - i)`, but
`(units - i)` alone was already the correct answer — `i` is seeded to
`-self->pixelsComingOffTop` for exactly that reason. Adding
`self->pixelsComingOffTop` back in is harmless in the ordinary
multi-line case (every whole line consumed along the way resets it to
0 first), but this renderer's whole-message-as-one-giant-embedded-view
shape means the very first line examined is also the last, so this
branch runs on the loop's first iteration, before any such reset,
double-counting the already-scrolled amount. Confirmed live: four
successive 367px page-forward requests produced `pixelsComingOffTop` =
367→1101→2569→5505, exactly `2×previous + 367`, capping after 5
requests instead of the ~18 a linear advance needs — while the same
367px page-*backward* requests (no equivalent double-count) decremented
linearly, 19 requests to unwind the same range. That's the entire
"forward reaches an apparent end in a handful of presses, backward
needs several times as many to get back to content forward never
showed" bug. Fixed by dropping the erroneous re-add
(`newOffTop = units - i;`); re-ran the identical trace post-fix and
forward now advances linearly too (18 requests to cap, matching
backward's 19). Committed 2026-09-13.

That fix's claim that the re-add was harmless outside the last line
was wrong. The branch for any other line taller than the remaining
distance had the same `+=`, and it is original 1994 code. Hand-typed
documents rarely have a line taller than the window, so it never
showed. HTML mail does: in the Economist, every `<space>` after the
first inside a tall table row jumped a screen plus everything already
scrolled into the row, and the "Vote in the poll" block was usually
among what went by unseen. Fixed 2026-11-15 the same way.

**Book Rack's review cards and page margin (2026-09-27) — also this
project's own code, and misdiagnosed for several sessions.** In
bookrack.html, each Book Reviews card's text was crushed to a word or
two per line, one card's cover was clipped to half its width, and
Featured Titles text ran flush against the right edge of the page. The
working theory was that ATK couldn't pass a table's declared width down
through a text view embedded in another text view. Several fixes built
on that theory were tried and reverted. The dump of the table tree built
by the HTML renderer (`htmlatktest.test dump`) already showed a simpler
cause, and a screenshot confirmed the theory wrong: the card pair was
getting its full 630px. The table builder (`htmlatk.c`) had three
separate gaps:

- It ignored `rowspan` when counting columns. Each review card places a
  15px spacer beside its text with `rowspan="5"`; the rows below it
  looked one cell short and were padded with a proportional filler
  that took half the text's width. The renderer's own comments assumed
  real mail never uses `rowspan`, from an early fixture survey that
  predated bookrack.html, which uses it 17 times.
- An empty `<td>` with no `width=` got an equal share of its row, where
  a browser gives it no width. One card uses such a cell beside its
  cover, so the cover got half the space.
- A fixed-width cell could only be placed as the left child of a
  split, so fixed-width cells at the right end of a row got no width.
  The newsletter's whole body sits in a row framed by 1, 10 and 4px
  columns on each side; the left frame rendered and the right one
  vanished, leaving no right margin. `lpair` already supported a
  fixed-width right child in AUIS 6.3.1 (`lpair_BOTTOMFIXED`), but `lset`
  had never exposed it; a new `lset` split type now does.

The page margin was found by measurement, not by reading code: a
temporary trace, enabled by an environment variable, logged each table
cell's placed position and width against its visible clip rectangle for
one run of the HTML previewer. It showed a 15px inset on the left and
none on the right, which pointed straight at the frame columns.

The same measurement exposed a fourth, smaller gap, outside the table
builder: the scrolling wrapper around a pixel-width table reported
itself 4px narrower than the width its content was laid out at, so a
table that fit the window was clipped on the right without a scrollbar.
Two separately chosen safety margins (8px and 12px) had drifted apart;
they are now one shared constant.

Closing the remaining differences from Thunderbird turned up one more
old default. Text in table cells was fully justified, stretched to both
margins, and nothing in the HTML asked for it. A `text` object with no
global style starts from `style_LeftAndRightJustified` (`text.c`), a
default that dates back to AUIS itself. The message body had never
shown it only because `text822.c` gives the body its own left-justified
style; the cell text objects the table renderer creates had none.

The rest were places where the table builder fell short of how a
browser lays out a table, each visible in the same newsletter:

- A cell got only the height of its content, so side-by-side cells
  with different backgrounds ended at different heights. Each cell now
  takes the full row height, paints its background across it, and
  places its content by `valign`.
- A cell whose `rowspan` covers the whole table put its full height
  into the first row; since rows are built as separate strips, that
  pushed an author's name far below its title. Such cells now become a
  column beside the other rows.
- Floated tables were paired two at a time and sized only by
  percentage, so two 290px review cards stretched to meet each other.
  A run of floats now keeps each pixel width and leaves the gap between
  them.
- `<div>` was treated like `<p>`, with a blank line before and after.
  Browsers give a `div` no margins, and Gmail writes one per line, so
  its mail was double-spaced.
- ATK text can't flow around an image, so a paragraph opening with a
  floated author photo put one line beside the photo and the rest
  below it. The paragraph now becomes two columns, image and text.

The Economist's "Insider" newsletter exercised a different corner: a
600px column of black and white bands, built from layers of 1x1 wrapper
tables and `<div>`s that carry the colors and the width.

- The hidden preheader is a run of zero-width and narrow-space
  characters behind `max-height:0; overflow:hidden`. Each character
  showed as a `?`, and the styles that hide the block weren't kept.
  Both are handled now.
- Wrapper tables are flattened so one huge view doesn't break
  scrolling, but flattening threw away their colors and widths. They
  now pass background and `max-width` down to the tables inside them,
  which are drawn as a centered column.
- ATK paints no background behind text, only behind table cells. Light
  text sitting over a background that only CSS painted came out
  invisible, and links on black kept the default dark blue. Text colors
  are now checked for contrast against the background actually painted
  under them, and a link on a dark cell gets a light blue.
- Paragraphs whose CSS sets zero margins no longer get a blank line,
  and empty spacer cells take their column's width from the other rows.

The same newsletter's editor photo never appeared, and the cause was
older than the mail code. AUIS shipped its own copy of the IJG JPEG
library, version 4 from December 1992. Progressive JPEGs, which
modern image servers favor, arrived in version 6 three years later,
so the old decoder rejected them outright. The codec now comes from
the system's libjpeg-turbo, linked statically into `jpeg.do` just as
the vendored copy was. That makes it the first library the build
takes from Homebrew in place of one it once carried itself. The
rewrite also picked up CMYK JPEGs, which the 1992 code couldn't read
either.

A play icon on one of its buttons drew as a black square. ATK images
have no alpha channel, and the PNG decoder simply dropped it, so
see-through pixels kept whatever color they stored, which is usually
black. The decoder now blends them onto the color the HTML renderer
paints behind the image. The same button belonged to a phone-only
block that the email's stylesheet hides on desktop. The parser now
reads one kind of stylesheet rule, a class set to `display:none`, and
skips `@media` blocks.

National Grid's giant navy box was a fallback inside `lpair`, the
class that splits a view in two. When the top half of a stacked pair
asked for more height than the pair had, `lpair` split it 50/50
instead. The message's outer border is a 1px rule stacked under the
content. With the content a few pixels short, that rule got half the
message, and every nested pair halved again. Overflowing content now
gets the whole pair, clipped at the bottom.

Why the content came up a few pixels short took a test page of two
floated tables to find. The horizontal scroller that holds a wide table
reserves room for its own scrollbar as a constant, because the real
sizes aren't set until its first paint. Its comment adds up the parts
to 24 pixels; the constant said 20. Every scrolled table had been 4
pixels short since the scroller was written.

A review of the renderer's shortcut paths followed. Each table cell
is rendered by a walk of its own, and several paths build table
structure without going through the normal one. Each had rebuilt the
surrounding context by hand and dropped a different part of it: a
cell's borders, its side padding, its background, every font and color
set outside its own table. Cells now inherit what CSS says they should,
including Firefox's quirks-mode rule that only color and font family
cross into a table when a message has no doctype, and the two splice
paths share one helper. The audit is in
`html-mail-rendering-design.md`, "Context across the build paths".

bookrack's book covers lost their right edge for a simpler reason.
Each review card declares a 150px cover column beside a 140px text
column, but the renderer split table rows by column count alone and
ignored declared widths, so the cover got 145px. Rows whose cells all
declare pixel widths are now split in those proportions.

That was only part of it. Every table cell is a text view, and a text
view keeps a 2px margin on each side of anything embedded in it, so
each level of nesting cost 4px that a browser doesn't spend. The covers
sat two levels deep. HTML cells now set that margin to zero. The same
pass turned up three other ways cells came out a few pixels short: the
newsletter's fixed-width side columns were left out of its minimum
width, `cellpadding` was left out of fixed icon columns, and a
flattened wrapper cell lost its side padding. The last one had kept
The Economist's masthead text pressed against the edges of its column,
with only that 2px margin between them.

Rounded corners came next. ATK has rounded-rectangle drawing calls,
but a table cell's color is painted by the text view inside it, so the
corners have to be cut afterward: once the cell's content has drawn,
its view repaints each corner pixel outside the curve in the color of
the cell around it. X draws curves without antialiasing, so each
corner pixel is sampled sixteen times and blended. Two bugs surfaced
on the way: the first draw of a cell takes a different code path from
a redraw and skipped the corners, and a cell nested directly in
another had its background overwritten by its parent's, which no one
had noticed while such cells had no padding to show it. LinkedIn's
outlined buttons then needed shrinking to fit their labels, which this
renderer can't measure; their width is estimated from the label's
length and font size. Round images, LinkedIn's avatars and the
Economist's editor photo, can't be cut afterward the same way, so each
is masked as it loads, its corners blended into the color behind it,
as transparent PNGs already were. Testing them turned up an original
lset bug: a cell's first draw sized its content by the part of it
then visible, so a button drawn while still partly clipped had no
room for its label and showed an empty outline until redrawn. The
last square corners, the Economist's poll button, belonged to a table
whose border was assembled from four separate strips; wrapping the
table in one rounded cell gave the corners an owner.

LinkedIn's "extra space above the logo" turned out, once measured
against Thunderbird pixel by pixel, to be two errors pulling opposite
ways: the logo sat 18px low, while everything below it was packed too
tight, because a table's own CSS padding had never been applied
anywhere. Fixing the padding then exposed an `<hr>` drawn with a blank
line on each side, 13px more than a browser's margins, which the
missing padding had been hiding. Sizing buttons to their labels was
less tidy: the layout is built before any font exists, so label widths
are estimated, and each improvement to the estimate wrapped some other
label. The estimate now errs wide, and measuring the text at layout
time, as a browser does, is the next piece of work.

Email templates space their sections with blank table rows of a
declared height, and the renderer had always dropped them, because a
row could be no shorter than a line of text and keeping them doubled
the whitespace. The padding work had meanwhile produced rows of exact
pixel height, so spacer rows now come back at the height they ask for.
Bookrack opened up by about ninety such gaps, close to Thunderbird.

That exposed covers and buy buttons sitting lower than Thunderbird's.
The first diagnosis, read from the markup, was wrong; the second, a
blank line at the end of each cell, made no difference on screen. A
temporary trace of every card cell's height request found it in one
run: a 25px buy button standing in a 44px row. An embedded view hangs
below the text baseline, so a line holding only an image still
reserved a font's height above it. Table rows had been given a
one-point font on their lines for exactly this in September, but
images never had. With images treated the same way, the covers, the buy
buttons and LinkedIn's long-misplaced logo all moved into place.

The button-width estimates were then retired. The layout is still
built before any font exists, but lset now marks a box as shrink-to-fit
and measures its text once it reaches the screen, with the same
line-layout routine textview uses to draw. Every button fits its label
snugly, in whatever font and size it is drawn.

The GIF loader had always closed a file it was handed, and every
caller then closed it again. It went unnoticed for thirty years
because a second `fclose` of a stdio stream usually fails quietly. Mail
made it a real double free: the renderer reads a fetched image from
memory through `fmemopen`, and the senders that label JPEGs as GIFs
send each one through the GIF loader first, which fails and closes the
stream, after which the renderer closes it again. The JPEG loader had
the same habit and lost it when it moved to libjpeg-turbo; the GIF
loader now closes only files it opened itself.

The JPEG loader also never read Exif orientation, which predates it:
the 1992 decoder came before phone cameras recorded rotation instead
of rotating pixels. A sideways-stored photo now turns upright on load.

The mail address parser had never seen a carriage return. Its lexer
knew that a newline followed by a space continues a header, but CRLF
mail, which is how IMAP stores everything, puts a CR before that
newline. The CR was a bad token, and the grammar's error recovery
returned what it had read so far as the whole address and reported
success. A two-line `From:` such as `Kohl's` on one line and the
address on the next came back as the bare name with no host, which
the caption showed as `Kohl's@???`. The lexer now treats a CR as
whitespace.

The same lexer had a second, older-style flaw. Its helpers for
comments and quoted names copy what they read into `yytext`, which in
the original `lex` was an array of its own. `flex`, which replaced lex
long ago, makes `yytext` a pointer into its input buffer unless told
otherwise. A sender written the old way, `jdoe@example.com (Jane
Doe)`, ends in a comment; reading it ran to the end of the buffer,
flex moved the buffer, and the name came back as a lone `(`. One line,
`%array`, restores lex's behavior.

One hang turned out to be a new library meeting old code. Every so
often, every open ATK window froze at the same moment, idle, with the
X server and its `xterm` still fine. The stuck processes were all
waiting for the X display lock inside `XRefreshKeyboardMapping`, which
`xim.c` calls when the server reports that the keyboard or modifier map
has changed. On a modifier change, libX11 takes the lock and then
recomputes any keys rebound with `XRebindKeysym`. That recomputation
asks which modifier a keysym belongs to, which fetches the map, which
takes the same lock again. AUIS has rebound its keys with Caps Lock and
Num Lock variants since the early 1990s. The double lock did no harm
until libX11 1.8 turned thread locking on by default, making the lock
real. `xim.c` now skips the call for modifier changes when XKB is
active, since Xlib then follows the new map on its own. A no-op
`xmodmap` command that clears and restores the Lock modifier
reproduces the hang every time on the old code.

Kohl's builds its hero picture from three slices in a row of table
cells, each `<img width="100%">`, and the renderer drew them as
mismatched 100px strips. The image scaling added in August read the
width with `strtol`, which stops at the `%`, so every full-width
image in every message had been shrunk to 100 pixels. Fixing that
alone wasn't enough: the slices are double resolution, and
"100% of my cell" can't be answered while the layout is being built.
Such images now carry their percentage to a small view that scales
them to whatever width the window gives, and a row of image-only
cells is split by the images' own widths, as a browser does. The
picture came together on the first live try.

Bringing an Amazon shipment notice up to Thunderbird turned up two
genuine bugs below the HTML layer. The GIF decoder, on reading a
GIF with a local colormap, copied the global colormap a second time
instead, so such GIFs have drawn in the wrong colors since the code
arrived; it also skipped the extension that marks a transparent
color, which is now drawn as the background behind the image, as
PNG transparency already was. And rounding an image's corners, added
the day before for LinkedIn's avatars, silently did nothing to
palette images: `image_Expand` converts an image to true color in
place and returns it, and the new code took that return for failure.
Two layout bugs were the renderer's own. A full-width table row
with a minimum width was measured at that minimum width, which
wrapped Amazon's tracker labels into 24-pixel columns and left 86
pixels of blank space; a one-line trace of every size query, run
once live, pointed straight at it. And a box sized to fit its
content asked the content's width by offering it effectively
unlimited room, which an aligned cell answered by echoing back, so
the Track package button filled the page.

**A fix that broke every image (2026-11-30).** Trunk's filter for
`.ez` files saved with PC line endings (2026-08-17) wrapped each file
ez opened in a stream that turned CRLF into LF as it read. The stream
had no way to seek, and nothing warned that it couldn't.
`image__Read` copies an image's data to a temporary file, then seeks
back to parse it; the seek failed quietly, the parser found itself at
`\enddata`, and every document with an image inset failed to load,
with a cascade of mismatched-`\enddata` warnings after it. It
surfaced in the first ez test after merging trunk into the `html`
branch. The filter now hands back a real file every time: the file
itself when it has no CRLF, which is nearly always, or a temporary
file holding the normalized text.

**Space at the end of a message (2026-12-01).** In messages, space
pages through a message and goes on to the next once the whole body
has been seen. On HTML mail it sometimes took an extra press onto a
blank page first. The end test asked ATK whether the document's last
position was on screen, and two things defeated it. The body ends in a
newline, which puts that position on an empty line that is laid out
only when there is room for it; and a body that is one tall table,
paged to its end, stops with its bottom at the window's full height,
five pixels below the margin the test allows. Two fixes built on
guesses failed in testing; a trace of the textview's line table on
each press showed both causes at once, and that a line's recorded y
is already its position on screen. Messages now measures how far the
body's last line of content reaches below the window: nothing left
goes on, less than a window scrolls exactly that far, so the last page
ends at the bottom, and more pages as before.

**A class that was built but never installed (2026-12-03).** Three help
files (`hlptext.help`, `rawtext.help`, `srctext.help`) are stored as
`hlptext`, a text subclass from the source-editing package. The
package's Imakefile has built `hlptext.do` since 1994, but it was left
out of the list of objects to install, in both the 6.3 and 6.3.1
releases; 8.0's Imakefile has it. Nothing noticed because `help` and
`ez` choose a document's class from its file name, and `.help` maps to
plain `text`. `ezprint`, built for the first time in the revival during
the PDF printing work, takes the class from the file's own
`\begindata` header instead, failed to load `hlptext`, and crashed on
the NULL it got back. The class is now installed, and `ezprint` falls
back to `text` for any class it cannot load.

**Error messages sent to a stranger (2026-12-03).** A firewall prompt
asked why `ez` wanted to send a UDP packet to 16.2.0.0 while printing.
At startup `ez` redirects its stderr over UDP to a "console" error-log
server on the display's host, a CMU-era feature that was on by default
(`ErrorsToConsole`). With `DISPLAY=:0` there is no host name, so it
asked `getaddr()` for this machine's own address. `getaddr()` walked
the `SIOCGIFCONF` interface list as an array of fixed-size records, but
on BSD-derived systems, macOS among them, the records vary in length,
so after the first one it read from the wrong offsets. It took its
"address" from the first four bytes of the next record's socket
address, `10 02 00 00` (length 16, family `AF_INET`), which is
16.2.0.0. Every later stderr line from such an `ez` went there. The
same garbage address also fed AMS message-ID generation and the other
`getaddr()` callers. `getaddr()` now uses `getifaddrs()`, and
`ErrorsToConsole` defaults to off.

**A layout cell asked to update a view it never had (2026-12-07).**
Opening the `launchapp` tour's "Layout" page crashed `ez` at once. An
`lset` (the inset that divides a space into rows and columns of cells)
can be a split, which only holds other lsets, or a deliberately empty
cell; neither has a child view. `lsetview__WantNewSize` nonetheless put
every cell that received it into "update" mode, and the next update
called through the missing child. That page has 13 empty cells and 48
splits, more than any other document in the tree, which is why nothing
else tripped it. `WantNewSize` now ignores splits and empty cells, and
`Update` refuses a missing child as a backstop. The first, narrower fix
(guarding only `Update`) turned the crash into an endless redraw loop,
since `WantNewSize` kept re-arming the cell.

**`.ezinit` errors reported through a 32-bit hole (2026-12-07).**
`init.c`'s `ErrorMsg`, which reports mistakes in a user's `.ezinit`,
was declared as taking a format and four `int`s, and callers passed it
strings for `%s`. On a 32-bit machine an `int` and a pointer were the
same size; on arm64 every file name or command name in such a message
was cut to 32 bits. It is now a true variadic function using
`vsnprintf`. Found by the K&R prototype pass described under "Migrating
to ANSI C", the moment the function had a real prototype.

**A calculator that overflowed on big numbers (2026-12-08).** The
calculator inset keeps the number being typed in a 25-byte buffer. Any
value above about 10^17, whether loaded from a document or produced by
a calculation, needed more room once printed in full, and ran off the
end of it. Its operator keys had a second fault: they built the display
by formatting the old display text into the same buffer it was being
read from, one of the overlapping-copy errors that modern libraries
catch and abort on. Both turned up while writing test documents for PDF
printing, and both are fixed with bounded copies.

**A missing `break` in `ezprint` (2026-12-08).** `ezprint`'s option
parser handled `-F` (endnotes) and then fell through into the `-c`
case, so any `-F` setting overwrote the table-of-contents option with
the endnotes argument. Nobody used the two together, so nothing ever
looked wrong.

**Tree attributes the tree never accepted (2026-12-08).** The tree view
declares `NodeWidth` and `NodeHeight` attributes, and its layout code
reads them, but the routines that set and report attributes had no case
for either. Setting one printed "Unrecognized Attribute" and was
ignored. Nothing in the tree ever set them, so it went unseen until the
PDF printing work tested every tree style.

**Charts with nothing in them (2026-12-08).** The chart's printed scale
divided by the tick spacing, which is zero for an empty chart, and
stopped one tick short of the screen's last label; the screen's own
scale read an uninitialised value in the same case. A pie chart whose
values summed to zero divided by zero for every angle and percentage,
and its print code passed `current_degree` and `current_degree +=
degrees` as two arguments of one call, an order C leaves undefined.
Empty and all-zero charts were rare enough that none of it showed.

**A print child that flushed its parent's buffers (2026-12-08).**
`print.c` ended its `execlp` argument list with a plain `0` where a
pointer is required, a hazard for variadic calls on arm64, and when the
`exec` failed, its forked child called `exit(0)`, which flushes the
stdio buffers it inherited from the parent and so can print the
parent's pending output twice. It now passes `(char *) NULL` and calls
`_exit(127)`. The same file looked for `rgb.txt` only under the X
installation directory, so on XQuartz every named colour printed black.

**An equation that crashed the printer driver (2026-12-08).** Printing
through troff asks each equation to rewrite itself in `eqn`'s language.
One equation in the tree's own test document, a `y` with an accent over
it and then a superscript, was rejected: the equation editor's parser
treats both "above" and "sup" as superscripts, and its grammar allowed
only one per item. That alone would have dropped one equation. But the
error handler then searched forward through the equation for a cursor
position with no end limit and ran off the end of the array, and the
caller, thanks to a stray semicolon after its `if`, went on to print
the failed parse's result anyway, an unset pointer. Any equation the
grammar rejected took `ez` down. The grammar now accepts the doubled
superscript, the search stops at the end, and a failed equation is
simply left out. (The troff preamble defines "above" as the word "to",
so that accent still prints as "y to −" on the troff path; the PDF path
draws it properly.)

**A line justified by chance (2026-12-08).** The PDF text layout,
which came from 8.0, sometimes printed a full line of `ezscan.help`
unjustified. When the words read so far filled the line except for the
last one's trailing space, the line breaker asked whether the next word
was an inset before that word had been read, and so looked at whatever
`malloc` had left in the buffer. Leftovers that resembled an inset
turned justification off. A golden test PDF matched in about a third of
runs; `MallocScribble` made it repeatable. The layout now reads the word
before testing it. 8.0 probably has the same bug.

**A print routine that waited for everyone (2026-12-08).** Before
starting a print job, `print.c` called `wait` in a loop until every one
of `ez`'s child processes had exited, swallowing exit statuses meant for
other code; that loop was also the only thing collecting finished print
jobs. Its temporary files had predictable names, checked and then
opened in two steps, and the print and preview commands from a user's
preferences were used as `sprintf` formats into fixed buffers. A print
command taken from preferences never removed its temporary file. The
job now runs detached through a double fork, temporary files come from
`mkstemps`, commands are built with bounded, format-free copies, and the
temporary file is always removed.

**Notes that crashed on opening (2026-12-08).** A note (the `annot`
annotation inset) can hold any data object, but `note__SetChild` sent
`text_SetReadOnly` to whatever it held. A note holding a table crashed
`ez` as the document was read, the text method landing in an unrelated
slot of the table's method table. A note holding nothing at all, which
the datastream allows, crashed as soon as it was drawn: `iconview`'s
move-and-remove case passed its missing child view straight to
`view_FullUpdate`. Notes were nearly always made from the menu with text
inside, so neither case came up. Both were found writing test documents
for printing notes.

**Widths measured in one font, drawn in another (2026-12-08).** When
the revival switched screen text to anti-aliased Xft fonts, the
per-character width table and the line-height summary were changed to
use the Xft font's real metrics, but `StringSize`, `TextSize` and the
centring/right-alignment step in `DrawChars` were deliberately left on
the old core X font, judged low-traffic. They have 56 callers: every
inset that sizes a box to its label (timeoday, buttons, sliders, tree
and org nodes, chart labels, zip captions, figure text, dialog answers)
and every table cell. The Xft glyphs were wider, so text was cut off at
its right end ("December 8, 202", "8:19 PN"; the second column of a
formatted table). Centring still looked right while the box had room,
because halving the width halved the error too; the bug showed only
where the right end of the text landed. All three now add up the same
per-character widths the text is drawn with. The same mismatch probably
explains why Xft menus looked wrong when they were tried early in the
port. A heap overflow and a read past the end of the format string in
timeoday's formatter (a `%r` needs 11 characters where 10 were
allocated) were found in the same pass.

**Buttons that vanished three ways (2026-12-08).** Testing every
pushbutton style for printing turned up three screen bugs. A button
whose style number the view did not know drew nothing: the drawing code
fell back to plain, but the sizing code set a height only for the six
known styles, so the view asked for zero height. A button with a colour
name the window system could not parse came out black on black, because
the colour map substitutes the colour nearest the caller's RGB and the
button passed black for its background as well as its text. And a
Motif-style label showed a patch of white behind its second word: after
drawing anti-aliased text, the revival's Xft code copies the text area
onto itself to make XQuartz show it, and that copy used the view's
drawing context, whose function follows the current transfer mode, so
in some modes it was not a plain copy. Unknown styles now draw as
plain, a bad background name falls back to white, and the self-copy
always copies plainly.

**Labels hidden for thirty years (2026-12-09).** Before choosing how to
print a fad drawing whose marks reach past its picture frame, every fad
in the tree was measured. Only two drawings had anything outside their
frames. The "Hello" animation's extra marks are zero-length anchor
points that later frames move things to, invisible on screen. The AMS
demo's architecture diagram (`src/ams/demo/d10`) has two labels below
its frame, "Client Program" and "Message Database (in Andrew File
System)": leftovers from an earlier draft (the box now reads "Message
Database"), never deleted because the screen clipped them out of sight.
Printing clips to the frame as the screen does, so they stay hidden.
The same pass bounded two array overruns in fad's reader: a sixteenth
icon-font line, or long font names, wrote past its fifteen-entry font
tables and 512-byte name buffer, and a two-hundred-and-first icon point
past its point table. No file in the tree triggers either.

**Two fillers, one crash; a layout that could not read itself
(2026-12-11).** Print fixtures for the layout insets turned up two old
bugs. A document holding two empty boxes (or any two unnamed cels:
a filler is a cel) crashed ez as it drew: the arbiter keeps every cel
on a list, unnamed ones with no name at all, and three lookups compared
names without checking for that, so the second unnamed cel read
through a null pointer. And layout's reader rejected what layout's
writer produces: an empty component is saved as `<l,t,w,h>`, but the
reader only accepted a comma after the four numbers, so any layout
with an empty component reopened as "The layout inset is not
supported".

**Text that drew through the part in front (2026-12-11).** Printing a
layout whose parts overlap hid what lay behind the front part, and the
screen did not: the text of the parts behind showed through between
the words in front. The printed version was the right one. A layout
draws its front part first and takes that rectangle out of the area
the parts behind may draw in, and lines and fills obeyed that. Text
did not, because our Xft rendering, which has no use for the X
graphics context's clip, was clipped only to the bounding box of that
area, which for an L-shaped area covers the front part too. Each
glyph's clip is now its own cell inside the real area.

**One-letter buttons (2026-12-11).** A test page of sbutton styles,
each row ending in buttons labelled "A", "?" and "g", came up on
screen with its captions gone and its lines spread far apart, and
differently in two builds. sbuttonv sizes a one-letter button from
that letter's own height, and in that branch never fetched the font
summary that every style then reads, so the button's height and its
baseline came from whatever the stack held. Three smaller sbutton
faults were fixed alongside: a plain button group saved without its
style and came back as Motif; in a grid whose last row is short, the
leftover pixels were reckoned from the whole box, which could push the
last button off the bottom; and an unknown background colour name was
drawn black, hiding black label text, where pushbutton already falls
back to white.

**A tool that copied one byte too many (2026-12-11).** `createinset`,
which starts a new inset by copying the `null` template and renaming
it, had not been built in this tree, so the ANSI conversion never saw
it. Building it, to get the `null` inset the print tests use, turned
up three old faults. It copied the user's name into a buffer
allocated one byte short. It wrote the new inset's name with the name
itself as the `fprintf` format, so a name containing `%` would print
garbage. And it dated the template's log line with the raw
`tm_year`, which reads "126" this year. Its path buffers were also a
fixed 50 and 100 bytes, which an ordinary checkout path or a long
inset name could overrun.

**A home directory cut at 100 characters (2026-12-12).** `gethome()`
keeps a copy of `$HOME` for later calls, in 100 bytes filled by
`strncpy` with no terminator. Any HOME of 100 characters or more came
back cut short and unterminated from the second call on. The message
server re-reads the preferences file through it, so every preference
was lost. Testing mail printing under a long scratch HOME, a job that
the test preferences sent to a copy command went to `lpr` instead;
only a stand-in `lpr` stopped it. The copy is now path-sized, and a
HOME too long for it is read from the environment on each call.

**The piano, in a mail message (2026-12-17).** Reviving `play` and
the piano controller (`play-sound-design.md`) built two directories
for the first time in this tree, and with them three old faults. The
piano's controller checked for the RT's `/dev/speaker` before doing
anything, so on every other machine a key press recorded nothing as
well as playing nothing. The help controller passed an `int` to a
function that stores a `long` through it, writing 8 bytes into 4 on
every help lookup. And the AMS demo's piano message crashed `messages`
when its Go button was clicked: the message stores its arbiter as
`\begindata{cel,...}`, so it is read as a plain `cel`, and
`arbiterview` walked that object's child chain as if it were an
arbiter's, reading past the end of the `cel`. The same document opened
fine in `ez` only because `piano.txt` stores a real arbiter. The chain
is now walked only for a real arbiter.

**Ness, built at last (2026-12-17).** Ness, ATK's scripting language,
had never been built in this revival, so none of the 64-bit fixes had
reached it. Building it found that every call a script made would have
crashed: the compiled code kept the called function's address in 32
bits. No script could even compile, because an access level declared
`unsigned long` was compared with -1 and every level read as the most
restrictive. A run-time error in a script crashed rather than
reporting, through a -1 passed to a function declared only in a
comment. And Ness could not pass a real number to C at all: the code
for it, a trick that split a double into two 32-bit words, had long
been disabled. Real arguments now go in floating-point registers, so a
script can call `play_tone(440.0, 500)`. The grammar itself was never
the problem: the system bison accepts it, but Ness's parse engine
needed the old bison's split output, which a new script,
`bison-split`, now recreates.

**Buttons that were there all along (2026-12-23).** In the Ness
calculator demo the buttons under the script's warning text looked
like thin bars and could not be clicked, while the same warning
worked in the other demos. The warning was never wrong. A text view
scrolls by copying the pixels it already shows and drawing only the
new strip, and that copy assumed the whole view was on screen. The
calculator's script is long enough that its inset is usually partly
scrolled out of the document, so the copy picked up what lay over the
hidden part: the menu bar, or nothing. Copying only a fully visible
view, and redrawing otherwise, fixed it.

## Word size issues

The largest, most systemic category of defect came from a single
architectural fact: this code was written when a C `int` and a C `long`
were the same size — 32 bits, on the machines of the early 1990s. On
today's 64-bit Apple Silicon, `long` is 64 bits while `int` remains 32.
Code that quietly assumed the two were interchangeable — a reasonable
assumption for decades — now loses or corrupts data at every boundary
where the two are confused.

This is most acute in AUIS's object system, which implements polymorphism
(one class of object overriding a method defined by another) in plain C,
using function pointers stored in a dispatch table. Historically, every
method call went through generated code that cast that function pointer to
a completely generic, typeless signature — meaning the compiler, seeing no
argument types at the call site, could not insert the instructions needed
to correctly widen a 32-bit value to 64 bits, or to preserve its sign. Five
distinct, recurring failure patterns followed from this one root cause,
each responsible for real, visible bugs during the revival:

1. **A function returning a pointer — or any other 64-bit value — called
   with no declaration in scope.** Pre-standard C assumes an undeclared
   function returns a plain 32-bit `int`. If the function actually returns
   something wider, the upper half is silently discarded — typically
   producing a crash the moment a truncated pointer is used, or a
   silently wrong number when the return is an ordinary integer instead.
   This was the single most common defect in the codebase: more than
   twenty separate sites, all the same shape, once the pattern was
   recognized in one core function used to locate files on disk. The
   later, tree-wide sweep for exactly this class of gap (M2, below) found
   the same shape recurring by the hundreds across the rest of the tree —
   including several genuinely `long`-returning (not pointer-returning)
   library functions, such as a mail client's directory-lookup and
   session-initialization calls, each confirmed against its real
   definition, independently, before any declaration was written.
2. **More arguments than the processor's registers hold.** Apple Silicon
   passes the first eight integer/pointer arguments in registers and
   spills the remainder to the stack — but only if the compiler knows, at
   the call site, that there are more than eight. Through the generic,
   typeless dispatch above, it did not, and the ninth and later arguments
   were silently dropped.
3. **A sentinel value corrupted by zero-extension.** The value `-1` is
   commonly used as a special "unset" or "apply to everything" marker.
   Passed as a plain 32-bit constant through the same typeless dispatch, it
   is not sign-extended as it should be — the receiving 64-bit field ends
   up holding 4,294,967,295 rather than "negative one," and any code
   checking "is this negative?" or "does this equal -1?" silently takes the
   wrong branch. This is what made a help-browser list open scrolled to the
   bottom instead of the top: the "no position set yet" marker for a
   freshly opened list was corrupted into a large number crossing one of
   these dispatch calls, and the scroll position duly followed it.
4. **A 64-bit number read with a 32-bit text-parsing format.** Numbers
   stored as text within document files were read back with `%d` (32-bit)
   into variables that were actually 64 bits wide, leaving the upper half
   as whatever value happened to occupy the stack. The clearest instance:
   a drawing's on-page position was parsed this way and came out corrupted
   by exactly 4,294,967,296 — the figure was being drawn correctly, just
   roughly four billion pixels off-screen.
5. **A 64-bit parameter fed a corrupted 32-bit argument** — the same
   zero-extension mechanism as pattern 3, but for ordinary values rather
   than named sentinels, tripped by negative numbers used for scroll
   positions, indentation, and margins.

Three related but mechanically distinct defects showed up alongside these
five, corrupting data across a similar boundary disagreement without being,
strictly, width problems:

- **A signedness mismatch rather than a width mismatch.** One inset type's
  interface declared a method as returning a plain (signed) character
  where the implementation actually returned an *unsigned* one. At low
  compiler-optimization levels the discrepancy had no effect; at normal
  optimization, the compiler exploited the declared (incorrect) signedness
  and generated a comparison that could never succeed, so a "no line width
  configured" sentinel was silently read as "maximum width," and an entire
  figure was painted over in solid black. This belongs to the same family
  as the width bugs above — a value crossing a boundary where the two sides
  disagree about how to interpret its bits — differing only in that the
  disagreement is over sign rather than size.
- **A pointer stored in a field only wide enough for a plain number.** Two
  font-style fields in the note and troff-text insets had, since the
  1990s, been mistakenly assigned the literal text `"fontdesc_Plain"`
  rather than the symbolic constant of the same name — a copy error that
  was harmless on the original 32-bit machines, where a pointer and an
  `int` were the same size, and became live pointer corruption only once
  the same code ran on a 64-bit processor. A related instance: a widget
  class declared a parameter as a plain `unsigned` value where the actual,
  pointer-carrying implementation needed something wide enough to hold a
  full address, silently truncating a `self` pointer on every
  control-panel widget built from that class.
- **A file-header struct declared its fields `long`, matching the on-disk
  format only by 32-bit coincidence.** A raster-format command-line
  converter, untouched by every earlier width-bug sweep because nothing
  about it resembled the dispatch-related patterns above, declared its
  file-header struct's three fields `long` — matching the format's actual
  on-disk layout, a fixed 14-byte header, only on the 32-bit machines this
  was written for. On a 64-bit build the struct is more than twice that
  size, so every field after the first lands at the wrong offset; reading
  such a file back fed uninitialized stack memory into an image-resize
  call that ran away, consuming multiple gigabytes of memory before being
  killed. The same file's color-inversion routine carried an independent
  case of the identical assumption: a hand-optimized loop inverting four
  bytes at a time walked a raw pointer cast to `long *`, with address
  arithmetic sized for a 4-byte word; on this LP64 build each step
  silently inverted eight bytes instead, missing a row's first few bytes
  and overrunning its last few into whatever memory followed. Both had
  sat unexercised since the format was written — nobody had tested this
  converter's own output against itself on this platform until it finally
  was, byte-for-byte, against the original image.

Related in spirit, though not in mechanism — a fixed width chosen once,
long ago, that modern usage has simply outgrown — the screen-color cache
underlying every image and colored table cell (`xcolormap`, one instance
per X display connection, shared for the life of the process across
every window and message) has counted its distinct allocated colors in a
16-bit field since 1988. A live crash on 2026-09-25 traced this exactly:
`nObservers` had reached 27,310 — comfortably past a `short`'s signed
32,767 ceiling by the time it actually overflowed the field it shared
with bookkeeping elsewhere in the structure — while displaying nothing
more exotic than an ordinary sequence of photo-heavy HTML mail. Nothing
about 1988's typical image made 32,767 distinct colors a meaningful
limit at the time; a handful of richly-colored modern photos reaches it
on their own. Widened to a plain `int`, which — since this field is
embedded in a class inherited nearly everywhere in the tree — required a
full rebuild rather than a targeted one, but removes the ceiling from
practical reach. That fix addresses the crash, not the underlying
growth: nothing currently releases a message's colors when a different
message replaces it on screen, so the cache still only ever grows for as
long as the process runs. A real fix — releasing a message's colors when
its content is torn down, the way an already-existing (if
narrowly-called) helper function already does for the one case that
currently invokes it — is a separate, still-open piece of work; see
the HTML mail rendering entry in `roadmap.md`.

The stack-spill problem is not confined to class dispatch. Any plain C
function declared without a prototype (`static int Draw_Symbol();`) and
called with more than eight arguments has the same hazard: on arm64 the
caller lays out its stack arguments by the types it happens to pass,
and the callee reads them by the types it declares. In zip's symbol
code an 11-argument drawing routine was called with `1, 1, false` as
`int`s while its definition read two `long`s, so the final `print` flag
was read from the wrong slot. On screen it came up true, the routine
took its printing branch, and called through a printing object that
does not exist when drawing to a window: every zip drawing containing a
symbol crashed `ez` the moment it was shown. A full prototype fixed it.
The bug went unseen until a test document for PDF printing happened to
put symbols in a zip drawing.

A mechanically unrelated defect, described above in "Modernizing," produced
a very similar-looking symptom: a code generator's own choice of table
storage width — not the processor's register width — changed underneath
old code. It does not belong to this family mechanically, but the
underlying lesson is the same: 1990s code that hard-assumed a fixed width
is fragile against any later link in the toolchain — compiler, processor,
or code generator — making a different, reasonable-at-the-time choice.

The `createinset/null` inset template, the skeleton the documentation
gives programmers to copy when writing a new inset, read and wrote its
coordinates with `%d` against `long` variables, another instance of the
format-width bug above. It isn't part of the build, so no compiler had
looked at it under the tree's current flags. It is fixed, and now
compiles cleanly, so a new inset copied from it starts out correct.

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
  interface bugs along the way — several are recounted below — and the
  conversion tool itself needed two rounds of fixes for K&R declaration
  shapes its own parser had missed.
- **M4 — enable full compiler strictness** tree-wide, once every subsystem
  has been converted, which closes the remaining scanf-format-code bug
  family as a side effect. Completed August 2026, directory by directory,
  seven waves plus an initial pilot batch.

As of this writing, M1 through M4 are complete across the entire active
codebase, each having turned up several of the decades-old defects
described above. A follow-on tree-wide census closed the one remaining blind
spot the four milestones couldn't see on their own — stale argument-less
forward declarations shadowing correctly-typed real definitions — and is
described in its own entry above. That census deliberately left alone
declarations whose real definition was itself still K&R, since typing
those meant converting the definition. A December 2026 pass finished
that remainder after one of them, zip's 11-argument `Draw_Symbol`,
crashed `ez` (see "Word size issues"): about 400 functions in 45 built
directories now have ANSI definitions and real prototypes. It found one
more real bug, the `.ezinit` error reporter described above.

## Where things stand today

`ez` (the word processor), `help`, and `messages` (mail, running against a
local mailbox and, now, a live IMAP mirror, rather than the original 1990s
shared-filesystem delivery system) all run and render correctly, including
most embedded inset types: text, equations, tables, drawings, animations,
footnotes, spreadsheets, and more. `bush`, `org`, `chart`, and `layout` all
run cleanly too. The ANSI C conversion described above (M1 through M4) is
complete across the entire active tree — every method call and function
definition in it is now compiler-checked. A live, itemized table of what's
fully working versus still rough is in `roadmap.md`, rather than repeated
here.

One rendering feature is specific to this fork rather than a restoration
of 1994 behavior: `messages`' HTML renderer no longer crushes a `<table>`
declaring a genuine pixel width down to whatever narrow space the
surrounding message text happened to offer it. A table's own `width=`
attribute is read as a statement of intent — a flowing, percentage-based
table still reflows to fit, exactly as before, but a table with a real
pixel-width layout now renders at that true width inside its own
self-contained, horizontally-scrollable inset, the way a modern mail
client (Thunderbird, for instance) handles the same email, rather than
being squeezed into an unreadable strip. Making this work also meant
extending AUIS's own scrollbar model — clicking or dragging a position
in the scrollbar brings that exact row of pixels to the top of the
window, rather than the position-based paging most other toolkits use —
to correctly handle embedded views many times taller than a single line
of text, a case the original 1988 design never had reason to consider.
Both the new table rendering and the underlying scrollbar math needed
several rounds of live-testing fixes against a genuinely nested,
multi-table message to get right; the individual defects found along
the way are recorded in `porting-changelog.md` (2026-09-13 to 2026-09-28).

Printing works again, and no longer through troff. The 1994 code
printed by writing troff, which nothing on a modern Mac can run. `ez`
now lays out pages itself, on Andrew 8.0's text layout ported back to
C, and writes PDF or PostScript directly. Each inset prints what the
screen draws, through one small drawing interface with a PDF and a
PostScript device behind it; the value insets and panels go further
and run their own screen drawing code against a print drawable. Print
shows the document's state, not the window's: a value prints as set,
a scrolled panel prints from its start. Mail prints the same way:
`messages` makes one PDF job of the messages you print, can preview it
on screen instead, and prints HTML mail as it displays it. Mail now
shows and prints only its few key headers by default, where it once
showed dozens. The details are in `roadmap.md` and
`pdf-printing-design.md`.

One deliberate scope decision from early in the project: the Console
(terminal-emulator) subsystem is not part of this build.
Console's interprocess-communication layer would need a rewrite of its own,
and the project set that aside rather than take it on alongside everything
else. A small side effect: two icon fonts used by an unrelated animation
inset happen to live inside Console's own build directory, so they go
silently unbuilt too, unless Console — or just its font directory — is
built on its own.

A handful of smaller, known issues remain open, described below in "Open
issues" and tracked in full in `roadmap.md`.

## Open issues

A few problems remain unresolved, either because the root cause itself
isn't confirmed or because a workaround is in place without a real
upstream fix.

- **A completely empty build directory fails on the very first build.**
  The class-system directory everything else depends on builds its own
  pieces in a fixed order, and that order builds one piece needing
  `class.h` already in place before the piece that actually installs
  `class.h` runs. Any build directory that already has a copy sitting
  around from an earlier build never hits this; only a genuinely empty one
  does. The current fix is a manual step — copying the header into place
  before the first build — and a build-ordering problem is the leading
  explanation, though not a settled one: this step wasn't always necessary
  earlier in the project, and it isn't yet certain whether the analysis
  has found the real root cause or only a reliable workaround.
- **`metamail` has never successfully run in this environment.** Invoking
  it — directly, or indirectly through `messages`' MIME-attachment
  handling — raises `SIGTTOU` inside the routine that spawns a
  mailcap-entry viewer subprocess: ordinary 1980s terminal job-control
  code performing an `ioctl()` a foreground process doesn't expect.
  Confirmed unrelated to the ANSI C conversion work happening alongside
  it — the crash lives entirely in terminal/process-group handling,
  untouched by any declaration or typing fix — and predates this project;
  nobody has reported metamail working here at any point. Root cause
  identified; not yet fixed.
- **`ez`, opened directly on a raw `.html` file, heap-corrupts in an
  unrelated pre-existing template class — and the crash is invisible
  under `lldb` by default.** Found live 2026-09-12 trying to re-confirm
  the repro above: `build/bin/ez revival/tests/bookrack.html` segfaults
  every time run directly, but appeared not to reproduce under `lldb`
  (exited cleanly, status 0) — a false lead. Root cause of the
  non-reproduction: `lldb` disables ASLR by default
  (`target.disable-aslr` = `true`); `settings set target.disable-aslr
  false` reproduces the crash immediately with a full backtrace,
  confirming a real memory-corruption bug (`EXC_BAD_ACCESS` inside
  `mfm_alloc`, malloc's own internals) whose visibility depends on
  ASLR's randomized layout. More important than the ASLR wrinkle: the
  crash isn't in the HTML-mail-rendering pipeline at all — `html.do`
  here is `src/contrib/srctext/html/html.c`, `ez`'s own pre-existing,
  extension-selected document template class (unrelated to
  `atkams/messages/lib/htmlatk.c`), so opening a raw `.html` file
  directly with `ez` was never a valid way to exercise the mail
  renderer. Not investigated further — a real, reproducible bug, but
  off the critical path. Full detail and backtrace:
  `porting-assessment.md` item s.
- **An inline image silently eats its own button-release, for any ATK
  application, not just this one.** Wiring up click-to-launch for
  HTML mail links (2026-09-15/16) hit a wall on image-wrapped links
  specifically — text links worked, but nothing happened for any
  `<a href><img></a>`. Root-caused with a live `lldb` session attached
  to the running `messages` process, breakpointing every relevant
  `Hit()` override down to `xim__Hit` itself (the true top-level
  entry point every mouse event redispatches through). The trace:
  clicking an image correctly delegates all the way down to the
  image's own `imagev__Hit` (core ATK, `src/atk/image/imagev.c`,
  confirmed by hand-chasing the object's `classheader` pointer chain
  in `lldb` to the literal string `"imagev"`), which requests input
  focus for itself on first click — and the matching button-release
  then simply never redispatches again. Not a bug this project
  introduced: it reproduces for any embedded `imagev` in flowing
  text, in any ATK app, and predates this work by decades. Worked
  around rather than fixed at the root (core class, wide blast
  radius for one feature): the click handler now acts on mouse-down
  instead of mouse-up specifically for a click that resolved to an
  embedded view, since that's the only event such a click will ever
  produce. Full trace and the two other real bugs found along the
  way (table-cell links reaching the wrong view class; a message-line
  word-wrap visibility issue): `porting-assessment.md` item t.

- **The launcher's leftovers (2026-12-18).** `launch`, built for the
  first time in this revival, had two bugs from the start. Closing its
  window called `free()` on the button count, an integer rather than a
  pointer. And when a button's program failed to start, the forked
  child never exited: it carried on as a second copy of the launcher.
  Both fixed in `launchapp.c`; see `porting-changelog.md` (2026-12-18).

- **RTF from 1994 (2026-12-19).** `2rtf` and `rtf2` were written by MIT
  interns reporting to wdc, so that Andrew documents could reach
  Microsoft Word, whose own format was then proprietary and
  undocumented; RTF was the only common language. Built again here,
  they aborted on their own sample file: about 28 places copied a
  buffer onto itself, which 1994's C libraries tolerated and today's
  checked `strcpy` does not. `rtf2` also compared a string with `==`,
  so RTF's `\dn` (lowered text) never worked, and every parse loop ran
  forever on a truncated file.

## Further reading

- `porting-changelog.md` — the complete, dated history of every fix, in
  the order it happened
- `porting-assessment.md` — the underlying bug-class analysis, strategy
  decisions, and the full ANSI C conversion plan
- `roadmap.md` — current status, open issues, and near-term plans
- `version-comparison.md` — why 6.3.1 (the last C release) was chosen over
  the later, unfinished C++ rewrite
- `quickstart.md` — how to build and run this on a Mac
