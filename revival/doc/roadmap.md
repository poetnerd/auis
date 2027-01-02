# AUIS Revival Roadmap

Last updated: 2026-12-31

This document is intended primarily for AUIS revival participants,
with a summary of what's running, what's active, what's next, and the
high level rationale for the various tradeoffs made.

You can make a deep dive into the details in the documents below:

| Doc | Description |
|---|---|
| `revival.md` | What's been accomplished, told as a narrative, for readers who already know AUIS or are meeting it for the first time |
| `porting-assessment.md` | Bug-class root-cause analysis and the full ANSI C conversion plan |
| `porting-changelog.md` | Dated log of every fix |
| `claude-history/README.md` | Index of retired working docs — task prompts, investigation write-ups, rollout runbooks, and this document's full pre-2026-08-07 history (`roadmap-old.md`) |
| `quickstart.md` | Build and run instructions |
| `mail-quickstart.md` | IMAP/SMTP mail setup |

---

## Status

`ez`, `help`, and `messages` all run. The codebase has been through a
multi-month modernization effort — what that involved and why is in
Key tradeoffs, below — which is now done for its original scope. Most
applications and insets work well; the table below tracks what's
solid versus still rough. Active work is listed under Projects. This
file is the only place status is kept: other documents point here.
Finished work and fixed bugs are in `porting-changelog.md`.

---

## Applications and insets

| Component | Status | Notes |
|---|---|---|
| `ez`, `help` | Fully working | |
| `bush`, `org`, `chart`, `layout` | Fully working | |
| `messages` | Mostly working | New: renders HTML mail (tables, colour, images, links), which 6.3.1 never did (Projects → HTML mail rendering). Runs against a local mailbox and a live IMAP mirror; the mirror still needs a manual `imapsync` step (Projects → AMS over IMAP/SMTP) |
| `typescript` | Out of scope | Crashes on launch (PTY allocation fails, and a missing NULL check turns that into a crash); not to be fixed (Key tradeoffs) |
| `ness` (scripting) | Fully working | Built since 2026-12-17 (`MK_NESS`); demos and the AtkTour Dict chapter run; scripts can call `play_notes`/`play_tone` |
| `prefed`, `datacat` | Fully working | Built since 2026-12-17 (`MK_PREFS`). Quirks: the first save rewrites the whole preferences file in `prefed`'s own form; an unset text value's editor is an invisible empty line (click there to type) |
| `toez` (troff/Scribe to ez) | Mostly working | Built since 2026-12-18 (`MK_TOEZ`); Scribe, troff and man pages convert. Left: see Open issues. Test: `revival/tests/rofftext-tests` |
| `launch` and the AtkTour | Fully working | Built since 2026-12-18 (`MK_LAUNCHAPP`, without console) |
| `2rtf`, `rtf2` (ez ↔ RTF) | Mostly working | Built since 2026-12-19 (`RTF_ENV`). Written in 1994 for interchange with Word, so lossy by nature: ez-only style names do not survive a trip through Word. Left: see Open issues. Test: `revival/tests/rtf-tests` (330 checks) |
| Core embedded insets — `eq`, `table`, `fad`, `fnote`, `bp`, `srctext`, `figure`, `value`/slider/button, `pushbutton`/`link`, `lset`, `org`, `apt`/`cel`/`arbiter` | Fully working | Two open bugs: `figure` italic-text sizing, `eq` multi-line deletion (Open issues) |
| `calc`, `zip` (contrib) | Fully working | |
| `clock` | Fully working | |
| `play` and the piano controller (`pcontrol`) | Fully working | CoreAudio since 2026-12-17; see Projects → Sound |
| `raster` (as an embedded inset) | Fully working | |
| `contentv` (Table of Contents) | Fully working | A report that it ignored enumerated headings was a false alarm: input focus was inside an embedded inset |
| `convertraster` (standalone CLI) | Fully working | Tested 2026-08-08 |
| `image` (GIF/JPEG/TIFF/PNG import) | Fully working | PNG import added 2026-08-19 (`png.c`, decode-only, system zlib). GIF import was not retested after the 2026-08-08 render fix |
| `htmlview` | Superseded | Real-world HTML mail goes through a separate parser and renderer in `messages`/`cui`; `htmlview` stays as the HTML editor (Projects → HTML mail rendering) |

