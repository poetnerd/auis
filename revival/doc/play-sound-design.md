# Sound design: `play` and the piano

This document is the plan for making AUIS play sound again: the `play`
class (`src/atk/music`), its Ness entry points, and the piano keyboard
controller (`pcontrol`, `src/atk/controllers`). In 6.3.1 all of this
worked only on IBM hardware.

Project status lives in `roadmap.md`, not here (see the "Doc status
tracking" convention). This document describes the current code, the
design and the order of work.

---

## 1. What exists today

There are two separate sound paths. The piano does not use `play`.

### 1.1 The `play` class (`src/atk/music/play.c`)

- **Interface.** Five classprocedures (`Volume`, `Retard`, `Tuning`,
  `Tone`, `Notes`) and five proctable entries (`play-volume`,
  `play-retard`, `play-tuning`, `play-tone`, `play-notes`). Ness
  scripts call the proctable entries, for example `play_notes(...)` in
  `ness/demos/happybday.d` and `xmas.d`. No C code outside `music/`
  calls the class.
- **Note language.** `play_notes()` reads the Microsoft BASIC `PLAY`
  string language: `O` octave, `<`/`>`, `L` length, `P` pause, `T`
  tempo, `N` note number, `V` volume, `.` dotted notes, sharps and
  flats (`#`, `+`, `-`). `M` and `X` are skipped.
- **Tuning.** An 85-entry frequency table (note 0 is a rest; middle C is
  37; A440 is 46), built from interval ratios measured in cents for four
  temperaments: Equal, Pythagorean, Just and Meantone. This code is
  portable and is kept unchanged.
- **Timing.** Lengths are milliseconds at tempo 120, scaled by tempo,
  then by the global retard factor `(1 + Retard/50)`.
- **Volume.** Global volume and per-note volume are each 0–9. `volTable`
  folds the pair into the RT's four hardware levels (off, low, medium,
  high).
- **Backends**, chosen by `#ifdef`:
  - `IBM032_ENV` (RT/PC): `open("/dev/speaker")`, then `write()` one
    `struct spk_blk` per note: volume 0–3, duration in 1/128 s, and a
    `freqhigh`/`freqlow` divider pair computed by `setbl()`.
  - `_IBMR2` (RS/6000): finds the active HFT virtual terminal, sets the
    volume with `ioctl(HFRCONF)`, and writes `hfsound` escape sequences.
    Rests are faked with a 12 kHz tone.
  - Any other platform: `openSpeaker()` returns FALSE and nothing sounds.

### 1.2 The piano controller (`src/atk/controllers/pcontrol.c`)

- The piano demo (`controllers/piano.txt`, an arbiter document) is a
  set of `pianoV` views on `value` objects, plus buttons for note
  length, rest, record mode, undo, clear, save, read and replay.
- `pianoV` (`atk/value/pianov.c`) makes no sound. A click flips one bit
  in its `value`: a 12-bit mask with one bit per key of an octave, so a
  value can hold a chord.
- `pcontrol`'s `kbCallBack` sees the change. For each set bit it formats
  a score line `"vol,dur,freq name"` and passes it to a private
  `play()` function. In record mode the line is appended to the `score`
  text, which Save, Read and Replay store and play back.
- That private `play()` is a copy of `play.c`'s RT code (`setbl()` and
  `/dev/speaker`). It covers only `sys_rt_r3`/`sys_rt_aos4`, not the
  RS/6000.
- `pcontrol` has its own frequency table `arr[61]`, built down from
  `arr[60] = 7040` Hz by dividing by `1 - 1/17.817` per step. That
  factor is exactly an equal-tempered semitone, so `arr[n]` equals
  `play`'s `freq[n + 34]`: keyboard `kb-0`'s C (`arr[3]`) is middle C
  (play note 37), and its A (`arr[12]`) is 440 Hz.
- Score lines carry volume 0–3 and a duration in RT units, whose size
  no surviving document gives; section 2.7 reads it as 1/80 s.

### 1.3 Why nothing sounds now

1. **Not built.** `music` and `controllers` are under `MK_AUTHORING`,
   which is off in `src/config/allsys.h`. Neither directory has a
   Makefile or object files, and neither has had the ANSI conversion.
