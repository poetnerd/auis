# Scroll wheel and trackpad scrolling -- implementation report

## 1. Status

**Stopped at Gate 2.** Implemented, compiled per object and class-checked;
nothing installed, nothing committed, no GUI run. Waiting for wdc's
rebuild. Gate 2 is section 0 below; sections 2 onward are the Gate 1 plan,
kept as written (the step size has since changed).
Checkout: trunk, d89bab48a7.

## Gate 3: after wdc's full rebuild

**Build clean; waiting for wdc's hand tests.** Nothing needed rebuilding
and nothing was committed.

- `dependInstall.log` (197410 lines, finished Jan 1 14:17): no compile or
  link errors and no failed `make` step.
- All 405 `.do` files and all of `build/bin` date from this build. The
  changed classes' `.do` files export their `__Wheel` methods; `runapp`
  has those of the statically linked ones (`view`, `scroll`, `lpair`,
  `matte`, `frame`, `textview`).
- Warnings in the changed files are the same kinds as at Gate 2, none on
  added code. No warning anywhere in the log names a wheel enum value, so
  adding the values made no previously silent `switch` start warning.

### Test list (from the tree root)

Use a trackpad, and a wheel mouse if there is one.

1. `build/bin/ez` on a long document: two-finger up and down. Text moves a
   line at a time; note the speed, any lag while momentum runs on, and that
   it stops cleanly at each end.
2. In the same window, make the first line large (Bigger, several times).
   Scroll down past it, then back up: it should end fully visible, not
   partly cut off. Going up it may pause partway into the large line,
   although going down steps over it whole.
3. `build/bin/runapp htmlprv revival/tests/html-synth/r14-gray-frame-tall.html`:
   scroll slowly down through the tall table and past its bottom edge, then
   back up. Inside it the steps should be small (12 pixels).
   - Watch for a jump from near the bottom of a table back to its top, or
     a place where the wheel sticks. Then left-click the scroll bar near
     that place: if the click jumps too, that is older than this change.
   - Down then up may not return to exactly the same spot, by a few pixels.
4. `build/bin/runapp htmlprv revival/tests/html-synth/r11-wide-pixel-tables.html`:
   a sideways slide over a wide table scrolls it; a vertical slide over it
   scrolls the page.
5. In the same sideways-scrolled table (or a mail with a link in a wide
   table), **click a link** after scrolling sideways. Expected by my
   reading: the click lands off by the distance scrolled. Also try it
   unscrolled for comparison. (Existing `lsetscrollcontent__Hit` code, not
   changed here.)
6. `build/bin/help`: the text and each panel list scroll.
7. `build/bin/messages`: the captions, folder list and message body scroll;
   in an HTML mail with nested tables the inner one scrolls first, then the
   message; in a composition window the body scrolls.
8. Start a text selection drag and slide two fingers without releasing;
   do the same while dragging the scroll bar elevator. Neither drag ends.
9. After scrolling, click once: no double-click selection. Buttons and
   insets behave as before.
10. A window whose document is shorter than the window: nothing moves.
11. If `build/bin/prefed` shows a slider, the wheel over it changes
    nothing.

## 0. Gate 2

### Rebuild command (from the tree root)

```
(cd src; make Clean; make World) >& dependInstall.log
```

A full clean build is required: `view` gains a method, and the generated
headers now in some source directories are ahead of `build/include`.

### wdc's Gate 1 answers, as applied

1. `Wheel` added to `help`, `sendmessage`, `lsetview` (leaf child in
   `app`).
2. `ssliderv__Wheel` returns TRUE and changes nothing.
3. The down/right probe grows and stops at the view's height, returning
   FALSE.
4. `panner`, `oscroll` unchanged.
5. **Not fixed, to check by hand:** `lsetscrollcontent__Hit`
   (`atkams/messages/lib/lsetscrlc.c`) passes coordinates to `inner`
   unconverted although `inner` is shifted left by `panx`. Test: scroll a
   wide HTML table sideways, then click a link in it; by my reading the
   click lands `panx` pixels off.

