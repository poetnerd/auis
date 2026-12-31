# Roadmap rewrite: inventory (Gate 1)

Source: `claude-history/roadmap-2026-12-28.md` (verbatim copy of the
1,826-line roadmap). Every line below must have a home in the new
roadmap, or in another document, by Gate 3. Line numbers refer to the
snapshot.

Marks: OPEN = not done; DEC = decision and reason; PTR = pointer to
another document; DONE = finished; DONE* = finished but holds a fact
found in no other document (checked by grep of `porting-changelog.md`,
`revival.md` and the three design docs; see the note at the end).

## A. Open items, open issues, next steps

### Applications and insets table

1. OPEN messages: mirror still needs a manual `imapsync` step (l.38).
2. OPEN prefed: first save rewrites the whole file in its own form;
   an unset text value's editor is an invisible empty line (l.43). Quirks, not bugs.
3. OPEN toez: mdoc page piped on stdin is not converted (l.44).
4. OPEN toez: `.nf` blocks show a blank line between lines (l.44).
5. OPEN toez: `ez` has no file-type mapping to `mantext`, so it does not open man pages by name (l.44).
6. OPEN toez: a line beginning with an escape is mishandled (`rofftext.c` `Scan`; worked around in `tmac.an`) (l.44).
7. OPEN 2rtf/rtf2: real inset conversion (rasters to pictures, tables to tables) (l.46).
8. OPEN rtf2: page margins and tab stops ignored (l.46).
9. OPEN rtf2: size-only text nests as stacked `\bigger`/`\smaller` (correct, ugly) (l.46).
10. OPEN 2rtf: a `\define` late in an ez file writes the RTF stylesheet late (l.46).
11. OPEN 2rtf: file truncated inside a style command writes `\'ff` garbage, exit 1 (old) (l.46).
12. OPEN (inherent) Word drops the `atk` notes when it saves (l.46).
13. OPEN figure: italic-text sizing non-monotonic (l.47).
14. OPEN eq: deleting lines of a multi-line equation leaves "zilch" placeholders (l.47; `porting-assessment.md` s.23).
15. OPEN image: GIF import likely fixed with the shared render path, never retested (l.58).
16. OPEN htmlview: retargeting onto the mail parser is optional, not done; closed as "two readers by design" (l.59, l.766).
17. DONE* typescript: out of scope, crashes on launch (PTY allocation, missing NULL check) (l.37).
18. DONE* contentv: earlier "ignores enumerated headings" report was a false alarm; cause was input focus inside an inset (l.54).

### Projects

