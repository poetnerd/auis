# binary-dist REPORT

## 1. Status

Stopped at **Gate 1** (manifest and classification). Gates 2 and 3 not started.

## 2. What was done

- Read the playbook, `binary-dist-prompt.md`, `binary-dist-design.md`.
- Surveyed `build/` (3,980 files: bin 93, etc 12, lib 325, dlib 406, doc 207,
  help 207, X11fonts 49, include 929, build 1221, desc 510, config 20,
  `.MESSAGES` 1; `examples/` and `man/` are empty directories).
- Wrote `revival/dist/runtime.manifest` (rule format documented at its top)
  and `revival/dist/mkdist` (POSIX sh + awk; only `--check` so far).
- `revival/dist/mkdist --check build` (from the tree root):

```
included:         1216 files      44452677 bytes (42.4 MB)
excluded:         2764 files      24220269 bytes (23.1 MB)
unclassified:        0 files             0 bytes
```
  Exit 0. The first run found 13 unclassified files (`lib/help.index/` is a
  directory, not a file; `lib/templates` is a symlink to `tpls`); fixed in the
  manifest, no catch-all added. Every file directly under `bin/`, `etc/`, `lib/`
  is named by its own rule (lib directories by `dir/` rules).
- Both files `fossil add`ed. `binary-dist-session.diff` written (`fossil diff -N`).
  Nothing under `src/` or `build/` touched; nothing committed.

## 3. Findings: classification

Excluded, per the prompt/design: `include/ config/ build/ desc/`, `lib/*.a`
(36 archives; the `*` crosses `/`, so this also covers `lib/atk/*.a`),
`lib/genstatl/`, `lib/null/`, `etc/bison.simple`, `etc/bison.hairy`,
`etc/AndrewSetup`, `bin/sendmail`, the twelve inset-building tools
(`class cregister createcon createinset genmake genstatl gentlex makedo mkparser
bison-split chtest fdbbdf`), `.MESSAGES/` (all: only `.SubscriptionMap`
exists as a file; `demo/` is an empty directory because gendemo is disabled
in the Imakefile).

Included: `dlib/atk/` (405 `.do` plus `index`), `doc/`, `help/`, `X11fonts/`,
72 programs in `bin/`, 7 files in `etc/`, and everything named in `lib/`.
`lib/help.index/` (the help index directory, H0..H10, V11.1) is included.

### Classifications I was unsure of (my own additions beyond the prompt)

1. **`.CKP` files excluded** (`exclude *.CKP`): `lib/ness/demos/calc.d.CKP`
   is a checkpoint written 2026-12-23 20:32 by a test run, not installed by the
   build. Excluded by pattern so any future stray checkpoint is caught too.
2. **`etc/amsdemo`, `etc/gendemo`, `help/gendemo.help` excluded.** `amsdemo`
   opens `$ANDREWDIR/.MESSAGES/demo`, which is empty (gendemo disabled, hangs).
   `gendemo` is the broken script. Reverse this if a pre-generated demo folder
   is to ship (design step 7 "perhaps"); then `.MESSAGES/demo` content would
   need its own includes.
3. **Bellcore/SunOS metamail helpers excluded**: `showaudio`,
   `sun-audio-file.csh`, `sun-to-mime.csh` (design asked to check; they need
   `audiotool`, `uudecode`, Bellcore hosts `greenbush`, `/u/andrew/phone-sau`),
   plus on the same grounds `audiocompose` and `audiosend` (use `/dev/audio`,
   `/usr/sony`), `mailserver` (Bellcore ftp mail server, hard-coded
   `thumper.bellcore.com`, CR/LF line endings) and `patch-metamail`
   (Bellcore maintainer script). Their help files excluded too:
   `showaudio.help audiocompose.help audiosend.help patch-metamail.help`.
   **Consequence:** `etc/mailcap` (kept, metamail reads it) still lists
   `showaudio`, `audiocompose`, `sun-to-mime.csh`, `sun-audio-file.csh`; a
   message with audio content would try a missing program. Same as before on
   a Mac (they could not work), but the mailcap lines could be dropped.
   `audiocompose`/`audiosend`/`mailserver` are beyond what the prompt listed:
   please confirm.
