# Binary distribution design

This document is the plan for a binary distribution of AUIS: one
installable ANDREWDIR that a customer unpacks and runs without building
from source. It covers how the Andrew Consortium made its binary
releases, how the current build compares with them, the design, and how
AUIS's run-time loading affects code signing on macOS.

Project status, including which of the problems in section 5 are still
open, lives in `roadmap.md` (Projects → Binary distribution), not here.

---

## 1. What the old releases did

The Andrew Consortium shipped binary releases of 6.3 (1994–95) and 7.5
(1996). The archive (`bin-dist/` and `dist-6.3.1/` beside this
checkout, not in the repository) records how to *install* those
packages, but nothing records how they were *made*. No script,
Imakefile target or document builds them, and `dist-6.3.1/` holds only
the six source tarballs. The 6.3 and 7.5 packages themselves show the
method:

1. Build normally into `DESTDIR`. The 95Spring newsletter calls the 6.3
   "full" package "the full ~40MB /usr/andrew tree that results when
   building Andrew." Its binaries are dated Sep 1994.
2. Add files written by hand, dated Mar–Apr 1995, that no build makes:
   - `etc/complete-setup`, a csh script run after unpacking. It runs
     `doindex` over `dlib/atk`, rebuilds `lib/help.index` with
     `mkindex`, merges the per-package
     `lib/help.{overviews,programs}.<pkg>` lists, and sets the mail
     domain in `AndrewSetup`.
   - `bin/runapp.faker`, which refuses to run until `complete-setup`
     has been run.
   - `sample.preferences`, `README.install`, `bin/auishelp` (one line:
     `$ANDREWDIR/bin/help $*`), and the `lib/global.*init` files for
     bush, help, messages and typescript.
3. Tar subsets of the tree from hand-kept lists. The 6.3 packages
   (`wp`, `src`, `mail`, `doc`, `full`) each repeat the `wp` core. The
   7.5 packages (`w`, `h`, `i`, `m`, `d`, `a`) don't overlap, are rooted
   at ANDREWDIR itself, and assume `/usr/local/andrew` as the default
   install location. The split served different kinds of customer.

The hand-kept lists drifted. The 6.3 SunOS package left out
`lib/arbiters`, which had to be shipped separately afterwards, and the
packages shipped help files for programs they didn't include (`champ`,
`chimp`, `alink`, `play`).

`config/loginstall` was meant for exactly this kind of record: it wraps
`install` and logs each file's source and destination to
`$DESTDIR/doc/InstallLog`. It gets installed, but no rule in 6.3.1, 6.4,
8.0 or trunk ever calls it.

---

## 2. trunk/build compared with the 6.3 "full" package

SunOS `auis63S3-full.tgz`; trunk measured 2026-12-23.

| | 6.3 full | trunk/build |
|---|---|---|
| Files | 1,137 | 3,980 |
| Size | 34 MB | 76 MB |

**What trunk has that 6.3 didn't ship.** About 2,700 build, developer
and revival-tooling files:

- `include/` (929 files, 13 MB), 18 static `lib/lib*.a` libraries, and
  `config/` (20 files).
- `build/` (1,221 `.lls`/`.ols`/`.ref` class-registration records that
  `register.csh` writes for `genstatl`). 6.3.1 wrote the same files and
  left them out of the packages.
- `desc/` (510 files, 7 MB): the class-signature database that
  `ansify --build-db` writes (`porting-assessment.md`). This is revival
  tooling, not part of AUIS.
- About 200 more `.do` files (406 in all). In 6.3, core classes such as
  `text`, `view`, `im` and `lpair` lived only inside `runapp`; trunk
  also installs them as `.do` files. The rest are new insets: zip,
  `calc`, `sched`, `png`, the print devices, and the HTML viewer
  classes.
- 30 more programs (93 in `bin/`), among them `ez2pdf`, `imapsync`,
  ADEW and the inset-building tools.
- Fonts are compiled `.pcf` (49, including `con10`/`con12`) rather than
  `.bdf` source (43).

**What 6.3 had that trunk lacks.**

