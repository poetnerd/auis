# Task: binary distribution tooling (manifest, `mkdist`, post-install, `INSTALL`)

Read `revival/doc/sonnet-playbook.md` first. This is a **debug
session** in `/Users/wdc/src/AUIS/trunk`. Task name for the report:
`binary-dist`.

## Why

A customer wants a binary distribution of AUIS. The design is
`revival/doc/binary-dist-design.md`; read all of it before starting,
especially section 3 (the design) and section 5 (the problems). The
decisions that bind this task:

- One **runtime** package. No headers, static libraries, Imake config
  or build records; developers clone the source instead.
- It installs at `/usr/local/andrew` and nowhere else (or a symlink
  there). Other locations are not supported.
- macOS arm64; XQuartz required; OpenSSL bundled.
- Signed ad hoc, **no hardened runtime**; users clear the quarantine
  mark.

The real release build (a full `make World` into `/usr/local/andrew`)
is wdc's and is **not** part of this task. You build and test the
tooling against a copy of `trunk/build`, whose files carry the
checkout path instead of `/usr/local/andrew`. That is expected; it is
why the path scan in Gate 3 takes the expected prefix as an argument.

## What to create

All new files go under `revival/dist/` (create it; `fossil add` each
file). Scripts are POSIX `sh`, not csh or bash-only.

- `revival/dist/runtime.manifest`: the include and exclude patterns.
- `revival/dist/mkdist`: builds the package from an installed tree.
- `revival/dist/postinstall`: shipped in the package as
  `etc/postinstall`, run once by the user after unpacking.
- `revival/dist/INSTALL` and `revival/dist/README`: shipped at the top
  of the package, for customers.

`mkdist` must **never modify the tree it reads.** It copies the
included files into a work directory and changes only the copy.

## Gate 1: manifest and classification

