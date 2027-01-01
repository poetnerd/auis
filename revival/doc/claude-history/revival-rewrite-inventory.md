# revival.md rewrite: inventory and outline (Gate 1)

Line numbers are those of `revival-2026-12-28.md`.

"CL" = `porting-changelog.md` (line of the entry), "PA" =
`porting-assessment.md`, "HD" = `html-mail-rendering-design.md`.

Group letters: A declarations nothing checked; B memory and pointers;
C word size; D files and data formats; E screen layout and scrolling;
F printing; G mail and messages; H the build.

## 1. Entries in "Old bugs never found till now" (55)

"Keep" means keep as a 5-12 line entry. "Current title" for a bullet is
its bold lead sentence, shortened.

| # | Line | Current title | Decision | Group | Proposed plain title | Now at |
|---|---|---|---|---|---|---|
| 1 | 242 | A core interface's arguments were declared in the wrong order | keep (CL 435) | A | Figure method declared with its arguments swapped | revival, Old bugs, Declarations nothing ever checked: "Figure method declared with its arguments swapped" |
| 2 | 250 | A parser that never checked whether an embedded inset loaded | keep (CL 188) | D | A failed inset read corrupted the rest of the document | revival, Old bugs, Files and data formats: "A failed inset read corrupted the rest of the document" |
| 3 | 260 | A debug-tracing macro that could corrupt the C library's own declarations | keep (CL 226, 629) | A | A debugging macro rewrote the declaration of open() | revival, Old bugs, Declarations nothing ever checked: "A debugging macro rewrote the declaration of open()" |
| 4 | 280 | The message store's id scheme assumed case-sensitive filenames | keep | G | Message ids assume case-sensitive filenames | revival, Old bugs, Mail and messages: "Message ids assume case-sensitive filenames" |
| 5 | 303 | Adew's build silently destroyed its own sample document | keep, shorten (CL 1757) | H | A build step overwrote a source document | revival, Old bugs, The build: "A build step overwrote a source document" |
| 6 | 325 | Two independent header parsers ... same assumption | keep, shorten (CL 775, 1636, 1708) | G | Two header parsers did not accept CRLF | revival, Old bugs, Mail and messages: "Two header parsers did not accept CRLF" |
| 7 | 355 | An explicit cast was correct on 32-bit hosts and wrong on 64-bit ones | keep (CL 912, PA s.12) | C | A cast overflowed the stack when measuring text | revival, Old bugs, Word size: "A cast overflowed the stack when measuring text" |
| 8 | 375 | A folder-action dialog held pointers into a cache | keep (CL 805) | G | Subscribe crashed on freed folder names | revival, Old bugs, Mail and messages: "Subscribe crashed on freed folder names" |
| 9 | 397 | An error-cleanup path deleted the wrong file | keep | G | A name collision deleted an existing message | revival, Old bugs, Mail and messages: "A name collision deleted an existing message" |
| 10 | 418 | Misspelled function names linked silently to the wrong library | keep; no CL entry (only `claude-history/m3/m3-o3-mail-eli-bison-REPORT.md`): add one | A | Mail filters called the wrong regular-expression library | revival, Old bugs, Declarations nothing ever checked: "Mail filters called the wrong regular-expression library" |
| 11 | 443 | The same declaration mismatch ... in five unrelated parts | keep, shorten (check CL at Gate 2) | A | Interface files that disagreed with their implementations | revival, Old bugs, Declarations nothing ever checked: "Interface files that disagreed with their implementations" |
| 12 | 463 | Attacker-controlled mail headers, used as a format string | keep (CL 930) | G | Mail headers used as printf format strings | revival, Old bugs, Mail and messages: "Mail headers used as printf format strings" |
| 13 | 481 | A stale, argument-less forward declaration shadowed ... | keep, shorten (CL 1399) | A | Empty forward declarations hid type errors | revival, Old bugs, Declarations nothing ever checked: "Empty forward declarations hid type errors" |
| 14 | 514 | A crop rectangle was never checked | keep (CL 1472) | B | Raster crop read past the end of the image | revival, Old bugs, Memory and pointers: "Raster crop read past the end of the image" |
| 15 | 525 | Backward scrolling silently no-op'd through any tall embedded view | keep, shorten (PA s.24) | E | Page-up did nothing inside a tall inset | revival, Old bugs, Screen layout and scrolling: "Page-up did nothing inside a tall inset" |
| 16 | 546 | textview_Visible treated containment as visibility | keep, shorten (PA s.24f) | E | "Go to end" did nothing in a tall document | revival, Old bugs, Screen layout and scrolling: ""Go to end" did nothing in a tall document" |
| 17 | 562 | Backward-move-to-a-position always failed inside the first line | keep, shorten (PA s.24g) | E | "Go to end" jumped to the start | revival, Old bugs, Screen layout and scrolling: ""Go to end" jumped to the start" |
| 18 | 579 | Forward-paging past the end blanked the screen | keep, shorten (PA s.24h) | E | Paging past the end blanked the window | revival, Old bugs, Screen layout and scrolling: "Paging past the end blanked the window" |
| 19 | 598 | The scrollbar bottom-endzone click blanked the screen | keep, shorten (PA s.24i) | E | A held click on the scrollbar end blanked the window | revival, Old bugs, Screen layout and scrolling: "A held click on the scrollbar end blanked the window" |
| 20 | 620 | A decades-old include trick silently disabled dispatch macros | move out: the include bracket is not a defect; the crash was in new code. CL 1814 already has it | - | - | changelog 2026-08-19 (cross-`.do` call entry) |
| 21 | 649 | Every embedded image bevels its whole rectangle | move out: a design choice that did not suit HTML. HD 1071, 1386 already have it | - | - | HD "Images" and Implementation (`image_SetNoBorder`); PA s.24j |
| 22 | 663 | `<img width=/height=>` was silently ignored | move out: this project's renderer. HD 1077, PA s.24k already have it | - | - | HD "Images" and Implementation (`width=`/`height=`); PA s.24k |
| 23 | 679 | image Zoom() read an uninitialized pointer | keep, shorten (PA s.24l) | B | Zooming a truecolor image used an unset pointer | revival, Old bugs, Memory and pointers: "Zooming a truecolor image used an unset pointer" |
| 24 | 696 | image Zoom() truncated its pixel count | keep, shorten (PA s.24n) | E | Zoomed images lost a row or column | revival, Old bugs, Screen layout and scrolling: "Zoomed images lost a row or column" |
| 25 | 717 | An interactive demo's display size was a short | keep, cut from ~90 lines to ~14; the tuning attempts stay in CL 1924-2260 | C | A 16-bit height made the piano demo invisible | revival, Old bugs, Word size: "A 16-bit height made the piano demo invisible" |
| 26 | 807 | A real, separate build bug turned up along the way | keep, shorten (CL 2261) | H | A generated header kept another tree's path | revival, Old bugs, The build: "A generated header kept another tree's path" |
| 27 | 841 | One exception, caught the same day it was made | keep: both halves are original code (zip), so it is two old bugs, one exposed by fixing the other (CL 1363) | D | Zip dropped the halo flag when saving | revival, Old bugs, Files and data formats: "Zip dropped the halo flag when saving" |
| 28 | 864 | Forward paging through a long HTML mail stopped short | move to HD (first half; CL 2366 has it). Extract the 1994 half (lines 898-905, CL 2814) as entry N1 | - | - | changelog 2026-09-13, PA s.24r (first half); entry N1 (1994 half) |
| 29 | 907 | Book Rack's review cards and page margin | move to HD (CL 2569-2829 has most). Extract N2-N5 and two items for Modernizing (section 2) | - | - | changelog 2026-09-13 to 2026-11-16 HTML mail entries and HD; entries N2-N5; Modernizing |
| 30 | 1202 | A fix that broke every image | move out: this project's own. CL 2867 already has it | - | - | changelog 2026-11-30 `crlffilter.h` |
| 31 | 1215 | Space at the end of a message | move out: came with the HTML renderer. CL 2918 already has it | - | - | changelog 2026-12-01 `<space>` |
| 32 | 1231 | A class that was built but never installed | keep (CL 2930) | H | A class that was built but never installed | revival, Old bugs, The build: "A class that was built but never installed" |
| 33 | 1244 | Error messages sent to a stranger | keep (CL 2942) | G | Error output sent to a garbage network address | revival, Old bugs, Mail and messages: "Error output sent to a garbage network address" |
| 34 | 1260 | A layout cell asked to update a view it never had | keep (CL 3050) | B | An empty layout cell crashed ez | revival, Old bugs, Memory and pointers: "An empty layout cell crashed ez" |
| 35 | 1273 | `.ezinit` errors reported through a 32-bit hole | keep (CL 3033) | C | `.ezinit` error messages truncated pointers | revival, Old bugs, Word size: "`.ezinit` error messages truncated pointers" |
| 36 | 1282 | A calculator that overflowed on big numbers | keep (CL 3060) | B | Calculator buffer overflow on large numbers | revival, Old bugs, Memory and pointers: "Calculator buffer overflow on large numbers" |
| 37 | 1292 | A missing break in ezprint | keep (CL 3072) | F | A missing `break` in ezprint's options | revival, Old bugs, Printing: "A missing `break` in ezprint's options" |
| 38 | 1298 | Tree attributes the tree never accepted | keep (CL 3072) | E | Tree node width and height were ignored | revival, Old bugs, Screen layout and scrolling: "Tree node width and height were ignored" |
| 39 | 1305 | Charts with nothing in them | keep (CL 3072) | F | Empty charts divided by zero | revival, Old bugs, Printing: "Empty charts divided by zero" |
| 40 | 1314 | A print child that flushed its parent's buffers | keep, merge-free but short (CL 3072) | F | A failed print command could repeat output | revival, Old bugs, Printing: "A print child that flushed its parent's buffers" |
| 41 | 1323 | An equation that crashed the printer driver | keep (CL 3099) | F | An accented superscript crashed printing | revival, Old bugs, Printing: "An accented superscript crashed printing" |
| 42 | 1339 | A line justified by chance | keep; the code came from 8.0, say so (check CL at Gate 2) | F | A line's justification depended on uninitialized memory | revival, Old bugs, Printing: "A line's justification depended on uninitialized memory" |
| 43 | 1349 | A print routine that waited for everyone | keep (CL 3099) | F | Printing waited on every child process | revival, Old bugs, Printing: "Printing waited on every child process" |
| 44 | 1361 | Notes that crashed on opening | keep (CL 3120) | B | Notes without text crashed ez | revival, Old bugs, Memory and pointers: "Notes without text crashed ez" |
| 45 | 1372 | Widths measured in one font, drawn in another | move to Modernizing, anti-aliased text (revival's own Xft change). Extract the timeoday overflow as N6 (CL 3128) | - | - | revival, Modernizing, anti-aliased text; entry N6; changelog 2026-12-08 |
| 46 | 1391 | Buttons that vanished three ways | keep the two old faults; the Xft self-copy goes to Modernizing (CL 3146) | E | Buttons with an unknown style or color did not show | revival, Old bugs, Screen layout and scrolling: "Buttons with an unknown style or color did not show" |
| 47 | 1407 | Labels hidden for thirty years | keep; lead with the array overruns, mention the hidden labels (CL 3162) | B | Hidden labels in a fad drawing; array overruns in its reader | revival, Old bugs, Memory and pointers: "Hidden labels in a fad drawing; array overruns in its reader" |
| 48 | 1422 | Two fillers, one crash; a layout that could not read itself | keep (CL 3170) | D | Unnamed cels crashed; empty layout parts did not reload | revival, Old bugs, Files and data formats: "Unnamed cels crashed; empty layout parts did not reload" |
| 49 | 1434 | Text that drew through the part in front | move to Modernizing: the revival's Xft clipping (CL 3180) | - | - | revival, Modernizing, anti-aliased text; changelog 2026-12-11 |
| 50 | 1445 | One-letter buttons | keep (CL 3193) | E | One-letter buttons sized from uninitialized memory | revival, Old bugs, Screen layout and scrolling: "One-letter buttons sized from uninitialized memory" |
| 51 | 1459 | A tool that copied one byte too many | keep (CL 3229) | B | Buffer overruns in createinset | revival, Old bugs, Memory and pointers: "createinset allocated one byte too few" |
| 52 | 1471 | A home directory cut at 100 characters | keep (CL 3241) | B | Long home directory paths were cut short | revival, Old bugs, Memory and pointers: "Home directory paths cut at 100 characters" |
| 53 | 1481 | The piano, in a mail message | keep the three old faults; drop the event framing (CL 3329-3383) | B | Three faults behind the piano demo | revival, Old bugs, Memory and pointers: "Three faults behind the piano demo in mail" |
| 54 | 1496 | Ness, built at last | keep the old faults; drop the event framing (CL 3438-3480) | C | Ness could not run a script on 64-bit | revival, Old bugs, Word size: "Ness could not compile or run scripts on 64-bit" |
| 55 | 1512 | Buttons that were there all along | keep (CL 3682) | E | Scrolling a partly visible inset copied the wrong pixels | revival, Old bugs, Screen layout and scrolling: "Scrolling a partly visible inset copied the wrong pixels" |

### Entries added to the section (from elsewhere in revival.md)

| # | Source | Group | Title | CL | Now at |
|---|---|---|---|---|---|
| N1 | #28, lines 898-905 | E | Paging skipped text inside a line taller than the window | 2814 | revival, Old bugs, Screen layout and scrolling: "Paging skipped text inside a line taller than the window" |
| N2 | #29, lines 1076-1081 | E | A partly visible layout cell drew as an empty box | 2725 | revival, Old bugs, Screen layout and scrolling: "A partly visible layout cell drew as an empty box" |
| N3 | #29, lines 1122-1130 | B | The GIF loader closed its caller's file | 2783 | revival, Old bugs, Memory and pointers: "The GIF loader closed its caller's file" |
| N4 | #29, lines 1183-1188 | D | GIF local colormaps were ignored | 2890 (one line only: add detail) | revival, Old bugs, Files and data formats: "GIF local colormaps were ignored" |
| N5 | #29, lines 1136-1144 | G | A folded From line lost the host name | 2804 | revival, Old bugs, Mail and messages: "A folded From line lost the host name" |
| N6 | #45, lines 1387-1389 | B | timeoday's formatter overflowed its buffer | 3128 | revival, Old bugs, Memory and pointers: "timeoday's formatter overflowed its buffer" |
| N7 | Open issues, line 1893 | B | Two faults in the launcher | 3499 | revival, Old bugs, Memory and pointers: "Two faults in the launcher" |
| N8 | Open issues, line 1900 | B | RTF converters copied buffers onto themselves | 3520 | revival, Old bugs, Memory and pointers: "RTF converters copied buffers onto themselves" |

N7 and N8 are fixed, so they are not open issues.

## 2. Facts that leave the section for other places

| Item | From | Goes to | Now at |
|---|---|---|---|
| flex makes `yytext` a pointer; `(Name)` addresses came back as `(` | #29 | Modernizing, "Bison and flex" (CL 2808) | revival, Modernizing, Bison and flex; changelog 2026-11-14 to 16 |
| X display-lock hang after libX11 1.8 | #29, lines 1155-1169 | Modernizing, "Required to run at all" | revival, Modernizing, Required to run at all; changelog 2026-11-14 Xlib |
| 1992 JPEG library had no progressive, CMYK or Exif support | #29, lines 1000-1009, 1132-1134 | Modernizing, two or three sentences (CL 2676). Missing features, not defects | revival, Modernizing, JPEG library; changelog 2026-11-14 JPEG |
| Xft width mismatch, Xft clip, Xft self-copy | #45, #49, #46 | Modernizing, anti-aliased text, one short paragraph (CL 3128, 3146, 3180) | revival, Modernizing, anti-aliased text; changelog 2026-12-08, 12-11 |
| Full justification was `text`'s default | #29, lines 950-956 | HD | changelog 2026-09-13 to 09-28 (bookrack against Thunderbird) |
| Everything else in #29 and the first half of #28 | | HD, after checking it against HD and CL; add only what is in neither | HD and changelog HTML mail entries |

## 3. Open issues (lines 1822-1908)

| # | Issue | In roadmap.md? | Decision | Now at |
|---|---|---|---|---|
| O1 | Empty build directory fails on first build (`class.h`) | **no** (in `quickstart.md`, PA 3899) | pointer; report to wdc | roadmap, Open issues, Crashes and failures |
| O2 | `metamail` raises SIGTTOU | **no** (CL 1000) | pointer; report | roadmap, Open issues, Crashes and failures |
| O3 | `ez` on a raw `.html` file corrupts the heap | **no** (PA s.24s) | pointer; report | roadmap, Open issues, Crashes and failures |
| O4 | An image swallows its button-release | **no** (PA s.24t; CL 2575 as a workaround) | pointer; report | roadmap, Open issues, Crashes and failures |
| O5 | Launcher's leftovers | fixed | N7 | revival, Old bugs, Memory and pointers: "Two faults in the launcher" |
| O6 | RTF from 1994 | fixed | N8 | revival, Old bugs, Memory and pointers: "RTF converters copied buffers onto themselves" |

## 4. Fact-bearing paragraphs outside "Old bugs"

| # | Line | Content | Decision | Now at |
|---|---|---|---|---|
| P1 | 5 | What the document is, doc table | keep, trim | revival, introduction |
| P2 | 21 | History of the names | keep | revival, What AUIS is |
| P3 | 29 | ez, messages, other apps | keep; mention HTML mail and PDF printing | revival, What AUIS is |
| P4 | 36 | Why 6.3.1, target platform | keep | revival, What AUIS is |
| P5 | 43 | The inset model and "Class" | keep | revival, What AUIS is |
| P6 | 58 | Environment changed and code had defects | keep | revival, What AUIS is |
| P7 | 67 | Required vs optional modernizing | keep | revival, Modernizing |
| P8 | 75 | Overlapping strcpy | keep; recheck "fifteen sites, nine files" against CL 496 | revival, Modernizing, Required to run |
| P9 | 86 | dlopen | keep | revival, Modernizing, Required to run |
| P10 | 94 | Compiler leniency | keep | revival, Modernizing, Required to run |
| P11 | 103 | Bison and flex, two bugs | keep; add the `yytext` item | revival, Modernizing, Bison and flex |
| P12 | 129-148 | Core fonts, Xft, hybrid | keep, trim | revival, Modernizing, anti-aliased text |
| P13 | 150 | Calculator ghosting and redraw | keep, shorten; add the Xft paragraph from section 2 | revival, Modernizing, anti-aliased text |
| P14 | 166 | Fossil | keep | revival, Modernizing |
| P15 | 172-221 | Lessons: raster/PNG, AMS/IMAP | keep; editorial only; possible third bullet on lset | revival, Finding ATK lessons (with the `lset` bullet) |
| P16 | 225-240 | Old-bugs introduction | rewrite: the "not yet consolidated" claim becomes "every fix is in `porting-changelog.md`" | revival, Old bugs introduction |
| P17 | 829-839 | Why they stayed hidden; how found; Claude Code | keep, as the close of the Old-bugs introduction; "no test suite" means none came with the source | revival, Old bugs introduction |
| P18 | 1525-1539 | What the word-size problem is | keep | revival, Word size issues |
| P19 | 1543-1584 | Five patterns | keep, trim | revival, Word size issues |
| P20 | 1586-1630 | Signedness, pointer field, file header | keep, shorten (PA s.16, s.22) | revival, Word size issues; PA s.16, s.22, PA 1641 |
| P21 | 1632-1654 | xcolormap counter | keep, shorten; open part is in roadmap | revival, Word size issues; roadmap (colors not released); changelog 2026-09-25 |
| P22 | 1656-1668 | Draw_Symbol | keep, shorten (CL 3019) | revival, Word size issues; changelog 2026-12-07 zip |
| P23 | 1670-1676 | Generator table width analogy | keep, shorten | revival, Word size issues |
| P24 | 1678-1683 | createinset/null `%d` | keep, shorten (CL 3090) | revival, Word size issues; changelog 2026-12-08 |
| P25 | 1687-1706 | K&R, failed mass conversion, keystone | keep | revival, Migrating to ANSI C |
| P26 | 1708-1747 | M1-M4 | keep, trim | revival, Migrating to ANSI C |
| P27 | 1749-1760 | Census and December pass | keep, shorten | revival, Migrating to ANSI C |
| P28 | 1764-1773 | What runs | replace by pointer to roadmap | revival, Where things stand today (pointer); roadmap, Applications and insets |
| P29 | 1775-1793 | HTML tables and scrollbar | one or two sentences in the pointer paragraph; detail is in HD | revival, Where things stand today (one clause); HD, `html-scroll-plan.md` |
| P30 | 1795-1808 | PDF printing | one or two sentences; detail in roadmap and `pdf-printing-design.md` | revival, Where things stand today (one clause); roadmap, `pdf-printing-design.md` |
| P31 | 1810-1817 | Console excluded; icon fonts unbuilt | pointer. The font statement is out of date: built since 2026-12-19 (roadmap) | revival, Where things stand today (pointer); roadmap, Key tradeoffs |
| P32 | 1819-1826 | Open issues lead-in | replace | dropped with the section; roadmap |
| P33 | 1912-1919 | Further reading | keep; add the design docs | revival, Further reading |

## 5. Outline

1. **What AUIS is**
2. **Modernizing**
   - Required to run at all: overlapping copies; dynamic loading;
     compiler leniency; the display-lock hang
   - Bison and flex: table width; flex init flag; `yytext`
   - Adopted by choice: anti-aliased text (calculator; widths, clipping
     and self-copy) and the system JPEG library
3. **Finding ATK lessons in modern implementations**: raster and PNG;
   AMS and IMAP; (proposed) how `lset` took on HTML table layout, four
   lines pointing to HD "How lset grew to carry HTML layout"
4. **Old bugs never found till now** (54 entries), after the
   introduction (P16, P17)
   - *Declarations nothing ever checked* (5): 1, 3, 10, 11, 13
   - *Memory and pointers* (13): 14, 23, 34, 36, 44, 47, 51, 52, 53,
     N3, N6, N7, N8
   - *Word size* (4): 7, 25, 35, 54
   - *Files and data formats* (4): 2, 27, 48, N4
   - *Screen layout and scrolling* (12): 15, 16, 17, 18, 19, N1, N2,
     55, 24, 38, 46, 50
   - *Printing* (6): 37, 39, 40, 41, 42, 43
   - *Mail and messages* (7): 4, 6, 8, 9, 12, 33, N5
   - *The build* (3): 5, 26, 32
5. **Word size issues**
6. **Migrating to ANSI C**
7. **Where things stand**: one paragraph pointing to `roadmap.md`
8. **Further reading**

Estimated length: Old bugs about 520 lines, whole document about 900.