4. **Help for excluded programs also excluded**: `class.help`, `cres8et.help`,
   `genmake.help`, `genstatl.help`, `null.help`. Design section 1 calls
   shipping help for absent programs a 1990s failure. `class.help` is the
   one I hesitate over: it documents the Class language, useful reading. Also
   `class.chng` and `insets.help`, `setup.help` etc. stay and may mention
   these tools; `help.aliases` still has aliases for them (`createinset`,
   `generic`, `prototype`, `null`... -> `cres8et`/`null`), which will now
   lead to "no such help file". Proposed fix (not done): drop those alias
   lines in mkdist's help.aliases pass in Gate 2.
5. **`bin/sys` included**: a Mach-O program I could not identify (no usage
   string); it is built by the normal tree, so I left it in.
6. **`bin/mailto-hebrew` included** (design only lists it as holding a path):
   works under `/usr/local/andrew`, a niche feature, harmless.
7. **`bin/arb`, `lib/arbiters/`, `bin/runadew` included** per design; whether
   they work without headers is a Gate 2/3 check.
8. **`doc/` kept whole**, including programmer docs (`ImakeMacros.d`,
   `SetUp.ref`, `doc/atk/*`) and `doc/contrib/mit`. Per design (help links into
   it); I did not try to trim developer-only documents.
9. **Symlinks**: `bin/*` links to `runapp`/`cuin` are relative and stay; 
   `lib/templates -> tpls`, `lib/tpls/*.tpl`, `doc/atk/adew/*.doc` are
   relative symlinks. Absolute-target symlinks only exist in the excluded
   `config/` (checked). The `@` extended-attribute flags on some files in
   `build` (e.g. libs, `lib/arbiters/*`) are not preserved by the checker;
   Gate 2 should consider `tar` xattr handling (`COPYFILE_DISABLE=1`).
10. **Empty directories** `examples/` and `man/` are not represented (no files),
    so they will not appear in the package. `.MESSAGES/` likewise.
11. `lib/Hello` (1989 welcome mail) and `lib/flames`, `lib/samples`,
    `lib/zip/samples` etc. included as ordinary runtime data.
12. The `mkdist` size excludes directories and counts a symlink as its own
    link length; 42.4 MB is below the design's ~49 MB estimate mainly because
    of the extra exclusions above.

`mkdist --check` also prints a "note: no file matches <rule>" line for any
rule that matches nothing, to expose manifest drift; there are currently none.

## 4. Files touched

- `revival/dist/runtime.manifest` (new, fossil add)
- `revival/dist/mkdist` (new, fossil add; `--check` only; run OK on `build`)
- `binary-dist-session.diff` (tree root)

## 5. Open questions

- Confirm items 2, 3, 4 above (demo launcher, extra Bellcore helpers, help
  and alias handling).
- The mailcap lines for excluded helpers.

## Notes on these instructions and tools

- No command was denied.
- The playbook's one-command-per-Bash rule for tree changes was followed;
  `mkdist` itself uses `rm -rf` only on its own `mktemp` work directory.
- Prompt says "from the tree root, relative path": works; the manifest is found
  relative to the script, and `MKDIST_MANIFEST` can override it.
- Pattern semantics (`*` crosses `/`) are a deliberate simplification; the
  prompt left the format open.
- Design section 5 says `etc/amsdemo` holds `$(DESTDIR)`; it is now excluded.
  The design's list of excluded bin tools omits `audiocompose`, `audiosend`,
  `mailserver`, `patch-metamail`; suggest adding them if confirmed.
- Roadmap/design edits proposed: none beyond the above.

## Suggested runtime checks for wdc

Gate 1 has no runtime changes. Check the classification yourself with:

```
cd /Users/wdc/src/AUIS/trunk
revival/dist/mkdist --check build
```
GUI smoke test of the unpacked package comes with Gate 2/3.

---

# Gate 2 (stopped here)

Status: Gate 2 done; stopped. Gate 3 not started.

## Manifest corrections applied (orchestrator review of Gate 1)

- `bin/typescript` excluded (out of scope); `dlib/atk/tscript.do`/`tscripta.do` stay.
- `etc/gendemo`, `etc/amsdemo`, `help/gendemo.help` now included; `.MESSAGES/` stays excluded.
- `mkdist --check build`: included 1218 files (42.4 MB), excluded 2762, unclassified 0.

pipescript vs. typescript, from source: `tscript.c` opens a PTY for typescript
(`GetPtyandName`, line ~1284, plus the termios/TIOCNOTTY/PTYSETM handling).
pipescript (`pscripta.c`) calls `typescript_CreatePipescript(stdin, outfile, TRUE)`;
in `tscript.c` ~1246-1283 the `pipescript` flag takes a separate branch that
uses the supplied stdin/stdout FILEs, before the `GetPtyandName` call. So
pipescript does not use a PTY. It shares the `tscript.do` class code but not the
PTY path that typescript crashes in (not run; no GUI).

