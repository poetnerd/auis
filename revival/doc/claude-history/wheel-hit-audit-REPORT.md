# Scroll-wheel Hit audit

## 1. Status

Stopped at Gate 1. Read-only audit: no tracked file edited, nothing built
or run, so there is no `session.diff`. This report is left unmanaged
(not `fossil add`ed).

When the audit started, the ThumbScroll-default change to `scroll.c` and
`oscroll.c` was uncommitted; it was committed (d89bab48a7) during the
audit. Line numbers include it.

Method: a script brace-matched every `<class>__Hit` definition under
`src` (122 definitions in 120 files, contrib, ams, rdemo and examples
included; every `.ch` that overrides Hit has one). All bodies were read,
plus the helpers they hand the action to where that mattered (scroll,
panner, spread, suite, DoHit, Touch, chart, figure tools, zip, ness,
callbacks). Classification is from reading only; nothing was traced live.

## 2. Counts (primary category, most severe first)

| category | meaning | count |
|---|---|---|
| 1 | treated as release, click or other activation | 31 |
| 2 | treated as movement | 2 |
| 3 | remembered | 2 |
| 4 | passes to a child | 48 |
| 5 | ignores safely | 39 |

15 of the category 1 entries are the near-identical example programs
(`atk/examples`). No `Hit` method does arithmetic on the action. The one
array index is `MouseEvent[(long)action]` in `rastvaux.c:725` (a DEBUG
print; the table at 710 has no entry for the new values).

## 3. Findings that change the design

1. **`im__HandleMouse` must special-case the wheel** (section B). Without
   that, wheel steps go alternately to the view under the pointer and to
   the view returned by the previous step.
2. **`textview__Hit` does not forward to embedded insets** except on
   Down. It needs a wheel forward (`vptr != NULL`), or nested scroll views
   in text (message tables, `lsetscrollview`) never see the wheel. That
   forward also exposes every embedded inset to wheel actions, so the
   category 1 guards are needed in the same change.
3. **Other places that block nesting:** `spread` forwards only to the
   anchor cell; `palette`, `helptextview`, `captions`, `papers`,
   `figview`, and `oscroll` do not forward.
4. **Subclasses of scroll:** `panner` and `oscroll` override Hit and do
   not inherit a hook. `lsetscrollview` inherits it and has only a
   horizontal bar, so a vertical wheel must not be counted as consumed
   there.
5. **Return value matters.** `pintv`, `help`, `flexview`, `lsetview`
   compare the returned view and act. The scroll hook should always
   return the scroll view itself, never the child's result.
6. **Redraw between steps.** textview's `whatisat`/`setframe` read the
   rendered line table, so several queued steps without a redraw would
   compute from stale lines. Use `im_ForceUpdate()` per step (as bar
   repeat does), or coalesce steps into one move.
7. **xim.c** (beyond the planned ButtonPress/Release filter): filter
   before the menubar test (a wheel over the menubar would call
   `mb_Activate`); the drag-and-drop loop (`xim.c` ~5666) ends the drag on
   any ButtonRelease, including a wheel step. `menubar.c` closes an open
   menu on a non-hold-button release (harmless); `cmactiv.c` ignores other
   buttons.
8. **Compiler warnings.** The many `switch (action)` statements without
   `default` will draw clang `-Wswitch` "not handled" warnings once the
   enum grows, if warnings are on for those files. Not checked by build.
9. **Suggested predicate** in `view.ch`, used by every guard below:
   `#define view_IsWheel(a) ((a) >= view_UpScroll)` (they are after the
   file-drop values).

## 4. Risky methods (categories 1-3). Guards are described, NOT applied.

"wheel" means `view_IsWheel(action)`.