- Programs: none. Everything CMU's build turned on is built or
  deliberately left out (`roadmap.md` → Programs not yet built);
  `gestures` is the one possible later project.
- The hand-written files from section 1, step 2. Of these, `auishelp`
  is now built.
- A pre-generated `.MESSAGES/demo` folder (24 messages, from
  `gendemo`).

---

## 3. Design

1. **One runtime package; source by clone.** The package holds what a
   user needs to run every in-scope application. It leaves out headers,
   static libraries, Imake config and build records. Developers, and
   customers who want to write insets, clone the repository
   (`fossil clone` or the GitHub mirror) and build the whole tree as
   `quickstart.md` describes; `genmake`, `genstatl` and `createinset`
   are not supported against a binary install.
2. **Platform and dependencies.** macOS on arm64 only, to start.
   - Required: XQuartz (`libX11` and `libXft` from `/opt/X11`).
   - Required for mail: Homebrew's `openssl@3`, used by `cuin`,
     `imapsync`, `amsn.do` and `etc/nns`, which link
     `/opt/homebrew/opt/openssl@3/lib`. Decided 2026-12-24, instead of
     bundling a copy: Homebrew keeps OpenSSL patched (a bundled copy
     would be frozen at build time), and its `ca-certificates`
     dependency provides the certificate store that `tlscon.c` loads
     with `SSL_CTX_set_default_verify_paths`. (A bundled Homebrew build
     would have looked for certificates under `/opt/homebrew` and found
     none on a Mac without Homebrew.) Users install both requirements
     with `brew install --cask xquartz` and `brew install openssl@3`.
     Without OpenSSL, `ez`, `help` and the other non-mail programs
     still work. MacPorts' OpenSSL lives in `/opt/local` and is not
     supported. JPEG is linked in statically.
   - System, nothing to install: zlib, AudioToolbox (`play`), and
     `mandoc` (`toez` on mdoc man pages).
   - Optional: Ghostscript (PostScript figures in printing) and ispell
     (spelling).
3. **Install location: `/usr/local/andrew`, and only there**
   (decided 2026-12-23). It is the 7.5 default, so `PATH` is the only
   setting a user must change. The distribution build sets
   `DEFAULT_ANDREWDIR_ENV` to it in `site.h`, on a clean rebuild.
   `INSTALL` says that no other location is supported (section 5
   explains why). To keep AUIS on another disk, make `/usr/local/andrew`
   a symlink to it. This is how MIT Athena ran AUIS, where fixing every
   build-time copy of ANDREWDIR was too hard; on macOS `/usr/local` is
   not protected by System Integrity Protection, so no system image
   needs changing.
4. **Build in place, not into a staging folder.** The install rules
   write the install location into the tree as plain text, not only into
   binaries (section 5), and no script after unpacking can fix compiled
   paths. So the release build runs `make World` with `DESTDIR` set to
   `/usr/local/andrew` itself, on a build account that can write there
   and has no other AUIS install. `mkdist` then tars that tree. The
   class index (`doindex`) and `lib/help.index` are already correct for
   that location.
5. **One manifest, checked against the tree.** `revival/dist/mkdist`
   reads a manifest of include and exclude patterns, and fails if any
   installed file matches neither. That catches the 1990s failures
   (a forgotten directory; help shipped for a program not in the
   package) and anything a new build starts installing. Excluded:
   - `include/`, `lib/lib*.a`, `config/`, `build/`, `desc/`;
   - `lib/genstatl`, `lib/null` (the `createinset` template), and
     `etc/bison.simple`/`bison.hairy`;
   - `etc/AndrewSetup`, which in a build tree holds the builder's own
     mail domain; the post-install script writes the customer's;
   - the inset-building tools in `bin/`: `class`, `cregister`,
     `createcon`, `createinset`, `genmake`, `genstatl`, `gentlex`,
     `makedo`, `mkparser`, `bison-split`, `chtest`, `fdbbdf`.

   Kept: `doc/`, because help documents link into it
   (`linkins.help` → `doc/atk/linkinset/`). Estimated size about 49 MB
   uncompressed. `mkdist` also strips the `!<source directory>` field
   from the 383 lines of `help/help.aliases`: `help` ignores it
   (`helpdb.c` stops reading a line at `!`), but it records the
   builder's source path.
