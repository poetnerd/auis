# Print support inventory of built view classes (2026-12-11)

Method: `.do` files in `build/dlib/atk/` plus classes with `T` symbols named
`<class>_*` in `nm -g build/bin/runapp`, mapped to `.ch` files under `src/`;
views = superclass chain reaches `view`; support = `GetDevPrintInterface`
declared in the `.ch` (the base `view.ch` also declares it, as the generic
placeholder, so "none" below means "falls through to view's placeholder").
152 built views: 69 none, 49 inherited, 34 own. 16 static, 136 .do.
Mapping is by `.ch` class name / short name vs `.do` name; a view compiled
into a differently named `.do` would be missed (none seen).

## 1. Built views with NO print support (placeholder)

Document insets (can appear in a saved document):

| class | short | dir | built | support | notes |
|---|---|---|---|---|---|
| valueview + family (sliderV, sliderstrV, stringV, buttonV, onoffV, checkv, controlV, thumbV, thumbstrV, bargraphV, pianoV, fourwayV, clicklistV, enterstrV, menterstrV, mbuttonv, GetRecV) | valuev etc | src/atk/value | .do | none | The `value` inset: sliders, dials, buttons, piano keys, bar graphs, driven by arbiter/cel. Docs (data `value`): build/lib/arbiters/Arb, build/lib/arbiters/vallist, src/atk/adew/{Arb,vallist}, revival/piano_isolated.ez, src/atk/controllers/piano.lst, src/atk/launchapp/text/{Volume,Birth,Insets,Layout,Ness}, src/ams/demo/d7 |
| lookzview | lookzv | src/atk/lookz | .do | none | Style editor panel; data `lookz` appears only in src/atk/ness/nesslib/fromrtf.n and src/doc/papers/atk/Hansen.Algebra (embedded, rarely) |
| suite (+suiteev, aptv base) | suite | src/atk/apt/suite | .do | none | Suite widget set (caption/button/list groups); no `suite` data in any document found. suitecv inherits textview (below) |
| iconview | iconview | src/contrib/mit/annot | .do | none | Abstract base of note/ps/stroffet; the three subclasses declare their own print, so the base itself never appears as an inset |
| circlepiview | circpiv | src/contrib/demos/circlepi | .do | none | Demo: pi by circle-area; no document found |
| wincelview | wincelv | src/atk/adew | .do | none | Window-cel (cel opened in own window); no document found |
| strtblview | strtblv | src/atk/supportviews | .do | none | String table pop-up chooser; no document found |
| labelview | labelv | src/atk/supportviews | static | none | Label inset (data `label`); no document found |
| noprintview | noprintv | src/atk/printdev | .do | none | Deliberately none: fixture proving the placeholder path; docs: revival/doc/claude-history/print-noprint-inset-*.md (data `noprint`) |
| zipobject family (zipoarc, zipoarrow, zipocapt, zipocirc, zipoelli, zipofcapt, zipoimbed, zipoline, zipopath, zipoplin, zipopolygon, ziporang, ziporect, ziposymbol, zipotrap) | zipo* | src/contrib/zip/lib | .do | none | Not insets: drawing-object views inside zip. Zip prints via zipview (own), which draws them itself |

Not a document inset (app, dialog, tool, or plumbing views), none:

| class | short | dir | built | notes |
|---|---|---|---|---|
| aptv | aptv | src/atk/apt/apt | .do | base of apt framework (suite, chart, tree, org) |
| bushv | bushv | src/atk/bush | .do | bush file-browser app |
| help | help | src/atk/help/src | .do | help app view |
| colormapv, colorv, sliderv | cmapv, colorv, sliderv | src/atk/image | .do | image-tool palette/slider panes |
| dialogv, strinput | dialogv, strinput | src/atk/utils | static | dialog boxes / string prompt |
| figtoolview, fontselview, fontsample | figtoolv, fontselv, fontsamp | src/atk/figure | .do | figure toolbox, font selector |
| rastoolview | rastoolv | src/atk/raster/cmd | .do | raster tool palette |
| im, xim | im, xim | src/atk/basics/{common,x} | static | window/interaction manager |
| frame | frame | src/atk/frame | static | frame (buffer window); frameview inherits textview |
| lpair, bpair | lpair, bpair | src/atk/supportviews | static | pane plumbing (bpair used for splitters) |
| lprrulerview, tabrulerview, palette | lprrulv, tabrulv, palette | supportviews / lookz | .do | rulers and palettes |
| messwind, sendmessage, lsetscrollcontent | | src/atkams/messages/lib | .do | messages app |
| printopts | popts | src/contrib/mit/util | .do | print options dialog |
| ltv, schedv | ltv, schedv | src/contrib/zip/utility | .do | zip utility apps (lt, sched) |

## 2. Built views whose support is INHERITED