| cat | file | class | lines | note | smallest guard |
|---|---|---|---|---|---|
| 1 | src/atk/adew/celv.c | celview | 1669-1692 | Forwards (cat 4), but first calls hitfunc: a Ness mouse script runs once per wheel step, and consumes it. Also consumes the one-shot copy/cel-mode click | if wheel: skip hitfunc and the arbiter block, just view_Hit the child |
| 1 | src/atk/adew/lsetv.c | lsetview | 485-515 | In Delete Mode any action destroys the view under the pointer; otherwise cancels Delete Mode | if wheel: forward (IsSplit/HasView) and skip the DeleteMode tests |
| 1 | src/atk/apt/suite/suiteev.c | suiteev | 1362-1388 | Sets CurrentItem, CVIF (any non-Up) and LastHit (cat 3), and calls client handlers; chartp Palette_Titles_Handler ignores the action and retitles the chart, marking it modified | if wheel return self at entry (an item view object that scrolls would then need forwarding instead) |
| 1 | src/atk/apt/tree/treev.c | treev | 1074-1113 | With no node handler, any action selects the node and exposes its children. Handlers get it too (bush TreeHitHandler highlights first; orgv Tree_Hit is safe) | if wheel, return before Which_Node_Hit, after ScrollView/super_Hit |
| 1 | src/atk/console/lib/conclass.c | consoleClass | 180-209 | Off the log views, `default:` reports "Unrecognized mouse std" as an internal error and returns NULL | add a wheel case that returns NULL or self |
| 1 | src/atk/examples/ex10/hellov.c | helloworldview | default: arm of first switch | Example code: `default:` clears HaveDownTransition, ending a drag in progress; also redraws/notifies | if wheel return self at entry |
| 1 | src/atk/examples/ex11/hellov.c | helloworldview | default: arm of first switch | Example code: `default:` clears HaveDownTransition, ending a drag in progress; also redraws/notifies | if wheel return self at entry |
| 1 | src/atk/examples/ex12/hellov.c | helloworldview | default: arm of first switch | Example code: `default:` clears HaveDownTransition, ending a drag in progress; also redraws/notifies | if wheel return self at entry |
| 1 | src/atk/examples/ex13/hellov.c | helloworldview | default: arm of first switch | Example code: `default:` clears HaveDownTransition, ending a drag in progress; also redraws/notifies | if wheel return self at entry |
| 1 | src/atk/examples/ex16/hellov.c | helloworldview | default: arm of first switch | Example code: `default:` clears HaveDownTransition, ending a drag in progress; also redraws/notifies | if wheel return self at entry |
| 1 | src/atk/examples/ex17/hellov.c | helloworldview | default: arm of first switch | Example code: `default:` clears HaveDownTransition, ending a drag in progress; also redraws/notifies | if wheel return self at entry |
| 1 | src/atk/examples/ex18/hellov.c | helloworldview | default: arm of first switch | Example code: `default:` clears HaveDownTransition, ending a drag in progress; also redraws/notifies | if wheel return self at entry |
| 1 | src/atk/examples/ex19/hellov.c | helloworldview | default: arm of first switch | Example code: `default:` clears HaveDownTransition, ending a drag in progress; also redraws/notifies | if wheel return self at entry |
| 1 | src/atk/examples/ex3/hellov.c | helloworldview | default: arm of first switch | Example code: `default:` clears HaveDownTransition, ending a drag in progress; also redraws/notifies | if wheel return self at entry |
| 1 | src/atk/examples/ex4/hellov.c | helloworldview | default: arm of first switch | Example code: `default:` clears HaveDownTransition, ending a drag in progress; also redraws/notifies | if wheel return self at entry |
| 1 | src/atk/examples/ex5/hellov.c | helloworldview | default: arm of first switch | Example code: `default:` clears HaveDownTransition, ending a drag in progress; also redraws/notifies | if wheel return self at entry |
| 1 | src/atk/examples/ex6/hellov.c | helloworldview | default: arm of first switch | Example code: `default:` clears HaveDownTransition, ending a drag in progress; also redraws/notifies | if wheel return self at entry |
| 1 | src/atk/examples/ex7/hellov.c | helloworldview | default: arm of first switch | Example code: `default:` clears HaveDownTransition, ending a drag in progress; also redraws/notifies | if wheel return self at entry |
| 1 | src/atk/examples/ex8/hellov.c | helloworldview | default: arm of first switch | Example code: `default:` clears HaveDownTransition, ending a drag in progress; also redraws/notifies | if wheel return self at entry |
| 1 | src/atk/examples/ex9/hellov.c | helloworldview | default: arm of first switch | Example code: `default:` clears HaveDownTransition, ending a drag in progress; also redraws/notifies | if wheel return self at entry |
| 1 | src/atk/figure/figv.c | figview | 1634-1723 | Passes any action to the current tool proc. While an object is being built, figorect/figotext Build `default:` returns figobj_Failed, which DELETES the half-built object. Tool_CreateProc also clears selectonup (cat 3) | if wheel return self after the OnScreen test (line 1593); forward to an embedded inset first if nested scrolling there is wanted |
| 1 | src/atk/frame/frame.c | frame | 991-1043 | In dialog-question mode, anything not Down/Movement ANSWERS the question (ConsiderReturning) if the pointer is over the default button or the answer box | In that branch (after line 990): `if wheel return (struct view *)self;`. The super_Hit branch above is fine |
| 1 | src/atk/help/src/helpaux.c | help | 597-617 | If the returned view is the text view, re-reads the stored hyperTopic from the last click and follows the link again (also cat 3) | if wheel, return before the `ret == self->info->view` block |
| 1 | src/atk/prefed/pintv.c | pintv | 1261-1281 | Treats the returned view as "what was clicked": if a wheel returns the categories or preferences textview, selects that line | if wheel, return before the result tests (return result). Safe if the scroll hook returns the scroll view, not the child |
| 1 | src/atk/raster/cmd/rastvaux.c | rasterview | 741-752, 787-794, 837-944 | Un-shrinks a shrunken raster as a click; touch-up takes it as an Up (notifies) and moves TouchUpX/Y; pan and box-select take it as movement (cat 2); a tool proc gets it (switches, safe) | if wheel return self right after the `ras == NULL` test (line 727) |
| 1 | src/atk/supportviews/oscroll.c | motif_scroll | 2126-2317 | Same; also redraws the endzones | As normal_scroll |
| 1 | src/atk/supportviews/oscroll.c | normal_scroll | 1826-1999 | Not Down, not Movement: falls into release code (cancels repeat, moves the view if a button is held). Idle: no visible effect | Wheel test at the top: handle it (section C) or return self. A Down-only child pass means the child never sees it today |
| 1 | src/atk/supportviews/scroll.c | scroll | 1818-1854; 1727-1742; 1807-1814 | While thumbing, HandleThumbing takes anything that is not Movement as the release (set_frame, cursor reset). In MAYBETHUMBING a non-Down action past SMALLDIST starts a drag (cat 2). HandleEndZone passes it to endzone() | The section C hook, placed above switch(self->mousestate), covers all of these |
| 1 | src/atk/textobjects/chlistv.c | chlistview | 90-99 | Highlights and calls the item proc with any action. The in-tree procs (bdffont, wpedit) act only on Up | if wheel, return before HighlightItem/proc, after super_Hit |
| 1 | src/atk/textobjects/panel.c | panel | 432-435 | Every action selects the item (SelectAtPos) and drops focus | if wheel: super_Hit only (or return self) before SelectAtPos |
| 1 | src/contrib/atkbook/flex/flexview.c | flexview | 194-208 | If the hit returns self, records display params and notifies observers (marks change) | if wheel, return before the SetDisplayParams block |
| 2 | src/atk/supportviews/lprrulv.c | lprrulerview | 545-649 | While an icon is being dragged, any non-Up moves it (relx also read unset unless Down) | if wheel return self after the CheckWindow test |
| 2 | src/atk/supportviews/panner.c | panner | 594-600, 518-549 | While thumbing, HandleThumbing ignores the action and pans to x,y. Idle: inside the panner rect does nothing; outside goes to the child. It overrides scroll__Hit, so it does not inherit the hook | if wheel: do what scroll does (call super_Hit) before switch(mousestate) |
| 3 | src/contrib/mit/util/headrtv.c | headrtv | 477-495 | Below the top line: forwards, takes input focus and records my_focus | if wheel: lpair_Hit only |
| 3 | src/contrib/zip/lib/zipv.c | zipview | 614-666; zipve03.c 303-330 | Stores MouseAction for the call (reset to NoMouseEvent). With a multi-click build pending, Handle_Edit_Selection records LastPoint from the wheel position (shape Build switches ignore the action) | if wheel return NULL/self at entry (or only forward to an inset figure) |