6. **Post-install script.** A short POSIX `sh` script, run once:
   - check that XQuartz is installed;
   - check that it is running from `/usr/local/andrew` (or a symlink
     there), since no other location is supported;
   - write `etc/AndrewSetup` if there is none, with the user's mail
     domain and `AMS_OnlyMail: No` (without it, mail defaults to
     `AMS_OnlyMail: Yes`). `revival/tools/write-andrewsetup` works only
     inside a checkout, so the script carries its own version.

   Because the indexes ship correct, the 1995 `runapp.faker` guard is
   no longer needed.
7. **Hand-written files.**
   - A customer `README`/`INSTALL`, including how to get the source.
   - `sample.preferences`.
   - Any `lib/global.*init` files still wanted. Probably
     `global.bushinit`, `global.helpinit` and `global.messagesinit`;
     not `global.typescriptinit`, since typescript is out of scope.
   - Perhaps a pre-generated demo mail folder.
8. **Fonts.** `con10`/`con12` are installed by the build (2026-12-19).
   Users do not need `xset fp+`: `xim.c` adds `$ANDREWDIR/X11fonts`
   to the server's font path at startup. *Found 2026-12-31:* when an
   AUIS program starts XQuartz, XQuartz's `10-fontdir.sh` resets the
   path during startup, and on the first start after an XQuartz update
   the reset can come after the program's addition. Three later cold
   starts were correct, so this is documented (INSTALL, `quickstart.md`
   "Font path setup": quit and restart) rather than fixed. Considered
   and set aside: a `~/.xinitrc.d` script (one per user) and re-checking
   the path before each font lookup (three places in the code).
9. **Format and signing.** A `.tar.gz` that unpacks into
   `/usr/local/andrew`, plus the post-install script; a macOS `.pkg`
   (`pkgbuild`, with the script as its `postinstall` step) later if
   needed. Binaries stay signed ad hoc, as the linker signs them, with
   **no hardened runtime**. A free Apple developer account cannot
   notarize, so users clear the quarantine mark that a browser download
   sets: `xattr -dr com.apple.quarantine /usr/local/andrew`. Section 4
   explains why this also keeps user-built extensions working, and what
   a notarized release would need.
10. **Verification.** Install on another machine, or in a separate
    macOS account (a scratch `HOME` is not enough: the mail system finds
    the home folder from the account database, not `$HOME`), with no
    checkout and Homebrew holding only `xquartz` and `openssl@3` (no
    development tools). Run `ez`, `auishelp`, `messages` (local mailbox and
    IMAP), `ez2pdf` against the golden PDFs, `launch` and the tour, and
    a Ness demo. Load a user-built `.do` through `CLASSPATH`. Repeat
    the smoke test with `/usr/local/andrew` as a symlink to another
    disk. Scan every file in the package for the builder's home
    directory or any path other than `/usr/local/andrew`.

---

## 4. Code loading and signing

Checked 2026-12-23, with a trial on a scratch copy of the build.

**How code is loaded.** The Darwin loader
(`src/overhead/class/machdep/darwin/doload.c`) is plain
`dlopen(path, RTLD_LAZY)` followed by `dlsym` for one entry point per
class, `<class>__GetClassInfo`. The class system finds `.do` files
through `dlib/atk/index` and the `CLASSPATH` environment variable, so
users can load `.do` files from their own folders.

- Programs that contain the loader: `runapp` (every ATK application;
  `ez`, `help`, `messages` and the rest are links to it), `doindex`,
  `convertraster`, `ppm2atkimage`, `xwd2atkimage`, and the developer
  tools `createcon` and `chtest`.
- Every `.do` lists `dlopen` among its imports only because the
  class-system code is linked into each one; no `.do` loads others
  itself. The `.do` files are built with `-undefined dynamic_lookup`
  and get their symbols from `runapp` at load time.
- `CLASS_CTRAMPOLINE_ENV` (`darwin/system.h`) is not code generation:
  it makes class lookup go through `dlsym`, and the old trampoline
  table (`darwin/classproc.c`) is an unused stub.