### The step (replaces the 30-pixel step and `WheelScrollPixels`)

All in `scroll.c` (`WheelTo`, `WheelForward`, `scroll__Wheel`), through
the scroll interface; `textv.c`'s scrolling code is unchanged.

- Down/right: `what_is_at(m)` for m = 12, 13, 14, ... below the view
  height; the first answer past `seen.beg` is set at offset 0, the view
  redrawn, and `seen.beg` checked. The 1-pixel growth gives exactly the
  next line over text and one 12-pixel grid step inside a tall inset.
  Views that scroll by pixels move 12.
- Up/left: `set_frame(side, seen.beg, 12)`. With a non-zero numerator
  `setframe` ignores the decoded offset and takes `MoveBack`'s
  `pixelsComingOffTop`: 12 less within the top line, otherwise into the
  previous line, where offsets under 24 become 0.

Two things found while doing this, both from reading `textv.c`, neither
tried:

- **A forward position can decode backwards.** `position()` rounds the
  offset to the nearest 12 pixels, `DecodeWeight` treats only offsets up
  to `height/12` as real. Within the last few pixels of a recorded tall
  line (height mod 12 of 7 or more) the rounded value is one past that,
  and decodes to offset 0, the top of the line. A plain probe would loop
  from the bottom of such an inset to its top. `WheelForward` notices
  `seen.beg` going backwards and uses the position 12 pixels further on;
  if that fails too it restores the old position and returns FALSE. A
  left click on the scroll bar uses the same calls and so can presumably
  show the same jump; not changed.
- **A tall first line of plain text** partly off the top still reports
  `seen.beg == total.beg` (only inset lines carry an offset). An up step
  there sets `total.beg` at the top, then returns FALSE.

Step-up does not always mirror step-down exactly: crossing upward into a
tall line lands 12 pixels above its bottom, which can be a few pixels from
where the last down step was. Tall lines of plain text (36 pixels or
more, e.g. a large heading) are stepped over whole going down but can be
entered partway going up.

### Files changed (28, all under `src/`)

| file | change |
|---|---|
| `atk/basics/common/view.ch`, `view.c` | enums, `Wheel` method, `view__Wheel` |
| `atk/basics/common/im.ch` | typed `g_enQuser*` pointers |
| `atk/basics/common/im.c` | wheel branch in `im__HandleMouse` |
| `atk/basics/x/xim.c` | `IsWheelButton`; press, release, drop loop; casts; Meta cast dropped |
| `atk/basics/wm/wim.c` | casts only (**not compiled**: `WM_ENV` only) |
| `atk/supportviews/scroll.ch`, `scroll.c` | the scroller |
| `atk/supportviews/lpair.ch`, `lpair.c`, `matte.ch`, `matte.c` | forwarding |
| `atk/frame/frame.ch`, `frame.c` | forwarding |
| `atk/text/textv.ch`, `textv.c` | `textview__Wheel` (new function only) |
| `atk/adew/celv.ch`, `celv.c`, `lsetv.ch`, `lsetv.c` | forwarding |
| `atk/help/src/help.ch`, `helpaux.c` | forwarding |
| `atk/prefed/ssliderv.ch`, `ssliderv.c` | swallow the step |
| `atkams/messages/lib/lsetscrlc.ch`, `lsetscrlc.c`, `sendmsg.ch`, `sendmsg.c` | forwarding |

Also `revival/doc/scroll-wheel-design.md` (step rule, added overrides,
capped probe). It is unmanaged in fossil, as is this report, so neither is
in the diff; both need `fossil add` at commit time.

Session diff: `/Users/wdc/src/AUIS/trunk/scroll-wheel-session.diff`.

### Compile and class-check results

- `class -s -pe` on all 13 changed `.ch` files: status 0, first in a
  scratch directory, then in place through `make x.eh` for the compiles.