## 5. Categories 4 and 5

| cat | file | class | lines | note |
|---|---|---|---|---|
| 4 | src/atk/adew/pagev.c | pagev | 264-272 | to the current page |
| 4 | src/atk/apt/apt/aptv.c | aptv | 601-650 | only to the help text; elsewhere ignored |
| 4 | src/atk/apt/suite/suite.c | suite | 834-856 | forwards by position; title handlers (if set) get any action |
| 4 | src/atk/basics/common/im.c | im | 1223-1226 | to topLevel |
| 4 | src/atk/basics/x/xim.c | xim | 2974-2980 | to topLevel; swallows while a popup is active |
| 4 | src/atk/bush/bushv.c | bushv | 1026-1030 | to lpair |
| 4 | src/atk/chart/chartobj.c | chartobj | 510-519 | super, then HitChart (acts only on known actions; redraws status text while dragging) |
| 4 | src/atk/chart/chartv.c | chartv | 491-510 | super, then forwards by position |
| 4 | src/atk/image/cmapv.c | colormapv | 256-259 | to lpair |
| 4 | src/atk/image/sliderv.c | sliderv | 108-119 | to its scroll view |
| 4 | src/atk/layout/boxview.c | boxview | 284-295 | to its child |
| 4 | src/atk/layout/fillerv.c | fillerview | 235-278 | super_Hit when filled; empty filler ignores it but takes focus |
| 4 | src/atk/layout/layoutv.c | layoutview | 640-824 | forwards by position only in exec/initializing mode; initializing also changes the selection |
| 4 | src/atk/lookz/lookzv.c | lookzview | 1590-1608 | to lpair or shrink icon |
| 4 | src/atk/ness/objects/nessv.c | nessview | 1433-1518 | super textview |
| 4 | src/atk/org/orgv.c | orgv | 543-572 | forwards by position |
| 4 | src/atk/prefed/pvalbv.c | pvalbv | 66-85 | super; own logic only on LeftDown/Up |
| 4 | src/atk/prefed/pvaltvc.c | pvaltvc | 189-199 | super; selects only on LeftUp |
| 4 | src/atk/prefed/wrapv.c | wrapv | 103-107 | to intv or super |
| 4 | src/atk/supportviews/lpair.c | lpair | 225-309 | forwards by position; returns NULL if that side is empty; swallows while the divider is being dragged |
| 4 | src/atk/supportviews/matte.c | matte | 269-308 | forwards by position (unless resizing) |
| 4 | src/atk/supportviews/oscroll.c | oscroll | 2320-2329 | dispatcher to normal_scroll / motif_scroll above |
| 4 | src/atk/table/spread.c | spread | 368-373 | NOT by position: only to the inset in the current anchor cell (hit.c 129-138); otherwise ignored |
| 4 | src/atk/text/textrefv.c | textrefv | 90-124 | super |
| 4 | src/atk/text/texttagv.c | texttagv | 54-57 | super |
| 4 | src/atk/typescript/tscript.c | typescript | 1888-1916 | super textview; acts only on file drop |
| 4 | src/atk/utils/dialogv.c | dialogv | 256-276 | forwards by position (rider, sidekick, else buttons) |
| 4 | src/atk/utils/strinput.c | strinput | 158-161 | to its textview |
| 4 | src/atk/value/entrintv.c | enterintV | 116-122 | to its textview; also steals input focus |
| 4 | src/atk/value/entrstrv.c | enterstrV | 140-146 | to its textview; also steals input focus |
| 4 | src/atkams/messages/lib/htmllinkv.c | htmllinkview | 13-19 | super textview; link handler ignores it |
| 4 | src/atkams/messages/lib/lsetscrlc.c | lsetscrollcontent | 250-254 | to inner |
| 4 | src/atkams/messages/lib/sendmsg.c | sendmessage | 461-464 | to lpair |
| 4 | src/atkams/messages/lib/text822v.c | t822view | 257-263 | super textview; link handler ignores it |
| 4 | src/contrib/atkbook/console/clogview.c | clogview | 56-62 | to its scroll view |
| 4 | src/contrib/atkbook/switcher/switview.c | switview | 222-235 | to the current page |
| 4 | src/contrib/champ/chompv.c | chompview | 129-135 | to lpair |
| 4 | src/contrib/mit/annot/iconview.c | iconview | 394-434 | forwards by position when open |
| 4 | src/contrib/mit/neos/eframe.c | eframe | 227-236 | to frame |
| 4 | src/contrib/mit/neos/eosaux.c | eos | 254-263 | to lpair |
| 4 | src/contrib/mit/neos/papersaux.c | papers | 370-447 | to lpair outside the list; over the list it SWALLOWS the action (its scroll view never sees it) |
| 4 | src/contrib/mit/neos/pickup.c | pickup | 429-435 | to lpair |
| 4 | src/contrib/mit/neos/turninaux.c | turnin | 244-265 | to lpair, then may take focus |
| 4 | src/contrib/mit/util/popts.c | printopts | 546-551 | to lpair, then takes focus |
| 4 | src/contrib/srctext/html/htmlview.c | htmlview | 188-208 | super textview |
| 4 | src/contrib/zip/utility/ltv.c | ltv | 519-603 | buttons to suite (with focus); chart area ignores it |
| 4 | src/contrib/zip/utility/schedv.c | schedv | 289-348 | buttons to suite; chart area ignores it |
| 4 | src/rdemo/messages/sendmsg.c | sendmessage | 473-479 | to lpair |
| 5 | src/atk/adew/wincelv.c | wincelview | 47-54 | LeftUp only |
| 5 | src/atk/basics/common/view.c | view | 275-278 | base method, returns self |
| 5 | src/atk/createinset/null/nullv.c | nullview | 568-621 | known actions only |
| 5 | src/atk/eq/eqv.c | eqview | 237-266 | selection unchanged; takes focus |
| 5 | src/atk/examples/ex2/hellov.c | helloworldview | 92-111 | known actions only |
| 5 | src/atk/fad/fadv.c | fadview | 959-1089 | switch default; takes focus (and clears a pending point) if unfocused |
| 5 | src/atk/figure/fontsamp.c | fontsample | 99-102 | returns NULL |
| 5 | src/atk/frame/helptxtv.c | helptextview | 50-55 | returns NULL for anything but Left Down/Up, no forwarding |
| 5 | src/atk/hyplink/pshbttnv.c | pushbuttonview | 776-829 | switch without default |
| 5 | src/atk/image/imagev.c | imagev | 687-760 | switch ignores; takes focus |
| 5 | src/atk/lookz/tabrulv.c | tabrulerview | 420-589 | known actions only |
| 5 | src/atk/prefed/phelpv.c | phelpv | 114-124 | super, then Up only |
| 5 | src/atk/preview/preview.c | preview | 899-910 | only takes focus |
| 5 | src/atk/srctext/compressv.c | compressv | 96-112 | Up only |
| 5 | src/atk/supportviews/labelv.c | labelview | 205-213 | passes to hitproc; only user (HitShrink) ignores non-Down |
| 5 | src/atk/supportviews/palette.c | palette | 332-421 | default returns self; does not forward to child |
| 5 | src/atk/supportviews/sbuttonv.c | sbuttonv | 1133-1198 | switch without default; outside a button it un-highlights. Touch overrides (sbttnav, prefsbv, mailobjv, nbutterv) are safe |
| 5 | src/atk/supportviews/strtblv.c | strtblview | 304-338 | Down only |
| 5 | src/atk/text/bpv.c | bpv | 230-235 | only takes focus |
| 5 | src/atk/text/fnotev.c | fnotev | 150-184 | Up only |
| 5 | src/atk/text/textv.c | textview | 1451-1545 | no effect but WantUpdate; does NOT forward to embedded insets (only Down does) |
| 5 | src/atk/textobjects/diredv.c | diredview | 589-627 | switch default, no-op |
| 5 | src/atk/value/buttonv.c | buttonV | 537-601 | sendEvent is left unset (existing bug) but DoHit ignores unknown actions |
| 5 | src/atk/value/valuev.c | valueview | 465-540 | takes focus; calls DoHit with any action, and every DoHit override ignores unknown ones |
| 5 | src/atkams/messages/lib/captions.c | captions | 160-205 | known actions only; swallows |
| 5 | src/atkams/messages/lib/folders.c | folders | 195-201 | Up only |
| 5 | src/contrib/atkbook/buttons/buttview.c | buttview | 117-131 | hit function; in-tree users act on Down only |
| 5 | src/contrib/atkbook/console/conview.c | conview | 75-90 | Down only |
| 5 | src/contrib/atkbook/doodle/doodview.c | doodview | 40-91 | switch without default |
| 5 | src/contrib/atkbook/hggh/butt.c | butt | 54-64 | hit function; in-tree users act on Down only |
| 5 | src/contrib/calc/calcv.c | calcv | 394-420 | switch without default |
| 5 | src/contrib/champ/butterv.c | butterview | 86-97 | hit function; ButtHit acts on Up only |
| 5 | src/contrib/champ/monthv.c | monthview | 278-334 | Down only |
| 5 | src/contrib/demos/circlepi/circpiv.c | circlepiview | 249-265 | switch default, no-op |
| 5 | src/contrib/gestures/gtext/gtextv.c | gtextv | 194-328 | if/else on known actions |
| 5 | src/contrib/mit/annot/dpstextv.c | dpstextview | 227-231 | only takes focus |
| 5 | src/contrib/mit/neos/newbttnv.c | newbuttonview | 405-461 | switch without default |
| 5 | src/contrib/time/clockv.c | clockview | 569-576 | only takes focus |
| 5 | src/contrib/time/timeodayv.c | timeodayview | 185-192 | only takes focus |