**What the hardened runtime would restrict, and doesn't find.**

- Nothing in trunk sets or reads `DYLD_*` or `LD_LIBRARY_PATH`.
- No shipped binary or `.do` imports `mprotect`, `vm_protect`,
  `MAP_JIT` or the JIT write-protect calls. Ness interprets its own
  compiled form; it does not generate machine code.
- Many components start other programs (`system`, `popen`, `execvp`:
  printing, filters, mail, `bush` and others). The hardened runtime
  does not restrict that.

**Files changed after installation.** No code file changes. The
post-install script writes `dlib/atk/index` (only `doindex` writes it;
the run-time loader only reads it), `lib/help.index` and
`etc/AndrewSetup`. These are data files; a standalone program's
signature covers only its own file. Preferences are written in the
user's home folder. Upgrades and patches must install new files rather
than copy over existing signed programs, which can get them killed
(`runtime-debugging-guide.md`: use `install -m 755`, never `cp` over
an existing binary).

**Trial result (ad hoc, 2026-12-23).** `ez2pdf` on three print-test
documents (`inset-fig-all`, `inset-chart`, `eq-inline`):

| `runapp` signature | Result |
|---|---|
| Ad hoc, as built | All three PDFs written |
| Ad hoc + hardened runtime | `runapp` aborts at launch: dyld rejects `/opt/X11/lib/libX11.6.dylib` ("mapping process and mapped file (non-platform) have different Team IDs") |
| Ad hoc + hardened runtime + `com.apple.security.cs.disable-library-validation` | All three PDFs written, the same sizes as the first row |

XQuartz's libraries are signed with XQuartz's own Team ID
(`NA574AWV7E`). Library validation accepts only Apple's libraries and
ones with the program's own Team ID, so it rejects them before any
`.do` is loaded. A real Developer ID would hit the same mismatch.

**Consequences.**

- **This release:** ad hoc, no hardened runtime. Library validation
  does not apply, so XQuartz loads, and user `.do` files on `CLASSPATH`
  work.
- **A future notarized release** (paid developer account) must enable
  the hardened runtime and give `disable-library-validation` to every
  shipped program that links XQuartz: `runapp`, `doindex`,
  `convertraster`, `ppm2atkimage`, `xwd2atkimage` and `atkatoms`.
  Entitlements apply only to programs, not to the `.do` files they
  load. That entitlement also lets user-built `.do` files load, so
  supporting extensions costs nothing extra. Sign every `.do` with the
  Developer ID. Homebrew's OpenSSL is not signed with our Team ID, so
  `cuin`, `imapsync` and `nns`, which link it but not XQuartz, need the
  same entitlement. The trial was ad hoc
  (no Team ID); confirm with the real Developer ID before such a
  release.

---

## 5. Problems the design must handle

Which of these are still open is tracked in `roadmap.md`.

- **Install paths written into text files.** Besides the compiled
  default (in 19 programs and 9 `.do` files, which the distribution
  `site.h` fixes), the install rules write `$(DESTDIR)` into:
  - `help/linkins.help` and the `doc/atk/linkinset/*.d` documents
    (their link targets);
  - `etc/amsdemo`;
  - `bin/arb` (the `lib/arbiters/Arb` path);
  - `bin/shownonascii` (the `X11fonts` path);
  - `bin/mailto-hebrew`;
  - `etc/bison.simple`.

  Building in place (section 3, step 4) makes these right for
  `/usr/local/andrew`. Installed anywhere else, with `ANDREWDIR` set,
  they would still point to `/usr/local/andrew`. Decided 2026-12-23:
  support only `/usr/local/andrew` (or a symlink there) and say so in
  `INSTALL`, rather than change those files. The same issue affects
  anyone who moves a self-built tree.
- **`bin/sendmail` shadows the system one.** It is a 1990s script that
  opens a `messages` compose window (and writes to `/dev/console`). If
  `$ANDREWDIR/bin` comes before `/usr/sbin` on `PATH`, any program that
  runs `sendmail` opens a window instead of sending mail. Leave it out
  of the package, or rename it, and tell users to add `$ANDREWDIR/bin`
  to the end of `PATH`. A self-built tree has the same problem.