| class(es) | dir | built | from | verdict |
|---|---|---|---|---|
| text subclasses: asmtextview, ctextview, cpptextview, m3textview, modtextview, mtextview, rawtextview, srctextview | src/atk/srctext | .do | textview | sensible: source text prints as text (source-code styling handled by the text path) |
| ltextview, ptextview, htmlview | src/contrib/srctext/* | .do | textview | sensible (same) |
| hlptextview, cltextview, chlistview, contentv, unknownv, etextview, metextv | atk/{frame,text,textobjects,textaux,value} | mixed | textview | sensible: text-like content; unknownv prints the stored unknown-inset text |
| panel, diredview | src/atk/textobjects | .do | textview | not inset (tool/app windows built on text) |
| frameview, typescript | src/atk/{frame,typescript} | static | textview | not inset (typescript is a window, not a document inset) |
| suitecv | src/atk/apt/suite | .do | textview | coincidence: caption cell of suite, whose container prints none |
| messages, captions, folders, t822view, htmllinkview | src/atkams/messages/lib | .do | textview | app views; t822view and htmllinkview are document-ish and print as text (links dropped) |
| writestampview | src/contrib/time | .do | timeodayview | sensible (writestamp = timeoday variant) |
| arbiterview, fillerview | atk/{adew,layout} | .do | celview | sensible: cel container prints its child; filler is a blank cel |
| chartcsn, chartdot, charthst, chartlin, chartpie, chartstk | src/atk/chart | .do | chartobj | sensible: chartv draws these plot kinds through chartobj's print |
| htmlimgview | messages/lib | .do | imagev | sensible (image) |
| foldertreev | messages/lib | .do | orgv | app view, not inset |
| linkview | src/atk/hyplink | .do | pushbuttonview | sensible: prints as the link button |
| mailobjv, nbutterv, sbttnav | messages/lib, supportviews | .do/static | sbuttonv | sensible: button-set variants |
| lsetscrollview, oscroll, panner, scrollandpanner | messages/lib, supportviews | .do | scroll | sensible: scroll prints its child; not insets |
| zipstatus | src/contrib/zip/lib | .do | zipview | app view (status window) |

## 3. Document insets in src/ that are NOT BUILT

| class(es) | dir | switch (off in this site) |
|---|---|---|
| nessview, nessmv | src/atk/ness | MK_AUTHORING (src/atk/Imakefile) or MK_NESS |
| champ: monthview, butterview, enodeview, chompview, chimpview | src/contrib/champ | MK_CHAMP |
| prefed: prefsv, textintv, pval* (about 14 views) | src/atk/prefed | MK_AUX_UTILS or MK_PREFS (preferences editor, app-only) |
| consoleClass, logview | src/atk/console/lib | MK_CONSOLE / MK_BASIC_UTILS (console app) |
| preview | src/atk/preview | DITROFF_ENV (or MK_EZPRINT without it) |
| wmim | src/atk/basics/wm | WM_ENV |
| helloworldview | src/atk/examples/ex12 | MK_EXAMPLES |
| tmview | src/contrib/tm | MK_TM (pre-POSIX sgtty) |
| bdffontv | src/contrib/bdffont | MK_BDFFONT (missing bdfparse.act) |
| gtextv | src/contrib/gestures/gtext | MK_GESTURES |
| alinkview | src/contrib/alink | only on sun4_41/sun3_41 |
| eos, papers, turnin, pickup, blank, eframe, newbuttonview | src/contrib/mit/neos | NEOS_ENV |
| dpstextv | src/contrib/mit/annot | DPS_ENV (note/ps/stroffet are built unconditionally) |
| atkbook examples: buttview, conview, clogview, ekgview, doodview, flexview, butt, hwview, hgghview, switview | src/contrib/atkbook/* | no switch: directory absent from src/contrib SUBDIRS |
| eintview, enterintV | src/atk/value | not listed in the Imakefile DOBJS (dead source) |
| chartmap | src/atk/chart | not listed in the Imakefile (dead source) |

None of these appears in the unbuilt-switch sense as a print gap; there are
no `GetDevPrintInterface` declarations in any of them. Docs holding their
data (nessview in launchapp texts, `ness` begindata in 18 files) will load
as unknown insets in this build.

## 4. Built views with OWN print support (34)

| class | short | dir | built |
|---|---|---|---|
| textview | textv | src/atk/text | static |
| fnotev, textrefv, texttagv, bpv | | src/atk/text | .do |
| matte, scroll, sbuttonv | | src/atk/supportviews | static (plumbing, not insets except sbuttonv) |
| imagev | imagev | src/atk/image | .do |
| rasterview | rasterv | src/atk/raster/cmd | .do |
| figview | figv | src/atk/figure | .do |
| eqview | eqv | src/atk/eq | .do |
| fadview | fadv | src/atk/fad | .do |
| spread | spread | src/atk/table | .do |
| chartv, chartobj | | src/atk/chart | .do |
| orgv, treev | | src/atk/org, src/atk/apt/tree | .do |
| celview, pagev, lsetview | | src/atk/adew | .do |
| layoutview, boxview | | src/atk/layout | .do |
| nullview | nullv | src/atk/createinset/null | .do |
| pushbuttonview | pshbttnv | src/atk/hyplink | .do |
| compressv | | src/atk/srctext | .do |
| clockview, timeodayview | | src/contrib/time | .do |
| zipview | zipv | src/contrib/zip/lib | .do |
| calcv | | src/contrib/calc | .do |
| noteview, psview, stroffetview | | src/contrib/mit/annot | .do |
| headrtv | | src/contrib/mit/util | .do |

## Surprises

- `view.ch` itself declares `GetDevPrintInterface`; "none" means only the
  base default, so a "none" inset prints as a placeholder, not a crash.
- The whole `value` inset family (about 17 view classes, 25 documents,
  including the shipped arbiter templates) is the biggest uncovered area.
- `iconview` is none, yet all three subclasses are own: the pattern is
  fine, but a bare `icon` inset would print as a placeholder.
- `suitecv` inherits textview by accident while `suite` itself prints none.
- Several dead sources (eintview, enterintV, chartmap) are not in any
  Imakefile at all.