## B. Dispatch above the views (`atk/basics/common/im.c`)

Path: `xim.c` calls `enQuserMouse` -> `userMouse` (498; queues the action;
its logging switch has no default, so a wheel is not logged) ->
`ProcessInputQueue` (2069) -> `im__HandleMouse` (1228-1286) ->
`im_Hit` -> `view_Hit(topLevel)`, or `view_Hit(mouseFocus)`.

`im__HandleMouse` routes as follows (1242-1276):

- if (no button was down and one now is) OR `mouseFocus == NULL`: hit the
  top view **by position**, and store the returned view in `mouseFocus`;
- else: send to `mouseFocus`, coordinates converted to its drawable; if the
  new button state is AllUp, clear `mouseFocus`.

So a new action is **not** routed by position reliably:

- With a button held, it goes to the drag's focus view.
- With no button held (`newButtonState = im_AllUp`), the first step goes by
  position and leaves the returned view in `mouseFocus`; the second goes to
  that view and clears it; and so on, alternating.

Needed: a wheel branch in `im__HandleMouse` that calls
`im_Hit(self, action, x, y, 1)` and leaves `mouseFocus`, `buttonState`,
`clickCount`, `lastX/Y` untouched. It should set
`lastMouseDown = view_NoMouseEvent`, or click, wheel, click at one spot
counts as a double click. The rest of the function also runs:
`keystate_Reset` (drops a half-typed key sequence, as a click does),
`SetArgProvided(FALSE)`, `lastCommand = 0` (breaks kill chaining).
Keyboard-macro recording would record wheel steps; replaying them is
harmless. `im__UnlinkNotification` needs no change.

