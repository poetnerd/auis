# Scroll wheel and trackpad scrolling — design

Scroll-wheel and two-finger trackpad scrolling for every ATK view that
sits in a scroll bar, asked for by Tom Neuendorffer. Status lives in
`roadmap.md`. The audit this design rests on is
`claude-history/wheel-hit-audit-REPORT.md` (2027-01-01).

## What the X server sends

XQuartz reports one wheel or trackpad step as a `ButtonPress` followed at
once by a `ButtonRelease`, for button 4 (up), 5 (down), 6 (left) or 7
(right), with no pointer motion. A quick trackpad slide sends dozens of
steps, and more after the fingers lift (momentum). macOS applies "natural
scrolling" before XQuartz sees them.

Today `xim.c` ignores buttons 4-7 on press, but its release code ends any
left or right button action without checking which button was released,
and its press code ends a held button when any other is pressed. So a
trackpad scroll during a drag ends the drag. The fix below removes that
too.

## Why not through `Hit`

The first plan sent wheel steps through `view_Hit` as new
`view_MouseAction` values. The audit found that 31 `Hit` methods treat an
action they do not know as a release or click (a wheel step would answer
a dialog in `frame`, delete a half-built object in `figview`, destroy a
view in `lsetview`'s Delete Mode, run a Ness mouse script per step in
`celview`), 4 more treat it as movement or remember it, `im.c` would route
it to the last view pressed rather than the one under the pointer, and
`textview` forwards hits to embedded insets only on a press. That is
about 35 guards plus routing changes, all in shared code.

## Design: a `Wheel` view method

### `view.ch` / `view.c`

```c
enum view_WheelDirection { view_WheelUp, view_WheelDown,
                           view_WheelLeft, view_WheelRight };

methods:
    Wheel(enum view_WheelDirection dir, long x, long y) returns boolean;
```

`x`, `y` are in the view's own coordinates. The return value is TRUE if
this view or one inside it used the step. `view__Wheel` returns FALSE, so
every existing view ignores the wheel and no `Hit` method changes. The
method goes at the end of `methods:` so no existing dispatch slot moves;
the class version still changes, so this needs a full
`make Clean; make World`.

### Containers: pass the step to the child under the point

Only views that can contain a scroll view override `Wheel`. Each finds the
child under `(x, y)` the way its `Hit` already does, converts the point
with `view_EnclosedXToLocalX`/`YToLocalY`, and returns the child's answer:

- `frame`: through its `lpair` parent part; not into dialog rectangles,
  nor when `Hit` would keep a click from it while a question is up.
- `matte`: its one child.
- `lpair`: the half under the point; nothing while the divider is being
  dragged.
- `lsetview`: a split node passes to its `lpair` part; a leaf keeps its
  child in `app`, not in the `lpair` slots, so it passes to that.
- `textview`: the embedded inset under the point, found as `textview__Hit`
  finds it for a press (the `vptr` lookup). If none, or it returns FALSE,
  return FALSE so the enclosing scroll view scrolls the text.
- `celview`: its child.
- `lsetscrollcontent` (`atkams/messages/lib/lsetscrlc.c`): its `inner`.
- `help` and `sendmessage`: plain views wrapping an `lpair` (or, for
  `help` without panels, a scroll view).

One view overrides `Wheel` for the opposite reason. `ssliderv` is a
`scroll` that is its own scrollee, so a step would change a preference
value; its `Wheel` returns TRUE and does nothing.

Others can be added later if a scroll view inside them is found not to
scroll (`spread`, `palette`, `helptextview`, `captions`, `papers`,
`figview` do not forward today).

### `scroll`: the one that scrolls

`scroll__Wheel`:

1. If a bar drag is in progress (`mousestate != scroll_NOTHING`), return
   TRUE and do nothing: the wheel must not disturb a drag.
2. If the point is in the child's area, call `view_Wheel` on the child. If
   it returns TRUE, return TRUE.
3. Scroll itself, using the interface a bar click uses (`DoRepeatScroll`):
   - pick the side: a vertical step needs `scroll__LEFT` or
     `scroll__RIGHT` in `desired.location`, a horizontal one
     `scroll__TOP` or `scroll__BOTTOM`; none means return FALSE. This is
     what keeps `lsetscrollview`, which has only a horizontal bar, from
     taking vertical steps;
   - `calc_desired` for a fresh bar; if `seen` already reaches the end
     being scrolled towards, return FALSE so the step goes to the outer
     scroll view (scroll chaining, as browsers do);
   - require non-NULL `SetFrame` and `WhatIsAt` in the interface
     (`what_is_at` returns 0 without one, which would jump to the top);
   - move by one step (below), `im_ForceUpdate()` because the next
     `whatisat` reads the redrawn line table, and return TRUE.