## mkdist source summary (`revival/dist/mkdist`, POSIX sh + awk)

- `--check <tree>`: as Gate 1. `classify()` converts manifest globs to regexes in awk.
- `<tree> <outdir>`: (1) check, stop on unclassified; refuses if `<outdir>/andrew`
  exists. (2) `tar -T <included list>` piped to `tar -xp` (COPYFILE_DISABLE=1), so
  symlinks and modes survive; the tree is only read. (3) in the copy only:
  - `help/help.aliases`: strips the `[ \t]*!...` field from non-comment lines (the
    `helpdb.c` reader ends the original-name field at `\n`, `!` or tab, so the
    result reads the same, comment lines starting `#`/`!` untouched); drops
    aliases whose original name has no file with that base name in `help/`.
  - `etc/mailcap`: removes entries (continuation lines joined) whose command, or a
    `compose=/edit=/print=/test=` command, is a program named by an
    `exclude bin/NAME` manifest rule.
  - OpenSSL: discovers Mach-O files (via `file`/`otool -L`) linking
    `/opt/homebrew/.../libssl|libcrypto`; any other Homebrew dependency is an error.
    Copies the two libs to `lib/`, `install_name_tool -change` to
    `@loader_path/<up>/lib/<name>` per file, `-id @loader_path/<name>` on each lib,
    libssl's libcrypto reference changed, then `codesign --force --sign -` on the four
    users and both libs (no runtime option, no entitlements; no denial occurred).
  - `VERSION` (check-in id/date from `fossil info`, build date, placeholders for
    release name/number), `INSTALL`, `README` (stubs for now), `postinstall` (stub)
    as `etc/postinstall`.
  (4) `tar --uid 0 --gid 0 --numeric-owner -czf` rooted at `andrew/` with
  COPYFILE_DISABLE=1. Name: `auis-RELEASE-NAME-TBD-macos-arm64.tar.gz`.
- Side files written next to the package (not in it): `help.aliases.dropped`,
  `mailcap.dropped`, `openssl-users.txt`.
- Two bugs found and fixed while testing: a shell variable clobbered across
  function calls (sh has no locals), and `die` inside a pipeline subshell not
  stopping the build; the loops now read from files.

## Results (run in the scratchpad `binary-dist/run2`, unpacked into `binary-dist/unpack`)

- Package: 13,679,928 bytes compressed (13.7 MB); unpacked 50,112,304 bytes of
  file data (51.7 MB by `du`), of which the bundled OpenSSL is about 5.6 MB.
- Mach-O files: 438; `codesign --verify --verbose` passed for every one; none
  references `/opt/homebrew`. OpenSSL users found by discovery: `bin/cuin`,
  `bin/imapsync`, `etc/nns`, `dlib/atk/amsn.do`; references now
  `@loader_path/../lib/libssl.3.dylib` (`../../lib` for the `.do`), libs carry
  `@loader_path/...` ids and libssl points at `@loader_path/libcrypto.3.dylib`.
- help.aliases: 66 alias lines dropped (list in `help.aliases.dropped`). Only about
  10 relate to the excluded help (`cres8et` 5, `null` 3, `genmake` 2); the rest
  (`sh`, `mp`, `aix-port`, `mxproc`, `rcs`, `malloc`, `csh`, ...) were already
  dead in the build because no help file of that name exists. Remaining source
  paths in the file: none (`grep '!/'` empty).
- mailcap: 4 entries removed (`audio/*`, `audio/basic`, `x-sun-attachment`,
  `audio-file`).
- `lib/help.index/*`, `lib/help.programs`, `lib/help.overviews` do not name
  genmake/genstatl/createcon (grep).
- Headless smoke test (HOME scratch, `ANDREWDIR`=unpacked copy), `ez2pdf` on
  `revival/tests/print-tests/text/`: inset-chart 8094 bytes, inset-fig-all 5612,
  eq-inline 1546; the same run against `build` gave identical sizes.
- `bin/imapsync` with no arguments (scratch HOME, no `.netrc`): starts and loads
  both libraries, then stops at "netrc lookup ... failed" without contacting any
  server; it prints no usage text. `bin/cuin -h` starts and reports its own
  "Unrecognized command" (libraries load).