- `make` of `view.o im.o xim.o scroll.o lpair.o matte.o frame.o textv.o
  celv.o lsetv.o lsetscrlc.o sendmsg.o helpaux.o ssliderv.o`: all status
  0, each exporting its `__Wheel` symbol. Nothing installed. To see the
  new headers without installing, `COMPILERFLAGS` and `CLASSINCLUDES`
  were overridden on the command line to put the scratch directory first.
- Warnings: none point at added code. `-Wswitch` on `view_MouseAction` in
  `im.c:501`, `scroll.c:1562`, `matte.c:280`, `celv.c:1705` are switches
  that already omitted values; the count in the message grows by 4.
- `make World` may show warnings in files outside this set that switch on
  the enum; to be read at Gate 3.

All line facts below are from reading the code; nothing was run.

## 2. Where the code contradicts the design

1. **`help` and `sendmessage` would block the wheel.** Both are plain
   `view` subclasses that wrap an `lpair` and forward `Hit` to it
   (`helpaux.c:593`, `sendmsg.c:463`). Neither is on the design's list.
   Without overrides the `help` window (which the design's test list
   names) and the mail composition window never see a wheel step.
   Plan: add `help__Wheel` and `sendmessage__Wheel`.
2. **`lsetview` is not covered by `lpair__Wheel`.** Only a split node
   (`lsetview_IsSplit`) keeps children in `obj[]`. A leaf
   (`lsetview_HasView`) keeps its child in `self->app`, which lpair knows
   nothing about. HTML mail tables end in leaves, so nested tables would
   never scroll. Plan: add `lsetview__Wheel`.
3. **The scroll step as designed can stick.** `textview`'s `whatisat`
   answers with the *start of the line* containing pixel n. If the top
   line is taller than n (a heading, a large font, n tuned small),
   down-scrolling sets the same top position again, forever. Plan: grow
   the probe (n, 2n, ... below the view height) until the answer is past
   `seen.beg`.
4. **`panner` and `oscroll` are subclasses of `scroll`**, so they inherit
   `scroll__Wheel`, not `view__Wheel`. `oscroll` keeps its own `child`,
   `scrollee` and `location`; the inherited scroll fields stay empty, so
   it ignores the wheel (safe, no change needed). `panner` uses scroll's
   fields, so it will scroll by wheel. Plan: leave both as inherited.
5. **`ssliderv` is a `scroll` too**, and is its own scrollee: a wheel over
   a preference slider (`pvalslv`) would change the preference value
   rather than scroll the page. See question 2.
6. **`lsetscrollcontent__Hit` does not convert coordinates**, although the
   inner view is inserted shifted left by `panx`
   (`lsetscrlc.c`, `place_inner`). `Wheel` will convert, as the design
   says. By the same reading, clicks in a horizontally scrolled table
   reach the inner view `panx` pixels off; that is an existing bug, not
   part of this change, and I have not tried it.

## 3. Finding the child under the point

Conversion everywhere: `view_EnclosedXToLocalX(child, x)` and
`view_EnclosedYToLocalY(child, y)`.

| class | how Hit finds the child today | Wheel |
|---|---|---|
| lpair | `typex` picks x or y; `< objcvt[0]` is `obj[0]`, else `obj[1]`; may be NULL | same; FALSE if NULL or the divider is being dragged |
| matte | the one `child` | same; FALSE if NULL |
| frame | dialog rectangles `mesrec`/`bufferrec`, else `super_Hit` when `UsingDialog \|\| !IsAsking \|\| (!IsBlocking && outside AnswerBox)` | FALSE inside a dialog rectangle or when Hit would not call `super_Hit`; else `super_Wheel` |
| celview | `child`, after a Ness hitfunc | `child` only; no hitfunc, no arbiter actions; FALSE if no cel, invisible or no child |
| textview | `textview_Locate(self, x, y, &vptr)` | same; FALSE if `nLines <= 0` or `vptr == NULL` |
| lsetview | split: `super_Hit`; leaf: `self->app` | same two cases, else FALSE |
| lsetscrollcontent | `inner`, coordinates unconverted | `inner`, converted |
| help | `mainLpair` or `info->scroll`, same coordinates | same; FALSE while `showing` |
| sendmessage | `SendLpair`, same coordinates | same |

