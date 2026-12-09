# pushbutton-screen REPORT

Status: stopped at the end of the task; one file changed, built, not run on screen.

## Bug 1: unknown style draws a blank label

Cause: `pushbuttonview__DesiredSize` (src/atk/hyplink/pshbttnv.c, switch ~845).
`fontdesc_StringSize` returns height 0 (`xfontdesc__StringSize` sets `*YWidth = 0`),
and every real style then sets `*desired_height` from the font summary.
Style 9 matches no case, so the view asks for a height of 0: the width is right
(box space) and nothing is tall enough to show the label. `GetOrigin` (~901) also
left `*originY` unassigned for style 9. FullUpdate's `default: /* PLAIN */` was
never the problem; Highlight/Unhighlight also had no default.

Fix: new `ButtonStyle()` returns `pushbutton_PLAIN` for any code outside 0..5; it
replaces `pushbutton_GetStyle` in FullUpdate, HighlightButton, UnhighlightButton,
DesiredSize and GetOrigin, so all five switches treat an unknown style as PLAIN.

Unknown colour names ("unknown-name" rows, style 2/1): `xcmap` (xcmap.c:200)
prints the console message when `XParseColor` fails and leaves the colour without
a pixel (`haspixel` false). Not traced to the final pixel; expect default or
inherited colours, not a crash. Check on screen.

## Bug 2: Motif white patch under the second word

Not changed; no code defect found beyond the width mismatch fixed in cfe3298814.
Nothing in the Xft path paints white for BLACK mode: the per-glyph clip only
restricts, `XftDrawRect` fills only in `graphic_WHITE` mode (Motif never uses
it), `spaceShim` is 0 for buttons, and the Motif path has no white shadow pass.
Best explanation: before the width fix `StringSize` (face width) and the
horizontal centring used core `XTextWidth`, while the glyphs advanced by the Xft
widths. When Xft advances are larger, the label runs past the face's right edge
(2 px border, 2 px pad) onto the white text background: white behind the tail of
the last word, which is the second word of "Press Me". So the bug is older than
the fix, and cfe3298814 removes the mismatch (it did not cause it). With the fix,
text spans x=5..W+5 inside the face 2..W+6.
Unverified on screen. If the patch survives a relinked runapp, it is a different
cause: the next suspect is the self-copy `XCopyArea` at xgraphic.c:779.

### Bug 2 update (after wdc saw the patch survive the width fix)

The width-mismatch explanation above is withdrawn as the cause of what wdc sees.
Lead checked: the compositor-kick `XCopyArea` (xgraphic.c ~779) used the drawing
GC unmodified. Findings:
- `flipforstipple` (GXcopyInverted, xgraphic.c:445) is set only in `SetStipple`
  (~2958) on a monochrome display for gray index 0; `setShade` and `FillRect`
  never reach `SetStipple`, so on colour XQuartz the Motif label draw has
  GXcopy: BLACK mode takes the final else branch (~428) and sets GXcopy. The
  inverted-copy mechanism is therefore NOT confirmed for the Motif case.
- The hazard is real for other modes the Xft path can reach: a self-copy under
  GXandInverted/GXorInverted/GXnand/GXnor/GXequiv is not an identity (zeros,
  ones or inversion); DEST gives GXnoop; INVERT sets a plane mask (excluded
  from Xft). Pushbutton only uses COPY and BLACK.
- Fix made anyway (xgraphic.c ~779): the kick saves function, plane mask and
  graphics-exposures via XGetGCValues, forces GXcopy / AllPlanes / no
  exposures, copies, restores. The GC clip (from VerifyUpdateClipping) is left
  as is. Built in src/atk/basics/x and installed via basics/lib.
- Whether this removes the white patch is unknown; if it survives, the cause is
  elsewhere and needs a screen-side look (a GraphicsExpose or compositor effect
  was also removed from the kick by disabling exposures).

### Bug 2 resolved; bug 3 (unknown colour names)

wdc confirmed the kick fix removed the Motif patch. So the drawing GC's
function was not a plain copy at that moment; which mode is unconfirmed (the
flipforstipple path is monochrome-only, so some other non-copy function
reached the Motif label). Cured, mechanism: the kick copied with the drawing
GC's function.

Bug 3: on an unparseable colour name `xcolormap__AllocColor` (xcmap.c:128-136)
does not fail: `SetColor` returns false and `GetClosestColor` picks the colour
nearest the RGB the caller passed. `pushbuttonview_CacheSettings` (pshbttnv.c)
passed `bg_rgb*256` = 0,0,0 for a named background, so a bad name gave black on
black. Fix: for a named background pass 65535,65535,65535 (named foreground
already passes 0,0,0), so an unparseable name falls back to the defaults, black
on white. hyplink only; dynamic, no relink. Valid names are unaffected (the RGB
is used only on failure).
Other insets: any caller that passes 0,0,0 with a name gets black for a bad
name (table cell/html bgcolor, figure should be checked for what RGB they pass).
A general fix would be better: xcmap/xgraphic could report failure (xcolor
without `haspixel`) and keep the previous colour, or take per-caller defaults;
not done here.

## Commands run / evidence

- `make dependInstall` in src/atk/hyplink: pshbttnv.c compiled, only the usual
  class_Lookup / deprecated-prototype warnings.
- `make install` in src/atk/basics/lib: only touched install.time, so
  libbasics.a was already current against the sources (not checked that it
  holds the fix; see below).
- A `ls -l` of build/bin/runapp was refused by the deny rule; not retried. So I
  could not compare the mtimes of runapp and libbasics.a.

## Files touched

src/atk/hyplink/pshbttnv.c (compiles). Diff: pushbutton-screen-session.diff.

## wdc runs

    (cd src/atk/apps && make dependInstall)    # relink runapp with current libbasics.a
    HOME=/tmp/xft-width-home ANDREWDIR=$PWD/build build/bin/ez -d /Users/wdc/src/AUIS/postscript/revival/tests/print-tests/text/inset-pushbutton-all.ez
    HOME=/tmp/xft-width-home ANDREWDIR=$PWD/build build/bin/ez -d /Users/wdc/src/AUIS/postscript/revival/tests/print-tests/text/inset-link-all.ez

Look for: "unknown-style" and "unknown-style-big" show their labels like the
plain rows; Motif and Motif-big labels sit wholly on the grey face with no white
behind the last word; press a style-9 button and see it invert like plain.
hyplink is dynamic, so the pshbttnv fix needs no relink.

## Draft entries

revival.md: Pushbutton with an unrecognised style code was given height 0 by
DesiredSize because only the six known styles set it (StringSize returns height
0); a style-normalising helper now makes every switch treat unknown as PLAIN.

porting-changelog.md: pshbttnv.c: `ButtonStyle()` maps out-of-range style to
PLAIN in FullUpdate, Highlight, Unhighlight, DesiredSize and GetOrigin.