2. **The classes refuse to load.** `play__InitializeClass` and
   `pcontrol__InitializeClass` both return FALSE on any platform other
   than the RT or RS/6000. For `pcontrol` that disables the whole
   controller, not just its sound, so the piano's "Go" button fails to
   load its class.
3. **No modern audio path.** There is no backend for a platform AUIS
   runs on today. `XBell` pitch control is the one portable X11 route,
   but no AUIS code uses it, and XQuartz ignores the pitch.

### 1.4 Bugs and quirks to carry into the rewrite

- The `play-tone` proctable help says the duration is in 1/128 s; the
  code and `play.ch` treat it as milliseconds. Milliseconds is right.
- `C-` in octave 0 gives note index 0, which is the rest slot. In higher
  octaves it correctly gives the B below.
- Both paths play synchronously in the UI thread, one note at a time.
  The RT's kernel driver queued the notes; a modern backend must not
  block in that loop.
- `pcontrol` plays the notes of a chord one after another, never
  together.
- The RT had four volume levels; 0–9 was folded down to them.

---

## 2. Design

### 2.1 One backend, two callers

`play` becomes the only code that makes sound. `pcontrol` loses its
private speaker code and calls `play`.

`play.c` keeps the note language, tuning, tempo, retard and volume
logic. In place of writing to a device per note, it renders into a PCM
buffer:

- **Format.** 16-bit signed mono, 44100 Hz.
- **Rests** are real silence, not a 12 kHz tone.
- **Voices.** Each note is drawn by the current voice (section 2.2).
  The new sound does not try to match the RT speaker's square wave.
- **Release tails.** A note's release is mixed past its end into the
  next note, so notes join without clicks or gaps.
- **Chords** are mixed by summing the voices, scaled by 1/√n, and the
  mix is clamped.
- **Volume** uses all ten levels instead of the RT's four. Each level
  is 3 dB, so 9 is full and 1 is 24 dB down; 0 is silent. The gain is
  the product of the global and per-note gains. The global volume now
  defaults to 9 and the note volume to 6, so the computer's own volume
  control sets loudness.
- **One buffer per call.** `play_Notes` renders the whole string, then
  hands it to the backend once. The UI thread never waits for the sound
  to finish.

### 2.2 Voices

A voice is a function that adds one note into the buffer. Two ship
first:

- **`piano`** (the default): two-oscillator FM synthesis, the
  technique behind the Yamaha DX7's electric piano. The modulation
  index decays faster than the amplitude, so each note starts bright
  and mellows as it fades, which sounds struck. Low notes ring longer
  than high ones. The note's duration is when the damper falls, not
  how long it holds at full level.
- **`organ`**: a sine plus its 2nd, 3rd and 4th harmonics at fixed
  levels, held for the note's length. Harmonics above 18 kHz are left
  out so high notes do not alias.

Why these two:

- **Low notes need harmonics.** Laptop speakers cannot reproduce the
  bottom octaves' fundamentals (`O0` C is about 33 Hz). A pure sine is
  nearly silent there; with harmonics the ear hears the pitch anyway.
- **Temperaments need harmonics.** Just, Meantone and Equal temperament
  differ audibly in chords through beating between overlapping
  harmonics. With pure sines `play-tuning` would seem to do nothing.
  `organ` makes the differences clearest.

A plucked string (Karplus–Strong) is a candidate third voice. It needs a
fractional-delay filter to keep high notes in tune. A sampled piano was
rejected: it brings sample files, licensing and pitch-shifting for the
non-equal temperaments.

### 2.3 Articulation (`M` codes)

6.3.1 skipped `M` and one following character. GW-BASIC defined them,
and `play` now does too:

| Code | Meaning | Note sounds for |
|---|---|---|
| `MN` | normal (the default) | 7/8 of its length |
| `ML` | legato | all of its length |
| `MS` | staccato | 3/4 of its length |
| `MF`, `MB` | foreground, background | ignored: `play` always returns at once |

The rest of each note's length is silence, apart from the release tail.

### 2.4 Class interface

The existing classprocedures keep their signatures. These are added:

