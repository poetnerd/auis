# Task: ez segfaults opening a zip drawing that contains symbols (trunk)

Work in `/Users/wdc/src/AUIS/trunk/` (trunk checkout). Follow
`revival/doc/sonnet-playbook.md`'s hard rules: no fossil commits; no
`rm -rf`; no `rm` on a shell-variable path; one action per Bash call;
file edits through the file-editing tool; stop and report any permission
refusal without retrying another way. Build log:
`/Users/wdc/src/AUIS/trunk/dependInstall.log`. Be frugal with tokens:
grep and line ranges, output through `tail`/`grep`, short replies.

## The bug

Opening a document whose zip drawing contains a symbol (zip's symbol
libraries, `build/lib/zip/symbols/`) segfaults `ez` on screen, in trunk
and on the `postscript` branch alike. Drawings without symbols open fine.
Repro files (read-only, in the scratchpad):
`/private/tmp/claude-501/-Users-wdc-src-AUIS/375ea01f-e71c-415c-b64b-1631062793a8/scratchpad/zipcrash/symbols-newname.ez`
(symbols `flowchrt;3` and `math;1`; crashes) and `nested-only.ez` (no
symbols; opens fine).

wdc's lldb run (postscript build, same crash in trunk):
```
lldb --batch -o run -o bt -o quit -- build/bin/runapp eza -d <file>
stop reason = EXC_BAD_ACCESS (code=1, address=0x0)
frame #0: ziposym.do`Draw_Symbol + 300
->  ldr x8, [x0]        ; x0 == NULL: an object pointer
    ldr x8, [x8, #0x80] ; method slot 0x80
    mov w1, #0x1        ; second argument 1
    blr x8
```
`Draw_Symbol` is in `src/contrib/zip/lib/ziposym.c` (~line 470); on
screen it is called with `print == false` from `ziposymbol__Draw_Object`
(~line 379). Candidate calls passing 1 early in the function:
`zipview_SetLineWidth( View, LineWidth )` (view macro:
`graphic_SetLineWidth((self)->drawable, ...)`, `view.ch:274`) and
`zipprint_Set_Line_Width( Print, 1 )`. Don't guess: use
`otool -tV` on `build/dlib/atk/ziposym.do` (or wherever it is installed)
around `Draw_Symbol+300` to see which call it is and which pointer is
NULL, then find why (an unlinked view, a stale `View`/`Print` member in a
shared object, an LP64 truncation, a missing prototype, a static
sentinel; see `revival/doc/revival.md` for the bug classes this tree has
had).

You may run the lldb command above yourself on the repro file (it opens a
window on wdc's display and crashes at once, no interaction needed). Use
`DISPLAY=:0;` before it. If that is refused, stop and report what you
want run.

## Fix and record

- Fix it in trunk (`make dependInstall` in `src/contrib/zip/lib`; zip is
  dynamic). If anything statically linked would need to change, stop and
  ask.
- Confirm: the lldb run on `symbols-newname.ez` no longer crashes (the
  window stays open; wdc will quit it), or ask wdc to open it.
- Write a short entry for `revival/doc/revival.md`'s bug narrative and
  `revival/doc/porting-changelog.md` (draft them in your report; don't
  edit those files).
- Reply in under 20 lines: root cause, the fix (file:line), how
  confirmed, the draft doc entries, and the diff. Write
  `/Users/wdc/src/AUIS/trunk/zip-symbol-crash-session.diff`.