---

## Projects

Active work. Each entry has a short description, its status, its next
step, its open items and its design doc.

### AMS over IMAP/SMTP

- **Description:** Local-mailbox AMS talking to a real IMAP/SMTP
  server through a one-way mirror. Read, browse, send, and writeback
  all work.
- **Next step:** The mirror integration is still manual and clunky
  (a separate `imapsync` step) — thread it into the normal workflow.
  After that, XOAUTH2 auth.
- **Design doc:** `ams-IMAP-project.md`.

### PDF printing

- **Description:** Direct PDF output (PostScript as a second backend)
  replaces troff-based printing, reusing Andrew 8.0's text layout
  engine. Printing in `ez`, every built document inset, and mail
  printing all work. Branch `postscript` (closed, merged).
- **Status (2026-12-14):** done and merged into trunk: phases 0-4
  (`c69a306418`) and phase 5, mail printing (`2e2e65dc14`). 192 golden
  PDFs test it (`quickstart.md`, "Print tests"). Phase 6, retiring
  troff, is out of scope (troff stays). The small differences left after
  phase 5 are accepted, not open work (design doc, decision 7).
- **Next step:** none planned.
- **Open items:**
  - A table taller than a page is cut mid-row; needs a way for an inset
    to offer break points (`view`/`txtvps.c`).
  - An unprintable inset inside a text inset inside a figure or table
    cell is not counted (needs a `text` change).
  - Clickable PDF links (target file, position, `!command`) not done.
  - PDF previews leave their temp file in `/tmp`; keep them in one
    private directory and clear old ones at the next preview.
  - Value family: `pianoV` never bolds stored notes or draws label 0;
    `GetRecV` writes a heap pointer into its value on first draw; lset
    value leaves ignore their parameter text. Views still without print
    support: `claude-history/print-inventory-REPORT.md` (label, strtbl,
    lookz, suite among them).
  - Not printed as on screen: the 5 pt top border in a scroll view and
    the 2 pt border of texts with no scroll view.
  - Seen on screen and in print, not investigated: a document that is
    only a compress shows "0 compressed lines" (it holds 5), and a
    compress inside another under-counts the outer one after a read;
    italic Xft text loses the overhang of its last glyph to the
    per-glyph clip; zip labels print smaller relative to the drawing
    than on screen (to check); sbutton threedee shadows on coloured
    buttons differ slightly in shade.
  - `chartmap` (map chart): a 1990 prototype at version 0.0, never in
    the Imakefile, with an empty print routine; a separate project that
    needs design.
- **Design doc:** `pdf-printing-design.md`; baselines
  `troff-printing-model.md` (6.3.1) and `postscript-printing-model.md`
  (8.0). Per-phase reports: `claude-history/print-*-REPORT.md`.

### HTML mail rendering

- **Description:** Real-world HTML mail shown in `messages` and `cui`
  through a purpose-built parser and renderer: a sanitization allowlist,
  tables as `lset`/`lpair` trees (they reflow with the window; the old
  `table`/`spread` grid did not), clickable links, inline and `cid:`
  images, remote images only on request.
- **Status (2026-12-01):** core rendering done and verified live
  against real mail (National Grid, the Economist, LinkedIn, Kohl's,
  Amazon, bookrack), compared with Thunderbird. Merged into trunk
  (`925ac8161d`), branch closed; further work happens in trunk. The
  work log is in `porting-changelog.md` (2026-09-13 to 2026-12-01
  entries). Stages: parser `htmlpart.c`, plain-text renderer
  `htmltext.c` (what `cui` uses), ATK renderer `htmlatk.c`. Tests:
  `revival/tests/html-render-tests`, fixtures under `revival/tests/`.
- **Next step:** none scheduled. Forwarding (below) is the one piece
  that needs its own project.