Containers asked about:

| view | how it passes hits down |
|---|---|
| frame | by position via `super_Hit` (lpair) and the dialog rectangles, except in dialog-question mode (see category 1) |
| matte | by position to its one child unless resizing; all actions |
| lpair | by position; all actions; keeps them while the divider is dragged |
| scroll | idle: passes ONLY Down and file drop to the child (1835-1838); everything else returns self. So it needs the hook |
| lsetscrollview (`atkams/messages/lib/lsetscrlv.c`) | no Hit of its own, inherits scroll; its child `lsetscrollcontent` forwards everything to `inner` |

## C. Proposed hook in `scroll.c`

At the top of `scroll__Hit` (1818), above `switch(self->mousestate)`,
returning early so `mousestate`, `lastaction` and `side` are untouched:

```c
static boolean wheelTaken;	/* set by the innermost scroll view that moved */

    if (action == view_UpScroll || action == view_DownScroll) {
	wheelTaken = FALSE;
	if (self->child && PTINRECT(&self->childrect, x, y))
	    view_Hit(self->child, action,
		view_EnclosedXToLocalX(self->child, x),
		view_EnclosedYToLocalY(self->child, y), num_clicks);
	if (!wheelTaken && self->mousestate == scroll_NOTHING)
	    wheelTaken = WheelScroll(self, action);
	return (struct view *)self;
    }
```