- No GUI program was run; nothing written outside the scratchpad and `revival/dist/`.

## Things that surprised me / proposals

1. **Certificate store (important, not fixed; needs src/).** The bundled
   `libcrypto` has `/opt/homebrew/etc/openssl@3/cert.pem` (and `certs`) compiled in
   as its default CA location, and `src/overhead/mail/lib/tlscon.c:131` verifies
   with `SSL_CTX_set_default_verify_paths`. On a machine without Homebrew every
   TLS connection (IMAP, SMTP) will fail certificate verification. Options:
   `tlscon.c` falls back to `SSL_CTX_load_verify_locations(ctx, "/etc/ssl/cert.pem", NULL)`
   (macOS ships that file), or the launching scripts set `SSL_CERT_FILE`.
   Needs a decision and a real test on a machine with no Homebrew. Also, the
   bundled libs contain `/opt/homebrew/...` strings (config dir, engines, modules);
   Gate 3's scan will flag them.
2. `imapsync` has no usage output when run bare; "starts and loads libraries" is
   all that can be confirmed.
3. `ez2pdf` smoke test: the compiled-in default ANDREWDIR in the copy is still the
   checkout path (expected for this test build); `ANDREWDIR` in the environment
   points the programs at the copy, but I did not separately prove that no file was
   read from `build/` (Gate 3 scan will show the text files that name it).
4. Tarball rooted at `andrew/` with uid/gid 0; the packaged symlinks relative.
5. No command was denied at Gate 2.

## Suggested runtime checks for wdc (Gate 2)

From a native Terminal, scratch location, not /usr/local:
```
mkdir -p ~/scratch/auis-test && cd ~/scratch/auis-test
tar -xzf <scratchpad>/binary-dist/run2/auis-RELEASE-NAME-TBD-macos-arm64.tar.gz
ANDREWDIR=$PWD/andrew PATH=$PATH:$PWD/andrew/bin HOME=$PWD/home ez
ANDREWDIR=$PWD/andrew PATH=$PATH:$PWD/andrew/bin HOME=$PWD/home help
```
(mkdir `home` first; GUI check of ez, help, messages and `launch` is the real
smoke test; with the checkout's own compiled-in path this is only meaningful
for programs that honour ANDREWDIR.)

---

# Gate 3 (stopped here)

## Decision applied: OpenSSL is not bundled (wdc, 2026-12-24)

