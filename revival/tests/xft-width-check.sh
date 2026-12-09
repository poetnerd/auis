#!/bin/sh
# Visual check for Xft string-width consistency.  Run once before and
# once after relinking runapp.  Opens one document at a time with a
# scratch HOME (never your real preferences); quit each window (File >
# Quit) to go on to the next.  Run from Terminal.app.  Nothing is printed.
#
# The help files for most insets only describe them, so most documents
# come from the postscript branch's print fixtures, which hold the
# insets themselves.

ROOT=${ROOT:-/Users/wdc/src/AUIS/trunk}
FIX=${FIX:-/Users/wdc/src/AUIS/postscript/revival/tests/print-tests/text}
SCRATCH=${TMPDIR:-/tmp}/xft-width-home.$$
mkdir -p "$SCRATCH"
HOME=$SCRATCH
export HOME
ANDREWDIR=$ROOT/build
export ANDREWDIR
DISPLAY=${DISPLAY:-:0}
export DISPLAY

run() {
    file=$1
    shift
    if [ ! -f "$file" ]; then
	echo "SKIP (missing): $file"
	return
    fi
    echo
    echo "== $file"
    echo "   look for: $*"
    "$ROOT/build/bin/ez" -d "$file" 2>/dev/null
}

H=$ROOT/build/help
run "$H/timeday.help" "the date and time insets in the menu table: whole text ('December 8, 2026', '8:19 PM'), centred in their boxes"
run "$H/wrtstmp.help" "the write-stamp insets: whole text, not clipped"
run "$H/linkins.help" "link (pushbutton) labels: whole and centred in their buttons"
run "$FIX/inset-org.ez" "org node labels: whole and centred in their boxes"
run "$FIX/inset-chart.ez" "chart scale numbers right-aligned flush to the axis; labels and titles whole"
run "$FIX/inset-calc.ez" "calculator title, legend and display: whole, centred"
run "$FIX/inset-table-all.ez" "number columns: decimal points line up, digits not clipped; centred cells centred"
run "$FIX/inset-fig-all.ez" "figure text boxes: centred and right-aligned text sits inside its box"
run "$FIX/inset-zip.ez" "zip captions: centred, not clipped"
run "$FIX/inset-clock.ez" "clock face labels: centred on their tick marks"
echo
echo "== frame dialog"
echo "   In this ez: type a few characters, then File > Quit.  At the"
echo "   'unsaved changes' question, look for answer labels fully visible"
echo "   and evenly sized.  Answer so ez quits without saving."
"$ROOT/build/bin/ez" -d 2>/dev/null
echo
echo "Also, in any text window: the cursor sits exactly between characters"
echo "and footnote marks sit right after their word (CharSummary changed)."
echo "scratch HOME was $SCRATCH"