Each scroll view clears the flag before calling its child, so a stale
value cannot leak between events; a deeper view that moves sets it, and
every outer one then sees it. The return value cannot carry this: the base
`view__Hit` and most leaves return self.

`WheelScroll` uses the calls a bar click already uses (DoRepeatScroll,
1493-1496):

- choose a side: `scroll__LEFT` or `scroll__RIGHT` set in
  `self->desired.location`; none means return FALSE (horizontal-only views);
- `calc_desired(self)` for a fresh `desired.bar[scroll_VERT]` (`getinfo`);
  return FALSE if `seen` already reaches the relevant end of `total`, so the
  wheel chains outward;
- `get_interface` and require non-NULL `SetFrame` and `WhatIsAt`
  (`what_is_at` returns 0 without one, which would jump to the top);
- down by n pixels: `set_frame(self, side, what_is_at(self, side, n), 0)`;
- up by n pixels: `set_frame(self, side, bar->seen.beg, n)`;
- `im_ForceUpdate()`; return TRUE.

The interface is pixel-based (a position placed at a pixel offset of
`CHILDBARHEIGHT`), with no notion of lines: "a few lines" means a fixed n,
for example 40-60 pixels, clamped below the view height. Not verified:
that textview's `seen.beg`/`seen.end` compare exactly with `total` at the
two ends (positions are encoded), and how `whatisat` behaves in the other
interfaces for small offsets (imagev, spread, suiteev, figv, rastvaux,
zipv, captions, preview, ssliderv, sliderv).

