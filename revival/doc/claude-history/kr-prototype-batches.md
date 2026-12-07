# K&R prototype pass: batches

Directories under `src/` with untyped `static T f();` forward declarations (2026-12-07 census, 187 files). Not built on Darwin and skipped: `contrib/mit/fxlib/rpc3.9/rpc`, `overhead/bison`. Batch C ends with the six directories statically linked into `runapp` (one relink for wdc).

## Batch A

- [-] `ams/delivery/queuem` (not built on Darwin: no Makefile; skipped)
- [-] `ams/delivery/trymail` (not built on Darwin: no Makefile; skipped)
- [x] `ams/libs/ms`
- [x] `ams/libs/shr`
- [-] `ams/ms` (not built on Darwin: no Makefile; skipped)
- [x] `atk/apps`
- [x] `atk/apt/apt`
- [-] `atk/basics/wm` (not built on Darwin: no Makefile; skipped)
- [x] `atk/bush`
- [-] `atk/console/lib` (not built on Darwin: no Makefile; skipped)
- [x] `atk/eq`
- [-] `atk/examples/ex10` (not built on Darwin: no Makefile; skipped)
- [-] `atk/examples/ex11` (not built on Darwin: no Makefile; skipped)
- [-] `atk/examples/ex12` (not built on Darwin: no Makefile; skipped)
- [-] `atk/examples/ex13` (not built on Darwin: no Makefile; skipped)
- [-] `atk/examples/ex16` (not built on Darwin: no Makefile; skipped)
- [-] `atk/examples/ex17` (not built on Darwin: no Makefile; skipped)
- [-] `atk/examples/ex18` (not built on Darwin: no Makefile; skipped)
- [-] `atk/examples/ex19` (not built on Darwin: no Makefile; skipped)
- [-] `atk/examples/ex6` (not built on Darwin: no Makefile; skipped)
- [-] `atk/examples/ex7` (not built on Darwin: no Makefile; skipped)
- [-] `atk/examples/ex8` (not built on Darwin: no Makefile; skipped)
- [-] `atk/examples/ex9` (not built on Darwin: no Makefile; skipped)
- [x] `atk/extensions`
- [x] `atk/figure`
- [x] `atk/help/src`

## Batch B

- [x] `atk/hyplink`
- [x] `atk/image`
- [-] `atk/launchapp` (not built on Darwin: no Makefile; MK_BASIC_UTILS leaves it out of atk/Makefile SUBDIRS; skipped)
- [x] `atk/layout`
- [x] `atk/lookz`
- [-] `atk/ness/objects` (not built on Darwin: no Makefile; atk/ness not reached; skipped)
- [-] `atk/prefed` (not built on Darwin: no Makefile; not in atk/Makefile SUBDIRS; skipped)
- [-] `atk/preview` (not built on Darwin: no Makefile; needs DITROFF_ENV; skipped)
- [x] `atk/raster/cmd`
- [x] `atk/raster/lib`
- [x] `atk/raster/scan`
- [x] `atk/rofftext`
- [x] `atk/syntax/sym`
- [x] `atk/table`
- [x] `atk/textaux`
- [x] `atk/typescript`
- [x] `atk/value`
- [x] `atkams/messages/lib`
- [-] `contrib/alink` (not built on Darwin: no Makefile; skipped)
- [-] `contrib/atkbook/console` (not built on Darwin: hand-written /usr/andrew Makefile, not reached by the Imakefile chain; skipped)
- [-] `contrib/atkbook/flex` (not built on Darwin: hand-written /usr/andrew Makefile, not reached by the Imakefile chain; skipped)
- [-] `contrib/bdffont` (not built on Darwin: no Makefile (needs MK_BDFFONT); skipped)
- [x] `contrib/eatmail`
- [-] `contrib/gestures/gestsrc/gdev` (not built on Darwin: no Makefile; skipped)
- [-] `contrib/gestures/gtext` (not built on Darwin: no Makefile; skipped)
- [-] `contrib/mit/2rtf` (not built on Darwin: no Makefile; skipped)

## Batch C

- [x] `contrib/mit/annot`
- [-] `contrib/mit/rtf2` (not built on Darwin: no Makefile; skipped)
- [x] `contrib/mit/util`
- [-] `contrib/parsec` (not built on Darwin: no Makefile; skipped)
- [x] `contrib/srctext/ltext`
- [x] `contrib/zip/lib`
- [x] `contrib/zip/utility`
- [x] `doc/mkbrowse`
- [x] `overhead/class/cmd`
- [x] `overhead/class/lib` (no change needed: untyped declarations are dead #else branches)
- [x] `overhead/eli/bglisp`
- [x] `overhead/eli/lib`
- [x] `overhead/image/tiff` (only tif_getimage.c, tif_lzw.c live; other untyped declarations are dead #else branches)
- [x] `overhead/mail/lib`
- [x] `overhead/mail/metamail/richmail`
- [x] `overhead/mkparser`
- [x] `overhead/util/lib`
- [-] `rdemo/messages` (not built on Darwin: no Makefile; skipped)
- [-] `rdemo/rdemosh` (not built on Darwin: no Makefile; skipped)

Static (relink after):

- [x] `atk/text`
- [x] `atk/basics/common`
- [x] `atk/supportviews`
- [x] `atk/support`
- [x] `atk/basics/x`
- [x] `atk/frame`