1. Write `runtime.manifest`. Choose a simple line format and document
   it at the top of the file: patterns are paths relative to ANDREWDIR,
   each line marked include or exclude. Rule: a file matching any
   exclude pattern is excluded; otherwise a file matching an include
   pattern is included; a file matching neither is an **error**.
   Exclusions are listed in design section 3, step 5. In addition,
   exclude:
   - `etc/AndrewSetup` (it holds the builder's own mail settings;
     `postinstall` writes the customer's);
   - `bin/sendmail` (design section 5);
   - `.MESSAGES/.SubscriptionMap` and anything else under `.MESSAGES`
     that a build or a test run wrote, as opposed to what an Imakefile
     installs (check `src/ams/demo/Imakefile`);
   - `dlib/atk/index` **is included**: the class index ships.
   Check every exclusion against design section 5 and against what the
   programs that stay need at run time. Example: `doc/` stays because
   help documents link into it.
2. Write `mkdist` with a `--check` mode:
   `revival/dist/mkdist --check <tree>` lists every file under `<tree>`
   (regular files and symlinks; directories are implied) and prints
   counts of included, excluded and unclassified files, then lists the
   unclassified ones. It exits non-zero if any file is unclassified.
3. Run it on `build` (from the tree root, relative path) and refine the
   manifest until nothing is unclassified. Do not add a broad catch-all
   include to get there: every top-level directory and every file
   directly under `bin/`, `etc/` and `lib/` should be deliberately
   classified.

**Gate 1 report:** the manifest, the final counts, the total size of
the included files, and a list of every classification you were unsure
of, with your reasoning. Then stop.

## Gate 2: building the package

`revival/dist/mkdist <tree> <outdir>` (no `--check`):

1. Runs the check from Gate 1; stops on any unclassified file.
2. Copies the included files into `<outdir>/andrew`, keeping symlinks
   as symlinks (`bin/ez` → `runapp` and the rest) and file modes.
3. In the copy only:
   - Removes the `!<source directory>` field from each line of
     `help/help.aliases` (design section 3, step 5). Confirm from
     `src/atk/help/src/helpdb.c` that the result reads the same.
   - Bundles OpenSSL. Find every file that links Homebrew's
     `libssl`/`libcrypto` (`otool -L`; today `bin/cuin`,
     `bin/imapsync`, `dlib/atk/amsn.do`, `etc/nns`, but discover them,
     don't hard-code them). Copy the two libraries into
     `andrew/lib/`. Change each reference with `install_name_tool
     -change` to an `@loader_path`-relative path correct for that
     file's own directory. Set each library's own install name
     (`-id`), and fix `libssl`'s reference to `libcrypto`. Then
     re-sign every changed file and both libraries ad hoc:
     `codesign --force --sign - <file>`. **Do not** use
     `--options runtime` or any entitlement. If any `codesign` command
     is denied, stop and report it; do not look for another way.
   - Writes `andrew/VERSION`: the trunk check-in id and date (from
     `fossil info`) and the build date. The release name and number
     are undecided; leave a clear placeholder.
   - Copies in `INSTALL`, `README` (Gate 3 writes their final text; a
     stub now is fine) and `postinstall` as `etc/postinstall`.
4. Writes `<outdir>/auis-<placeholder>-macos-arm64.tar.gz`, rooted at
   `andrew/`, so that `tar -xzf <file> -C /usr/local` creates
   `/usr/local/andrew`.

Run it with `<outdir>` in your session scratchpad (subfolder
`binary-dist/`), never inside the tree.

**Verify** on the unpacked copy in your scratchpad:
- `otool -L` on every bundled-OpenSSL user shows no `/opt/homebrew`
  path; `codesign --verify --verbose` passes on every Mach-O file in
  the copy (report any failure).
- Headless smoke test, with a scratch home folder and the copy as
  ANDREWDIR, for example:
  `HOME=<scratch>/home ANDREWDIR=<copy>/andrew <copy>/andrew/bin/ez2pdf
  revival/tests/print-tests/text/inset-chart.ez <scratch>/chart.pdf`.
  Also `inset-fig-all.ez` and `eq-inline.ez`. Each must write a PDF;
  compare sizes with the same run against `build`.
- Run `<copy>/andrew/bin/imapsync` with no arguments (or its help
  option, if it has one) and confirm it starts and prints usage rather
  than failing to load a library. Do not connect to any server.
- Do not launch GUI programs (`ez`, `help`, `messages`, `launch`,
  `runapp`).

**Gate 2 report:** the `mkdist` source summary, the package size
(compressed and unpacked), the verification output, and anything that
surprised you. Then stop.

## Gate 3: post-install, path scan, customer documents

1. **`postinstall`** (installed as `etc/postinstall`). It:
   - checks it is running from `/usr/local/andrew`, allowing for
     `/usr/local/andrew` being a symlink. If not, it says only
     `/usr/local/andrew` is supported, explains the symlink option, and
     exits non-zero;
   - checks XQuartz is installed (`/opt/X11/lib/libX11.6.dylib`); if
     not, it says where to get it;
   - writes `etc/AndrewSetup` if there is none, never overwriting an
     existing one. Base the content on `revival/tools/write-andrewsetup`
     (which works only inside a checkout) and on the "AndrewSetup
     settings" section of `quickstart.md`. `ThisDomain` is the user's
     mail domain: take it from an argument, or ask, and write a clearly
     marked placeholder if neither is given. Set `AMS_OnlyMail: No`;
   - prints what to do next: `PATH`, the quarantine command, XQuartz.

   It must be safe to run twice. Test it against your unpacked copy
   with a test mode or environment override that skips only the
   `/usr/local/andrew` location check; say how you did it.
2. **Path scan.** Add `revival/dist/mkdist --scan <dir> <expected-prefix>`:
   search every file in `<dir>` (text and binary, `strings` for Mach-O
   files) for absolute paths under `/Users/`, `/private/`, `/tmp/` or
   `/opt/homebrew`, and for any path that starts like an ANDREWDIR but
   is not `<expected-prefix>`. Print each hit with its file. Also flag
   the builder's login name, mail domain and e-mail address, read from
   the environment and `fossil user default`, wherever they appear, so
   no personal details ship. Run it on your unpacked copy with the
   checkout's `build` path as the expected prefix and report what is
   left. Hits against `/Users/.../trunk/build` are expected in this
   test (the real release build replaces them); everything else is a
   finding.
3. **`INSTALL` and `README`.** Written for customers: people who use
   Unix and X11 but have never seen AUIS or this project. Plain,
   complete and short. `INSTALL` covers:
   - requirements: macOS on Apple silicon, XQuartz; optional
     Ghostscript and ispell;
   - unpacking into `/usr/local` (needs `sudo`), clearing the
     quarantine mark, running `etc/postinstall`;
   - **only `/usr/local/andrew` is supported**, with the symlink
     option for keeping it on another disk;
   - `PATH`: add `/usr/local/andrew/bin` at the **end**, and why
     (AUIS ships some 1990s program names that would shadow system
     commands);
   - first commands to try: `ez`, `help`, `messages`;
   - where the source is (`fossil clone https://poetnerd.com/wdc/auis`
     or `git clone https://github.com/poetnerd/auis.git`) and that
     building insets of your own needs the source tree;
   - uninstalling (remove the folder).

   `README` says in a few paragraphs what AUIS is and what is in the
   package, and points to `INSTALL`. Use `quickstart.md`,
   `auis-overview.md` and the archive's 7.5 `INSTALL` style as sources;
   do not invent features, and check each claim against the build.

**Gate 3 report:** both documents in full, the scan output, the
`postinstall` test output. Then the playbook's end-of-session steps.

## Constraints

- No full build (`make World`, `make dependInstall` at the top), and
  nothing written to `/usr/local`.
- Never modify `build/`. Work on copies in your scratchpad.
- No changes under `src/`. If something in `src/` needs changing,
  describe it in the report instead.
- Do not edit `roadmap.md` or `binary-dist-design.md`; put proposed
  changes to them in the report.

## STOP

Write `revival/doc/claude-history/binary-dist-REPORT.md` in the
playbook's report format and `binary-dist-session.diff` in the tree
root (`fossil diff -N`). Include a **"Notes on these instructions and
tools"** section: anything in this prompt, the playbook or the design
doc that was unclear, wrong, missing or in your way, including any
command you were not permitted to run. Include the playbook's
"Suggested runtime checks for wdc", with exact commands, among them a
GUI smoke test of the unpacked package. Then stop and say you have
stopped.