- **SunOS-era metamail helpers.** `showaudio`, `sun-audio-file.csh` and
  `sun-to-mime.csh` are written for SunOS audio. Check whether they do
  anything useful on macOS; otherwise exclude them.
- **The tour's console button.** In `launch`, the button promises a
  console window that never appears, since console is not built.
  Customers would see this. Handled in `launchapp.c`: a button is shown
  only if its program is installed in `$ANDREWDIR/bin`. The typescript
  button was removed, since typescript is out of scope.
- **ADEW without headers.** With headers excluded, `createcon` (which
  generates C) and the other inset-building tools cannot work, so the
  manifest leaves them out. `arb` and `runadew` stay, and need a check
  that they work without headers.
- **Source route.** "Clone and build" depends on `quickstart.md`
  staying correct for an outsider on a fresh clone: the Homebrew
  packages, the `site.h` path (`DEFAULT_ANDREWDIR_ENV`), and the
  `config/Makefile` `BASEDIR` caveat.
- **Versioning.** The package needs a release name and number, and a
  record of the trunk check-in it was built from. Section 6 is the
  design (decided 2026-12-27).

---

## 6. Version numbers

Decided 2026-12-27. Three numbers, each with one job.

| Number | Example | Job | Changes |
|---|---|---|---|
| ATK version | `9.0` | Lineage and stability | Rarely |
| Release identifier | `2026.12.0` | Which customer drop | At each release |
| Application version | `messages 8.5` | What changed in one application | At a release, when that application changed visibly |

### 6.1 ATK version

- Stored in `lib/atkvers.num` (source `src/atk/atkvers/atkvers.num`);
  every application prints it at start-up, and bug reports quote it.
- **9**: the revived C line. It continues the 6.x C code line; CMU's 7.x
  and 8.0 were a separate C++ effort, and 9 orders after everything an
  Andrew user knew without implying descent from 8.0.
- **Second number**: as in the old `atkvers.doc`, 0 means not yet
  stable. ATK stays **9.0** while the planned volatile projects run
  (asynchronous HTML image manager, per-message IMAP, mouse dragging and
  scroll wheel, gestures); **9.1** is the first release called stable.
- The old rules go: the first number no longer follows the MIT X tape
  release, and the old third number ("internal releases") is replaced by
  the release identifier. `atkvers.doc` is rewritten to say so.

### 6.2 Release identifier

- Form `YYYY.M.N`, month unpadded: `2026.12.0`, a second drop that month
  `2026.12.1`, then `2027.1.0`. `sort -V` and package tools compare it
  numerically.
- Assigned when a release is cut, not kept in a file in trunk (it would
  go stale between releases): `mkdist --release 2026.12.0 <tree> <outdir>`.
- `mkdist` writes it into `lib/release.num` (one line, read at
  start-up), `VERSION` (with the ATK version, the check-in and the build
  date), and the package name `auis-2026.12.0-macos-arm64.tar.gz`.
- The release check-in is tagged `auis-2026.12.0` in fossil, matching
  the existing `auis-6.3.1` tag.

### 6.3 Development builds

A tree that is not a release has no `lib/release.num`. Instead the end
of every full build records the source it came from:

- A folder of its own, `src/buildstamp`, listed last in the top-level
  `SUBDIRS`, so it is visited at the end of `make World` and of a
  top-level `make dependInstall`, and by no rebuild of another folder.
  Its install step runs `mkbuildstamp`, which writes `lib/buildstamp`.
  (A rule in the top-level Imakefile cannot do it: the template appends
  the folder recursion after the Imakefile's own rules, so any such
  rule runs first.)