Horizontal, if wanted: same with `scroll__TOP`/`BOTTOM` and
`scroll_HORIZ`.

Ignoring the wheel while `mousestate != scroll_NOTHING` avoids touching a
bar drag. A wheel during a text selection drag would scroll the view, and
the next Movement would extend the selection, which seems useful.

## D. Other places that switch on or store `view_MouseAction`

| place | effect of a wheel action |
|---|---|
| `im.c` userMouse logging switch (501) | not logged |
| `im.c` im__HandleMouse | section B |
| `xim.c` ButtonTimerFire, SendButtonUp, HandleDropin | never see it |
| `wm/wim.c` mouseTable | the other window system; produces only old values |
| `textview/typescript/cltextview/helptextview/hlptextview/contentv/tmview __GetClickPosition` | reached only from Down/Movement/Up |
| `scrollfns` EndZone implementations, `scroll.c` endzone() | reached only through the Hit paths above; covered by the hook |
| `sbutton` Touch overrides | safe |
| `ness/objects/nessm.c` mousehits() (62) | returns "ERROR" for a wheel |
| `ness/objects/nevent.c` MouseProcStub (666) and `mouseaction` | script runs and sees the new number; see celview |
| `rastvaux.c` MouseEvent[] (710) | DEBUG string index out of range |
| `zip` View->mouse_action readers | only compare with LeftMovement |
| `keyrec.ch` action field | stores it; no switch |
| `scroll.ch` lastaction | untouched if the hook returns early |
| `overhead/cmenu`, `menubar.c` | raw X events; finding 7 |

## 6. Open questions for wdc

1. Keep the "new action values through Hit" design (35 risky entries,
   15 of them example programs), or deliver the wheel through a new view
   method (default: ignore)? The latter needs no guards but every
   forwarding container (the category 4 list) would need an override.
2. Are `atk/examples` worth guarding?
3. At the end of an inner scroll view, should the wheel chain to the outer
   one (proposed) or stop?
4. Horizontal wheel now (wide message tables) or later?
