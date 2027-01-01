# HTML mail rendering — design

Design doc for the project tracked in `roadmap.md` under "HTML mail
rendering". Developed on the `html` branch, merged into `trunk`
2026-12-01 (`925ac8161d`); the work now lives in trunk.

**Implementation status.** The core is built and in daily use. Unlike
PDF printing, which followed its plan closely, this project was a
process of discovery: each real message exposed something the plan had
not foreseen, and the design changed to meet it. So the status of each
decision is recorded where the decision is, through this document,
rather than gathered here. Open work is in `roadmap.md`; the dated
history is in `porting-changelog.md` (2026-09-13 to 2026-12-01).

Not calling this "html5" — nothing here targets HTML5 conformance.
It's a deliberately small, explicit allowlist subset aimed at what
real mail actually contains, closer in spirit to how `mimepart.c` is
scoped than to a browser engine.

## Goals

- Render real-world HTML mail (which leans on table layout, inline
  styles, and inline images) as ATK rich text, not stripped plain
  text.
- Make links clickable (launch via `open`, macOS LaunchServices).
- Do this with one shared, ATK-independent parser used by both a
  plain-text renderer (`cui`, and `text822.c`'s fallback path) and an
  ATK-styled renderer (`text822.c`'s primary path), per the staged
  plan already in `roadmap.md`.
- Fail closed and gracefully: unsupported input degrades to something
  readable, never to a blank pane or a corrupted document (the
  `htmlview` DOCTYPE bug this project exists to not repeat).

## Non-goals

- No CSS layout engine (box model, flexbox, floats). No JS. No
  external stylesheets. No full HTML5 tag set.
- No general-purpose web rendering. This is a mail-body renderer;
  scope is what MIME `text/html` parts actually contain, not what a
  browser must handle.
- `htmlview`'s authoring/composition side is untouched — this only
  affects the read path.

## Architecture (unchanged from roadmap.md)

1. **Parser library** — tokenizer → simplified tree, ATK-independent,
   fixture-tested (`mimepart.c`/`imap_prot.c` shape).
2. **Plain-text renderer** — walks the tree, emits text. Used
   unconditionally by `cui`; used by `text822.c` as the fallback path
   (see Fallback strategy below).
3. **ATK-styled renderer** — walks the tree, builds ATK text/`lset`/
   image insets (`lset`, not `table` — see Table strategy below for
   why). `text822.c`'s primary path.
4. *Optional, later* — retarget `htmlview`'s standalone viewer onto
   the same parser+ATK-renderer.

This doc fills in the parts roadmap.md deliberately left vague:
sanitization allowlist, table strategy, image strategy, and the
fallback contract between renderers 2 and 3.

## Sanitization: explicit allowlist

Default-deny. Anything not on this list is dropped (element) or
ignored (attribute), not passed through unrecognized. This is a
parser-level policy (stage 1), enforced before either renderer sees
the tree, so both renderers get the same already-sanitized input.

**Elements let through:**
`html`, `head`, `body`, `title` (read, not rendered), `p`, `div`,
`span`, `br`, `hr`, `a`, `b`, `strong`, `i`, `em`, `u`, `tt`/`code`,
`pre`, `blockquote`, `h1`–`h6`, `ul`/`ol`/`li`, `dl`/`dt`/`dd`,
`table`/`thead`/`tbody`/`tr`/`td`/`th`, `img`, `font` (mail HTML still
uses this constantly despite being deprecated everywhere else).

**Elements explicitly dropped, contents included (need to skip over,
not render their text):**
`script`, `style`, `head`'s non-`title` children (`meta`, `link`),
`iframe`, `object`, `embed`, `form` and all form controls (`input`,
`select`, `button`, `textarea`) — mail HTML sometimes carries these
from newsletter templates; render nothing rather than an inert
control.

**Elements unknown/unrecognized:** skipped structurally (don't push
an unpoppable entity — this is the exact `<!DOCTYPE>` bug class this
project exists to fix), no output, children still walked (so an
unknown wrapper `<div>`-alike doesn't eat its contents).

**Attributes let through, per element:**
- `a`: `href` only (must be `http:`/`https:`/`mailto:` scheme —
  anything else, e.g. `javascript:`, `file:`, is stripped and the tag
  degrades to plain text, not a dead/dangerous link).
- `img`: `src`, `alt`, `width`, `height` (see Images below for how
  `src` is resolved and gated).
- `table`/`td`/`th`: `colspan`, `rowspan`, `border` (cosmetic only —
  maps to a boundary color, not a real width).
- `font`: `color`, `size` (mapped through `html.c`'s existing
  tag→stylesheet machinery, same as today).
- Inline `style="..."` on any element: parsed for a **small** fixed
  property set only — `color`, `background-color`, `font-weight`,
  `font-style`, `text-decoration`. No selectors, no `!important`, no
  cascade — it's a flat per-element property bag applied at parse
  time, matching how `html.c`'s stylesheet lookup already works
  per-tag. Anything else in the `style` attribute is ignored.

Everything else — `class`, `id`, `on*` handlers, `style` properties
outside that list, any attribute on a dropped element — is discarded
silently. There's no JS engine to hand an `onclick` to and no CSS
cascade to resolve an `id` selector against, so keeping them around
would just be dead weight.

**Remote content:** `img src` pointing at `http(s)://` is not
auto-fetched. Default is to show a placeholder (alt text if present,
else `[image not loaded]`) with a per-message or per-preference
opt-in to fetch — this is the standard mail-client anti-tracking-pixel
posture, and worth stating outright rather than defaulting to "just
`popen` a fetch," which every image in every marketing email would
trigger silently otherwise. `cid:` (inline MIME-attached images,
already decoded by `mimepart.c`) are not "remote" and always render.
**Status (2026-08-19): remote http(s):// fetching is implemented.**
`httpimg.c`/`httpimg.h` (new, `src/atkams/messages/lib/`) is a
blocking, curl-backed `htmlatk_ImageResolver` — no shell (argv-exec,
not `popen`/`system`, so a hostile `src` can't inject anything), no
new library dependency (shells out to the system `curl`, already
TLS-capable). `text822.c`'s `RenderHtmlPart()` wires it in only when
`environ_GetProfileSwitch("ams.loadremoteimages", FALSE)` is true (new
Options-panel entry, `options.c`, default off — the anti-tracking-pixel
posture above, now actually enforced, not just described) **or**
`Mode`'s new `MODE822_LOADIMAGES` bit is set for this one message
(`This Message → Load Remote Images`, `messages.c`'s
`BSM_LoadRemoteImages`, one-shot the same way `MODE822_HTMLPLAINTEXT`
already is — falls out of `captions__DisplayNewBody()`'s existing
`MODE822_NORMAL` reset on navigating to a different message, no new
plumbing needed for that part). A `struct httpimg_budget` bounds one
render pass to a fixed fetch count and wall-clock deadline (currently
24 fetches / 25s, sized against a real 14-image newsletter with
headroom, not a guess — see `HTTPIMG_LOADIMAGES_MAXFETCHES`'s own
comment in `text822.c` for the measurement), with a per-render-pass
cache (`HTTPIMG_CACHE_SIZE`, `httpimg.h`) so a URL repeated across a
message (chrome icons re-referenced once per table row in real
newsletters) costs one fetch, not one per occurrence. **`cid:`
resolution is implemented, 2026-09-17** — `mimepart.c` now parses each
part's Content-ID header and `mimepart_FindByContentID()` looks one up
against `text822.c`'s already-parsed sibling parts; unlike the
`http(s)://` path this needs no opt-in (no network involved, matching
this doc's own "`cid:` ... are not remote" framing above) and is
confirmed against a real inbox message. See "Known issues and planned
work" #3, below, for the full mechanism.

**Why blocking curl, not something else.** Four options were weighed
before `httpimg.c` was written, cheapest to most correct:

- **A. Blocking `popen`/`fork`+`execvp` curl in the resolver** (what
  shipped). Matches an existing pattern in this tree (`papers.c:524`).
  curl is already on macOS, SecureTransport-backed, no new library to
  link. Costs: freezes the render for the fetch duration, one process
  spawn per image, no cross-message cache without extra work.
- **B. In-process HTTP client linked into ATK** (raw sockets + TLS,
  following imapsync's `${SSLLIB}` Imakefile precedent). Dead end
  checked, not assumed: `SSLLIB` isn't actually defined in
  `trunk/src/config/site.def`, so this would mean debugging a
  crypto-library link before writing a single fetch — no payoff over A
  given curl already works with zero build-system risk.
- **C. True async fetch via `im_AddFileHandler`** (`im.ch:269`,
  the same non-blocking-fd mechanism `xim.c`'s `select()` loop already
  uses elsewhere in ATK). The architecturally "right" answer for
  keeping `ez` responsive — non-blocking connect, register the fd,
  swap the real image in when the callback fires. Not chosen because
  it breaks `htmlatk_ImageResolver`'s current contract: resolvers fill
  out-params and return synchronously today; async means returning a
  placeholder view now and mutating it in place later, a bigger
  cross-cutting change to something that had just been finished.
- **D. Out-of-band prefetch/disk cache, imapsync-style.** A helper
  fetches and caches images to local disk (keyed by URL hash), and the
  resolver only ever does a fast synchronous local-file read — the
  same shape as the `cid:` case, and the same shape imapsync itself
  already chose for keeping network I/O out of `messages`/`ez`'s live
  event loop.

The call: **A now, D later if it turns out to matter.** Rendering is
already a batch tree-walk, not incrementally redrawn, so a fetch pause
is a smaller UX hit here than the same pause would be during
interactive typing. If image-heavy mail makes the pause routinely
annoying, graduate to D rather than jumping straight to C — C only
earns its complexity if images need to pop in progressively while the
user keeps working, which isn't a stated goal. What actually shipped
is a cheaper middle step: A, plus a same-render-pass in-memory cache
(`HTTPIMG_CACHE_SIZE`, next paragraph) — not full D, since nothing
persists past one render pass. See Open questions for what D would
still buy.

**Beacon/tracking-pixel blocking: DONE, 2026-08-19.** Fetching a remote
image is itself the tracking signal, regardless of what the image
actually shows — the request tells the sender your address is live and
that you opened this specific message. `LooksLikeBeacon()` (`htmlatk.c`)
checks *before* the resolver is ever called, not after: a declared
0×0/1×1 size, or a URL containing a giveaway keyword (`beacon`, `pixel`,
`track`, `open.aspx`, etc.), skips the fetch entirely, gated on a new
`ams.blockbeaconimages` preference (`options.c`, on by default). A
blocked image renders nothing at all, not a placeholder — an earlier
version showed `[blocked tracking pixel]` text instead, which broke real
table layout in practice (this renderer maps HTML tables onto
`lset`/`lpair`, which sizes columns from cell content, and substituting
a wide text run for what the page declared as 1×1 blew out a column
width and shifted the rest of a real message sideways, confirmed live
against National Grid's own open-tracking pixel). Rendering nothing
sidesteps that and is arguably more faithful anyway — a beacon is
supposed to be invisible on the original page.

**Per-sender trust: DONE, 2026-08-19/20.** A comma-separated
`ams.imageallowlist` preference (addresses or domains, substring-matched
against the message's `From:` address — same best-effort shape as the
beacon keyword match, not a strict parse) lets a sender's remote images
load automatically even while the global "Load remote images" switch
stays off, populated either by hand (`options.c`'s "Trusted senders"
row) or via a new "Add current sender to allow images" `This Message`
menu command (`messages.c`'s `BSM_AllowImagesFromSender`). **Deliberately
does not also bypass beacon-blocking** — trusting a sender's images and
vetoing tracking pixels are two independently-set preferences here, not
one implying the other (an explicit design decision, revisited once
after an earlier version *did* couple them: "my definition of 'trust
remote images' is that they're non-toxic, but I still veto beacons"). A
trusted sender's real photos and logos load; an obvious tracking pixel
from that same sender is still skipped, exactly like anyone else's.

A rendering gap surfaced live once trust let a real beacon actually
decode: even a genuinely 1×1 image doesn't render invisibly in this
toolkit the way it would in a browser. `imagev.c`'s embedded-view border
(`DEFAULT_BORDER_SIZE`, 5px, unconditional) pads every embedded image's
`DesiredSize` regardless of its real dimensions, so a true 1×1 pixel
becomes an 11×11 gray sbutton-bevel box, not a dot. Neither `gif.c` nor
`png.c` implement transparency either — GIF's Graphic Control Extension
is skipped wholesale (`gifin_skip_extension`), PNG alpha is decoded then
discarded — so even without the border a "trusted" beacon wouldn't
actually be invisible, just opaque. Known, not yet fixed; see Open
questions.

Two hazards found and fixed while building this, worth keeping in
mind for anything else that forks a subprocess from inside ATK's event
loop: (1) `im.c`'s `cleanUpZombies` (on by default for every ATK app)
wildcard-reaps *any* exited child via `waitpid(-1, WNOHANG)`, racing a
resolver's own `waitpid(pid, ...)` for its own child and silently
losing images to `ECHILD` when `im`'s sweep wins first — worked around
by bracketing the resolver-bearing `htmlatk_Render()` call with
`im_SetCleanUpZombies(FALSE)`/`(TRUE)`, not a change to `im.c` itself.
(2) A synchronous per-image network fetch is fundamentally incompatible
with `RenderHtmlPart()`'s existing `HTML_RENDER_TIME_BUDGET` (sized for
local CPU work, ~20ms observed) treating "took too long" as "discard
everything, fall back to plain text" — a separate, larger
`HTML_RENDER_TIME_BUDGET_WITH_IMAGES` is used only when the resolver is
actually live, so turning images on doesn't make the renderer throw
away a render that just finished successfully.

Servers lie about `Content-Type` more than expected in practice, not
in theory: real mail from `media.shelf-awareness.com` serves genuine
JPEG book-cover bytes under `.gif` URLs with a server-sent
`Content-Type: image/gif`. `RenderImageInline()` (`htmlatk.c`) now
retries once against `SniffImageMimetype()` (checks the fetched
bytes' own magic number) when the declared type's decoder fails,
before falling back to a placeholder — confirmed against the actual
mislabeled bytes, not synthesized ones. Placeholders themselves also
improved: `[image]` became `[img.png: alt text]` / `[img.jpg]`
(`ImgFormatLabel`), preferring the real fetched Content-Type (or the
sniffed one, if a sniff was attempted) over a guess from the URL's
extension, so a still-unrenderable image at least says what it is.

**No fixed size caps.** Earlier drafts of this doc proposed hard
size/depth thresholds (reject-and-fall-back beyond ~2MB of markup, a
table-nesting depth of 3, etc.), reasoning from what the fixture
corpus showed as "typical." That was importing a browser's
defend-against-the-hostile-open-web posture where it doesn't belong.
`dataobj.c`'s `dataobject_Read` already parses arbitrarily deep
`\begindata{...}` nesting with plain C recursion and no depth cap, and
that's been correct for the entire life of AUIS — the fixture corpus
itself proves real mail routinely exceeds any "reasonable-sounding"
size guess (28 levels of table nesting, 18MB of embedded images in a
single message, both ordinary commercial mail, not edge cases). Large
or deeply nested is not the same as pathological, and rejecting real
content because it's bigger than a guessed threshold is a worse
failure mode than just rendering it.

The one real concern hiding inside "size caps" is implementation
robustness against adversarial input (a message deliberately crafted
with, say, a million levels of nesting, aimed at a crash or a hang) —
but that's an implementation property, not a policy number. Build the
tree-walker with an explicit heap-allocated stack rather than
per-level C recursion (sidesteps stack overflow regardless of depth),
and let a parse *taking too long* — not a size or depth threshold —
be what triggers the renderer-level fallback below. Images decode
through the ordinary `image` object path, same as any other image
insertion in ATK; this project doesn't need its own size gate for
that.

## Table strategy: `lset`/`lpair`, not `table`/`spread`

### Superseded: the original `table`/`spread` plan

The original plan here (kept below for the record, not because it's
current) targeted `src/atk/table/table.ch` — a real grid dataobject
with `struct cell` positions holding text, a value, or an embedded
dataobject (`table_ImbeddedObject`), plus per-edge boundary colors
including `JOINED` for merged cells, viewed via `spread`
(`src/atk/table/spread.ch`). It mapped HTML fairly directly: `<table>`
→ `table_New`+`table_ChangeSize`, each real cell → a fresh `text`
dataobject via `table_ImbeddedObject` (not a scalar text/object
dispatch — real `table` datastreams like `PAPERS/atk/Sherman.Alloc`
lines 663–1066 confirm a cell's content is always a full nested `text`
document, mixed prose and embedded objects together, not a choice
between two cell kinds), `colspan`/`rowspan` → `JOINED` boundary
colors, `border="0"` → `GHOST`/`SUPPRESSED` boundary color instead of
`BLACK`.

This was built (Stage 3, Gates 1–5) and worked, but was **rejected and
replaced with `lset`/`lpair`** once real live testing (`revival/doc/
lset-table-reflow-*` reports) exposed the actual problem: `spread`'s
`DesiredSize` (`spread.c:290–311`) is a fixed-pixel grid that never
recomputes on resize — no `Reshape`/`SetSize`/`ObservedResized` path
touches it at all. Real HTML tables need to reflow (wrap text, resize
columns) as the window resizes; `table`/`spread` simply can't, by
design — it's built for the same "already-sized interactive spreadsheet
pane" use case `lpair`'s own fixed-pixel sizeforms serve (see
`src/contrib/mit/neos/eosaux.c` for a real app using `lpair` exactly
that way). `lset`/`lpair` (`src/atk/adew/lset.ch`, `src/atk/
supportviews/lpair.ch`) is percentage-based instead —
`objcvt[i] = objsize[i]*totalsize/100`, recomputed on every real
`DesiredSize` call (`lpair.c:385`) — genuinely resize-aware, which
`table`/`spread` structurally is not. `table`'s per-edge boundary
colors (`GHOST`/`SUPPRESSED`) have no `lset` equivalent; `lset` has
since gained cell backgrounds and borders of its own (see "How lset
grew to carry HTML layout" below).

### Current approach: one `lset` tree per row, inserted into the
### surrounding text's own line flow

Each HTML table row becomes its own `lset` — a binary split tree
(`lset` is strictly binary: `left`/`right` only, so an N-cell row is
N−1 nested horizontal splits) whose leaves are the cells' own `text`
dataobjects, built via the same `htmlatk_Render()` recursion used
everywhere else in this renderer (so nested tables, images, and mixed
content inside a cell all just work, no special-casing). `colspan`
gets a proportionally larger split weight in its own row's chain
(`LsetChainPctWeighted`) rather than any merged-cell representation
(`lpair` can't represent a genuine merged cell — it's a guillotine
split tree); cross-row column alignment for a colspan header over a
plain data row is preserved by expressing every row's weights as
fractions of one shared table-wide column count, not each row's own
local cell count.

That column count comes from a whole-table grid pass
(`ComputeTableGrid`, 2026-09-27), run over every source row before any
row is built. It honors `rowspan`: a spanning cell's content still
renders only in its first row, since separately built rows share no
vertical coordinate system, but the rows below it reserve its columns
with empty placeholder cells of the same fixed width and color, so
their own cells land in the right columns. Before this, rows under a
spanning cell looked one cell short and got padded with a proportional
filler (bookrack.html's review cards lost half their text width to
one). The same pass marks a column whose cells are all empty and have
no `width=` as collapsible, and those columns get 1px instead of an
equal share, matching a browser.

Cells with a pixel width (spacers, icon columns) become fixed-pixel
splits. A fixed cell before proportional content is the split's left
child (`lsetview_MakeHorzFixed`); a run of fixed cells at the end of a
row is split off as one right-fixed node holding their summed width
(`lsetview_MakeHorzFixedRight`, 2026-09-27). Without the right-fixed
form, trailing fixed cells got 0px, and a symmetric gutter frame like
bookrack.html's outer `[1|10|4|content|4|10|1]` lost its right side.

Two exceptions to "a spanning cell renders in its first row"
(2026-09-28). Cells at the start or end of the first row whose
`rowspan` covers every row become a side column
(`FindSideColumns`): the table is built as one row, `[side cells |
the other rows, stacked | side cells]`, so a star icon spanning a title
row and an author row sits beside both instead of pushing the author
below it. And where a later row's cell overlaps a `rowspan` cell whose
own row holds nothing else (legal in HTML; browsers draw the cells
over each other), the overlapping row is placed first
(`RowFirstPlacement`), which puts bookrack.html's star badge above its
cover rather than below.

Splits between cells give every cell the full row height; the leaf
places its own content (2026-09-28, `lset` format `\V 8`, all in
`lsetv.c`'s `placechild`). It paints its whole rectangle in its
`bgcolor`, insets the content by the table's `cellpadding`
(`padding`), and places it horizontally by `halign`/`contentwidth`
and vertically by the cell's `valign` (default middle). Cell and table
`height="N"` is a minimum (`minheight`). Horizontal placement serves
nested tables inlined as one leaf: a `<table align="center">` of pixel
width is centered, and a table with no `width=` whose content has a
fixed width (a lone image) shrinks to that width, placed by the outer
cell's alignment. The previous approach, `lpair_VCENTER` on each split,
shrank the shorter cell's whole rectangle, so its background stopped
short of the row's bottom, and it could only center.

Floated tables (`align="left|right"`) are laid out as runs
(`TryPairFloatedTables`, 2026-09-28): a floated table and any floated
tables directly after it, up to a CSS `clear`, become one row, left
floats from the left edge and right floats from the right. A pixel
`width=` gives a fixed column; a lone icon or cover with no `width=` is
measured from the loaded image; otherwise the member gets a
proportional share. When every member is fixed, a filler takes the
leftover width in the surrounding color, the gap a browser leaves
between two 290px review cards in a 600px column. A paragraph that
opens with a floated `<img>` is handled the same way in miniature
(`TryRenderFloatImageBlock`): image column plus text column, since ATK
text can't flow around an image.

**Rows are deliberately NOT stacked via a second `lset`/`lpair` split
layer.** An earlier version of this renderer did that, and it's wrong
for the same reason `table`/`spread` was rejected: `lpair`'s
`HORIZONTAL` (stacking) branch never sums its children's real heights,
only echoes back whatever height it was given — fine for `lset`'s
original fixed-window-pane design target, wrong for content that needs
to report its own real height. Instead, `RenderTableAsLset` inserts
each row as its own view directly into the enclosing `text`'s own line
flow — the exact mechanism this renderer already uses for every other
block (paragraphs, images) — and relies on `lsetview`'s own
`DesiredSize` (added to core ATK by this project, see below) to report
each row's real height correctly within that flow.

**Exception: pixel-width ("tableau") tables are stacked** (2026-09-22).
A table that declares a pixel `width=`, or has a row with a nonzero
composed `minwidth`, gets all its rows folded into one vertically
stacked `lset` subtree so the whole table can scroll horizontally as a
unit inside `lsetscrollview` (see `html-scroll-plan.md`). This became
possible once `lpair`'s stacking branch was fixed to sum its children's
heights (`b38e9fda90`) and stacked splits gained `lpair_AUTOHEIGHT`. The
stack is a balanced binary tree (`BuildLsetBalancedVertStack`) rather
than a linear chain, to bound recursion depth for tables with many
rows. Percentage-width tables still embed each row separately, as
above. One consequence: a newsletter built as a single pixel-width
table, like bookrack.html, renders as one embedded view in a
one-character document, so scrolling depends on the pixel-weighted
elevator described in `porting-changelog.md` (2026-09-25, elevator drag), not on the peeling heuristic
below.
The wrapper and its content child must agree on the table's width:
both use `minwidth` plus `lsetscrollcontent_MINWIDTH_SAFETY_PAD`
(`lsetscrlc.ch`), for layout, the reported `DesiredSize` width, and the
scroll-or-not decision (`porting-changelog.md`, 2026-09-27).

**Two core ATK toolkit gaps, not specific to this renderer, found and
fixed along the way** (both in `src/atk/adew/lsetv.c`/`.ch`, additive,
no existing `lset` behavior changed): `lsetview` had no `DesiredSize`
override at all — a leaf inherited `lpair`'s generic fallback, which
never consults `self->child`'s real content size, so it always echoed
back whatever it was asked for. Fixed by forwarding to `self->child`
for leaves (modeled on the sibling `celview` class's already-working
equivalent), falling through to `lpair`'s existing split-node behavior
unchanged. Similarly, `lsetview_WantNewSize` only handled local redraw
and never escalated to the parent the way `view__WantNewSize`/
`celview__WantNewSize` do — fixed with the same `super_WantNewSize`
escalation pattern (debounced against a real re-triggering loop
observed live). Neither gap was `lset`'s fault exactly — nothing in
this codebase had ever needed a resizable, content-driven `lset` leaf
embedded inline in flowing text before; `eosaux.c`'s real usage
confirms every other caller uses `lpair` for fixed-size UI chrome,
which never exercised this path.

### Peeling: eliminating superfluous wrapper tables/cells

Real marketing HTML almost universally wraps its *entire* body in an
outer single-row, single-cell `<table>` shell (the "bulletproof
layout" pattern, for cross-email-client compatibility), with the real
content nested one or more tables deep inside that one cell — often
several layers of this, each one alone doing nothing but reproducing
the same shell. Built literally, this collapses the whole visible
message into a tiny handful of `lset` objects sitting behind just one
or two character positions in the top-level document (confirmed live,
National Grid fixture, 2026-08-16: the entire ~2000+ pixel-tall body
ended up as ONE embedded view at one single character position out of
68 in the whole document).

That disproportion isn't just wasteful nesting — it actively breaks
things, because ATK's own scrollbar model (`textview`'s `getinfo()`,
`textv.c`) sizes the elevator/thumb from **character count**
(`total->end = text_GetLength(...) << FINESCROLL`), with no pixel-height
term anywhere in it. That assumption — character position is roughly
proportional to vertical space — holds for ordinary typed text (every
character contributes a small, bounded sliver of height) and breaks
down completely the moment one character position *is* an embedded
view worth thousands of pixels: the elevator reports "nearly the whole
document visible" when almost none of it, pixel-wise, actually is.
Narrower windows make it worse (more text-wrapping inside the one
oversized view, making it even taller), which is why the practical
symptom was "can't reach a lot of real content via `^V` no matter how
many presses, unless the window is made much wider."

Fixed with two complementary checks in `htmlatk.c`, both applied via
the same iterative walk used for everything else (so chains of nested
wrappers collapse all the way down, not just one level):
- `TableIsTrivialWrapper`: a `<table>` with exactly one real row and
  one real cell is pure structural boilerplate — inline its cell's
  children directly, no `lset` built for it at all.
- `BuildLsetGrid`'s own row loop: a `<tr>` with exactly one real cell
  whose sole content is itself a nested `<table>` (per
  `NodeIsSoleNestedTable`) has that inner table's rows spliced in
  directly — each inner table rebuilt **recursively and
  independently**, with its own separately-computed
  column count and column alignment, not flattened into one raw row
  list and re-padded against the *outer* table's column count. That
  distinction mattered in practice: an earlier version of this fix did
  the naive flatten-then-pad, and a single genuinely 2-column row
  elsewhere in the same wrapper (a footer logo-plus-social-icons row)
  pushed the whole table's column count to 2, so every other,
  genuinely single-column spliced-in row got padded with a spurious
  empty 50% filler — visually squishing real content into the left
  half of the window, inconsistently across window widths. Keeping
  each nested table's column scope fully self-contained (via real
  recursion, not list-splicing before the fact) fixed that.

A third, related bug surfaced and got fixed in core ATK itself while
chasing this: `BackSpace` (`textv.c`), used by `^V`/`^B`'s "get line
aligned" step, pads the last line's matched span by one phantom
character so that `pos == textLength` always matches *some* line when
the document has no trailing newline. That padding also made it think
a position exactly at the true end of the document was still *inside*
the previous (very tall) line, snapping the scroll position back to
that line's start on literally every keystroke — an infinite loop
through the same content, confirmed via live instrumented tracing.
Narrow ordinary text essentially never has a single line taller than
one screen, so this had presumably been a dormant bug in ATK for
decades; a document with one or more disproportionately tall embedded
views (exactly what an unpeeled wrapper table produces) is the first
thing to reliably trigger it. Fixed narrowly (only the specific
boundary case, not the general "snap to line start" behavior every
other caller relies on) rather than removing the padding outright,
since other callers depend on `pos == textLength` always matching some
line to avoid a different failure.

A fourth bug, also `htmlatk.c`-local, surfaced from live testing after
the peeling fixes above landed: `BuildLsetGrid`'s blank-row coalescing
only dropped a blank `<tr>` when the row immediately before it was
*also* blank, on the theory that an isolated blank row was ordinary,
intentional spacing worth preserving. Real templates that alternate
one blank spacer row with every single content row (confirmed live,
National Grid) defeated that theory completely — every isolated blank
row fell straight through as its own real, empty `lset`, found by
careful mouseover boundary-hunting in the rendered view ("a blank line
between every lset") and confirmed structurally via
`htmlatktest.test roundtrip`. Fixed by dropping every blank row
unconditionally, isolated or not — there was never a real fidelity
trade-off here (this renderer can't represent a spacer's actual
intended height anyway; an 8px CSS spacer and a full blank text line
render identically), just an oversight in the original coalescing
logic.

### Known imperfections, and why this is still the right call

This is **not** a general HTML reflow engine, and peeling is a
heuristic, not a principled fix — it recognizes two very specific,
extremely common real-world wrapper shapes (whole-table 1×1, and
row-level "sole cell wraps a table") and collapses them. Real HTML
wrapper patterns this doesn't catch (a 1-row wrapper with incidental
whitespace-only sibling cells that don't quite match the exact
node-shape checked, for instance) will still under-peel and reproduce
some version of the same disproportion, just less severely. `lset` has
no notion of a transparent/no-op grouping container the way a real box
model does — every non-empty node in the tree costs a real `lset`+
`lpair` object, so "peeling" is fundamentally working around a
structural mismatch rather than resolving it. It's kept anyway because
the alternative (leaving wrapper tables in place) is worse in a way
that's directly visible to the user (the scrollbar/reachability
breakage above) — this is the best fit available within `lset`/
`lpair`'s actual capabilities, not a claim that it's correct HTML
rendering.

`lset` also has no counterpart to `table`/`spread`'s per-edge
`JOINED`/`GHOST`/`SUPPRESSED` boundary colors. Backgrounds and borders
are drawn another way (see "How lset grew to carry HTML layout").

The other capability gap noted here originally — every `lset` split
rendering a visible resize-divider bar, with no way to suppress it —
is now fixed (2026-08-20): `lpair.ch` gained an `lpair_NOBAR` bit
(packed onto the existing `movable` parameter/field, not a new struct
field) and `lset.ch` a persisted `nobar` field; `BuildLsetChain` sets
it on every split it builds, since a real browser never shows one here
regardless of table shape.

The scrollbar-elevator inaccuracy itself (`getinfo()`'s character-count
model) is *mitigated*, not fixed, by peeling — spreading real content
across many more character positions makes the character-count proxy
for "position in the document" roughly accurate again, but the
underlying assumption is still there and could still mislead for any
single remaining embedded view disproportionately taller than its
neighbors. A properly pixel-aware elevator would mean changing
`getinfo()`/`position()` in core `textv.c` to weight by real per-line
height — shared scrollbar code used by every ATK application, a much
bigger and riskier change than anything in this renderer, and out of
scope here.

Separately, a related-looking but distinct scrollbar bug, now fixed: a
held click on the bottom endzone (long enough to trigger the button's
auto-repeat) could blank the whole screen. Root cause was in core ATK's
`BackSpace` (`textv.c`), not this renderer, and not specific to HTML
mail — see `revival/doc/revival.md`'s "Old bugs never found till now"
for the full writeup.

**Degradation, not failure:** email templates nest tables deeply for
Outlook-compatibility hacks — the fixture corpus's real max is 28
levels (see `revival/tests/html-synth/README.md`), and that's
rendered correctly, not flattened. Degradation to sequential
paragraph text is still the right response to a genuine parse
failure partway through a table (a malformed/unclosed structure the
parser can't make sense of), just not to depth or nesting alone.

### Context across the build paths

A browser computes each element's style once, from the cascade and
inheritance, and every box gets it the same way. This renderer has no
such single place. Each table cell is rendered by its own walk
(`htmlatk_RenderAmbient`) into its own `text`, and several shortcut
paths assemble a table's lsets without going through the normal one.
Each path rebuilds the surrounding context by hand. Several bugs fixed
on 2026-11-14 had the same cause: a path that forgot part of it.

- Section rules missing: the sole-nested-table splices dropped
  borders and padding.
- LinkedIn's icons boxed in gray: the splices rendered the inner
  table against the body color, not the white cell around it.
- Serif text in every cell: no nested walk inherited `font-family`.
- Light bands in The Economist's footer: one centering leaf can't
  hold both the color outside a column and the column's own.

An audit of every path (2026-11-14) gave this picture.

**The normal path** (`BuildLsetCell`'s general case, then
`RenderTableAsLset`) provides two kinds of context:

- Text styles: a cell's walk opens marks (`PushFormattingMarks`)
  for exactly two nodes, its `<table>` and its `<td>`
  (`ambientNode1`/`ambientNode2`). Within a walk, marks nest, so
  everything inside the cell inherits them.
- Box: the background (cascaded cell, row, table:
  `CellBgColorX11Cascaded`), padding (`cellpadding` plus CSS, four
  sides), borders (table and cell, four sides, as rule-strip lsets),
  `valign`, `height` as a minimum, and centering of fixed-width tables
  (`CenterFixedTable`).

**What each path carries:**

| Path | Text styles from outside the cell's table | Background | Padding | Borders | Why it exists |
|---|---|---|---|---|---|
| Normal cell walk | `font-family` only | yes | 4 sides | yes | Core design: each cell is its own `text` |
| Cell-level sole-table splice (`BuildLsetCell`) | as normal | yes | 4 sides | outer cell's dropped | Avoids an lset-in-text-in-lset for the spacer-table idiom |
| Row-level sole-table splice (`BuildLsetGrid`) | as normal | yes | top and bottom only | outer cell's sides dropped; inner table's `height` dropped | Keeps a nested table's rows as row views in the text flow, for paging |
| Flattened 1×1 wrapper | wrapper's own reach direct text only | yes (ambient) | top and bottom only | top and bottom (side borders prevent flattening) | One huge embedded view breaks paging |
| Floated table (`BuildLsetLeafFromFloatTable`) | as normal | yes | per cell | floated table's own dropped | Float pairing needs one leaf per table |
| `RenderLinkButton`, `TryRenderFloatImageBlock` | own node, plus family | yes | yes | yes | Features |

**Gaps common to every path,** confirmed with a test page:

1. Inheritance: `color`, `font-size`, weight, style and `text-align`
   set outside a cell's own `<table>` and `<td>` never reach it. That
   covers an outer `<td>`, a `<div>`, `<body>`, and a flattened
   wrapper's styles reaching tables inside it.
2. `<tr>`: its text styles are never applied (its background and
   `valign` are).
3. `<th>`: not bold or centered by default.

**Quirks mode.** Correct inheritance depends on the document mode. A
message with no doctype renders in quirks mode, and Firefox (hence
Thunderbird) applies this to every table (`layout/style/res/quirk.css`):

```css
table {
  text-align: start;
  white-space: normal; /* compatible with IE & spec */
  line-height: normal;
  /* Quirk: cut off all font inheritance in tables except for family. */
  font-size: initial;
  font-weight: initial;
  font-style: initial;
  font-variant: initial;
}
```

So in quirks mode only `color` and `font-family` cross into a table;
with a doctype, everything inheritable does. Of the fixtures, only
National Grid declares one.

**The design that follows.** Context should flow through one record
rather than be rebuilt per path:

1. An inherited-context record: effective `color`, `font-family`,
   `font-size`, weight, style, `text-align`, the painted background,
   and the quirks flag. Each walk starts from the record it is handed,
   marks update it as elements open, and every nested walk receives a
   copy, reset per the quirks rule when it enters a table. It replaces
   the separate `NextRenderPaintedBg` and `NextRenderFamily` handoffs.
   `<tr>` (and `<th>`'s defaults) join the nodes a cell's walk opens.
2. One splice helper for both sole-table splices, carrying the union
   of what each handles today.
3. Floated tables stack their own borders, as other tables do.

Status of this work is tracked in `roadmap.md`.

### Rounded corners and shrink-to-fit labels

A cell or button link with CSS `border-radius` gets `lset.ch`'s
`radius`; when its border is the same on all four sides it also gets
`borderwidth` and `bordercolor`, in place of the square border strips
`StackBorders` would build (`RoundLeaf`). A border that differs by side
keeps the strips, and the corners stay square. The border pads the
leaf's child, in both `placechild` and `DesiredSize`; leaving it out
of `DesiredSize` gave the text a line too short to draw.

The cell's color is painted by its child text view, not by the leaf,
so the leaf can only round it afterward: `lsetv.c`'s `DrawRoundedBox`
runs after the child draws and repaints each corner pixel outside the
curve in the color behind the leaf, and each pixel on the border in
the border's color. That color is the nearest enclosing `lsetview`
leaf's background, found by walking up the view tree, else white;
this works the same whatever build path made the cell. The X
rounded-rectangle calls aren't antialiased, so each corner pixel is
supersampled 4x4 and blended among the outer, border and fill colors.
Pixels are grouped by blended color so each color is set once.

A leaf's first draw goes through `lsetview__Update` (mode
`FirstUpdate`), not `FullUpdate`; both now paint the corners. Making
it showed an older bug: a leaf holding another leaf sets the inner
view's background to its own color when it makes it, so a white
button centered in a dark leaf erased its padding dark. `placechild`
now sets the leaf's own color before it erases.

A table's own border is built as four strips around its rows
(`StackBorders`: a fixed column each side, a rule row top and
bottom), so no single view owns its corners. A table with a radius
and the same border on every side (`TableIsRound`) is instead joined
into one body (`JoinTableRows`, a balanced vertical stack, as floated
tables use) and wrapped in a leaf of its own (`RoundTable`, built on
`CenteredRowLeaf`) that `RoundLeaf` gives the table's radius and
border. The wrapper draws the corners after the whole table has drawn
inside it; its first draw is synchronous with its children's, so the
first view is already round. The cell's background, cascaded onto the
wrapper, is the fill the corner blend uses. A table with sides that
differ keeps the square strips.

The corners are repainted only when the leaf itself draws. A child
text view's own updates go straight to the window's update queue and
never pass through the leaf's update, so a repaint of the cell's text
would square them. In practice nothing does: textview draws a
selection by inverting pixels in place, corners included, and mail is
read-only. Should a case appear (an editable rounded cell), the fix is
an lsetview `WantUpdate` override: a rounded leaf that sees a
descendant's request passes it on, notes that its corners need
repainting, then queues itself. `updatelist` runs requests in order
and moves a repeat request to the end, so the leaf's update follows
the child's and can redraw the corners, which are computed from
colors rather than read from the screen and so are safe to repeat.

The first-draw path
also placed the child in the leaf's visual bounds where `FullUpdate`
uses its logical bounds; a button first drawn partly clipped gave its
text a box too short for a line and showed an empty outline, so both
now use logical bounds.

An image can't be rounded after it draws the way a cell is, since
nothing tracks what lies behind an embedded `imagev`. Instead
`RoundImageCorners` masks the image itself once it is decoded and
scaled to its declared size: each pixel outside the curve is blended,
4x4 supersampled, into `st->paintedBg`, the background PNG
transparency is already flattened onto. Only true-color pixels can be
blended, so a palette or bitmap image is first converted with
`image_Expand`, which converts in place and returns the same image; the
first version of the rounding took that for failure and left such
images square. The radius is clamped to half the shorter side,
so `50%` and LinkedIn's `9999px` both give a circle on a square image.
The cost is that the corner color is fixed at load time; an image on a
background the renderer doesn't track would show light corners.

A browser shrinks a table with no width to fit its contents, which
this renderer can't measure while the layout is built. For a table
that is one cell holding a short line of inline text (60 characters
at most, no line breaks, images or button links), `TableLabelWidth`
gives the cell's declared pixel width or else estimates the text as
`RenderLinkButton` does (`LabelTextWidth`), plus padding and side
borders. `CenterFixedTable` and `RenderTableAsLset` both use it,
placing the box by the enclosing cell's alignment (`CellContentSide`,
which also accepts browsers' `align="middle"`), or by a flattened
wrapper cell's inside it (`ContentSide`, through the ambient's `side`;
each cell renders in its own walk, so every ambient is inside the
cell). A rounded or colored leaf narrowed this way is wrapped
(`CenteredRowLeaf`) so its background and corners narrow with it.

A label's box is measured at layout, not estimated (2026-11-16). The
box is flagged `shrinkwidth` (`lset.ch`) unless its width was
declared; lsetv.c's `NaturalWidth` walks its content once linked: a
text view's first line laid out at unlimited width
(`textview_LineRedraw`, as textview's own `view_HeightSet` sizing
does) plus its side margins, a leaf's padding and border, a split's
parts. `ContentWidth` uses that in `placechild` and `DesiredSize`;
before the content is linked (the lazy-linking rule) and in the dump
tool, which has no display, the estimate below stands in.
`txtvinfo.h` is installed so lsetv.c can read `LineRedraw`'s result.

`LabelTextWidth` is the larger of two estimates: 55% of the font size
per character, and Helvetica's AFM advance widths (regular or bold,
by `font-weight` 600 and up or `<b>`/`<strong>`) at the size actually
drawn, plus 4px. Font sizes are whole points (`ParseCssFontSizePoints`
rounds px times 0.75), so 17px draws at 13pt, about 17.3px. Each
estimate alone wrapped some label: 55% wraps wide letters (LinkedIn's
bold "Read more", the Economist's "Watch now"), and the metrics at
the CSS size wrap a 17px or 14px label by the rounding. Characters
outside ASCII count a full em; a label holding an image gets only the
55%. All of this guessed at what the text view would draw, which is
why it gave way to measurement; it now only fills the gap before a
box can be measured.

`font-weight` maps to bold at 600 and up, regular below, and that is
a decision, not a gap (2026-11-16). ATK fonts have only regular and
bold. CSS font matching, given a 500 (medium) request and no medium
face, tries 400 first, so a browser with our fonts would also draw
500 regular. Thunderbird looks heavier only because the macOS system
font it reaches through `system-ui` has a real medium face. Medium is
also nearer regular (400) than bold (700) to the eye. A medium face
would mean a weight scale in fontdesc and its Xft naming, a lot of
work for a slight gain: the Economist's headings, author lines and
two buttons are nearly the only 500s in the fixtures. It isn't
planned.

A table's own CSS padding goes inside its borders. Real tables get it
around their rows (`TablePadRow`: side columns on every row, top and
bottom on the first and last, in the table's color if it has one); a
flattened wrapper gets spacer rows above and below and adds the sides
to the ambient's side padding, outside its cell's. A table with
`border-collapse: collapse` has no padding in CSS, and gets none here
(`TableCssPadding`). An `<hr>` is a 2px rule between 8px spacers, its
default 0.5em margins; the top spacer is dropped after a paragraph
break, since margins collapse rather than add.

Heights are minimums, as browsers treat a cell's: a node's pixel CSS
`height` wins over its `height=`, and percentages and keywords count
for nothing (`NodeMinHeight`). Blank rows were all dropped once,
because a row of cells can't be shorter than a text line, so keeping
an 8px spacer row cost a full line. A blank row that declares a pixel
height is now a fixed-height filler of exactly that height
(`RowSpacerHeight`), the same leaf table padding and `<hr>` margins
use; a blank row without one is still dropped, by the color- and
border-aware rule.

A view embedded in text hangs below the baseline (`view_GetOrigin`'s
default), so its line reserves the font's whole ascent above it; a
browser instead sits an image on the baseline. Table rows have long
put a 1pt font on their line for this (`InsertRowView`, and lset's
`toporigin` for the last pixel or two). Since 2026-11-16 every line
holding only views gets the same font (`SettleViewLines`), so an image
alone in a cell sits at its top, as in a browser; a line mixing views
and text keeps the text's ascent. It runs after `ApplyPendingStyles`
and wraps directly: `environment_WrapStyle` puts a later span inside
an earlier one over exactly the same text, and a cell holding only
its image under a table `font-size` would otherwise keep that size.

MJML, which builds Amazon's mail and much other marketing mail, has
two habits the table builder never saw. Side-by-side columns are
sibling `<div>`s with `display:inline-block` and percentage widths;
the equivalent table exists only inside Outlook's conditional
comments, which the parser drops. A block whose content is two or
more such columns totalling at most 100% renders as one row weighted
by the percentages (`TryRenderInlineBlockColumns`), each column
walked into its own text as a cell is. And every gap is a
`<div style="height:12px">&nbsp;</div>`; a `<div>` with a pixel
height and no visible content is a filler of exactly that height
(`SpacerDivHeight`), not a blank line.

A `<div>` has no margin of its own, so consecutive `<div>`s get no
blank line between them, as in a browser; but templates space
paragraph-like `<div>`s with a CSS margin instead. A `<div>` whose
top or bottom margin is 8px (6pt, half an em) or more gets a blank
line on that side, the way a `<p>`'s default margin does
(`DivMarginsBlank`). Smaller margins, `auto` and zero stay a plain
line break: the renderer has no sub-line spacing, and a full blank
line for MJML's `margin:0 auto` centering or a 4px nudge would be far
too much. Amazon's footer, `<div style="margin-top:20px">`, was the
one real case. Rather than an exact pixel gap (a filler row, as for
spacer `<div>`s), it is a blank line, which is what the margin is
standing in for and keeps the text one flowing paragraph sequence.

Borders on blocks other than tables and cells are still not drawn in
general, but an empty bordered `<p>` or `<div>` is a divider and
nothing else, so a blank row whose cell holds one becomes a rule of
the border's color and thickness (`RowRuleBorder`). It is handled
there rather than by counting the block as content, because the same
markup draws Amazon's tracker bars and total line inside colored
fixed-height rows, which the spacer path already draws right.

A `display:block` image inside a flattened wrapper that sets a
column (a `max-width` or side padding) is embedded as a one-cell row
(`TryInsertBlockImageRow`), since only rows carry the column
(`ApplyAmbient`); inserted into the flow it sat at the window's left
edge. A block image is a box on a line of its own anyway.

`lsetscrollview` measures a fixed-width ("tableau") row at its
natural width, so it doesn't grow with the window, and reserves
scrollbar space. A row that widens with the window (`FillsWidth`, a
centered column leaf) and fits is instead measured at the width it
is offered, with no reserve: Amazon's tracker gets a minimum width
from its 18px circle cells, and measured at that width its labels
wrapped into 24px columns. Natural-width probes (`NaturalWidth` lays
text out at an unlimited width) are answered by an aligned
`lsetview` leaf with its content width; echoing the offer, as it does
for real layout, made a shrink-to-fit box around one infinitely
wide.

## How lset grew to carry HTML layout

`lset` is ADEW's split-pane inset. As imported, it was a dataobject
holding either two child `lset`s, divided side by side or top and
bottom at a percentage (`type`, `pct`), or one named inset (`dobj`,
`dataname`, `viewname`). Its view, `lsetview`, is a subclass of
`lpair`. People built panel layouts with it from menus ("Set Cel",
"Set application"), and the documents under `src/` that use it, such
as `atk/adew/Arb` and `atk/launchapp/text/Layout`, are panels of that
kind.

An HTML table needs more from a split than a panel does. The additions
are listed below; "Table strategy" above has the reasoning for each.
Some are new saved fields, some are settings held only in memory, and
some are only view code.

### What HTML needed

- **Size that follows content.** A pane takes the size its window
  gives it; a table row has to report how tall its text is. `lsetview`
  gained a `DesiredSize` that asks a leaf's child, and its
  `WantNewSize` now passes the request on to its parent. Stacked
  splits sum their children's heights (a change in `lpair`). No saved
  data changed.
- **Fixed and natural widths.** Spacer and icon cells take a pixel
  width, using three new values of `type` (`lsetview_MakeHorzFixed`,
  `MakeVertFixed`, `MakeHorzFixedRight`). A table with a pixel width
  keeps it: `minwidth` carries the width up the splits, and the
  outermost row is inserted into the text with the view name
  `lsetscrollview`, a `scroll` subclass that scrolls it sideways. The
  dataobject is the same; only the view asked for differs.
- **Cell appearance.** No divider bar (`nobar`), no 1px seam between
  cells (`noseam`), and a background color (`bgcolor`), which
  `lsetview` sets on the leaf's child view so that the child's
  ordinary erasing paints it. `matte`, which wraps any inset in text,
  drops its frame around an `lset`.
- **Cell placement.** Side-by-side splits give every cell the full row
  height, and the leaf places its content by `valign`, `halign` and
  `contentwidth`, inside `padding` (from `cellpadding`) and the CSS
  per-side padding. `minheight` carries `height="N"`; `fixedheight`
  makes a rule out of a thin colored leaf. `autoheight` sizes the
  stacked rows of a floated table by their content. `vcenter`, an
  earlier way to do `valign=middle`, is still read and honored but the
  renderer no longer sets it.

### Settings held only in memory

`lset.ch` has fields that `lset__Write` does not write:

| Fields | Use |
|---|---|
| `radius`, `borderwidth`, `bordercolor` | rounded corners and the border along them |
| `shrinkwidth` | measure a button or label box from its text once it is linked |
| `toporigin` | report a small `GetOrigin` offset so a row's top meets the top of its text line |

This does not matter today: an HTML message is rendered again from the
message each time it is shown. It would matter if a rendering were
saved as a document, which would lose these settings on the way back
in. Persisting them would be a `\V 10`.

### Format versions

An `lset` writes a `\V` line at the start of its data. `lset__Read`
reads the number, scans the fields that version wrote, and gives the
later fields their original behavior as defaults.

| `\V` | Fields added | Enabled | Date | Commit |
|---|---|---|---|---|
| 1 | `type`, `pct`, `application`, child ids, inset names | split panes | original | `b28115fb2e` (import) |
| 2 | `nobar` | no divider bar | 2026-08-19 | `e641a29205` |
| 3 | `vcenter` | middle alignment (superseded by `valign`) | 2026-08-20 | `566ffcacc8` |
| 4 | `autoheight` | floated-table rows | 2026-08-20 | `06dd42f9c8` |
| 5 | `minwidth` | pixel-width tables | 2026-09-20 | `4d9de95d28` |
| 6 | `bgcolor`, on a new `>BGC<` line | cell background | 2026-09-25 | `abf89473c8` |
| 7 | `noseam` | cells that touch | 2026-09-26 | `82ea99e0e0` |
| 8 | `valign`, `minheight`, `halign`, `contentwidth`, `padding` | cell alignment, height, `cellpadding` | 2026-09-27 | `a232e8403c` |
| 9 | `padtop`, `padright`, `padbottom`, `padleft`, `fixedheight` | CSS padding, rules | 2026-11-14 | `65f31fee3e` |

Dates are those recorded in `lset.ch`; commit timestamps are UTC and
can be later. The new `type` values came in without a version change
(`c5f535ca9b`, `9e9ff1ce73`).

Old documents still read. The nine `lset` documents under `src/` are
all `\V 1`. Two limits apply:

- Compatibility runs one way. The original reader always scans the
  `\V 1` fields, so an older build misreads a newer file.
- Reading a file is not the same as laying it out as before. When
  stacked splits began summing their children's heights
  (`b38e9fda90`), the 1988 piano panel in the AMS demo came out far
  too tall. The fix took a change in `lpair` for empty leaves and a
  one-field edit to the demo's data (`porting-changelog.md`,
  entries of 2026-08-31 and 2026-09-02).

### What in ATK made this cheap

- **Each inset owns its datastream.** A new field is a change to
  `lset__Read` and `lset__Write`. The document format around it, and
  the other insets, are untouched.
- **Data and view are separate classes.** Layout behavior went into
  `lsetview`; printing was later added as further view methods. A
  different view of the same data, `lsetscrollview`, gave scrolling
  without a new dataobject.
- **Insets compose.** A cell is an ordinary `text` object, so styles,
  links, images and nested tables work inside it through the same code
  that handles them anywhere else.
- **Classes extend by subclass and override.** `DesiredSize`,
  `WantNewSize` and `GetOrigin` are methods every view already has, so
  the text view lays out the new rows without knowing about HTML.

It was not all local. `lpair` gained flag bits and a fixed-size form
and had its stacked sizing changed, `matte` learned to drop its frame,
and `textview` needed work on scrolling and paging once a single
embedded view could be several screens tall. Those are shared by every
ATK application.

## Images: the `image` inset, capability-checked

`image__ReadOtherFormat` (`src/atk/basics/common/image.c:2314`) checks
the MIME type against a known-decodable list and returns `FALSE` for
anything else, rather than silently producing garbage. As of
2026-08-19 that list is `image/gif`, `image/x-gif`, `image/pbm`,
`image/ppm`, `image/pgm`, `image/jpeg`, and **`image/png`**.

**PNG support: DONE, 2026-08-19.** PNG was a real gap, not a
hypothetical one — most signature logos and many inline images in real
mail are PNG (5.4% of HTML-bearing messages in the fixture corpus
carry one, see its README), and until this landed they always fell
through to a `[image: ...]` text placeholder. Filled by a new `png`
subclass (`src/atk/basics/common/png.c`/`png.ch`) following the
identical pattern `jpeg`/`tif` already use — override `Read`/`Write`/
`Load`, provide a class `Ident()` for format detection — decode-only
(no `WriteNative`, same as `tif`), using system zlib for DEFLATE and
hand-rolled PNG chunk/scanline-filter parsing rather than vendoring
libpng (matches this codebase's own precedent of hand-rolling
format-specific logic — `gif.c` hand-rolls LZW rather than linking
giflib — reserving actual vendoring, like `overhead/image/jpeg`+
`tiff`, for codecs too complex to hand-roll). Alpha channel is decoded
then discarded (`image.ch`'s data model has no alpha plane); 16-bit
channels truncated to 8; Adam7 interlacing not implemented (fails
cleanly, not silently). Wired into both image-dispatch sites:
`htmlatk.c`'s `ImageClassForMimetype` (previously routed `image/png`
to `"raster"`, which can't decode it) and `text822.c`'s
`InsertProperObject` (the plain MIME-attachment path, kept in sync per
that function's own comment). Verified offline against synthetic PNGs
covering every supported color type/bit depth, via a live `.ez`
render-check in `ez`, and end-to-end against real-world mail images in
`messages`. Committed `69396a0a`.

Rendering plan (as implemented — differs slightly from the original
sketch above, which said `image_New` + `ReadOtherFormat`): `<img>` →
resolve bytes (either `cid:`-referenced MIME part, or fetched remote
content per the policy above) → `class_NewObject()` the *specific*
subclass for the declared MIME type (`ImageClassForMimetype`) →
`ReadOtherFormat` against it, with one retry against the sniffed
format if the declared type's decoder fails (see `SniffImageMimetype`
— catches real-world mislabeled images, e.g. actual JPEG bytes served
under a `.gif` URL). On failure (or content not fetched because
remote-blocked), render a text placeholder using `alt` if present,
else `[image: <mime-type> not supported]` — same idea as
`PrintAttachmentLine` already does in `cui` for non-renderable MIME
parts, just at the inline-image granularity instead of the
whole-message granularity.

**Sizing and framing: DONE, 2026-08-19.** Two gaps found live-testing
image fetching/PNG support against the National Grid fixture, both
fixed in core ATK, not this renderer:

- Every embedded `image` view bevels its *entire* allocated rectangle
  (`imagev`'s `DrawBorder()`, a 5px "window pane" frame — fine for a
  normal editable `ez` image, wrong for a flat inline picture whose
  `lset`/`lpair` cell got stretched by a taller side-by-side sibling).
  Fixed with a new `image_SetNoBorder()` flag, set on every image this
  renderer inserts; other image usage (`ez`'s own Insert Image,
  `messages`' plain MIME-attachment display) is unaffected.
- `<img width=/height=>` was never applied — images always displayed
  at their raw decoded pixel size. Real mail relies on the browser to
  scale down oversized source assets (confirmed live: 3 of 5 icons in
  a real social-icon row were 100×100px native files declaring
  `width="30"`), and because a side-by-side split correctly reports
  its taller side's height, oversized images dragged their whole row's
  height up with them. Fixed: any image whose decoded size differs
  from its declared `width=`/`height=` gets scaled via `image_Zoom()`
  before insertion (aspect-preserving if only one dimension is given).

Fixing the second of these also surfaced (and fixed) a genuine,
decades-latent core `image__Zoom()` bug — an uninitialized pointer read
for truecolor (PNG) images, never triggered before because nothing had
called `Zoom()` on a plain truecolor image until this renderer did. See
`revival.md`, "Zooming a truecolor image used an unset pointer".

**Percentage widths are sized at layout time (2026-11-15).** An image
declared `width="100%"` (or CSS `width: N%`) means "as wide as my
container", and the renderer can't know a cell's width while it builds
the layout: it knows declared widths and CSS `max-width`, not what a
proportional split will give each cell. So such an image keeps its
natural pixels in an `htmlimage` (an `image` subclass carrying the
percentage and any `max-width`), whose view, `htmlimgview`, answers
DesiredSize with that percentage of the width offered and resamples
the pixels to exactly that width when it draws. Resampling averages
the source pixels each output pixel covers: `image_Zoom` is
nearest-neighbour at a whole percentage, which breaks up lettering in
a double-resolution image and can leave a pixel of seam between
slices. Offers above 8192 pixels are layout probes for a natural
width, and get the image's own. The alternative, tracking available
width through nested tables at build time and zooming then, would
not follow window resizes and needed special cases at every level.

A row of image-only cells with no declared widths is split by the
images' natural widths (`LsetFixedContentWidth`), as a browser's
table layout does. Kohl's hero is three double-resolution slices,
332, 616 and 332 pixels, in a 640px table: they get 166, 308 and 166,
each scales by one half, and they meet exactly.

Hidden content reaches tables too. A `display:none` cell is no cell,
as in a browser: `NodeIsCell` asks `NodeIsStyleHidden`, and every
table pass (column counting, the occupancy grid, row building) uses
`NodeIsCell`, so all of them skip it alike. Soft hyphens are dropped
rather than drawn, since this renderer never breaks a word at one.

An element with a background this renderer can't paint (a `<div>`,
not a cell) whose only content is one image shrinks to that image in
a browser, so its background is exactly what the image's transparent
pixels show, and its `border-radius` rounds the image. The image is
decoded onto that color and rounded by that radius
(`ImageBackdrop`); one that can't be shown at all (a blocked beacon,
a failed fetch, `htmlprv`'s no-network case) is drawn as its
declared box in that color, rounded (`BackdropBox`), not as alt
text. Amazon's tracker steps are exactly this: a white checkmark PNG
on a blue disk, and a transparent `pixel.gif` on a gray one. GIF
transparency is blended like PNG alpha, onto the color set by
`gif_SetAlphaBackground`. The CSS `background` shorthand counts as
`background-color` when it gives a plain color; a gradient or
`url()` value is skipped whole, so the separate fallback color
senders give for clients without gradients stands. The exception is
a gradient whose stops are all one color, which paints that color
(in `background` or `background-image`): senders use
`linear-gradient(c, c)` as a solid fill that dark-mode clients won't
invert, and Amazon's product box is one, a 3% black wash that comes
out `#f8f8f8` once `CssColorToX11` blends its alpha onto white. A real
two-color gradient is still skipped rather than approximated by one
of its colors.

Unstyled text is drawn in AUIS's default body font, which is serif;
a reader's own client default may differ. Amazon's header links have
no font family (the sender misspells the property, `font-familiy`),
so they come out serif here and in the user's own font in
Thunderbird. That is the default working as intended, not something
to special-case.

### Quoted text: indent and bars (2026-11-30)

A `<blockquote>` carries `htmlatk-quote`: a quarter inch of left
margin relative to its context, so each nested level of a quoted reply
steps in, and the core style flag `style_QuoteBar`, which `drawtxtv.c`
draws as a 2px gray bar beside every line carrying it, one per
enclosing style that adds the flag. The flag is general ATK: ez
templates and `lookz` can use it too.

A bar sits just right of the left margin in effect where its level
begins. That margin isn't stored anywhere: the text state vector holds
only the innermost result (where the quoted text itself starts), and
nested quotes set the same flag again, so neither the depth nor the
outer levels' margins can be read off a line's state. Two ways to get
them were weighed. Storing each level's starting margin in
`text_statevector` was rejected: it needs a fixed limit (no other
style has one -- you can indent or shrink as often as you like) and a
struct-size change for every user of the state vector. Instead
`DrawQuoteBars` recomputes at draw time: it walks outward from the
line's innermost style, and at each level that adds the flag, plays
the styles outside it through `text_ApplyEnvironment`, the same code
that places the text, and reads the margin. No limit, no struct
change, no duplicated margin logic; the cost is a short replay per
level, only on lines with the flag. Computing indent x depth was also
rejected: the outermost quote need not start at margin 0, and other
indentation can sit between levels.

The bars are drawn on every full-line redraw, not just inside the
per-line clear: a full repaint (textv.c's force flag, passed to
`LineRedraw` as `search`) clears the whole view first and skips the
per-line clear, and the first version lost its bars there.

A quote's span ends at its last line: the blank line after it is left
outside (`marks_finalize`), so its bar stops where Thunderbird's does,
and in a nested chain the outer bar runs through the gap while the
inner one stops.

### Fetching remote images: security and privacy (2026-11-16)

`httpimg.c` fetches remote images by running `curl` from an argument
list (no shell, `--` before the URL), so a URL can't inject options or
commands. Before handing a URL over it percent-encodes what a URL
can't hold (space, control and non-ASCII bytes, `"<>\^`{|}`), leaving
existing `%XX` escapes alone, as a browser does: The Economist's
sponsor image had literal spaces in its query string, and curl refused
it as malformed without sending anything. `-g` (`--globoff`) keeps
`[ ]` and `{ }` in a URL literal rather than curl ranges. That
encoding is correctness, not a security filter.

Already in place: only `http` and `https` are fetched (`SchemeOk`,
checked at every redirect hop); at most 5 redirects; per-fetch and per-message time budgets and a file-size cap
(16MB since 2026-11-30: an animated GIF carries every frame, and
Kohl's 6MB hero was refused at 4MB; only the first frame is decoded);
no cookies or Referer sent; `ams.blockbeaconimages` skips likely
tracking pixels before any request.

Not yet done, roughly in order of value:
1. **Whether to load remote images by default.** Every fetch tells the
   sender the message was opened, when, and from what address; the
   Economist's URLs carry the reader's segment, region and send date.
   Thunderbird blocks remote content by default and keeps a
   per-sender allow list. A policy decision, not yet made.
2. **Private-network addresses. IMPLEMENTED 2026-11-16**, wdc-confirmed
   (no image regressions). A message can aim an image at `localhost`,
   `192.168.x.x` or `169.254.169.254`, making the reader's machine send
   a GET inside its own network (routers and local services have been
   attacked this way). `VetUrl` resolves each host and refuses it if
   any address is loopback, private, link-local, shared (CGNAT),
   multicast or reserved, IPv4 or IPv6 (IPv4-mapped included). curl is
   pinned to the checked address with `--resolve`, preferring IPv4, so
   it can't re-resolve to a private one (DNS rebinding), and redirects
   are followed by `httpimg.c` rather than curl's `-L`, so every hop is
   checked, up to 5.
3. **Credentials in URLs** (`user:pass@host`). **IMPLEMENTED
   2026-11-16**: `VetUrl` refuses them.
4. **Clicked links** (not audited): only `http`, `https` and `mailto`
   should be launched, and showing the real address on hover would
   expose a link whose text names one site and points at another.
5. **Image bombs** (not audited): the size cap limits the download,
   but a small PNG or GIF can declare enormous dimensions; decoders
   should refuse those before allocating.
6. **Look-alike domains:** show internationalised names in their
   `xn--` form on hover, once item 4 exists.

## Fallback strategy (now explicit, per renderer)

Two levels, both explicit:

1. **Parser-level, per-construct:** already covered above (unknown
   tags skip-not-corrupt, disallowed attributes/elements dropped). The
   tree the renderers see is always well-formed, even if the source
   wasn't.

2. **Renderer-level, whole-message:** the ATK-styled renderer (stage
   3) is attempted first for any `text/html` part. If it hits a
   condition it can't recover from structurally (not "unknown tag" —
   that's already handled at the parser level — but something like a
   render-time failure constructing an inset, or parsing simply taking
   too long — the adversarial-input case, not a size/depth number, see
   the Sanitization section), the **whole message** falls back to the
   stage-2 plain-text renderer, not a half-rendered ATK document. No
   partial/
   corrupted rendering state is ever shown to the user — this is the
   direct lesson from the `htmlview` DOCTYPE bug (partial render,
   silently wrong) and is being stated as a hard requirement here
   rather than left implicit.

   `mimepart_SelectAlternative`'s existing plain-text-vs-html part
   selection is a separate, upstream decision (which MIME part to
   use); this fallback is downstream of that — it's what happens when
   the chosen `text/html` part itself defeats the renderer.

## Links: click-to-launch

`<a href>` → a text style applied to the URL run at insertion time
(new named style, e.g. `htmllink`, reusing `html.c`'s existing
tag→stylesheet plumbing) plus a `Hit()` view-method override on the
containing view that detects a click inside that style run and
`popen("open <url>", "r")`s it (matching `htmlview__Hit`'s existing
anchor-detection code, which today only echoes the URL to the message
line — this wires the same detection to an actual action). Scheme is
already restricted to `http`/`https`/`mailto` by the sanitization
pass, so nothing unexpected reaches `popen`.

**Status: half-built.** The style-application half of this landed in
Stage 3 (every `<a href>` run does get the underlined link style), and
`htmlatk_LinkAt()`/`htmlatk_LaunchURL()` (`htmlatk.c`) exist and work —
confirmed via `htmlatktest.test linkat`. But the `Hit()`-override half
was never actually written: grepping the live `messages`/`text822.c`
path (2026-08-17) turned up zero callers of either function outside
the offline test tool. Clicking a link in a real rendered message
today does nothing. See "Known issues and planned work" below.

## Implementation

Status snapshot of what's actually built and fixed — an inventory,
distinct from the architecture/rationale sections above. Full
bug-by-bug technical detail (root causes, code, live-verification
steps) lives in `revival/doc/porting-assessment.md` (§24 for the
`lset`/`lpair`/`textview` fixes below) and `porting-changelog.md` — this section is a pointer
and summary, not a duplicate.

**Stage 1 — Parser library:** done, committed (`756e137a`).
`htmlpart.c`/`.h`. 20/20 fixture tests (`html-parse-tests`).

**Stage 2 — Plain-text renderer:** done, committed (`56f48784`).
`htmltext.c`/`.h`. 13/13 fixture tests (`html-totext-tests`).

**Stage 3 — ATK-styled renderer:** done, committed. `htmlatk.c`/`.h`,
`text822.c`'s primary path. Walks the parsed tree into `text`/`lset`/
`image` insets — see "Table strategy" above for the `lset`-vs-`table`
decision and the peeling heuristic.

**Core ATK toolkit changes, `lset`/`lpair`** (`src/atk/adew/lsetv.c`/
`.ch`, `src/atk/supportviews/lpair.c`) — none of this is HTML-specific;
`lset`/`lpair` had simply never been asked to do this before this
project:
- `lsetview` gained a real `DesiredSize` override (previously inherited
  `lpair`'s generic no-op fallback, which never consulted a leaf's real
  content size) and `WantNewSize` escalation to its parent.
- `lset` gained real fixed-pixel splits (`lsetview_MakeHorzFixed`/
  `MakeVertFixed`), for small, non-reflowing decoration/spacer cells,
  and later a right-fixed form (`lsetview_MakeHorzFixedRight`,
  `9e9ff1ce73`) using `lpair`'s existing but previously unexposed
  `lpair_BOTTOMFIXED`.
- An `lset` leaf can place its child within its rectangle
  (`a232e8403c`): `valign`, `halign`/`contentwidth`, `padding`, and a
  `minheight` floor on its reported height, painting the uncovered
  band in its `bgcolor`. The on-disk format is now `\V 8`; older files
  load with the new fields zeroed, which is the original behavior.
- `lpair__DesiredSize`'s "pathological content" height clamp — a
  hardcoded 2048px cutoff from before any caller routinely exceeded it
  — raised to a practically-unreachable 1,000,000; real HTML mail
  bodies routinely exceed the old value.
- `lpair__DesiredSize`'s HORIZONTAL (stacked-row) branch never summed
  its children's real heights, only echoed back whatever height it was
  offered — fixed to query each child's real height and sum them
  (`b38e9fda90`).
- `htmlatk.c`'s `BuildLsetCell` splice-through (a shortcut meant only
  for a truly trivial single-cell wrapper) could also fire for a
  genuine multi-cell nested row, flattening whole subsequent newsletter
  sections into one side-by-side chain — fixed to only fire for a
  genuine single-cell leaf (`a9a82d66f1`).

**Core ATK toolkit changes, `textview`** (`src/atk/text/textv.c`) —
also general-purpose fixes, not HTML-specific, all first exposed by
this project because it's the first content to embed a view taller
than one screen:
- `BackSpace`'s end-of-file phantom-character padding could mistake the
  true end of a document for still being inside the previous
  (oversized) line, snapping the scroll position back to that line's
  start on every keystroke — an infinite loop.
- `BackSpace`'s `MoveByPixels` fast-path used a stale calculation that
  swallowed an entire backward-move request whenever the current line's
  height exceeded it — silently no-op'd `Escape-v`/prior-screen while
  inside any oversized embedded view, including plain `raster` images,
  not just HTML mail.
- `textview_Visible` conflated text-position containment with
  pixel-level visibility, treating a position at the end of an
  oversized, only-partly-scrolled-into line as "already visible" — made
  `Escape->` ("go to end") silently no-op.
- `BackSpace`'s pixel-budget search never credited a target position's
  own line height when the target sat at that line's *end* (only lines
  strictly before it) — made "go to end" snap all the way back to the
  top instead of framing near the bottom, once the `Visible()` fix
  above correctly detected it needed to move at all. (`1971a51eb3`,
  together with the `Visible()` fix)
- `textview__MoveForward`'s pixel branch unconditionally advanced the
  scroll-top to `text_GetLength()` whenever a forward page (`^v`)
  consumed the entire remaining height of the document's last line —
  a position with no line of its own, which the layout code renders
  as a blank screen. Not specific to oversized embedded views; latent
  for any document where forward-paging exactly exhausts the last
  line. Suspected root cause of the original motivating complaint
  ("space-space-space skips the last chunk of a message and moves to
  the next one"). Fixed to stop at the last line instead, capped at
  its own bottom edge, so further paging becomes a no-op once there
  (`de73971e25`).
- `BackSpace`'s `MoveByPixels` "stay within the current line" fast-path
  was applied to any `pos` passed in, though the shortcut's own logic
  only makes sense when `pos` is the current top position. The
  scrollbar's bottom-endzone "jump to end" (`setframe()`/`endzone()`)
  computes its target from a freshly-found line near the end of the
  document, not the current top — a held click (past the endzone
  button's ~100ms auto-repeat) re-issued the identical jump request
  while `pixelsReadyToBeOffTop` still held the first click's landing
  offset, tripping the fast-path against that unrelated value and
  returning the target completely unmoved: `text_GetLength()`, the same
  no-line-of-its-own position the `MoveForward` fix above already
  identified as rendering blank. Fixed by gating the shortcut on
  `pos == textview_GetTopPosition(self)`, matching what its own comment
  already claimed (`492e9b6e24`).
- `imagev`'s `DrawBorder()` bevels an embedded image's *whole allocated
  rectangle*, not just the picture — harmless for a normal image, but a
  glaring blank bevelled box for a decorative image whose `lset`/`lpair`
  cell got stretched to match a taller side-by-side sibling. Fixed with
  a new per-instance `image_SetNoBorder()` flag; other image usage is
  unaffected (defaults off).
- `<img width=/height=>` was never applied — images always displayed at
  their raw decoded pixel size, and because a side-by-side split
  correctly reports its taller side's height, an oversized image
  dragged its whole row's height up with it. Fixed by scaling via
  `image_Zoom()` before insertion whenever decoded size differs from
  declared.
- `image__Zoom`'s truecolor case read an uninitialized pointer — a
  decades-latent bug, triggered for the first time by the fix directly
  above (nothing had called `Zoom()` on a plain truecolor/PNG image
  before). Manifested as solid black boxes instead of shrunk pictures.
  Fixed by initializing the pointer.
- Real HTML's "floated adjacent tables" idiom (two sibling `<table>`s,
  `align="left"`/`align="right"`, instead of two `<td>`s in one `<tr>`)
  had no side-by-side representation at all — both tables, being
  individually a single row/single cell, were unwrapped by
  `TableIsTrivialWrapper` as boilerplate and flattened into one plain
  textview's flowing content, which has no CSS-style float layout of
  its own: text wrapped below the floated image instead of beside it,
  on every line but the first. Fixed by exempting an `align=`-bearing
  table from that unwrap and pairing it with its next real sibling
  table into a genuine 2-column `lset` split, weighted by each side's
  declared `width=` percentage (`align` also newly allowed through
  `htmlpart.c`'s attribute allowlist). This was item (1) of the five
  National Grid header issues below.
- That same floated-pair icon column used a *percentage* split at
  first, so it visibly shrank (and its bitmap clipped) as the window
  narrowed — a bitmap doesn't scale down to fit a smaller view the way
  flowing text does. Fixed 2026-08-19 by giving the icon side a fixed
  pixel width instead (`FloatTableSoleImageWidth`, reusing
  `BuildLsetChain`'s existing `fixedpx` mechanism), leaving the text
  side to take whatever's left.
- Pairing two at a time, by percentage only, couldn't express two
  pixel-width floats with a gap between them, or three or more floats
  in a row. Replaced 2026-09-28 by float runs (see the Table strategy
  section above).
- `image__Zoom` (`atk/basics/common/image.c`, core ATK, not
  HTML-mail-specific) truncated its output pixel count instead of
  rounding, systematically clipping a scaled image's right/bottom edge
  by a column or row — e.g. a 31px icon scaled to a declared
  `width="30"` landed at 29px. Combined with `ScaleImageToDeclaredSize`
  computing its zoom percentage via truncating integer division, this
  was a double truncation, visible on several of National Grid's
  scaled social-row icons. Fixed 2026-08-20 by rounding instead of
  truncating (plus a defensive clamp on the resulting source-pixel
  index).
- Every `lset` split drew a visible divider bar with no way to turn it
  off — see this document's Table strategy section above for the fix
  and the struct-layout pitfall hit along the way. This was item (2)
  of the five National Grid header issues below.
- Fixed-pixel icon columns (the two bullets above) still lost a few
  pixels off the right edge even after both fixes shipped — not a
  scaling or border bug (both re-verified live and ruled out), but
  `textview`'s own line-layout unconditionally reserving a small
  embedded border (`EBX`, 2px/side, `textv.c`) that the column's
  exact-fit sizing never accounted for. Live-traced against both the
  gas-meter icon (81px) and National Grid's social-row icons (30px) --
  same exact -6px shortfall regardless of size. Fixed 2026-08-20 by
  padding the fixed column's requested width (`ICONCELL_WIDTH_PAD`,
  `htmlatk.c`) rather than touching core `textview`. While chasing
  this, also extended the fixed-column treatment from just the
  floated-pair icon to any `<td>` whose sole content is one
  appropriately-sized `<img>` (so the 5-icon social row, previously on
  a percentage split, gets it too), capped to icon-scale widths
  (`ICONCELL_MAXFIXEDPX`) after an uncapped first attempt let a 350px
  decorative divider image starve its row sibling.
- A row's proportional cells were weighted by colspan alone, so
  declared pixel widths were ignored and a `150 | 140` row split
  evenly, clipping bookrack's 150px review covers (2026-11-15). A
  cell's weight also counts its columns, so it wasn't changed. Each
  cell records its declared pixel width (`width=` or CSS `width`, plus
  horizontal padding) separately, and `BuildLsetChain` divides by
  those widths only when every proportional cell in the chain has one.
  Otherwise it falls back to colspan. Splits are whole percentages, so
  the result is within about 1% of the declared widths.
- The `EBX` padding above (2026-11-15) is replaced at the source: every
  cell is an `htmllinkview`, which now sets its embedded side margin to
  0 through `textview_SetEmbeddedBorder`, the per-view setter help
  already uses. A browser cell has no such margin, and with it each
  nesting level cost 4px, enough to clip a 125px cover two tables
  deep. Core `textview` is unchanged, and the vertical margin stays.
  `ICONCELL_WIDTH_PAD` keeps 2px, the part of the original 6px
  shortfall that was never traced.
- Fixed widths now count the padding that `BuildLsetCell` applies
  inside a cell: `CellFixedPixelWidth` adds the table's `cellpadding`
  to the CSS padding it already added, and `LsetFixedContentWidth`
  adds a leaf's padding to the image width it measures.
- A row's minwidth leaves out its fixed cells, so that an icon column
  alone never makes a table scroll (the 2026-09-23 correction at
  `CellMinwidth`). Once some cell gives the row a real minwidth,
  though, the fixed cells' pixels are added, since the row truly needs
  them: bookrack's `[1|10|4|content|4|10|1]` frame had reported 648px
  for 678px of content, and the scroller clipped the difference.
- A flattened wrapper table has no leaf of its own, so its cell's
  top and bottom padding become spacer bands, and its side padding now
  rides on the ambient (`hax_ambient`'s `padleft`/`padright`).
  `ApplyAmbient` wraps each row inside it in a leaf with the summed
  side padding, in the innermost ambient color.

## Known issues and planned work

**The current, canonical open-items list lives in `roadmap.md`'s "HTML
mail rendering" project entry — check there for what's left and its
status.** This section keeps only the design-level *reasoning* behind
a few of those items, where the why is worth having next to the rest
of this document's architecture discussion; it does not track status
(open/fixed) itself, to avoid the two drifting out of sync the way they
already once did.

1. **Smart punctuation renders as `?`** — fixed 2026-08-17. Real
   marketing HTML is saturated with a small, common set of Unicode
   punctuation just above Latin-1 with an obvious ASCII fallback —
   curly single/double quotes (U+2018/2019/201C/201D), en/em dash
   (U+2013/2014), ellipsis (U+2026) — which is most of what actually
   produced the "ton of question marks" in a typical message. Both
   paths that turn Unicode into Latin-1 now special-case that set
   instead of the blanket `?`: the raw-UTF-8 path
   (`mimepart_Utf8ToLatin1`'s `emit_smart_punct`, `mimepart.c`, shared
   with plain-text mail bodies) and the HTML-entity path
   (`htmlpart.c`'s `try_smart_punct`, for `&rsquo;`/`&mdash;`/etc.).
   ATK's `compchar.c` compose feature was considered and doesn't
   apply: it's a *keyboard-input* helper (accent-key + letter →
   composed glyph while typing), not a rendering fallback, and can't
   display a codepoint with no Latin-1 slot regardless. **Scope
   boundary:** this fixes Western marketing-copy punctuation only —
   it does not, and cannot, help with the much bigger gap of
   genuinely non-Latin scripts (see Open questions below).
   Encoded headers (RFC 2047) reuse the same path:
   `mimepart_DecodeHeader` undoes the Q or B form, then hands UTF-8
   to `mimepart_Utf8ToLatin1`, so a subject's curly quotes come out
   as the body's do. text822 decodes only the displayed copy of each
   header line. The parsed copy and sendmessage's reply/forward
   headers stay encoded, since outgoing headers must be 7-bit.
2. **Link clicks** — fixed 2026-09-16. `htmlatk_HandleLinkHit()`
   (`htmlatk.c`) is a shared `Hit()`-override body used by both
   `t822view` (the message body) and a new `htmllinkview` class
   (`htmllinkv.ch`/`.c`) that table-cell leaves now use instead of
   plain `textview`, so link text reaches it whether it's top-level
   or nested in a table. Left-click launches the URL
   (`htmlatk_LaunchURL`); right-click copies it to the X cut buffer.
   Image-wrapped links (`<a href><img></a>`) needed a second fix on
   top of that: core ATK's `imagev` (`src/atk/image/imagev.c`)
   requests input focus for itself on click, which swallows the
   matching button-release before it ever redispatches — confirmed
   live with `lldb`, tracing a real click through `xim__Hit`'s
   top-level entry point and finding it simply never fires again for
   that gesture's Up half. Worked around (not fixed in core ATK) by
   acting on mouse-down instead of mouse-up specifically for a click
   that resolved to an embedded view; plain text keeps using mouse-up,
   unaffected. Full trace and mechanism in `porting-assessment.md`.
3. **Remote image fetching** — done 2026-08-19, http(s):// only; see
   the Images section above for the implementation. **`cid:`
   resolution — done 2026-09-17.** `struct mimepart` (`mimepart.h`)
   gained a `contentid` field (Content-ID header value, `<>` and
   whitespace stripped, parsed in `split_headers_body()`/
   `parse_one_part()` alongside the existing Content-Type/-Disposition
   capture) and `mimepart_FindByContentID()` (recursive children/next
   walk, exact-string match — a Content-ID is treated as an opaque
   token, same posture every real MUA takes). `text822.c`'s
   `RenderHtmlPart()` gained a `ResolveImage()` dispatcher: tries
   `cid:` first against the sibling-part scope its caller passed in
   (the same `MixedParts[]`/`AltParts[]` arrays the multipart boundary
   scan already built — a bare `multipart/alternative` or a top-level
   `text/html` body has no siblings to resolve against, so those two
   call sites pass an empty scope; the `multipart/mixed`-or-related
   case, where real embedded images actually live, passes
   `MixedParts`/`MixedCount`), falling back to the existing
   `httpimg_ResolveImage()` only for anything else and only when
   remote loading is on — unlike that path, `cid:` needs no opt-in,
   since the bytes are already in the message. Confirmed against a
   real inbox message (a Microsoft Teams notification's circular
   sender-avatar image, found via `grep -rlia '^Content-ID:' ~/.IMAP |
   xargs grep -lia 'src="cid:'` against the local IMAP mirror, not a
   synthetic message) — renders correctly instead of the placeholder.
   A synthetic fixture, `revival/tests/cid-image-test.eml`, also
   exists for offline/regression use. Full mechanism in
   `porting-assessment.md`.
4. **Forward paging stopping short of the true end** — fixed
   2026-09-13, a `textview__MoveForward` double-count; full mechanism
   and the `lldb` trace that found it are in `porting-assessment.md`
   item r.

## Open questions

- **Non-Latin scripts render as walls of `?`, and there's no fix short
  of a genuine Unicode text model.** Inventoried directly against the
  real National Grid message's multi-language "please translate this"
  footer (2026-08-17; the same block item 1 above partially addresses)
  — of ~200 non-ASCII characters in that block, only the ~14 Western
  European accented Latin letters (à, é, ô, etc.) and the one curly
  apostrophe item 1 fixes actually have a Latin-1-or-ASCII
  representation. Everything else is a different alphabet with no
  Latin-1 equivalent at all: Cyrillic (61 chars, Russian), Bengali
  (53), Hebrew (37, +Yiddish), Arabic (22), CJK ideographs (14,
  Chinese), plus 4 Vietnamese characters that specifically need
  combining dot-below diacritics (Unicode's Latin Extended Additional
  block, outside Latin-1's 256 codepoints) even though *other*
  Vietnamese diacritics (grave/acute/circumflex) are already Latin-1
  and already render fine — so a single Vietnamese sentence can be
  partially readable and partially not. No mapping-table trick fixes
  this the way item 1 fixes smart quotes; it would need ATK's text
  model to actually store/route multi-byte characters and a
  Unicode-aware font, which is a fundamentally bigger undertaking than
  anything else in this document. Not planned, not scoped — logged
  here as a known, structural limitation of building on ATK's 8-bit
  Latin-1 text model, not a bug to chase.
- SVG/WEBP support — PNG (see Images above) is done, but the fixture
  corpus also turned up SVG and WEBP images
  (`revival/tests/html-synth/README.md`), which weren't on this
  doc's radar originally. SVG in particular is a much bigger lift than
  PNG (a vector format, not a bitmap codec) and probably isn't worth
  it; WEBP is closer to PNG/JPEG in shape.
- **`imagev.c`'s unconditional 5px embedded-image border, and this
  toolkit's lack of GIF/PNG transparency, together mean no embedded
  image ever renders truly invisibly** — relevant now that a trusted
  sender's real (unblocked) beacon can actually reach the screen; see
  the "Per-sender trust" note above. Possible fixes not yet chosen
  between: special-case genuinely tiny (≤2px declared) images to skip
  the border in `imagev`, or have `RenderImageInline` suppress the
  border specifically for beacon-shaped-but-trusted images. Not
  requested yet, just documented.
- **Caching is per-render-pass only, not persistent.**
  `httpimg_ResolveImage()`'s cache (`struct httpimg_budget`,
  `HTTPIMG_CACHE_SIZE` = 16 entries, `httpimg.h`) dedups a URL repeated
  *within* one render — real newsletter chrome (the same icon
  re-referenced once per table row) hits it constantly — but it's
  freed at the end of that render pass. Reopening a message, or
  re-rendering it after any change, refetches every image from
  scratch. This is option A's dedup, not option D's disk cache (see
  "Why blocking curl, not something else" above); D would make
  revisiting a message free after the first open. Not implemented
  because nothing yet has made refetch-on-reopen actually annoying in
  practice — worth revisiting if that changes.
- **Paging lands approximately (accepted 2026-11-30).** Scrolling
  positions are character counts, and a tall table row is one
  "character" holding hundreds of pixels; the table peeling makes the
  steps small enough in practice. An exact model would mean reworking
  `textview`'s positioning, shared by every ATK app, for a cosmetic
  gain.
- **The link-hover cursor is per view, not per link (accepted
  2026-11-30).** A table cell's `htmllinkview` posts the cursor over
  its whole bounds if any run in it is a link, and links in the main
  message body get no cursor. Exact coverage would hook `DrawBar()` in
  core `drawtxtv.c` to post one cursor per line segment of each link
  run; the gain is small for a change to code every ATK app shares.
- Whether `font` element support is worth the complexity given `style`
  attribute parsing already covers `color`/weight — possibly `font`
  can be implemented as sugar over the same style-property path
  instead of a separate code path.
- What a parse-taking-too-long threshold should actually be, now that
  the renderer-level fallback is keyed on time rather than size/depth
  — needs a number once there's a working parser to benchmark against
  real (and deliberately pathological) input, not before.