- The stamp is the **check-in**, not the build time: the check-in's
  timestamp (readable, and the same in the GitHub mirror, whose commit
  hashes differ from fossil's) and its short ID, with `+` if there were
  uncommitted changes (`fossil changes`; from a git clone, `git log -1`
  and `git status --porcelain`). For example `2026-12-24 04:13 UTC
  d03f620b0c+`. Neither available (a tarball): `unknown source`.
  `fossil info` succeeds outside a checkout too, so the script tests for
  its `checkout:` line rather than its exit status.
- It names the last full build's source. A later partial rebuild, for
  example after `fossil update`, does not refresh it, so after one the
  stamp can name an older check-in than some binaries.
- A failed full build still writes it (the folder loop carries on past
  failures); it means "last full build attempt".

### 6.4 The start-up line

`application__PrintVersionNumber` (`atk/basics/common/app.c`) prints:

- Release: `Starting ez (Version 7.0, AUIS 2026.12.0, ATK 9.0); please wait...`
- Development: `Starting ez (Version 7.0, AUIS development 2026-12-24 04:13 UTC d03f620b0c+, ATK 9.0); please wait...`
- Neither file: `AUIS development, unknown source`.

`lib/release.num` wins over `lib/buildstamp`. `app.c` is in
`atk/basics`, which `runapp` links statically: the change needs a
`runapp` relink.

### 6.5 Application versions

Kept, and made meaningful from now on.

**Current values** (shipped applications):

| Application | Version | Set in |
|---|---|---|
| `ez` | 7.0 | `atk/ez/eza.c` |
| `ezprint` | 7.0 | `atk/ezprint/ezprinta.c` |
| `help` | 7.2 | `atk/help/src/helpsys.h` |
| `messages` | 8.5 | `atkams/messages/lib/msgsvers.h` |
| `toez` | 7.0 | `atk/toez/toeza.c` |
| `rofftext` | 7.0 | `atk/rofftext/rofftxta.c` |
| `runadew` | 7.0 | `atk/adew/runadewa.c` |
| `pipescript` | 7.2 | `atk/typescript/pscripta.c` |
| `launch` | 1.0 | `atk/launchapp/launchapp.c` |
| `bush` | 1.0 | `atk/bush/bushapp.c` |
| `chart` | 1.0 | `atk/chart/chartapp.c` |
| `org` | 1.0 | `atk/org/orga.c` |
| `lt` (zip) | 1.0 | `contrib/zip/utility/ltapp.c` |
| `datacat` | 1.1 | `atk/datacat/datacata.c` |

`nessrun` reports the Ness syntax level (`CURRENTSYNTAXLEVEL`,
`CURRENTMODIFICATIONLEVEL` in `ness.ch`), which follows the language;
it is not bumped by these rules.

**Where `messages`' version shows besides the start-up line**: the
"Messages 8.5" heading of the folders window, the `sendmessage` window
title, and every message sent, as `Received: from Messages 8.5-N via
MS...` (`ams/libs/ms/submsg.c`), passed in by `msgsa.c`
(`ams_CUI_SetClientVersion`). Bumping it shows in sent mail, which is
intended.

**Rules.** Minor number: a change a user would notice. Major number: a
big change. Bug fixes alone: no bump; the release identifier covers
them.

**Release-time check.** Part of cutting a release: a script lists the
applications whose source folders changed since the previous release
tag (`fossil diff` between tags, mapped through the table above), and
for each one the release manager decides whether to bump. The script
does the remembering; nothing relies on remembering to bump during
development.

**One-time catch-up at the first release.** The numbers have not moved
since the early 1990s. Candidates, to be confirmed against the
script's list then:

- `messages`: HTML mail, IMAP and SMTP, PDF printing, the header display
  options. A major bump (9.0).
- `ez`: PDF and PostScript printing, Xft text, many fixes.
- `help`: man pages through `rofftext`.
- `toez`: man pages, `.ce N`, options after the input file.
- `launch`: buttons only for installed programs, the tour's `dict.n`.
- `ezprint`: the new printing.

### 6.6 Work to do

1. `atkvers.num` to `9.0`; rewrite `atkvers.doc`.
2. The top-level build-stamp rule (6.3).
3. `app.c` start-up line (6.4), and the `runapp` relink.
4. `mkdist --release` writing `lib/release.num`, `VERSION` and the
   package name (6.2).
5. The release-time check script (6.5), and the catch-up at the first
   release.
6. A release checklist: run the check, bump, commit, tag, full build
   into `/usr/local/andrew`, `mkdist --release`.
