# revival/tests

Committed, repeatable test scripts for the AUIS revival (as opposed to
`revival/tools`, which holds one-off developer utilities).

The four live mail suites below (`smtp-protocol-tests`,
`imap-protocol-tests`, `imap-sync-tests`, `imap-writeback-tests`) send,
append, flag and delete real test mail, so they hard-code no account,
server or folder. Everything comes from the environment (no defaults):

```
export AUIS_TEST_ADDRESS=you@example.com      # your own test mailbox
export AUIS_TEST_IMAP_HOST=imap.example.com   # IMAP suites
export AUIS_TEST_SMTP_HOST=smtp.example.com   # smtp-protocol-tests
export AUIS_TEST_FOLDER=Scratch/AUISTests     # IMAP folder the write cases use
export AUIS_TEST_READ_FOLDER=Revival/SyncSamples  # read-only cases (imap-sync, imap-protocol)
```

Credentials come from `~/.netrc`, with the machine name equal to the
host you give (`machine imap.example.com`, `machine smtp.example.com`).

| Suite | Needs |
|---|---|
| `smtp-protocol-tests` | `AUIS_TEST_ADDRESS` (or a recipient argument), `AUIS_TEST_SMTP_HOST` |
| `imap-protocol-tests` | `AUIS_TEST_ADDRESS`, `AUIS_TEST_IMAP_HOST`, `AUIS_TEST_FOLDER`; `AUIS_TEST_READ_FOLDER` for cases 4, 6, 7, 9 |
| `imap-sync-tests` | `AUIS_TEST_ADDRESS`, `AUIS_TEST_IMAP_HOST`, `AUIS_TEST_FOLDER`; `AUIS_TEST_READ_FOLDER` for cases 1, 2, 4a, 5, 6 |
| `imap-writeback-tests` | `AUIS_TEST_ADDRESS`, `AUIS_TEST_IMAP_HOST`, `AUIS_TEST_FOLDER` |

If any variable a suite needs is unset, empty, or whitespace-only, the
suite prints one message at the start listing every missing variable
and how to set it, skips its live cases without touching any account,
and still runs its offline cases (if any).