`mkdist` no longer copies libssl/libcrypto, runs `install_name_tool` or
re-signs anything. In its place `check_links` fails the build if any Mach-O
file in the copy references anything but `/usr/lib/*`, `/System/*`, `/opt/X11/*`
or exactly `/opt/homebrew/opt/openssl@3/lib/libssl.3.dylib` /
`libcrypto.3.dylib` (a `.do` file's own name as its install name is accepted).
Run `run4` (fresh outdir): 436 Mach-O files; OpenSSL users: `bin/cuin`,
`bin/imapsync`, `dlib/atk/amsn.do`, `etc/nns`. Package: 11,050,182 bytes
compressed (11.1 MB); 44,443,896 bytes unpacked (45.0 MB by `du`).
Re-checks on the unpacked run4: `codesign --verify --verbose` passed on all 436
Mach-O files; ez2pdf PDFs 8094 / 5612 / 1546 bytes (inset-chart / inset-fig-all /
eq-inline), identical to the `build` run; `imapsync` starts and reaches its
netrc lookup (scratch HOME, no server contacted); `cuin -h` starts.
The earlier cert.pem problem goes away (system/Homebrew `ca-certificates`).

## postinstall (`revival/dist/postinstall`, installed as `etc/postinstall`)

POSIX sh. Resolves its own folder with `pwd -P`; requires
`cd /usr/local/andrew && pwd -P` to equal it (so a symlink works); otherwise
explains the symlink option and exits 1. Missing `/opt/X11/lib/libX11.6.dylib`:
message and exit 1. Missing Homebrew `libssl.3.dylib`: warning, continues. Writes
`etc/AndrewSetup` (ThisDomain from argument or prompt on a tty, else the marked
placeholder `SET-YOUR-MAIL-DOMAIN-HERE`; `AMS_OnlyMail: No`) via a temp file, never
overwriting an existing one; a domain with characters other than letters, digits,
`.` and `-` is refused. Test mode: `AUIS_POSTINSTALL_SKIP_LOCATION=1` skips only
the location check. Tested against the unpacked copy (see the Gate 3 message): no
override (exit 1, symlink advice); override with a domain (wrote file, exit 0);
second run (left alone); no domain (placeholder + warning); bad domain (refused,
exit 1); OpenSSL missing (warning, exit 0) and XQuartz missing (exit 1), each
tested on a copy of the script with that path changed. The real symlink case could
not be tested without writing `/usr/local`.

## mkdist --scan <dir> <expected-prefix>

`strings -a` over every non-symlink file. Reports PATH (`/Users/`, `/private/`,
`/tmp`, `/opt/homebrew` except `/opt/homebrew/opt/openssl@3`), ANDREWDIR (absolute
path with an `andrew*` component not under the expected prefix) and PERSONAL
(login name, `fossil user default`, `$EMAIL`, `$AUIS_TEST_ADDRESS` and their domain,
`$MKDIST_SCAN_TERMS`, as whole words, ignoring occurrences inside the expected
prefix); references under the expected prefix are counted per file. Exit 1 on any
finding.

Run on unpacked run4 with the checkout's `build` path as the prefix: 956 findings.
- PATH (500 hits, all `/tmp`): runtime temp-file names such as `/tmp/class.dmp`
  (372, in every program with the class loader), `/tmp/cuims.log`,
  `/tmp/menudbg_direct.log`, `/tmp/plumber_stats`, plus `/tmp` in scripts and
  documents. No `/Users`, `/private` or other `/opt/homebrew` hits outside the
  expected prefix.
- ANDREWDIR (451 hits): historical paths in docs/help (`/usr/andrew/...`,
  `/afs/andrew.cmu.edu/...`) and compiled-in defaults in programs
  (`/usr/andrew/etc/AndrewSetup` as a fallback config location in 20 programs,
  `/afs/andrew.cmu.edu/usr0/bb/.MESSAGES` mail-path defaults in cuin, imapsync,
  eatmail, `/andrew-inset` MIME type strings). INSTALL and VERSION name
  `/usr/local/andrew`, which is the real expected prefix.
- PERSONAL (5 files): `wdc` in 1990-91 credit comments (`lib/gnu.atkinit`,
  `lib/tmac/tmac.acc`, two help files, `doc/atk/text/txtstvec.doc`) and a joke
  comment in `bin/ez2ps`; the old address `wdc@athena.mit.edu` appears in them. No
  other login, domain or address.
- Under the expected prefix: 37 files, 71 references (the test-build's install
  path in 17 programs, 10 `.do`, 5 help-link documents, etc.), all replaced in the
  real release build.
Full output: scratchpad `binary-dist/scan.out`.

## Open points

- Proposed: the 1990s credit comments mention `wdc@athena.mit.edu`; this is
  historical authorship, not a leak, but you may want to keep or scrub them.
- The `/tmp/cuims.log` and `/tmp/menudbg_direct.log` names suggest debug logging
  to a fixed `/tmp` path; not a packaging matter.
- INSTALL tells users to run postinstall with `sudo` (the package is unpacked as
  root); if you prefer, unpack with a user-owned `/usr/local/andrew`.
- Suggested design doc edit: none beyond the 2026-12-24 OpenSSL change already made.

## Notes on these instructions and tools

- No command was denied in Gate 3.
- The prompt says the scan flags a "mail domain": there is no reliable source for
  it in the environment, so the scan uses `$EMAIL`, `$AUIS_TEST_ADDRESS` and
  `MKDIST_SCAN_TERMS`; none of them was set to a domain here, only the login
  name was searched (3 terms).
- `mkdist` writes `openssl-users.txt` next to the package (outside the tarball).

## Suggested runtime checks for wdc (Gate 3)

On a scratch copy (not /usr/local):
```
mkdir -p ~/scratch/auis-test/home && cd ~/scratch/auis-test
tar -xzf <scratchpad>/binary-dist/run5/auis-RELEASE-NAME-TBD-macos-arm64.tar.gz
AUIS_POSTINSTALL_SKIP_LOCATION=1 andrew/etc/postinstall example.org
export ANDREWDIR=$PWD/andrew HOME=$PWD/home PATH=$PATH:$PWD/andrew/bin
ez ; help ; messages ; launch
```
The real install test needs the release build in /usr/local/andrew and a machine
with only XQuartz and openssl@3 from Homebrew: unpack, `sudo
/usr/local/andrew/etc/postinstall`, run ez, help, messages (IMAP), launch, a Ness
demo, ez2pdf; repeat with /usr/local/andrew as a symlink.