## 4. The "already at the end" test

After the child has declined, `scroll__Wheel` calls `calc_desired(self)`
and compares `desired.bar[type]`:

- down/right: FALSE if `seen.end >= total.end`;
- up/left: FALSE if `seen.beg <= total.beg`.

For `textview` (`getinfo`, `position` in `textv.c`) this holds despite the
encoding:

- At the top, `seen.beg` is `(0 << 14) + off + 0`; `off` is non-zero only
  when line 0 is a partly scrolled inset, which is correctly "not at the
  top". So `seen.beg == total.beg == 0` exactly at the top.
- At the bottom, when the last displayed line is wholly visible, `getinfo`
  takes `lastpos = tl`, `off = 0`, giving `(tl << 14) + weight(tl - 1)`.
  `total.end` is `(tl << 14) + weight(tl)`, and no weight is recorded at
  position `tl`, so they are equal. A partly visible last line gives a
  smaller value.
- An empty text is bumped by `scroll.c`'s `getinfo` to `seen == total`,
  so neither direction moves. A document shorter than the window is the
  same.

Still to be confirmed by hand. Other interfaces (`imagev`, `figview`,
`raster`, `captions`, `lsetscrollcontent`) report `seen` and `total` in
one unit each, so the same test applies; `spread`, `suite` and `preview`
I did not check.

Granularity: `textview` moves by whole lines over text. With n=30 and
roughly 17-pixel lines, a down step moves about one line (floor) and an up
step about two (`MoveBack` rounds up). Over insets both move by pixels
(down in units of 12). I propose to implement as designed and judge the
asymmetry at Gate 3.

## 5. Per-file changes

### atk/basics/common

- `view.ch`: add `enum view_WheelDirection {view_WheelUp, view_WheelDown,
  view_WheelLeft, view_WheelRight}`; add `view_WheelUpAction,
  view_WheelDownAction, view_WheelLeftAction, view_WheelRightAction` at
  the end of `enum view_MouseAction`, with the "never passed to Hit"
  comment; add `Wheel(enum view_WheelDirection dir, long x, long y)
  returns boolean;` at the end of `methods:` (after `SetPrintOption`).
- `view.c`: add `view__Wheel` returning FALSE.
- `im.ch`: forward-declare `struct im; struct proctable_Entry; struct
  basicobject;` and type the three pointers:
  `g_enQuserKey(struct im *, long)`, `g_enQuserMouse(struct im *, enum
  view_MouseAction, long, long, long)`, `g_enQuserMenu(struct im *,
  struct proctable_Entry *, struct basicobject *, long)`.
- `im.c`, `im__HandleMouse` (line 1228): first thing, before recording and
  `keystate_Reset`, if the action is a wheel action: `view_Wheel` on
  `topLevel` (if non-NULL), set `lastMouseDown = view_NoMouseEvent`, and
  return with the existing `destroycount`/`stillexists` check.
  `lastMouseDown` is needed because `ProcessInputQueue` sets `lastEvent =
  im_MouseEvent` afterwards, which could otherwise turn click, key, wheel,
  click into a double click. `userMouse` needs no change (its logging
  switch skips them).

### atk/basics/x, wm

- `xim.c`, `ButtonPress` (line 3144): after `lastEventTime`, before the
  menu-bar test: buttons 4-7 queue the matching wheel action at the
  origin-adjusted position, unless `popup_active` (as `xim__Hit` swallows
  hits then), with `im_AllUp`; `continue`. A step over the menu bar is
  queued like any other, per the design.
- `xim.c`, `ButtonRelease` (3314): buttons 4-7 `continue`, same place.
- `xim.c`, drag-and-drop loop (5666): end only on a release of a button
  other than 4-7.