`mousestate`, `lastaction` and `side` are not touched.

#### The step

One wheel step moves by the smallest move a drag of the elevator makes at
that point. `textview`'s `setframe` can leave the top line partly off the
top only when that line is at least `VIEWTOOSMALL` (36) pixels tall, and
then in `FINEGRID` (12) pixel steps. So a step is one line in ordinary
text and 12 pixels within a tall inset or table. There is no preference
for it.

- **Down (or right):** probe `what_is_at(m)` for m = 12, 13, 14, ... and
  set the first position past `seen.beg` at the top, with offset 0. One
  FINEGRID step is enough inside a tall inset; over text the probe grows
  until it reaches the next line. After setting it, redraw and check that
  `seen.beg` advanced; if not, go on probing. The probe stops at the
  view's height, and the step then returns FALSE.
  - `textview` can decode a position in the last few pixels of a tall
    line as the top of that line (`DecodeWeight`). If the view moves
    backwards, use the position 12 pixels further on instead.
- **Up (or left):** `set_frame(self, side, seen.beg, 12)`, which brings
  what is at the top down 12 pixels. `textview` moves back whole lines
  over ordinary text (`MoveBack` drops offsets under 24 pixels) and by
  exactly 12 within a tall top line, so it undoes a step down.
- At the start, `seen.beg` is also `total.beg` when a tall first line of
  plain text is partly off the top, so an up step there sets `total.beg`
  at the top before returning FALSE.

`panner` and `oscroll` are subclasses of `scroll` and inherit
`scroll__Wheel`. `oscroll` keeps its own child and location, so the
inherited method finds nothing and returns FALSE; `panner` scrolls. Both
are left that way.

### `im.c`: deliver by position, outside the mouse-focus logic

`xim.c` queues a wheel step as a mouse event carrying one of four values
added at the end of `enum view_MouseAction` in `view.ch`:
`view_WheelUpAction` … `view_WheelRightAction`, with a comment that they
are never passed to `Hit`. `im__HandleMouse` checks for them first and
calls `view_Wheel` on the top-level view at the event position, then
returns. It does not touch `mouseFocus`, `buttonState`, `clickCount`,
`lastX`/`lastY`, the key state or the kill chain, and sets nothing that
would make the next click count as a double click. `userMouse`'s logging
and keyboard-macro recording may ignore them.

(Adding enum values may draw `-Wswitch` warnings where a `switch` on the
action has no `default`. They are harmless, since `Hit` never receives
these values; note any that appear.)

### `xim.c`: keep wheel buttons apart from clicks

In both `ButtonPress` and `ButtonRelease`, before anything else
(including the menu-bar test and the same-timestamp discard):

- buttons 4, 5, 6, 7 on press: queue the matching wheel value through
  `enQuserMouse` at the pointer position; `continue`;
- the same buttons on release: ignore; `continue`.

They never reach the left/right state machine. The drag-and-drop loop
(about line 5666) ends a drag on any button release; make it ignore
buttons 4-7 as well.

### Typed input-queue pointers (same rebuild)

`im.ch`'s `g_enQuserKey`, `g_enQuserMouse` and `g_enQuserMenu` are
declared `void (*)()`. Give them their real parameter types (matching
`userKey`, `userMouse`, `userMenu` in `im.c`) and drop the `(long)` cast
on `IM_METAESC` in `xim.c`. This caused the Meta-key bug of 2026-12-31.

## Testing

Build: one `make Clean; make World` (wdc runs it, then relinks nothing
extra: `runapp` is rebuilt by the World build). Then by hand, with a
Magic Trackpad and, if available, a wheel mouse:

- `ez` on a long document: up, down, speed, stopping at each end;
- `ez` on a document with a tall inset (a table or picture): pixel steps
  through it both ways, including across its bottom edge;
- `help`, and a mail composition window;
- a preference slider: the wheel leaves its value alone;
- `messages` with an HTML mail that has nested tables: the inner table
  scrolls while it can, then the message scrolls;
- a wide HTML table: two-finger sideways slide scrolls it; a vertical
  slide over it scrolls the message;
- during a text selection drag and during a scroll-bar elevator drag:
  neither drag ends;
- afterwards, click a pushbutton, a `figview` object, a tree node: each
  behaves as before (no stray clicks);
- a window whose document is shorter than the window: nothing moves.