19. OPEN AMS over IMAP/SMTP: thread the mirror into the normal workflow; then XOAUTH2 (l.69).
20. OPEN PDF: table taller than the page is cut mid-row (needs an inset break-point method in `view`/`txtvps.c`) (l.150).
21. OPEN PDF: unprintable inset inside a text inset inside a figure or table cell is not counted (needs a `text` change) (l.152).
22. OPEN PDF: `chartmap` (1990 prototype, never built) is a separate project needing design (l.176).
23. OPEN PDF: tree, org, chart titles and legends need sizes from font metrics (l.170); DONE later in phase 4 (l.171), so DONE.
24. OPEN PDF seen on screen: zip labels print smaller relative to the drawing than on screen (to check) (l.282).
25. OPEN PDF seen on screen: a document that is only a compress shows "0 compressed lines" (it holds 5) (l.284).
26. OPEN PDF seen on screen: a compress inside another under-counts the outer one after a read (screen and print) (l.285).
27. OPEN PDF seen on screen: italic Xft text loses the overhang of its last glyph to the per-glyph clip (l.286).
28. OPEN PDF seen on screen: sbutton threedee shadows on coloured buttons differ slightly in shade, screen vs print (l.287).
29. OPEN PDF seen on screen: stacked lset inline in text loses its bottom child (l.281). DONE 2026-12-13 ("lset fit", l.349).
30. OPEN PDF value family: old bugs seen, not fixed: pianoV never bolds stored notes or draws label 0; GetRecV writes a heap pointer into its value on first draw; lset value leaves ignore their parameter text (l.312).
31. OPEN PDF value family: could later cover label, strtbl, lookz, suite (l.309). Full list of view classes without print support: `print-inventory-REPORT.md` (l.358).
32. OPEN PDF: leftover differences: panel scroll view's text flush against the bar was fixed (l.325); the 5 pt top border in a scroll view and the 2 pt border of texts with no scroll view are not printed (l.331).
33. OPEN PDF: empty `CC:` shows as a bare header in "Show as it will look" (l.340).
34. OPEN PDF: a clickable PDF link (target file, position, `!command`) is a later feature (l.236).
35. OPEN PDF: PDF previews leave their temp file in `/tmp`; keep in one private directory, clear at next preview (l.362).
36. OPEN PDF: tree-wide `.ih` dependencies not tracked (l.376; see item 63).
37. OPEN PDF: chomp not built (`MK_CHAMP`) (l.263); covered by item 85.
38. DONE* PDF: figure format has no arrow or dash attributes; zip-imported arrowheads become polylines (l.205).
39. DONE* PDF: phase 6 (retire troff) out of scope; troff stays (l.347; design doc decision 1). Phase 5 differences accepted, not open work (design doc decision 7).
40. DONE PDF phases 0-5, 3a-c, 4 (eq, image, table, fig, zip, calc, tree/org/chart, note, clock, timeoday/writestamp, pushbutton/link, fad, containers I/II, sbutton/compress, stroffet, psview, value, piano panel), polish, lset fit: ~40 entries (l.84-358). Merged: c69a306418 (phases 0-4), 2e2e65dc14 (phase 5). Per-phase REPORTs exist (44 files in `claude-history/`).
41. DONE* PDF: wdc's choices that shape behaviour: a whole-document lset prints at content height; a document that is only a compress prints its text; troff requests print nothing (stroffet); scroll positions print at the start (design decision 6).
42. OPEN HTML: forwarding is broken: `reply.c` builds a `multipart/mixed` forward with `message/rfc822`; text822 lists it as `[attachment: unnamed ...]` and sendmessage sends that instead of the message. Needs its own project. Work saved in `patches/forwarding-mime-wip.patch` (l.1000-1020).
43. OPEN HTML: reply/forward subjects show raw `=?...?=` (patch decodes only when lossless) (l.1011).
44. OPEN HTML: outgoing Subject typed with accents goes out as raw 8-bit; patch's `EncodeSubject` (`submsg.c`) could land separately (l.1015).
45. OPEN HTML: Resend keeps whole original, adds `ReSent-*` (fact for the forwarding project) (l.1018).
46. OPEN HTML: real GIF animation deferred (`gif.c` decodes first frame only; needs all frames, disposal, a timer) (l.1464).
47. OPEN HTML: paging lands approximately (item 3; character-count model; mitigated by peeling) (l.704). Known limitation.
48. OPEN HTML: link-hover cursor covers a whole table cell, and main-body text links get none; the fix is a `DrawBar()` hook in core `drawtxtv.c` (l.722-770). Known limitation.
49. OPEN HTML: non-Latin scripts render as `?` (8-bit Latin-1 text model; needs a Unicode text model) (l.1490). Known limitation.
50. OPEN HTML: SVG unsupported (l.1493). Known limitation.
51. OPEN HTML: no truly transparent embedded image: PNG/GIF transparency flattened to one background colour at decode (l.1494). Known limitation.
52. OPEN HTML: image cache is not persistent across reopens (l.1495). Known limitation.
53. OPEN HTML: whether `font`-element support is worth its own code path (undecided) (l.1498).
54. OPEN HTML: properties other than colour/family (size, alignment) don't reach a cell from outside its table; bookrack's "BOOK REVIEWS" heading box is 27 px against Thunderbird's 47 (l.1204, l.1354).
55. OPEN HTML: stylesheet not parsed beyond one rule kind; the 600px column holds only because inline HTML says so; wdc chose to leave it (l.1030). DEC.
56. OPEN HTML: per-message release of colours (xcolormap is process-wide, colours never released per message; counters widened to `int`) is a real, separate follow-up (l.588).
57. OPEN HTML: GIF/JPEG etc. fixed bugs are DONE; the remaining security items for remote image fetching are listed in the design doc's Images section (l.1075).
58. DONE* HTML: quote-mark width 32x24 vs Thunderbird 28x20, and LinkedIn logo's last 4 px: both closed at wdc's call 2026-11-30 (l.1072, l.1205).
59. DONE* HTML: item 6 closed 2026-11-30: two HTML readers in the tree by design (`htmlview` editor round-trips HTML through its template styles; mail renderer is one-way) (l.766, l.1499).
60. OPEN Coverage inventory: inventory untested apps and insets (l.1517).
61. OPEN Sound: ALSA, OSS and Windows backends designed, not written (l.1550).
62. OPEN Binary dist next step: versioning steps 4-6 (`mkdist --release`, release-time check of application versions, release checklist; design doc 6.6), the real release build into `/usr/local/andrew` incl. the symlink case, a test in a separate macOS account (l.1595).
63. OPEN Binary dist gaps: no customer mail guide (INSTALL points to `mail-quickstart.md`, written for a checkout) (l.1604).
64. OPEN Binary dist: whether to ship the pre-generated demo folder (manifest excludes `.MESSAGES/`) (l.1606).
65. OPEN Binary dist: `arb`/`runadew` need a check without headers (l.1610).
66. OPEN Binary dist: re-run `quickstart.md` from a fresh clone as an outsider (l.1611).
67. OPEN Binary dist: a scratch `HOME` does not isolate a mail test (store's home comes from `getpwuid`); isolated tests need a separate macOS account (l.1612).
68. OPEN Programs not yet built: optional return of `champ`/`chimp`/`chump` if a customer asks; `gestures` "maybe later", a project to choose, near Pie menus; `thesis` could be installed as samples (l.1650-1655).

### Open issues section (l.1660-1683)

69. OPEN Arrow keys and a Meta key not bound.
70. OPEN `xcmap.c`: unparseable colour name resolves to the nearest of the caller's RGB; table cells, figure and HTML `bgcolor` unchecked; general fix is for lookup to report failure.
71. OPEN zip drawing holding an inset class trunk cannot load shows no objects at all (branch `zipoimbd.c` handles it, trunk's does not).
72. OPEN tree/org node label such as "Node Connector" overflows its box.
73. OPEN textview: scrolling in a paragraph over 200 display lines goes wrong (`BackSpace` `MAXPARA`); fix: grow the arrays.
74. OPEN messages: intermittent `X_OpenFont BadValue` errors during folder browsing.
75. OPEN Header dependencies (`.ih`/`.eh`) not tracked by generated Makefiles; workaround and task written out (l.1670).
76. OPEN `filetype.c DeleteEntry`: possible bogus free, inverted condition; never observed.
77. OPEN `runapp -d` with no app-class argument segfaults (1988 source).
78. OPEN (heisenbug) rare text drawing into the menu area, not reproduced.
79. DONE* menu-post ~510 ms delay: external (XQuartz/SkyLight), accepted, not pursued; diagnostic tracing left in tree (`MenuDebugTrace`, `MENUDBGTRACE`) (l.1681). In `porting-assessment.md`; keep one line plus the pointer.
80. DONE Arb launcher clobbering the arbiter doc (2026-08-12) (revival.md).
81. DONE `site.h`/`config/Makefile` hardcoded paths (docs fixed 2026-08-12) (`quickstart.md`).
82. DONE scrollbar endzone blanking (`492e9b6e24`, 2026-08-19) (revival.md).
83. DONE Xlib display-lock deadlock (`bb191f6ea9`, 2026-11-14).

### Stretch goals (l.1796)

84. OPEN Xft menus; OPEN Pie menus; OPEN `ez2md` improvements; OPEN `c99`/`c11` migration (not planned). Four items, kept as written.

## B. Decisions and their reasons

85. DEC Leave 1990s K&R source as-is; compiler flags not mass modernization (an automated conversion was tried and reverted).
86. DEC ANSI C conversion directory by directory, compiler as auditor (classpp emits `.ch` signatures).
87. DEC `gnu89`, not `gnu99`/`c99` (reserved-word collisions, e.g. `restrict`).
88. DEC `dlopen()`/`dlsym()` instead of the platform loaders (~70 lines against ~500).
89. DEC System `bison`, not the vendored fork (hangs on arm64).
90. DEC Console subsystem excluded (IPC layer would need a rewrite); `con10`/`con12` fonts still installed for `fad`.
91. DEC `typescript` excluded (other approaches in place).
92. DEC `vui`/`tm` and `bdffont` left out (not needed for the GUI `messages` path).
93. DEC Local mbox store plus one-way IMAP mirror, not a revived AMDS (no shared AFS cell).
94. DEC Hand-rolled IMAP client (reasoning in `ams-IMAP-project.md` s.8).
95. DEC PDF: phase 6 (retire troff) out of scope; troff kept (decision 1); phase 5 decisions (design doc s.8).
96. DEC HTML: tables via `lset`/`lpair` plus peeling, not `table`/`spread` (fixed-pixel grid does not reflow); a pixel `width=` means real width and gets a scrollable inset; a bare `100%`/unset flows.
97. DEC HTML: `cid:` always resolved (bytes already in the message); `http(s)` only when remote loading is on.
98. DEC HTML: elevator weight for tall lines, not a document-wide pixel-height rewrite (infeasible without defeating lazy rendering).
99. DEC Binary dist (2026-12-23): one runtime package; `/usr/local/andrew` only (symlink for another disk); macOS arm64 only; ad hoc signing, no hardened runtime (notarization would need `disable-library-validation` on nine programs).
100. DEC Binary dist versioning (2026-12-27): ATK 9.0 (9.1 when stable), release ids like 2026.12.0, application versions with a release-time check.
101. DEC Sound: `play` renders to a PCM buffer behind a backend seam, CoreAudio first; `pcontrol` calls `play`.
102. DEC Programs not yet built: the Leave-out table, 11 rows, each with its reason (console/typescript, vui, bdffont, preview, alink, champ, gestures, scribetext, thesis, eos, pobbconf/snap2/wpedit, parsec, atkbook). Keep the table.
103. DEC rtf: RTF is lossy interchange (1994 MIT interns' code for Word); ez-only style names do not survive Word.
104. DEC Programs scope: CMU's binary build turned on more `MK_*` levels than the default; trunk added AMS, CUI, contrib, zip, calc, ezprint, createinset (explains the Programs section).

## C. Pointers to other documents

105. PTR Table of documents at top (6 rows), kept as is.
106. PTR `porting-assessment.md` (11 mentions: s.14, s.22, s.23, items q., r., "Why gnu89", "Intermittent ~500ms ...", "Getting K&R-era source ...").
107. PTR `revival.md` (6 mentions, "Old bugs never found till now").
108. PTR `quickstart.md` (6: Print tests, Site configuration, Ghostscript).
109. PTR `porting-changelog.md` (5).
110. PTR `html-mail-rendering-design.md` (sections: Table strategy, Quoted text, Images, Context across the build paths, Open questions); `html-scroll-plan.md` (Step 3); `patches/forwarding-mime-wip.patch`; test fixtures `revival/tests/national-grid.html`, `cid-image-test.eml`, `html-render-tests`.
111. PTR `pdf-printing-design.md`; `troff-printing-model.md`; `postscript-printing-model.md`; 44 `claude-history/print-*-REPORT.md` / `binary-dist-REPORT.md` files (31 distinct named in the roadmap).
112. PTR `play-sound-design.md`, `revival/tests/play-tests`; `binary-dist-design.md` (s.5, s.6, s.6.6); `ams-IMAP-project.md`; `mail-quickstart.md`; `claude-history/README.md`; `roadmap-old.md`.
113. PTR Tests named: `revival/tests/rofftext-tests`, `rtf-tests` (330 checks), `play-tests`, print tests (`quickstart.md`).
114. PTR (broken) l.639 cites `project_lazy_linking_invariant.md`, which is a private memory note, not a repo file. Replace with a repo doc or drop.

## Counts

- Open items (A, marked OPEN, not already DONE): 62 (items 1-16, 19-22, 24-28, 30-35, 42-56, 60-78, minus the DONE-marked 23, 29, 37, 57; stretch goals counted once as 84).
- Decisions (B): 20 (85-104), plus the 14-row Leave-out table as one.
- Pointers (C): 10 groups (105-114), about 60 distinct documents and sections.
- Done items with a fact found nowhere else (DONE*): 10 (17, 18, 38, 39, 41, 58, 59, 79, and the two
  PDF decisions inside 95/96). The bulk of the finished HTML work (items 1-21 of
  "Open items", ~1,000 lines) is a different matter: see below.

## Note: finished HTML work is mostly not in the changelog

A grep for symbols named in the roadmap's HTML items (e.g. `DecodeWeight`,
`BodyPixelsBelow`, `HTTPIMG_MAX_BYTES`, `-recaption`, `solid_gradient_color`,
`CellDeclaredPixelWidth`, `png_SetAlphaBackground`, `Cursor_Gunsight`,
`lsetscrlv`) finds none of them in `porting-changelog.md`; `QuoteBar`,
`htmlimg`, JPEG turbo and the merge are there. So the roadmap's HTML list
is, for about 21 items, the only record of what was fixed and why. The
snapshot keeps it, but the rule "most are already in the changelog" does not
hold for this section. See the Gate 1 report for the proposal.

## Gate 3: where each item now lives

R = `roadmap.md`; CL = `porting-changelog.md`; HD =
`html-mail-rendering-design.md`; PD = `pdf-printing-design.md`; RV =
`revival.md`. Numbers are the items above.

| Items | Home |
|---|---|
| 1, 2 | R Applications table (`messages`, `prefed`); 1 also R AMS |
| 3-6 | R Open issues (`toez`) |
| 7-11 | R Open issues (`2rtf`/`rtf2`) |
| 12 | R Applications table (`2rtf` row) |
| 13, 14, 15 | R Open issues (13-15), Applications table (15) |
| 16 | R HTML mail ("Two HTML readers"); CL 2026-11-30 |
| 17, 18 | R Applications table |
| 19 | R AMS over IMAP/SMTP |
| 20-22, 24-28 | R PDF printing, open items |
| 23, 29 | done; CL not needed (`print-phase4-aptv-trio`, `print-lset-fit` reports) |
| 30-32, 34, 35 | R PDF printing, open items |
| 33 | PD decision 7: accepted, so removed from R's open items in Gate 3 |
| 36, 75 | R Open issues (header dependencies) |
| 37, 68 | R Programs not yet built (table and next step) |
| 38 | PD 7.5 (added) |
| 39, 95 | R PDF printing; PD decisions 1 and 7 |
| 40 | R PDF status and Major milestones; `claude-history/print-*-REPORT.md` |
| 41 | PD 7.3, 7.5 (added), decision 6 |
| 42-55 | R HTML mail, open items and known limitations |
| 56 | R HTML mail; CL 2026-09-25 |
| 57 | HD "Fetching remote images"; R HTML design-doc line |
| 58, 59 | CL 2026-11-30; 59 also R HTML |
| 60 | R Coverage inventory |
| 61 | R Sound |
| 62-67 | R Binary distribution |
| 69-74, 76-78 | R Open issues |
| 79 | R Open issues; `porting-assessment.md` |
| 80, 82 | RV |
| 81 | `quickstart.md` "Site configuration" |
| 83 | RV, CL |
| 84 | R Stretch goals |
| 85-94 | R Key tradeoffs (unchanged) |
| 96 | R HTML description; HD Table strategy; CL 2026-09-22 |
| 97, 98 | CL 2026-09-17, 2026-09-25; HD |
| 99, 100 | R Binary distribution |
| 101 | R Sound |
| 102, 104 | R Programs not yet built |
| 103 | R Applications table |
| 105-113 | R (document table, design-doc lines, Further reading); CL for fixtures |
| 114 | dropped; CL 2026-09-25 points to HD "Context across the build paths" |
| new | CSS `background-image` unsupported, and multi-row rounded tables untested: found in Gate 3, added to R HTML |

No numbered item is without a home.

### Detail kept only in the snapshot

These are not numbered items; the snapshot
(`roadmap-2026-12-28.md`) is their only full record, apart from the
per-phase REPORTs where noted.

- PDF: the dated "Done" entry per phase (also in the REPORTs).
- HTML: the root-cause narrative and confirmation notes ("wdc-confirmed
  against ...") behind each entry that the changelog condenses.
- HTML: the `LabelTextWidth` estimate "can be simplified" note.
- HTML: Amazon header links are serif because Amazon misspells
  `font-family`; not a bug.
- HTML: how the progressive diagnosis of the low-image layout bug was
  first wrong ("sole tables stretching"), and the trace method used.
