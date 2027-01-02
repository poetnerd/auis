# Double-buffered drawing in ATK windows — design

Status lives in `roadmap.md` (Open issues, "Scrolling"). This note is
the plan for removing the flicker seen while scrolling HTML mail, and
any other erase-then-repaint flicker in an ATK window.

## The problem

ATK views repaint by erasing an area and drawing into it, straight into
the X window, and the X server shows every stage. Scrolling through a
tall HTML table makes this constant: while the table is the only line
on screen, each 12-pixel wheel step erases it and redraws every cell
(`textv.c` skips its pixel copy for a lone oversized inset; see
`scroll-wheel-design.md`). Folding wheel bursts into one step
(2027-01-01) cut the number of repaints; each one still flickers.

Two other fixes were considered and set aside:

- **Copy the visible part and repaint only the exposed strip.** The
  containers in the way would need fixes (`lsetview` leaves and
  `lsetscrollcontent` pass a partial-redraw rectangle unconverted), and
  `textview` ignores the rectangle and repaints a whole cell. HTML
  cells can be taller than the window, so the flicker would return in
  them. Teaching `textview` to repaint part of itself is a large change
  to core code, and it would help only this case.
- **`xim`'s existing features.** Backing store (`UseBackingStore`, on)
  keeps a window's contents when it is covered; it does not hide our
  own erase-then-paint. `im_CreateOffscreen` gives an im whose window
  is a pixmap (used only by `rasterview` to capture an inset); it
  needs the view moved into a different im, which does not fit a live
  window. It does show that drawing an ATK view tree into a pixmap
  works.

## Design: a shadow pixmap per top-level window

Each top-level `xim` window gets a pixmap the size of the window. All
ATK drawing for that window goes to the pixmap. When the event loop has
finished a round of work, `xim` copies the changed part of the pixmap
to the window in one `XCopyArea`. The window goes from the old picture
to the new one in one step, so no intermediate stage is seen.

This needs no change to any view. Every child `xgraphic` takes its
drawing target from its enclosing graphic (`xgraphic__InsertGraphic`,
`xgraphic.c` around line 2480: `self->localWindow =
xgraphic_XWindow(EnclosingGraphic)`), so redirecting the top-level
graphic redirects the whole tree, Xft text included
(`XftDrawCreate(dpy, xgraphic_XWindow(self), ...)`).

### Why a pixmap rather than the X double-buffer extension

XQuartz offers `DOUBLE-BUFFER` (`Xdbe.h` is installed), and it would
work much the same way. But a swap replaces the whole window, and
`menubar.c` draws the menu bar straight into the top-level window
(`mb->mbi->client`), outside ATK's graphics. Every swap would paint
over the menu bar with the back buffer's stale copy of that area. With
a pixmap, `xim` copies only the area below the menu bar and leaves the
menu bar alone. A pixmap also needs no extension, so it works on any X
server.

### Changes

1. **`xim.ch` / `xim.c`: separate the window from the drawing target.**
   Today `xim2window(im)` is `xim2graphic(im)->localWindow`, used both
   for window operations (map, geometry, input selection, cursors,
   properties, about 80 uses in `xim.c`) and as the drawing target. Add
   a field holding the real window id; `xim2window` returns it. The
   top-level graphic's `localWindow` becomes the pixmap. Every use of
   `xim2window` in `xim.c` is then checked: window operations keep the
   window; anything that draws or reads pixels (`XClearWindow` before a
   redraw, about line 3676; the `XCopyArea` from the window around line
   5301) uses the pixmap.
2. **Create, resize and free the pixmap.** Create it when the window is
   created, at its size and depth. On a size change (the ConfigureNotify
   handling), make a new pixmap, copy the old contents in, free the old
   one, and set the top-level graphic (and, through `InsertGraphic`,
   its children) to the new id. Free it when the window is destroyed,
   next to `xgraphic_FinalizeWindow`.
3. **Copy to the window when idle.** At the point in `im__Interact`
   where the pending updates have been serviced and the loop is about
   to wait for the next event, copy from the pixmap to the window for
   each `xim` that drew since the last copy, below the menu bar. Also
   copy at the end of `im_ForceUpdate`, because the wheel code and
   others force a redraw and expect to see it. Keep a per-window
   "dirty" flag: set it where the top-level graphic's drawing
   primitives run (the shared GC set-up in `xgraphic.c` is one place
   they all pass through; to be confirmed), or simply set it whenever an
   update or redraw is dispatched to the window's views.
4. **Exposure.** When part of the window is uncovered, copy that part
   from the pixmap instead of asking the views to redraw. Views still
   redraw on size changes and on `view_FullRedraw` as they do now.
5. **Carets and XOR drawing.** The caret, selection highlighting and
   the scroll bar's drag feedback draw with XOR into the pixmap like
   anything else, then appear at the next copy. A blinking caret is
   drawn by a timer, so the copy must also run after timer callbacks,
   not only after input events.
6. **A preference, off by default.** `DoubleBuffer: yes` turns it on.
   With it off, `localWindow` stays the window and nothing changes.
   Once it has been used for a while, the default can change.

### Things to check while building it

- **Anything else drawing into the window directly.** The menu bar is
  known and handled by copying only below it. Pop-up menus (`cmenu`)
  and pull-down menus have their own windows. Outside `atk/basics/x`,
  `grep` finds only `contrib/mit/annot/dpstextv.c` (Display PostScript
  text, not built) using `xgraphic_XWindow`, and
  `contrib/gestures/gestsrc/gdev/x11r4.c` creating windows (not built).
  Check again at Gate 1.
- **Offscreen ims** (`IsOffscreenWindow`) already draw into a pixmap;
  they must not get a second one.
- **Pixel reads**, such as a window dump or rasterview's capture, must
  read from the pixmap.
- **Cost.** A window-sized pixmap is a few megabytes of server memory
  per window. Copying it is a server-side blit. Copy only the dirty
  bounding box if a whole-window copy proves slow; measure first.
- **Cursor and input windows** (`globalCursorWindow`, input-only) are
  unaffected.

## Testing

With `DoubleBuffer: yes`:

- `messages` and `htmlprv` with the bookrack message: scroll through it
  with the wheel and the elevator; no flicker.
- `ez` on plain text and on `revival/testing.ez`: typing, the blinking
  caret, selecting, scrolling, resizing the window, covering and
  uncovering it with another window.
- Menus: the menu bar draws and highlights; pop-up menus work.
- Several windows from one program (ez's new window), and closing them.
- `help`, `bush`, `launch`, and the `fad` animation (timer drawing).
- With `DoubleBuffer: no`: everything exactly as before.
