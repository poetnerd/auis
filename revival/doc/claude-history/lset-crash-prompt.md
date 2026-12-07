# Task: ez segfaults opening launchapp's "Layout" tour page (trunk)

Work in `/Users/wdc/src/AUIS/trunk/`. Hard rules
(`revival/doc/sonnet-playbook.md`): no fossil commits; no `fossil revert`;
no `rm -rf`; no `rm` on a shell-variable path; one action per Bash call;
file edits through the file-editing tool; never two builds at once (a
batch session is building other trunk directories: check
`ps aux | grep -E '[m]ake'` before each build and wait if one runs); stop
and report any permission refusal. Build log:
`/Users/wdc/src/AUIS/trunk/dependInstall-lset.log` (not the shared one).
Lean in process; short replies. Don't touch directories other than the
one the fix needs; another session is editing `overhead/`, `atk/text`,
`atk/support*`, `atk/basics`, `atk/frame` and others.

## The bug

`ez -d src/atk/launchapp/text/Layout` segfaults on open, on trunk and on
the `postscript` branch alike (an old bug, not caused by current work).
wdc's lldb run:
```
lldb --batch -o run -o bt -o quit -- build/bin/runapp eza -d src/atk/launchapp/text/Layout
EXC_BAD_ACCESS (code=1, address=0x0)
frame #0: lsetv.do`lsetview__Update + 196
->  ldr x8, [x0]; ldr x8, [x8, #0xa0]; add x2, sp, #0x10; mov x1, x19
```
That matches `view_InsertView(self->app, self, &rr)` at
`src/atk/adew/lsetv.c:850` with `self->app == NULL`: an lset cell is
updated as `lsetview_UpdateView`/`FirstUpdate` but its child view was
never created. `runapp -d eza` shows every data class loading (lset, cel,
note, icon, arbiter, value, layout, filler, clock, table, raster, eq,
fad, link, pushbutton, bp), so it is not a failed class load.

The document holds 98 lsets, 37 cels, 33 values, a layout, 2 fillers,
2 tables, a raster, an eq, a fad, a clock, links and notes. Find which
lset cell has no child and why: the cell's data (an inset type lset
can't make a view for, a dataobject with no view name, a missing view
class such as one that isn't built), or an LP64/prototype bug in
`lset.c`/`lsetv.c` (see `revival/doc/revival.md` for the bug classes).
Use `otool -tV` on the installed `lsetv.do`, a reduced copy of the
document in the scratchpad
(`/private/tmp/claude-501/-Users-wdc-src-AUIS/375ea01f-e71c-415c-b64b-1631062793a8/scratchpad/lsetcrash/`)
to bisect, and the lldb command above (you may run it yourself with
`DISPLAY=:0;` in front; it opens a window on wdc's display and crashes
at once). If running it is refused, stop and ask wdc.

## Fix

At minimum `lsetview__Update` must not call through a NULL child (draw
the cell empty, or a placeholder, as the screen does elsewhere); and fix
the real cause if it's a bug rather than unsupported data. `atk/adew` is
dynamic: `make dependInstall` there. If anything statically linked would
need to change, stop and ask.

Confirm with the lldb run (no crash), then ask wdc to open the document.
Reply in under 20 lines: root cause, fix (file:line), how confirmed,
draft `revival.md`/`porting-changelog.md` entries, and write
`/Users/wdc/src/AUIS/trunk/lset-crash-session.diff`.