- `xim.c`: `(struct im *)` casts on all `enQuser*` calls (2161, 2914,
  2920, 2965, 2968, 3139, 3141, 3226, 3296, 3300, 5475); drop the `(long)`
  on `IM_METAESC` and its comment.
- `wm/wim.c`: the same casts (244, 313, 316). Built only under `WM_ENV`,
  so not compiled here.

### atk/supportviews

- `scroll.ch`: override `Wheel`.
- `scroll.c`: `scroll__Wheel`:
  1. `mousestate != scroll_NOTHING`: return TRUE.
  2. Child present and point in `childrect`: if `view_Wheel(child, ...)`,
     return TRUE.
  3. Side: vertical needs `scroll_LEFT` or `scroll_RIGHT` in
     `desired.location`, horizontal `scroll_TOP` or `scroll_BOTTOM`;
     else FALSE. FALSE if no `scrollee`.
  4. `calc_desired`, end test (section 4).
  5. `get_interface`; FALSE unless `SetFrame` and `WhatIsAt` exist.
  6. n = `WheelScrollPixels` (default 30), kept below
     `CHILDBARHEIGHT(self, side)`; read once into a static, so the struct
     gains no field.
  7. Forward: probe `what_is_at(m)` for m = n, 2n, ... until past
     `seen.beg`, then `set_frame(side, p, 0)`. Backward:
     `set_frame(side, seen.beg, n)`.
  8. `im_ForceUpdate()`; return TRUE.
- `lpair.ch`, `lpair.c`: `lpair__Wheel` (section 3).
- `matte.ch`, `matte.c`: `matte__Wheel`.

### Other containers

- `atk/frame/frame.ch`, `frame.c`: `frame__Wheel`.
- `atk/text/textv.ch`, `textv.c`: `textview__Wheel`.
- `atk/adew/celv.ch`, `celv.c`: `celview__Wheel`.
- `atk/adew/lsetv.ch`, `lsetv.c`: `lsetview__Wheel`.
- `atkams/messages/lib/lsetscrlc.ch`, `lsetscrlc.c`:
  `lsetscrollcontent__Wheel`.
- `atk/help/src/help.ch`, `helpaux.c`: `help__Wheel`.
- `atkams/messages/lib/sendmsg.ch`, `sendmsg.c`: `sendmessage__Wheel`.
- `lsetscrollview` inherits `scroll__Wheel`; its bar is `scroll_TOP` only,
  so vertical steps pass outward. No change.

### Enum consumers and warnings

No `switch` on `view_MouseAction` in the files to be changed needs a new
case. `im.c:501` (logging) already omits the movement values. Warnings
elsewhere in the tree will be read from the build log at Gate 3.

## 6. Containers left alone

Views that forward `Hit` but will not forward the wheel, so a scroll view
inside them will not scroll: `spread`, `palette`, `helptextview`,
`captions` (panel), `papers`, `figview`, `pagev`, `switview`, `boxview`,
`layoutview`, `suite`/`aptv` family (`bushv`, `orgv`, `chartv`),
`dialogv`, `cmapv`, `lookzview`, and the contrib wrappers (`eos`,
`eframe`, `pickup`, `turnin`, `printopts`, `chompview`, `iconview`,
`clogview`, `ltv`, `schedv`), plus `rdemo`'s own `sendmessage`. Each can
be added later in a few lines.

## 7. Note for Gate 2 verification

`class` resolves a superclass from the *installed* `.ch` in
`build/include`, which has no `Wheel`. To check without installing, I will
stage copies of the changed `.ch` files and their generated `.ih` in the
scratchpad and put that directory first in `CLASSINCLUDES` on the `make
foo.o` command line. Nothing goes into `build/`.

## 8. Questions for wdc

1. Approve `Wheel` overrides for `help`, `sendmessage` and `lsetview`, in
   addition to the design's list?
2. Should `ssliderv` get a `Wheel` that returns FALSE, so the wheel never
   changes a slider value? I recommend yes (one method in
   `prefed/ssliderv.ch` and `.c`).
3. Approve the growing probe for down/right steps (item 3 of section 2)?