**`AUIS_TEST_FOLDER` must be a dedicated scratch folder that holds no
real mail.** Before writing anything, the IMAP suites list the folder
and refuse the live run, changing nothing, if it holds any message
whose Subject lacks one of the harness markers (the
`HARNESS_SUBJECT_MARKERS` list, identical in all three IMAP suites).
An empty folder, or one holding only earlier runs' leftovers, is fine.
Cleanup deletes only harness-created messages, by exact UID (`UID
STORE \Deleted` followed by `UID EXPUNGE` of the same explicit UID
list); no suite ever expunges a whole folder or a UID range. (An
earlier version's cleanup ran `expunge 1:*` on the whole folder and
deleted the owner's own mail there.)

Two limits come from C code these suites do not change, and show up
as skip reasons when your values differ:

- `imapsync` connects only to `imap.fastmail.com`
  (`src/ams/msclients/imapsync/imap_sync.c:214-216`, `DEFAULT_HOST`/
  `DEFAULT_NETRC_MACHINE`, no override), so `imap-sync-tests` and
  `imap-writeback-tests` run only with
  `AUIS_TEST_IMAP_HOST=imap.fastmail.com`.
- `imaptest.test`'s write subcommands refuse every mailbox except
  `Revival/WritebackTest` (`src/overhead/mail/lib/imaptest.c:400`,
  `WRITE_MAILBOX_GUARD`), so the write cases run only with
  `AUIS_TEST_FOLDER=Revival/WritebackTest`. Move any real mail out of
  that folder first, or the preflight will refuse it.

## smtp-protocol-tests

`smtp-protocol-tests [RECIPIENT]` -- the milestone 1 SMTP dropoff
module's Gate A protocol suite (see `revival/doc/claude-history/smtp-send-prompt.md`),
packaged as a durable regression test. It builds `smtptest.test` and
`dropoff.test` from `src/overhead/mail/lib`, generates its whole
message/PROFILES/netrc corpus fresh into a temp directory on each run,
and exercises the seven Gate A cases: simple send, dot-stuffing,
LF-only input, two recipients, a bad recipient, a bad password, and
the legacy sendmail path when `smtphost` is unset.

Run with `AUIS_TEST_ADDRESS` set (or an explicit recipient argument,
which overrides it) and `AUIS_TEST_SMTP_HOST` set to exercise the five
live-send cases against that server (mail goes only to that address).
The host is written as `smtphost` into scratch `PROFILES` files;
`smtp_dropoff()` looks up `~/.netrc` machine = `smtphost`. With the
host but no recipient, it runs the two deterministic cases (bad
password, `smtphost` unset), which need no real credentials -- though
the bad-password case still opens a connection to the server and is
refused there. Without the host, only the `smtphost`-unset case runs.
Never touches `~/preferences` or the real `~/.netrc`'s contents; never
prints a password.

```
AUIS_TEST_ADDRESS=you@example.com AUIS_TEST_SMTP_HOST=smtp.example.com revival/tests/smtp-protocol-tests
AUIS_TEST_SMTP_HOST=smtp.example.com revival/tests/smtp-protocol-tests you@example.com
```

For the real end-to-end acceptance counterpart -- driving the actual
`cui` UI through mail composition and submission, rather than the SMTP
module directly -- see `revival/tools/smtp-send-test`.

## imap-protocol-tests

`imap-protocol-tests` -- the milestone 3a IMAP protocol module's Gate 2
suite (see `revival/doc/claude-history/imap-protocol-prompt.md`), packaged as a
durable regression test. It builds `imaptest.test` from
`src/overhead/mail/lib` (a standalone ANSI C driver exercising
`imap_prot.c`'s API) and exercises nine cases: open + greeting +
CAPABILITY, login via netrc, LIST (INBOX and the read folder
present), EXAMINE of the read folder (exists/uidvalidity/highestmodseq),
`UID SEARCH ALL` on the full INBOX (the exact oversized-response case that broke the milestone 2
spike before `tlscon_ReadLineAlloc`), `UID SEARCH SUBJECT` + fetch
metadata, fetch body (streamed to a file, size and content verified),
a canned-response unit test proving a literal appearing inside
ENVELOPE parses correctly with no live traffic, and a reconnect drill
(force-close -> `IMAP_DEAD` -> `imap_Reopen` restores a working
session with a verified matching UIDVALIDITY).

Live cases need `AUIS_TEST_ADDRESS` (the From:/To: of case 11's
appended message), `AUIS_TEST_IMAP_HOST` and `AUIS_TEST_FOLDER`, plus a
usable `~/.netrc` stanza for that host; otherwise the suite runs only
its two offline cases (the canned-response case and the guard drill,
case 14) and says so cleanly rather than failing. All numeric
assertions are compared against what the server reports at runtime
(e.g. EXAMINE's own EXISTS count) -- never a hardcoded mailbox size,
since the real mailbox's message count drifts with ordinary use.

Cases 4, 6, 7 and 9 use `AUIS_TEST_READ_FOLDER` (the same small folder
`imap-sync-tests` reads) and skip if it is unset. The subject-search
and fetch cases (6-7) need a message in that folder with a subject
containing `STAGE-3-CUI-TEST` -- `smtp-protocol-tests`/`smtp-send-test`
leave such messages in your INBOX; move one over -- and skip cleanly
(rather than failing) if it isn't found. Case 5 stays on INBOX because
it needs a large folder (thousands of UIDs in one SEARCH response); it
fetches UID numbers only, no message content.

Cases 1-9 are strictly read-only: only `EXAMINE` and `BODY.PEEK[]`
ever reach the wire.

Cases 10-13 (added for the writeback milestone's Gate 2) exercise the
new write entry points -- `imap_Create`/`imap_UidStoreFlags`/
`imap_UidExpunge`/`imap_Append` -- via `imaptest.test`'s
`create`/`storeflags`/`expunge`/`append` subcommands: create (or
confirm) `AUIS_TEST_FOLDER`, append a test message into it (verifying
the `APPENDUID` response code), a flags round-trip
(`+FLAGS.SILENT`/`-FLAGS.SILENT`, each verified via a real FETCH), and
a `UID EXPUNGE` round-trip on that one appended UID (verified gone via
a real FETCH). Before case 11, a preflight counts the folder's
messages per harness subject marker (`UID SEARCH SUBJECT`) against
`EXAMINE`'s `EXISTS` and refuses cases 11-13 if anything is
unaccounted for. The only message this suite ever deletes is the one
case 11 appended. Case 14 proves the mailbox guard itself, offline:
all four write subcommands refuse, at the C level (`imaptest.c`'s
`guard_mailbox()`), to run against `INBOX` -- nonzero exit, before any
connection -- and the drill aims them at `127.0.0.1` port 1 with a
nonexistent netrc, so even a missing guard could not reach a real
server. This suite's own Python driver carries an independent copy of
that rule (`imaptest_write()`), so the "only touch the test mailbox"
rule has two enforcement points, not one. INBOX itself is never
written to anywhere in this suite.

```
revival/tests/imap-protocol-tests
```

## imap-sync-tests

`imap-sync-tests` -- the milestone 3b `imapsync` one-way IMAP mirror's
full acceptance suite (see `revival/doc/claude-history/imap-sync-prompt.md`), packaged
as a durable regression test. It builds `imaptest.test` (used only as
an independent, cross-checking client -- never to drive imapsync
itself) and `imapsync` (`src/ams/msclients/imapsync`), then exercises
the six spec cases. It sends no mail and makes no SMTP connection.

Cases 1, 2, 4a, 5 and 6 mirror `AUIS_TEST_READ_FOLDER` into a fresh
`mktemp -d` scratch mspath root and never write to that folder (only
EXAMINE and FETCH reach it). It should be a small folder set aside for
the purpose: a handful of messages, at least one read and one unread,
at least one with a plain-ASCII Subject. `INBOX` works too, but case 1
then mirrors the whole INBOX and case 5 re-mirrors it, which takes tens
of minutes. With the variable unset these five cases skip and the rest
still run. Cases 3 and 4b need a message to arrive, so they append one
to `AUIS_TEST_FOLDER` under the W-cases' preflight and cleanup rules
(below).

1. Fresh mirror: message count matches EXAMINE's EXISTS (checked
   independently via `imaptest.test examine`, never hardcoded); one
   message (the first with a plain-ASCII Subject) is spot-checked
   for a present caption, a readable body file, and an id matching the
   documented synthesized format (`IMAP` + 14 base32hex characters --
   see the case-insensitive-filesystem note below).
2. Idempotency: an immediate second run must not alter or remove any
   already-mirrored message, and any local growth must be exactly
   accounted for by genuinely new server uids that arrived in the same
   window (checked via an independent EXAMINE on each side of the
   re-run) -- a live mailbox can grow between case 1 and this re-run,
   and that is new mail, not an idempotency violation.
3. Incremental sync: mirrors `AUIS_TEST_FOLDER` into its own scratch
   root, appends one marker message (`IMAP-SYNC-TESTS-INCREMENTAL-`
   subject) via `imap_Append`, then re-runs imapsync until exactly one
   new message appears and it is the marker.
4. Flags mapping, checked by decoding `.MS_MsgDir` snapshot bytes
   directly, independent of imapsync's own code. 4a: for up to 25
   messages of the read folder, the local `AMS_ATT_UNSEEN` bit is the
   inverse of the server's `\Seen` flag (fetched read-only with
   `imaptest.test fetchflags`); skipped unless both read and unread
   messages are present. 4b: case 3's newly arrived marker has
   `AMS_ATT_UNSEEN` set.
5. UIDVALIDITY change drill: corrupts the state file's `uidvalidity`,
   re-runs, and checks for a loud full re-mirror and a correct final
   state. A single message's body fetch or append can legitimately fail
   mid-drill (e.g. a message expunged server-side between SEARCH and
   FETCH); imapsync treats that as a per-message warn-and-skip rather
   than a whole-folder failure, so this case still expects exit 0.
6. cui browse: with mspath extended to the scratch root via a scratch
   `PROFILES` file (never the real `~/preferences`), cui lists the read
   folder and displays case 1's spot-check message. Uses `headers
   <folder> since <date>` (a day before the message's own `Date:`)
   rather than a bare `headers <folder>`, since cui numbers messages
   by session-local display order, not mailbox position -- a bare
   `headers` would bury the message's number thousands deep if the
   read folder is a large one such as INBOX.

Skips
cleanly (rather than failing) when `~/.netrc` has no usable stanza for
`AUIS_TEST_IMAP_HOST`. The real `~/.IMAP/fastmail` mirror root is
never touched -- only the scratch root, removed on exit unless
`IMAPSYNC_KEEP_SCRATCH` is set.

Note for anyone re-running this on a case-insensitive filesystem (macOS
default APFS, as used for this revival): `imapsync`'s synthesized ids
use a fixed 32-character alphabet with no lowercase letters at all
specifically so that two distinct ids can never collide as the same
filename after case-folding -- a real bug found and fixed during this
milestone's Gate 1 testing (see `imap_sync.c`'s `synth_id()` comment).

Cases W2/W3/W4/W7 (added for the writeback milestone's Gate 2) exercise
`imap_sync.c`'s `replay_folder()` -- flags replay, purge replay, the
25-purge safety valve, and the stale-UIDVALIDITY skip -- against their
own fresh scratch root and mailbox, entirely separate from the
read-only cases' mirror above (own tempdir, own `imapsync` run, no
dependency on the read-only pass having completed first):

* **W2 flags round-trip**: appends a test message into
  `AUIS_TEST_FOLDER` via `imap_Append`, mirrors it, fabricates a
  `J1 flags` journal line forcing `AMS_ATT_UNSEEN` off (the
  `ASS_AND_ATTRIBUTES` mask shape `CUI_MarkAsRead` itself would
  produce), replays, and verifies `\Seen` landed server-side via a real
  `imap_prot` FLAGS fetch -- then confirms the journal is fully
  consumed (deleted, cursor zeroed) and a second replay run is a no-op.
* **W3 purge round-trip**: same setup, but fabricates a `J1 purge`
  line and first unlinks the local body file directly (simulating what
  `MS_PurgeDeletedMessages` itself would already have done -- replay
  only ever pushes the removal to the server, it never touches local
  body files, so the local half of "purge locally" has to be done
  explicitly here for a meaningful check). Verifies the uid is gone
  server-side (a real FETCH finds nothing) and that the local mirror's
  message count matches the server's `EXISTS` after the same run's
  mirror pass.
* **W4 safety valve**: fabricates a journal with 26 `J1 purge` lines
  (well past the 25-purge limit) and confirms `imapsync` refuses to
  replay any of it without `-force-purges` (journal left untouched,
  loud log line present, nonzero exit) -- then confirms `-force-purges`
  overrides the refusal and clears it (all 26 fabricated uids lie
  well above the folder's `UIDNEXT`, so none of them can exist).
* **W7 stale-journal drill**: fabricates a `J1 purge` line whose id
  encodes a UIDVALIDITY one more than the folder's real one, and
  confirms it is skipped with the documented loud log line, the journal
  is still fully consumed (cursor advances past the bad line rather
  than getting stuck on it), and a real, correctly-mirrored message
  elsewhere in the folder is left untouched.

W2/W3/W4/W7 fabricate well-formed journal lines directly (following
`msjournal.c`'s documented `"J1 ..."` grammar exactly) rather than
driving a real `cui` session to produce them -- `imap-writeback-tests`
(below) already proves real capture end-to-end, so these cases test
replay in isolation, faster and more deterministically.

Cases W5/W6 (added for the writeback milestone's Gate 3 -- note the
numbering gap after W4/W7 above, evidently reserved for exactly these)
exercise append replay (`replay_append_line()`) and its crash-resume
contract. Unlike W2/W3/W4/W7, append replay needs a real local
native-id body file plus a real `.MS_MsgDir` entry (`MS_GetSnapshot`)
to act on -- there is no safe way to fabricate that from Python without
hand-writing `.MS_MsgDir` binary bytes, so both cases use
`create_local_draft_via_cui()` (a real `cui` "mail" -> compose ->
"draft" session -- `MS_AppendFileToFolder`, no IMAP, no SMTP) for the
one real fixture message each needs:

* **W5 append round-trip**: composes and saves one native-id draft
  directly into `AUIS_TEST_FOLDER` via `cui` (its real capture
  hook produces the `"J1 append"` line for free -- nothing here
  fabricates it), then a plain `imapsync` run (replay+mirror in one
  invocation). Verifies the journal is fully consumed, the native-id
  local copy is gone, exactly one deterministic-id copy exists both
  locally and server-side (`EXISTS` count consistent), and the
  message's on-disk identity has "flickered" exactly as documented --
  the deliberate one-run flicker, not a bug.
* **W6 crash resume**: fabricates a `J1 flags` line that is
  *deliberately never applied* server-side, followed by a real
  `cui`-created native-id append (landing as the journal's second line
  for free, after the fabricated first one). Simulates a crash between
  a successful `APPEND` and its local cleanup/cursor-advance by direct
  state-file surgery: renames `.MS_Journal` to
  `.MS_Journal.replaying`, manually pre-applies the append server-side
  (standing in for "the crashed run's own `APPEND`, which already
  succeeded"), and sets `.MS_IMAPSync`'s `journal_offset` to point
  exactly at the start of the append line. A real `imapsync`
  invocation then resumes from there. Verifies: the already-past
  `flags` line was *not* reapplied (the discriminating proof that
  resume correctly started mid-file rather than restarting from
  offset 0 -- if it had restarted, that line's forced `\Answered` would
  now be set, and it is not); the append is duplicated *exactly once*
  (the one documented accepted exposure, not more, not zero); and the
  run completes cleanly (journal gone, cursor zeroed).

ALL destructive traffic in 3/4b and W2-W7 -- `STORE`/`EXPUNGE`/
`APPEND`/`CREATE`, and every `imapsync`/`cui` invocation that might
touch the mailbox -- is confined to `AUIS_TEST_FOLDER`, created if
absent; neither `INBOX` nor `AUIS_TEST_READ_FOLDER` is ever written
to. Before the first write,
a preflight lists the folder (a read-only `imapsync` mirror into a
throwaway root: with no journal there, `imapsync` only EXAMINEs and
FETCHes) and refuses all W-cases, changing nothing, if any message
lacks a harness subject marker; earlier runs' leftovers are removed by
exact UID so the W-cases start from an empty folder. Cleanup at the
end (pass or fail) removes only marker-subject messages by exact UID.
Enforced in layers: `imaptest.c`'s own `guard_mailbox()` refuses at
the C level regardless of caller, and this file's own
`run_imapsync_wb()`/`imaptest_wb()`/`create_local_draft_via_cui()`
wrappers refuse to be pointed at any other folder, or to write before
the preflight has passed, and refuse any expunge that is not an
explicit UID list. The `cui` draft sessions answer `yes` to `cui`'s
"Are you sure the host ... really exists" / "Proceed with mail
composition anyway" prompts only when those prompts actually appear.

Every case needs `AUIS_TEST_ADDRESS` (the From:/To: of every appended
or drafted message), `AUIS_TEST_IMAP_HOST` and `AUIS_TEST_FOLDER`;
without them the whole suite skips (it has no offline case) and makes
no connection. Cases 1, 2, 4a, 5, 6 also need `AUIS_TEST_READ_FOLDER`.

```
revival/tests/imap-sync-tests
```

## imap-writeback-tests

`imap-writeback-tests` -- milestone 4's Gate 1 capture/suppression
suite for `msjournal.c` and its four hook sites in `src/ams/libs/ms/`
(`altsnap.c`, `purge.c`, `clonemsg.c`, `apndfile.c`). See
`revival/doc/claude-history/imap-writeback-prompt.md`. Gate 1 scope: local capture
into a per-folder `.MS_Journal` file and the `MSJournal_Suppress(1)`
`imapsync` sets at startup. As of Gate 2, `imapsync`'s own
`replay_folder()` also *acts on* a pending `.MS_Journal` on every
ordinary run, so this suite's "suppression" re-run step is now a real
write path, not read-only. **This suite works only in a dedicated
scratch folder, `AUIS_TEST_FOLDER`** (see the 2026-07-23 incident in
`imap-writeback-REPORT.md`: an earlier version mirrored a real,
pre-existing folder, `INBOX/1-Admin/keys`, and once Gate 2's replay
code existed, this suite's own case 1 + suppression re-run permanently
deleted one real message from it via a genuine `UID STORE`/`UID
EXPUNGE`; and a later version's cleanup ran `expunge 1:*`, deleting
every message in the folder). Every write this suite performs -- the
`cui`-driven local mutations, the journal they produce, every
`imapsync` run that might replay that journal, and this suite's own
`APPEND` seeding and cleanup -- is confined to that folder, enforced by
`assert_folder_is_sandbox()` in addition to `imaptest.c`'s own
`guard_mailbox()` at the C level. Before any write, a preflight lists
the folder (read-only `imapsync` mirror into a throwaway root) and
refuses the run, changing nothing, if any message lacks a harness
subject marker; earlier runs' leftovers are removed by exact UID. The
suite then seeds two throwaway `\Seen`-flagged messages of its own (via
`imap_Append`/`imaptest.test append`, the same mechanism
`imap-sync-tests`' W-cases use) and, on exit, pass or fail, removes
only harness-created messages, by exact UID.

Case 1 (the only case at Gate 1):

1. Preflight/seed: create `AUIS_TEST_FOLDER` if absent, verify it holds
   only harness-created messages (removing leftovers by UID), then
   `APPEND` two throwaway messages (pre-marked `\Seen`) so the fresh
   mirror has the two messages this case needs.
2. Fresh mirror into a `mktemp -d` scratch root (never the real
   `~/.IMAP`), confirming `.MS_Journal` does not exist right after --
   imapsync's own append writes must never journal.
3. A scripted `cui` session (scratch `PROFILES`, never the real
   `~/preferences`) attempts `type 1` (mark-read; a no-op since message
   1 was seeded `\Seen` already -- proving the hook adds no spurious
   record when nothing actually changes), then `delete 2` (the
   `ASS_OR_ATTRIBUTES` path), `undelete 2` (the `ASS_AND_ATTRIBUTES`
   path), `delete 2` again, and `purge`. `.MS_Journal` is asserted to
   contain exactly the four expected lines, byte for byte,
   independently recomputed in Python from the documented OR/AND-mask
   grammar (not by re-trusting `msjournal.c`'s own encoding).
4. Suppression, two ways -- resolved into two separately-checked
   properties (2026-07-23's "suppression-semantics fix", see
   `imap-writeback-REPORT.md`): **replay** (an ordinary `imapsync` run
   right after capture must consume the pending journal for real --
   file removed, cursor zeroed) and **suppression** (a *forced* re-run,
   with the scratch `.MS_IMAPSync` state file's `highestmodseq`
   deliberately invalidated so a real flags-refresh pass genuinely
   re-applies real `MS_AlterSnapshot` calls from real FETCH data, must
   not spuriously create a *new* journal entry, checked against the
   now-empty baseline replay left behind, not the stale pre-replay
   content).
5. **Case 5 (Gate 3): append round-trip.** `run_cui_append()` composes
   a fresh message via `cui`'s "mail" command and saves it as a draft
   directly into `AUIS_TEST_FOLDER` (`SEND_SAVEDRAFT` ->
   `MS_AppendFileToFolder`, no IMAP, no SMTP) -- a genuinely native-id
   local message. A single `imapsync` run (replay+mirror in one
   invocation) is verified to: consume the resulting `"J1 append"`
   line; leave the local mirror with exactly one deterministic-id copy
   (the native-id copy gone); and leave the server with exactly one
   matching message (`EXISTS` consistent with the local count before +
   1). Uses `cui`'s compose+save-as-draft path rather than a literal
   "copy" -- see `run_cui_append()`'s own docstring for why (both
   directions of a two-folder copy hit `MS_CloneMessage`'s own
   id-collision guard, `EMSALREADYTHERE`).
   The scripted `cui` sessions answer `yes` to `cui`'s "Are you sure
   the host ... really exists" / "Proceed with mail composition anyway"
   prompts only when they actually appear (expect-style), and stop
   rather than type ahead if any expected prompt does not show up.
6. Cleanup: removes only harness-created messages (marker subjects,
   plus the UIDs this run's own `APPEND`s reported) by exact UID, run in
   a `finally` block so it happens whether the cases above pass or
   fail. Never a whole-folder expunge.

The acceptance case repeats preflight, seeding and cleanup on its own.
Skips cleanly (rather than failing) when any of `AUIS_TEST_ADDRESS`,
`AUIS_TEST_IMAP_HOST` or `AUIS_TEST_FOLDER` is unset (no connection is
made), when they differ from the C-hard-coded values above, or when
`~/.netrc` has no usable stanza for the host. Leaves its scratch root
in place on exit (path printed) for inspection.

```
revival/tests/imap-writeback-tests
```

## html-parse-tests

`html-parse-tests` -- Gate 2 regression suite for `htmlpart.c`/
`htmlpart.h` (`src/ams/libs/shr`, `src/ams/libs/hdrs`), the tokenizer/
sanitizer that is Stage 1 of the HTML-mail-rendering project (see
`revival/doc/html-mail-rendering-design.md`). Mirrors
`mime-display-tests`' structure and driver-invocation style for its
sibling module, `mimepart.c` -- built the same way, via a standalone
ANSI C driver (`htmlparttest.test`, `TestingOnlyTestingRule`) that
prints `KEY: value` lines for this script to parse. Entirely offline.

Two kinds of fixtures: synthetic HTML this suite writes itself into a
fresh temp directory on each run (allowlist/attribute/style/entity/
wrapper cases, and the deep-nesting regression case), and the
fixture corpus committed at `revival/tests/html-synth/` (synthetic
mail bodies reproducing real messages' structure; read-only
here -- this suite never writes into that directory), used for the
malformed-markup and full-corpus-smoke cases.

Cases:

1. **DOCTYPE/comments don't corrupt nesting**: a leading `<!DOCTYPE
   html>` and HTML comments are recognized and skipped without
   becoming an unpoppable entity -- the exact `htmlview` bug class
   this project exists to not repeat -- and content around/inside
   them still parses and nests correctly.
2. **Deep nesting, well-formed and deliberately unclosed**: 6000
   levels of nested `<div>`, both matched and never-closed, parse to
   completion without crashing. This is the regression test for the
   design doc's "No fixed size caps" decision: `htmlpart_Parse()`
   tracks open elements with an explicit heap-allocated stack rather
   than per-level C recursion, and `htmlpart_Free()` frees the result
   the same way, so neither building nor freeing a several-thousand-
   level-deep tree can blow the C stack. (Tried by hand up to 200,000
   levels during development, in ~50ms; the committed case uses 6000
   to keep the suite fast.)
3. **Dropped elements keep surrounding content**: `script`, `style`,
   `iframe`, `object`, `embed`, and `form` (with `input`/`select`/
   `button`/`textarea` inside it) are all dropped with their contents
   -- including a `<` inside embedded JS/CSS, which must not desync
   the tokenizer or swallow a real subsequent tag -- while `<p>`
   markers immediately before and after each survive untouched.
4. **href scheme allowlist**: `http:`/`https:`/`mailto:` hrefs
   survive; `javascript:`, `file:`, a bare relative path, and a bare
   `#fragment` are all stripped (the `<a>` tag itself survives, just
   without `href`).
5. **style property filtering**: only `color`/`background-color`/
   `font-weight`/`font-style`/`text-decoration` survive a
   `style="..."` attribute, canonicalized into that fixed order
   (not source order), last-value-wins on a repeated property (a
   second `color:` overrides the first); anything else in the value
   (`font-family`, a `-webkit-*` property) is dropped entirely.
6. **Unknown wrapper preserves children**: an unrecognized element
   produces no node of its own, but its children attach to *its*
   parent rather than being dropped with it -- the design doc's
   explicit anti-`<!DOCTYPE>`-bug rule for unrecognized constructs.
7. **Attribute allowlist per element**: `img`'s `src`/`alt`/`width`/
   `height`, `table`/`td`/`th`'s `colspan`/`rowspan`/`border`,
   `font`'s `color`/`size` survive; `class`/`id`/`onclick` and any
   attribute not on a given element's specific list do not, even on
   an element (like plain `<p>`) that keeps no attributes of its own
   at all besides `style`.
8. **Entity decoding**: named entities (`&amp;`/`&lt;`/`&gt;`/
   `&quot;`, plus Latin-1 accented-letter and currency names like
   `&eacute;`/`&pound;`), numeric decimal and hex entities
   (`&#169;`/`&#xE9;`) all decode correctly; an unrecognized entity
   name passes through verbatim rather than being guessed at or
   dropped.
9. **Malformed table tags, fixtures s07/s08**: the two
   fixtures with mismatched `<table>`/`</table>` counts (one extra
   open, one extra close -- opposite imbalance directions) parse
   without crashing and produce a non-collapsed tree, not an empty or
   corrupted one.
10. **Corpus smoke**: all 16 fixtures in
    `revival/tests/html-synth` parse cleanly (no crash, no
    nonzero exit) in one pass.

```
revival/tests/html-parse-tests
```

## html-totext-tests

`html-totext-tests` -- Gate 2 regression suite for `htmltext.c`/
`htmltext.h` (`src/ams/libs/shr`, `src/ams/libs/hdrs`), Stage 2 of the
HTML-mail-rendering project (see
`revival/doc/html-mail-rendering-design.md`): the plain-text renderer
that walks the tree `htmlpart_Parse()` (Stage 1, tested by
`html-parse-tests` above) produces. Built and driven the same way as
`html-parse-tests` -- a standalone ANSI C driver (`htmltexttest.test`,
`TestingOnlyTestingRule`) that prints `KEY: value` header lines plus
the rendered text itself framed by `BEGIN-TEXT`/`TEXTLEN`/`END-TEXT`
markers (rendered mail text is real Latin-1 output, not guaranteed
valid UTF-8, so this script captures the driver's stdout as raw bytes
and decodes the framed payload as Latin-1 rather than relying on
Python's default UTF-8 text mode). Entirely offline.

Two kinds of fixtures, same split as `html-parse-tests`: synthetic
HTML this suite writes itself into a fresh temp directory on each run
(table/list/link/image/whitespace/nesting cases), and the fixture
corpus committed at `revival/tests/html-synth/` (synthetic; read-only here),
used for the full-corpus-smoke case and a couple of fixture-specific
spot checks.

Cases:

1. **Corpus smoke**: all 16 fixtures render to non-empty,
   non-crashing plain text in one pass, with no literal `<tag>`
   markup surviving into the output -- deliberately excluding
   `<a href` from that check, since fixtures 06/11/14 share a
   mailing-list footer that *quotes* `<a href=...>` as literal
   instructional text (entity-escaped in the source HTML, correctly
   entity-decoded back to literal text by this renderer, same as any
   browser would show it) -- real content, not a leftover-tag bug.
2. **Fixture spot checks**: two fixtures checked for specific
   expected substrings in their rendered output -- a link's URL
   appearing in `text (url)` form, a `mailto:` link, an image alt
   placeholder -- not full golden-file comparison, but stronger than
   "didn't crash" for a couple of real, messy documents.
3. **Table degrades to sequential text**: a `<table>` with two rows of
   two cells each renders as one cell's text per line, in document
   order, with no leftover `<td>`/`<tr>` markup and no attempt at
   column alignment.
4. **Unordered list markers**: `<ul><li>` items get `- ` markers, one
   per line, no blank line between items.
5. **Ordered list numbering**: `<ol><li>` items get sequential `N. `
   markers restarting at 1 for each new `<ol>`, including a nested
   `<ol>`/`<ul>` inside a list item (numbering/markers restart under
   the nested list; nested items also pick up extra indent).
6. **Links show text and URL**: `<a href>` renders as `text (url)`; a
   `mailto:` link and an image-only link (no visible text besides the
   image placeholder) are both covered.
7. **Images show alt placeholder**: `<img alt="...">` renders
   `[image: alt text]`; `<img>` with no alt (or an empty one) renders
   `[image]`.
8. **Nested blocks, no excessive blank lines**: several levels of
   `<div><div><p>...</p></div></div>` nesting collapse to a single
   blank line between paragraphs, never a run of 3+ newlines anywhere
   in the output, regardless of how many block elements end at the
   same tree position.
9. **Whitespace collapsing**: a document with copious insignificant
   inter-tag whitespace (newlines/tabs/runs of spaces the way real
   mail template HTML is actually formatted) renders clean,
   single-spaced text with no doubled spaces and no stray blank lines
   from the whitespace itself.
10. **`<br>`/`<hr>`**: `<br>` forces a line break (`<br><br>` a blank
    line); `<hr>` renders a visible separator line, paragraph-broken
    from its surroundings.
11. **`<pre>` preserves internal whitespace**: text inside `<pre>` is
    copied through without whitespace collapsing, while still being
    paragraph-broken from surrounding content.
12. **`<title>`/`<head>` suppressed**: a `<title>...</title>` inside
    `<head>` never appears in the rendered output, even though it
    survives as a node in the Stage-1 tree (see
    `htmlpart.h`/`htmltext.h`'s "read, not rendered" note).

```
revival/tests/html-totext-tests
```

## html-render-tests

`html-render-tests` -- layout regression suite for `htmlatk.c`
(`src/atkams/messages/lib`), the styled ATK renderer behind `messages`
and `htmlprv`. It builds `htmlatktest.test`, renders each `r*` fixture
in `html-synth/` with `htmlatktest.test dump`, and checks the dump: the
order of rows and each row's background color, fixed height and split.
Entirely offline. The dump loads no images, so image sizing isn't
covered; open the fixtures in `htmlprv` to see each rule drawn.

1. **Colored band row** (`r01`): a textless 4px colored row is kept as
   a band of that color and height (Amazon's order tracker).
2. **Empty colored cells** (`r02`, item 7 of the old roadmap, `revival/doc/claude-history/roadmap-2026-12-28.md`): an empty colored
   cell beside text keeps its color; with no width it is a 1px column,
   with `width="8"` an 8px one.
3. **Colored spacer row** (`r03`): a `height="16"` `bgcolor` spacer
   keeps its height and color.
4. **`<div>` paragraph spacing** (`r04`, old roadmap item 12): no blank
   line between `<div>`s, one between `<p>`s, and one for a `<div>`
   margin of 8px (or 6pt, or half an em) or more.
5. **Divider rule** (`r05`): a cell holding only an empty `<p>` with a
   `border-top` is a 1px rule of the border's color.
6. **Spacer `<div>`** (`r06`): a `<div>` with a pixel height and only
   `&nbsp;` is a gap of that height, not a line of text.
7. **Inline-block columns** (`r07`): MJML's `display:inline-block`
   percentage columns render as one row, split 30/70.
8. **Background colors** (`r08`): the `background` shorthand,
   one-color gradients (alpha blended onto white), a real gradient's
   fallback `background-color`, and an image background (no color).
9. **Blockquote quote depth** (`r09`, old roadmap item 13): each run's
   count of enclosing `QuoteBar` styles, the number of bars drawn
   beside it, for a nested reply chain and a quote inside a list. The
   bars themselves are drawn, not dumped.

```
revival/tests/html-render-tests
```

## play-tests

`play-tests` -- regression suite for the `play` class
(`src/atk/music`), which the piano controller and Ness scripts play
through (see `revival/doc/play-sound-design.md`). It makes no sound:
`play.o` is linked with `playback_file.c`, which writes samples to
files, into a `play.do` of the suite's own, put ahead of the installed
one on `CLASSPATH`, and driven by `playtest` (built as `src/atk/music/play`).

1. **Lengths**, exact in frames: articulation (`MN`, `ML`, `MS`), a
   dot, tempo, a final rest, three notes in a row, both voices' release
   tails, a final `M`, and `N0`/`V0` as silence.
2. **Tones**: 440 Hz and middle C in both voices, checked for pitch,
   length, peak level, and ending at zero.
3. **Chords**: `Chord` queues and does not clip; `Strike` goes to the
   overlay path.
4. **Piano score**: a score in `pcontrol`'s format (the four notes
   saved in `piano.txt`, a rest, and a louder, longer C), through
   `Sequence`, checked for length and the saved notes' pitches.
5. **Tuning**: the `NoteFreq` table for all four temperaments: A is
   440 Hz, equal temperament is exact, octaves are 1200 cents (1199 in
   meantone), Just C differs from equal C.
6. **CoreAudio** (macOS): `playbacktest.c` drives the real backend with
   all-zero samples and the suite checks its timings: queueing,
   overlapping, the full overlay pool, Stop. It needs an output device
   but makes no sound; `--no-device` skips it.

```
revival/tests/play-tests
revival/tests/play-tests --no-device
```

The GUI is checked by hand: open `build/lib/arbiters/piano.txt` in `ez`
(and the AMS demo's piano message in `messages`), click Go, set Volume
to low, click Replay, and play some keys. `play-tests --write-score
FILE` writes the suite's score fixture, for the piano's Read button.

## rtf-tests

`rtf-tests` -- regression suite for `2rtf` (ez to RTF) and `rtf2` (RTF
to ez), the converters in `src/contrib/mit/2rtf` and
`src/contrib/mit/rtf2` (built with `RTF_ENV`). It runs both from
`build/bin` on fixtures it writes itself, under `MallocScribble` and
`MallocGuardEdges` and a 30 second alarm, and uses macOS's `textutil` as
the independent RTF reader and writer. It skips with a message when
`textutil` is missing, and starts no GUI program.

1. **ez to RTF**: the output is balanced, 7-bit RTF; `textutil` reads
   back the text, accents, bold, italic, bold italic, a bold heading, a
   larger and a smaller size, underline and a left indent. A document
   with an embedded inset, one with stray braces and a truncated one all
   finish without a hang and with balanced braces.
2. **RTF to ez**: TextEdit-style RTF made by `textutil` from an HTML
   fixture (headings, bold, italic, a list, size changes, accents, an
   em dash, curly quotes) becomes a datastream with one
   `begindata`/`enddata` pair, balanced braces, every style built in or
   defined first, and the text and its styles present. A truncated file
   and a file that is not RTF end cleanly.
3. **Round trip**: ez to RTF to ez keeps the words in order, and the
   bold, italic and indent.
4. **Semantic styles and notes**: a hand-written Word-style RTF (a style
   sheet with Normal, Title, heading 1, heading 2 and a custom name with
   spaces, paragraphs that repeat the style's own formatting) becomes
   `\majorheading{`, `\heading{`, `\subheading{` and a defined, applied
   custom style, with no `\bold{\bigger` inside a heading and a balanced
   datastream. `2rtf` writes its template, style and stylesheet notes as
   `{\*\atk...}` ignorable destinations, so `textutil` shows none of
   them, and an ez document with headings and custom styles keeps every
   word and the ez style names through ez to RTF to ez. Files with the
   older hidden-text notes (`{\v STYLE: x}`) still read. The word
   retention of `build/doc/FAQ.ez`, `build/doc/atk/table.doc` and
   `build/help/ez.help` through the round trip is printed as an `INFO`
   line, and counts as a check only when it reaches 100%.

```
revival/tests/rtf-tests
```

Known losses the suite does not hide: an embedded inset's datastream
comes out as plain text (so words inside a table or similar inset are
lost in the retention figures), `rtf2` turns on/off toggles such as `\b0` into
"close everything", and Windows punctuation outside Latin-1 becomes
ASCII (`--`, quotes). The GUI side (opening the `rtf2` output in `ez`,
the `2rtf` output in TextEdit and Word) is checked by hand; see
`revival/doc/claude-history/rtf-activation-REPORT.md`.