```
Voice(unsigned char *name);
    /* "piano" or "organ" (only the first letter is tested) */
Chord(double *freqs, long n, long duration, long volume);
    /* play n frequencies together for duration milliseconds */
Strike(double *freqs, long n, long duration, long volume);
    /* as Chord, but starts at once, ringing over what is playing */
Sequence(long n, double *freqs, long *durations, long *volumes);
    /* n notes back to back, in Hz (0 is a rest) and milliseconds */
NoteFreq(long note) returns double;
    /* note 1...84 in the current tuning (middle C is 37) */
Stop();
    /* cut off whatever is playing */
Wait();
    /* block until everything submitted has played */
```

`Tone` becomes a one-voice `Chord`. `Strike`, `Sequence` and
`NoteFreq` are what `pcontrol` uses (section 2.7). `Wait` is for programs that exit
after playing, such as `playtest`; an ATK view never calls it. New
proctable entries: `play-voice`, `play-stop`.

### 2.5 Backend seam

Each backend is one file behind five calls:

```c
int  playback_Open(void);                                  /* once; FALSE if no audio */
void playback_Submit(short *pcm, long nframes, int rate);  /* async: after what is queued */
void playback_Overlay(short *pcm, long nframes, int rate); /* async: now, over what plays */
void playback_Stop(void);                                  /* discard everything */
void playback_Wait(void);                                  /* block until played */
```

`Submit` appends to whatever is already playing, so successive calls are
gapless. `Stop` followed by `Submit` replaces it. Every backend makes
`Submit` asynchronous itself, so `play.c` does not know which one it is
using. A platform with no backend gets `playback_none.c`, whose `Open`
returns FALSE.

`play__InitializeClass` returns TRUE on every platform. If
`playback_Open` fails, the class loads and stays silent, so a document
that uses it still opens.

### 2.6 Backends

| Backend | Platforms | Mechanism | Size |
|---|---|---|---|
| CoreAudio `AudioQueue` | macOS | Output queue on CoreAudio's own thread; `Submit` copies the sound into one-second queue buffers and enqueues them; `Stop` disposes of the queue, which frees its buffers, and the next `Submit` makes a new one | about 150 lines |
| ALSA | Linux | `snd_pcm_open("default")`, `snd_pcm_set_params`, `snd_pcm_writei`, `snd_pcm_drain` | about 40 lines |
| OSS | FreeBSD and the other BSDs; Cygwin | `open("/dev/dsp")`, three `ioctl`s, `write()` | about 20 lines |
| `PlaySound` or `waveOut` | native Windows | `PlaySound(buf, NULL, SND_MEMORY \| SND_ASYNC)` on an in-memory WAV, or a `waveOutWrite` queue for gapless playback | 30–60 lines |

Only the CoreAudio backend is written now. The others are recorded here
so the seam is designed to fit them.

Notes on the others:

- **ALSA covers PulseAudio and PipeWire.** On a desktop Linux system the
  ALSA `"default"` device is routed through whichever sound server is
  running, so a separate PulseAudio backend is not needed.
  (`pa_simple_new`/`pa_simple_write` would be the same size if one ever
  is.)
- **ALSA and OSS writes block** until the sound has been accepted by the
  device. To keep `Submit` asynchronous, the backend forks a child that
  writes the buffer and calls `_exit`; `Stop` kills the child. The child
  must not touch the X connection. A worker thread with a queue would
  give lower latency but would be ATK's first pthread.
- **Windows.** A Windows port of AUIS would most likely run under Cygwin
  with an X server, and Cygwin emulates OSS `/dev/dsp`, so the OSS
  backend would probably work unchanged. A native Win32 build would use
  `PlaySound`, which is asynchronous already; its one limit is that a
  new call cuts off the sound still playing. `waveOut` queues buffers
  back to back. WASAPI and XAudio2 are much more code than this needs.

- **CoreAudio threading.** The queue's callback runs on CoreAudio's
  thread. It touches no ATK state: it only moves a used buffer to a
  done list under a mutex. The next `Submit`, on the UI thread, frees
  the done buffers.

### 2.7 `pcontrol` changes

- Delete `setbl()`, the private `play()`, `openspk`/`closespk`, the
  `arr[]` frequency table, and the `#ifdef` on the RT. (`openspk()`
  also gated recording: on any machine without `/dev/speaker`, a key
  press returned before adding its line to the score.)