- **Open items:**
  - **Forwarding is broken.** `reply.c` builds a `multipart/mixed`
    forward with the original as `message/rfc822`; `text822.c` lists it
    as `[attachment: unnamed ...]` and sendmessage sends that instead
    of the message. Needs its own project (forwarding in a modern MIME
    world). Set aside 2026-11-15 at wdc's call; the work and notes are in
    `patches/forwarding-mime-wip.patch` (`patch -p0` from the checkout
    root; as of 2026-12-29, 4 of its hunks in `mimepart.c` and
    `text822.c` no longer apply and need porting by hand).
  - Reply and forward subjects show raw `=?...?=`; an outgoing Subject
    typed with accents goes out as raw 8-bit (the patch's
    `EncodeSubject` in `submsg.c` fixes that alone and could land
    separately). Resend keeps the original whole and adds `ReSent-*`
    headers.
  - Animated GIFs show the first frame only (as Outlook for Windows
    does); animating needs all frames, disposal handling and a timer in
    the image view.
  - CSS from outside a table does not reach its cells except colour and
    font family (bookrack's "BOOK REVIEWS" heading comes out 27 px tall
    against Thunderbird's 47). Context audit: design doc, "Context
    across the build paths".
  - A message's colours are never released when it is replaced
    (`xcolormap` is process-wide; counters widened 2026-09-25). Not
    urgent.
  - CSS `background-image` is unsupported (a LinkedIn video cover shows
    the gray fallback, as in Thunderbird).
  - Rounded tables of more than one row are untested: no fixture has one.
  - Undecided: whether `font`-element support needs its own code path.
  - Known limitations, accepted (reasoning in the design doc's "Open
    questions"): paging lands approximately, not pixel-exactly
    (character-count model, softened by peeling wrapper tables);
    the link-hover cursor covers a whole table cell and main-body text
    links get none (exact coverage needs a `DrawBar()` hook in core
    `drawtxtv.c`, around line 922); non-Latin scripts render as `?`
    (8-bit Latin-1 text model); SVG is unsupported; no embedded image
    is truly transparent (flattened onto one colour at decode); the
    image cache is not persistent; the stylesheet is parsed only for
    simple top-level rules (wdc's choice).
  - Two HTML readers, by design: `htmlview` (the 1994 editor, which
    round-trips HTML through its template styles) and the one-way mail
    renderer; retargeting the editor buys little.
- **Design doc:** `html-mail-rendering-design.md`; scrolling:
  `html-scroll-plan.md`. Security and privacy of remote image fetching:
  the design doc's Images section.

### Sound: `play` and the piano

- **Description:** The `play` class (`atk/music`) and the piano
  controller (`pcontrol`, `atk/controllers`) drove only the IBM RT's
  `/dev/speaker`. `play` now renders notes into a PCM buffer behind a
  small backend seam, CoreAudio first; `pcontrol` calls `play`, so
  chords sound together and saved scores replay.
- **Status (2026-12-17):** complete. Piano and organ voices; works in
  `ez` and in the AMS demo's piano message. Tests:
  `revival/tests/play-tests`. Ness `play_notes` callers wait on Ness.
- **Next step:** none. ALSA, OSS and Windows backends are designed, not
  written.
- **Design doc:** `play-sound-design.md`.

### Binary distribution

- **Description:** An installable ANDREWDIR a customer can unpack and
  run without building. The Andrew Consortium shipped these for 6.3
  and 7.5; no tooling survives.
- **Decisions (2026-12-23):**
  - One **runtime** package; anyone wanting source or their own
    insets clones the repository and builds (`quickstart.md`).
  - Install location `/usr/local/andrew` only, built in place; to keep
    AUIS on another disk, symlink it, as at MIT Athena, where fixing
    the build-time copies of ANDREWDIR was too hard.
  - macOS arm64 only, to start. Requires XQuartz and Homebrew's
    `openssl@3` for mail (not bundled, so Homebrew keeps it patched).
  - Signed ad hoc, no hardened runtime: a free developer account cannot
    notarize, so users clear the quarantine mark. A notarized release
    would need `disable-library-validation` on nine programs (the
    hardened runtime rejects XQuartz's libraries).
  - Versioning (2026-12-27): ATK 9.0 (9.1 when stable), release ids
    like 2026.12.0, application versions kept with a release-time check
    (design doc section 6).
- **Status (2026-12-28):** tooling written and tested on a copy of
  `trunk/build` (`revival/dist/`: manifest, `mkdist`, `postinstall`,
  `INSTALL`, `README`); 11 MB compressed. wdc's GUI smoke test passed;
  its four findings are fixed. Versioning steps 1-3 done (ATK 9.0
  `81c89bf2a9`, build stamp `ed11774ba2`, start-up line `c4bdbc4d6a`).
  Report: `claude-history/binary-dist-REPORT.md`.
- **Next step:** versioning steps 4-6 (`mkdist --release`, the
  release-time application-version check, a release checklist; design
  doc section 6.6), then the real release build into
  `/usr/local/andrew` (including the symlink case) and a test in a
  separate macOS account.
- **Open items:**
  - No customer mail guide: `INSTALL` points to `mail-quickstart.md`,
    which is written for a checkout.
  - Whether to ship the pre-generated demo folder (the manifest excludes
    `.MESSAGES/`; users can run `gendemo`).
  - `arb`/`runadew` need a check without headers.
  - Re-run `quickstart.md` from a fresh clone as an outsider.
  - A scratch `HOME` does not isolate a mail test: the mail store's home
    comes from the account database (`getpwuid`), so `messages` opens the
    real `~/.MESSAGES`. Customers are unaffected; isolated tests need a
    separate macOS account.
- **Design doc:** `binary-dist-design.md` (detail in section 5).

### Coverage inventory

- **Description:** Most apps and insets are confirmed working or
  broken (table above), but a handful have never been exercised.
- **Next step:** Inventory untested apps and insets.

### Programs not yet built

- **Description:** Programs the 6.3 binary release included that trunk
  did not build as of 2026-12-13. CMU's binary build turned on more than
  the default `allsys.h` levels (`MK_AUTHORING`, `MK_AUX_UTILS`,
  `MK_BASIC_UTILS`, `MK_EXAMPLES` are off by default); trunk's `site.h`
  and `darwin/system.h` added only AMS, CUI, contrib, zip, calc, ezprint
  and createinset. Each program brought back was a fresh K&R-to-ANSI
  conversion, one directory at a time.
- **Status:** nothing left on the "Bring back" list: `helpcon`, `play`,
  `ness`, `prefed`, `datacat`, `toez`, `launch`, `2rtf`, `rtf2`,
  `auishelp` and the `con10`/`con12` fonts are built (2026-12-17/20).
- **Next step:** none. `champ` returns if a customer asks; `gestures`
  and `thesis` are optional (below).

**Leave out:**

| Program | Reason |
|---|---|
| `console`, `typescript` | Out of scope; other approaches are in place (see Key tradeoffs) |
| `vui`/`vuin`, and the 101-file `doc/inprogram` (which is `vui`'s in-program help) | Already excluded (see Key tradeoffs) |
| `bdffont` | Already excluded (see Key tradeoffs) |
| `preview` (ditroff previewer) | Superseded by PDF printing; 7.5 had already dropped it in favour of Ghostscript |
| `alink` | SunOS-only audio. 6.3 shipped help only |
| `champ`/`chimp`/`chump` calendar (`contrib/champ`, `MK_CHAMP`) | The 6.3 SunOS 4 package shipped help only, though the Solaris and AIX "full" packages include `champ.do`/`chimp.do`/`chimpv.do`; 7.5 listed it as no longer supported. Optional if a customer asks |
| `gestures` (`contrib/gestures`, `MK_GESTURES`) | Maybe later, not left out: Dean Rubine's 1991 gesture recognizer and a `gtext` inset that takes drawn gestures. Not in CMU's 6.3 packages. A project to choose (it sits near Pie menus), not a gap |
| `scribetext` (`contrib/mit/scribetext`, `SCRIBETEXT_ENV`) | MIT's Scribe-to-ez converter; `toez -scribe` already does this |
| `thesis` (`contrib/mit/thesis`) | MIT ez thesis templates with a user makefile and no install rule; could be installed as sample documents if wanted |
| `eos` (`contrib/mit/neos`, `NEOS_ENV`), with `fxlib` and `com_err` | Athena's homework-exchange editor; needs Athena's FX file-exchange server (RPC), a service that no longer exists |
| `pobbconf`, `snap2`, `wpedit` (`AMS_DELIVERY_ENV`, `WHITEPAGES_ENV`) | AMS post-office and bboard configuration, the SNAP client–server protocol, and the white-pages editor: AMS delivery infrastructure, outside the revival (see Key tradeoffs) |
| `parsec` (`contrib/parsec`, `MK_PARSEC`) | A library for parsing C source; nothing in the tree uses it |
| `atkbook` (`contrib/atkbook`) | Example programs from the ATK book, with hand-written Makefiles; reference source, never installed |


---

## Open issues

Open items only; fixed bugs are in `porting-changelog.md`, and the
long-hidden ones are told in `revival.md`.

**Insets and converters**
- `figure`: italic-text sizing is non-monotonic (10pt renders bigger than 12pt).
- `eq`: deleting a multi-line equation's lines leaves a "zilch" placeholder per line instead of merging to one line. Long-standing (`porting-assessment.md` §23).
- `toez`: an mdoc page piped in on stdin is not converted; `.nf` blocks show a blank line between lines; `ez` has no file-type mapping to `mantext`, so it does not open man pages by name; a line beginning with an escape is mishandled (`rofftext.c` `Scan`, worked around with `\&` in `tmac.an`).
- `2rtf`/`rtf2`: real inset conversion (rasters to RTF pictures, tables to RTF tables) instead of a placeholder sentence; `rtf2` ignores page margins and tab stops; sizes without styles nest as stacked `\bigger`/`\smaller`; a `\define` late in an ez file makes `2rtf` write its stylesheet late; `2rtf` on a file truncated inside a style command writes `\'ff` garbage (exit 1, old).
- `image`: GIF import shares the render path fixed 2026-08-08 but was not retested.
- A zip drawing that holds an inset of a class trunk cannot load shows no objects at all instead of skipping that one (the `postscript` branch's `zipoimbd.c` handles it).
- A tree/org node label such as "Node Connector" overflows its box (seen 2026-12-08; not investigated).

**Crashes and failures**
- A completely empty `build/` fails on the first build (`class.h` is needed before it is installed); the manual step is in `quickstart.md` (`porting-assessment.md`, "`overhead/class/Imakefile` SUBDIRS order").
- `metamail` raises `SIGTTOU` when it starts a mailcap viewer (`ExecuteMailcapEntry`'s `ioctl`), from the command line or from `messages`.
- `ez` on a raw `.html` file corrupts the heap in the `html` template class (`contrib/srctext/html`; `porting-assessment.md` item s.).
- An embedded image swallows its own button-release in any ATK application (`imagev` takes input focus on click); mail image links work around it (`porting-assessment.md` item t.).

**Scrolling** (found testing the scroll wheel, 2027-01-01; `scroll-wheel-design.md`)
- HTML mail flickers while scrolling through a tall table: when the table is the only line on screen, each 12-pixel step erases it and redraws every cell (`textv.c` skips its pixel copy for a lone oversized inset). Also with the elevator drag; the wheel makes it constant. Plan: combine wheel bursts; then copy the still-visible part and redraw only the exposed strip (`view_PartialRedraw`), after checking that `lsetscrollview`, `lsetscrollcontent`, `lsetview`, `lpair` and cell text views honour a partial rectangle; failing that, off-screen drawing in `xgraphic`. (Blank tables and the annotation caret, both 2027-01-01, are fixed.)
- Containers that may not re-insert their children on `view_MoveNoRedraw` (the `iconview` bug): only those above, `celview`, `table`, `matte`, `textview` and `iconview` have been checked. Audit the rest.
- Wide HTML tables (`lsetscrollview`): after a sideways scroll, clicks and the hover cursor hit the wrong link (`lsetscrollcontent__Hit` does not convert coordinates); enlarging the window until the bar goes away keeps the sideways offset, with no way back.

**Little annoyances**
- `xcmap.c` resolves an unparseable colour name to the colour nearest the RGB the caller passed, so an inset passing 0,0,0 with a bad name gets black. Pushbutton passes white for backgrounds; table cells, figure and HTML `bgcolor` are unchecked. A general fix has the lookup report failure and keep the previous colour.
- `textview`: scrolling within a paragraph longer than 200 display lines goes wrong (`BackSpace` in `textv.c` keeps line starts in fixed `MAXPARA` arrays) and `ez` stalls on such a paragraph. Fix: grow the arrays.
- `messages`: intermittent, non-fatal `X_OpenFont BadValue` X errors during folder browsing; not root-caused.
- Comments in `lset.ch`, `lsetv.c`, `htmlatk.c`, `lsetscrlv.c`, `lsetscrlc.ch`, `htmllinkv.ch` and `htmlprv.c` cite old roadmap item numbers (`claude-history/roadmap-2026-12-28.md`); repoint each when that file next changes.
- `filetype.c DeleteEntry`: a possible bogus free and an apparently inverted condition, flagged by the compiler, never observed.
- `runapp -d` with no app-class argument segfaults instead of printing usage (1988 source).
- **Header dependencies are not tracked.** Every Imakefile calls `DependTarget()`, but almost no generated Makefile records its `.ih`/`.eh` dependencies, so a `.ch` change does not rebuild the files that include it, and stale modules fail at run time with "Could not find the class methods for <class> version 0x…". Workaround: `grep -rl "<class>.ih" --include=*.c src`, `touch` those, `make install`, check every installed `.do` is newer than the `.ih`. Task: find why `DependTarget()` produces nothing (imake config, Makefile regeneration, or `makedepend` failing on these headers) and confirm a `.ch` change rebuilds its users.

**Intermittent**
- A rare report of text drawing into the menu area; not reproduced since first observed.
- The ~510 ms menu-posting delay is XQuartz waiting on macOS's compositor, not an AUIS defect; accepted, not pursued. Tracing is left in, off by default (`MenuDebugTrace`, `MENUDBGTRACE`). See `porting-assessment.md` → "Intermittent ~500ms menu-bar posting delay".
---

## Key tradeoffs

**Modernization strategy** — how the code itself was brought forward:

- **Compiler leniency, not mass modernization, as the base strategy.**
  Leave 1990s K&R source as-is; suppress the resulting compiler noise
  with flags (`-Wno-implicit-int` etc.) instead of rewriting the tree.
  *Why:* one automated mass-conversion attempt was tried first and
  reverted — it introduced bugs faster than it fixed real ones.
  `porting-assessment.md` → "Getting K&R-era source to build under a
  modern compiler."
- **The later ANSI C conversion (see Major milestones) went
  directory-by-directory with the compiler as auditor, not via a
  rewrite tool.** *Why:* `.ch` class-interface files already carried
  full ANSI signatures that the class preprocessor was silently
  discarding; emitting them let the compiler type-check every call
  site tree-wide before any file was hand-edited, catching decades of
  signature drift as compile errors instead of grep hits.
  `porting-assessment.md` §14.
- **`gnu89`, not `gnu99`/`c99`.** *Why:* verified empirically — the
  actual blocker isn't classpp's untyped-dispatch idiom (compiles
  identically under either standard), it's reserved-keyword collisions
  from 35 years of K&R-era identifiers (e.g. a parameter literally
  named `restrict`). A `c99` migration is possible later but needs a
  tree-wide reserved-word audit first. `porting-assessment.md` →
  "Why gnu89."
- **`dlopen()`/`dlsym()` instead of reviving the original
  platform-specific loaders.** *Why:* ~70 lines replacing ~500;
  POSIX-standard, no per-platform loader code to maintain.
- **System `bison`, not the vendored Andrew bison fork.** *Why:* the
  vendored fork hangs on arm64. `mkparser` was patched to match modern
  bison's output format instead.

**Scope decisions** — what's deliberately not part of this build:

- **Console (terminal-emulator) subsystem excluded.** *Why:* its
  interprocess-communication layer would need its own rewrite; set
  aside rather than taken on alongside everything else, and other
  approaches are in place. Its two icon fonts (`con10`, `con12`) are
  still needed by `fad` diagrams; since 2026-12-19 the build installs
  them without building console (`atk/console/Imakefile`).
- **`typescript` excluded.** *Why:* other approaches are in place; its
  launch crash (see the table above) is not worth fixing.
- **`vui`/`tm` (curses terminal clients on the removed BSD `sgtty`
  API) and `bdffont` left out rather than fixed.** *Why:* not needed
  for the GUI `messages` path; `bdffont` additionally has no working
  build machinery left in this checkout at all.

**Mail architecture** — how AMS talks to the outside world:

- **Local mbox store plus a one-way IMAP mirror (Thunderbird-style
  cache), not a revived AMDS delivery daemon.** *Why:* AMDS's
  shared-filesystem delivery model is a dead end on a modern
  single-user Mac — there's no shared AFS cell to deliver into. The
  local store stays authoritative; an IMAP sync agent mirrors a real
  mailbox into it. Full design: `ams-IMAP-project.md`.
- **Hand-rolled IMAP client, not an existing library.** Decision and
  reasoning recorded in `ams-IMAP-project.md` §8.

---

## Major milestones

- **2026-12-17** — The piano plays again. `play`, IBM RT-only since
  1988, renders notes through a CoreAudio backend with FM piano and
  organ voices, and the piano controller plays chords and notes that
  keep ringing, in `ez` and in a `messages` demo message.
- **2026-12-13** — Mail prints again, as PDF. `messages` Print and
  Print All make one job in order; new Preview and Preview All open it
  on screen instead; sendmessage previews a draft "as it will look".
  HTML mail prints with its colors, rounded boxes, borders and wide
  tables scaled to fit. Mail now shows and prints only the key headers
  by default, with Show All Headers and options to bring the rest back.
  Merged from the `postscript` branch (`2e2e65dc14`); troff printing is
  kept as it is (retiring it is out of scope).
- **2026-12-11** — Printing in `ez` works again, now straight to PDF
  and PostScript with no troff. Every built document inset prints as
  the screen draws it: text with notes, contents and index, equations,
  tables, drawings, charts, clocks, buttons, panels and value insets,
  and PostScript figures through Ghostscript. 155 golden PDFs test it.
  Merged from the `postscript` branch (`c69a306418`); the branch stays
  open for mail printing (phase 5).
- **2026-08-16** — HTML mail rendering's ATK-styled renderer (Stage 3)
  wired into `messages`/`cui`, retiring the old plain-text-only shim —
  real-world mail now gets clickable links, inline images, and styled
  text instead of stripped tags. Table strategy pivoted mid-stage from
  Andrew's `table`/`spread` object to `lset`/`lpair` (the former
  doesn't reflow with window width); a real core-ATK scrolling bug and
  two more real-mail rendering bugs found and fixed the same day,
  verified live against an actual message.
- **2026-08-07** — The ANSI C modernization effort (see Key tradeoffs)
  reached its conclusion: the entire active codebase now compiles
  clean under full strict-C compiler settings, closing out a
  systematic, decades-overdue type-safety pass across the whole tree.
  Dozens of long-latent bugs found and fixed along the way are
  cataloged in `revival.md`.
- **2026-07-23** — AMS-over-IMAP writeback complete: local edits to a
  mirrored mailbox replay back to the real IMAP server. Feature-complete
  except OAuth2.
- **2026-07-17** — First SMTP mail sent by AMS: a scripted client
  composes and submits over TLS to a real mail provider, authenticated,
  end-to-end — roughly 35 years after AMDS last moved a message by
  copying files through a shared filesystem.
- **2026-07-10** — Every method call site in the active tree became
  compiler-checked for the first time, via typed class dispatch — the
  first step of the ANSI C modernization effort above.
- **2026-07-05** — `messages` runs against a local mail store for the
  first time.

---

## Stretch goals

- **Xft menus** — menus still draw with core X fonts because Xft menus
  looked wrong when tried early in the port. The likely cause, string
  widths measured with core-font metrics while Xft glyphs were drawn,
  was fixed 2026-12-08 (`xfontd.c`/`xgraphic.c`); `menubar.c` measures
  with `XTextWidth` on its own fonts, so an experiment would switch its
  measuring and drawing together.
- **Pie menus** — AUIS's menu architecture suits Don Hopkins' pie-menu
  design well; a collaborative implementation project once other work
  settles down.
- **`ez2md` improvements** — table/eq/figure/fad/image/link objects
  still render as placeholder comments in the `.ez`-to-Markdown
  converter; batch-converting the archive's FAQ/newsletters/papers to
  Markdown is unstarted.
- **`c99`/`c11` migration** — not planned for the foreseeable future.
  `gnu89` is load-bearing today only because of ~35 years of K&R-era
  identifiers that collide with later reserved words (`restrict` is the
  one confirmed hit); a migration needs a tree-wide reserved-word audit
  first. `porting-assessment.md` → "Why `gnu89`."

---

## Further reading

Testing procedure material that used to live in this file (the
subsystem dependency lattice, the per-inset test-document table, the
regression checklists) is preserved in `claude-history/README.md` →
"Retired top-level docs" → `roadmap-old.md`. It may get a dedicated
home of its own in a later documentation pass rather than staying only
in the retired file.