- **Keyboard press.** Collect every set bit of the mask into one
  frequency list (keyboard `r1`'s key `i` is play note
  `i + 36 + 12·r1`, from `play_NoteFreq`) and call `play_Strike` once.
  Chords then sound together, and the piano follows `play-tuning`.
  Recorded lines carry the tuned frequency.
- **Volume control.** The document saves no value for it, so it starts
  at 0, "off", and the piano is silent until it is moved to low, med
  or high. This is the 1988 behaviour (RT volume code 0 was silence),
  kept rather than changed.
- **Score format unchanged.** Recorded lines keep their RT units, so
  songs saved in 1990 still read and replay. On playback the duration
  converts from 1/80 s to milliseconds (chosen by ear 2026-12-24:
  1/128 s, the unit of `play.c`'s RT code, played the AMS demo's piano
  far too fast, and 1/32 s too slow), the volume from 0–3 to 0–9
  (0, 3, 6, 9), and the frequency is used as written.
- **Replay** reads every score line (including a last line with no
  newline, which 1988 skipped; and no longer overflowing its 256-byte
  line buffer on a long line) and hands them to `play_Sequence` as one
  buffer, so playback no longer blocks the UI. Each note sounds its
  full length, as on the RT.
- **Notes keep ringing** (decided 2026-12-17). A key pressed while an
  earlier note is still sounding starts at once and rings with it, as
  on a piano; it neither waits for the earlier note nor cuts it off.
  `Submit` cannot do this, since it queues after what is playing, so
  the seam has `playback_Overlay` and `play` has `Strike`. On
  CoreAudio, `Overlay` uses a pool of eight queues, made as needed,
  which the system mixes: an idle queue if there is one, otherwise the
  one that started earliest, which is cut off. A key press returns in
  10–25 ms (about 0.1 s for the first). ALSA and OSS would get the same
  effect with one child process per overlay, mixed by the sound server.
- **Build order.** `pcontrol.c` includes `play.ih`, so `atk/Imakefile`
  now builds `music` before `controllers`.
- **Rest.** `restCallBack`'s `play()` call is already commented out, and
  stays out: a rest on its own is silence.
- `pcontrol__InitializeClass` returns TRUE on every platform.

### 2.8 Build

- Add `MK_MUSIC` and `MK_CONTROLLERS` to `src/config/site.h`, not all of
  `MK_AUTHORING` (which also turns on `layout`, `ness` and
  `createinset`). `controllers` is already on the
  roadmap's "Programs not yet built" list for `helpcon`.
- `music/Imakefile`: build `play.do` with `DynamicMultiObject` from
  `play.o` and the backend object, adding `-framework AudioToolbox`
  (as `png.do` adds `-lz`).
- **Check that the framework actually links.** Darwin `.do` files are
  linked with `-undefined dynamic_lookup`, so a missing framework does
  not fail the build; it fails when the first note is played. After
  building, `otool -L play.do` must list AudioToolbox. It is not yet
  known whether `makedo` passes `-framework` through.
- Both directories need the ANSI conversion on the M2/M3 pattern, one
  directory at a time, including the usual LP64 checks (`long` against
  `%d`, undeclared functions that return pointers).

### 2.9 Open questions

- **Ness.** Ness is inert (see `roadmap.md`), so `play-notes` from a Ness
  script cannot be tested until Ness builds. The proctable entries pass
  a `double` through the untyped proctable call path; that needs
  checking on arm64 when Ness comes back.

---

## 3. Order of work

1. ANSI-convert `src/atk/music`; turn on `MK_MUSIC`; build `play.do`
   with no backend and confirm it loads and stays silent.
2. Add PCM rendering and the CoreAudio backend. Test with `playtest`
   (the class test program in `music/`) on a short `play_Notes` string
   and on each temperament.
3. ANSI-convert `src/atk/controllers`; turn on `MK_CONTROLLERS`; confirm
   `helpcon` and the piano demo load.
4. Rewire `pcontrol` to `play` (section 2.7). Test key presses, chords,
   record, save, read and replay in the piano demo.
5. Add a fixture: a saved piano score and a `playtest` input, so both
   paths have something to replay after later changes.
