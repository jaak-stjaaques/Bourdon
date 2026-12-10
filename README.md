# SKIRL

<p align="center">
  <img src="docs/screenshots/boot.png" width="320" alt="SKIRL boot screen: three long steady lines in gold, copper and violet, above them one long honey note whose vibrato grows, breaking into dots that fade away">
  <img src="docs/screenshots/home.png" width="320" alt="HOME page: three drones filling with air, each its note; the pipe's name and country; the chanter's note and its finger holes; PIPE, DRONES, CHANTER, ORNAMENT">
</p>
<p align="center">
  <img src="docs/screenshots/edit.png" width="320" alt="EDIT CHANTER page: two cycles of the chanter engine's wave; ENGINE, VOWEL, NARROW, PARTNER">
  <img src="docs/screenshots/tuning.png" width="320" alt="EDIT TUNING page: the drones on a line of pitches from C1 to C7, the scale as ticks, the keyboard's range; DRONE 1, 2, 3 and BEAT">
</p>

> [!WARNING]
> Tested on a real FM-1, but use at your own risk.

SKIRL is a synth you **play like a bagpipe**, without sounding like one, on the **M‑VAVE FM‑1**: a **chanter** (the
melody, one note at a time) over **three drones**, with synth engines instead of reeds. *Skirl*: the high, wailing
sound of the pipes.

- **The bag**: **SEL** fills it, the drones strike in one after the other, rising into tune. SEL again: they sag and
  wail out.
- **13 pipes from around the world**: HIGHLAND, UILLEANN, GAITA, GAIDA, ZAMPOGNA, SMALLPIPES, MUSETTE, SACKPIPA, DUDY,
  GAJDY, MASHAK, MEZWED, TSAMBOUNA. Each tunes the drones its own way, brings its key, its concert pitch, its chanter
  scale (with its own cents) and its way of playing.
- **Grace notes**: a bagpipe never stops, so pipers separate notes with tiny grace notes. The **ORNAMENT** puts them in
  front of every new note: GRACE, DOUBLING, CUT, TAP, ROLL, BIRL, CLOSED, RANDOM. **LET GO** decides what happens with
  no key: STOP, HOLD, or GROUND (it falls to the tonic, as a chanter does).
- **A partner chanter** under the melody: unison (it shimmers, as the mezwed's twin pipes), a 3rd, 5th, 6th or octave
  below, on the tonic, or on the note before.
- **Four engines**, one for the chanter, one for the drones: **FOLD**, **FORMANT**, **SWARM**, **FM**.
- **Tuning as pipers tune**: each drone's note, **BEAT** (drones out of tune against each other), **PURE** (the chanter and
  the drones in pure intervals: no beating), **CONCERT** (±50 cents).
- **The scale comes last, and can be switched off**: 49 scales (the first, PIPE'S OWN, is the pipe's chanter scale); OFF,
  every key plays exactly the note it is.
- A reverb from a room to a glen and a tempo echo; an LFO (VIBRATO, TIMBRE, DRONES, BEAT, SQUEEZE the bag); the ARP (LATCH it: hold ARP); a
  32-step SEQ with 4 lanes of recorded knob moves; 8 sounds and 8 USER slots. Every button does what it says; one page
  each.
- **Dinghy inside**: MIDI clock sync, MIDI in and out, USB audio, FM‑1 Mirror, the backup page.

[Read the operator manual](docs/OPERATOR-MANUAL.md) · [Credits and licenses](LICENSING.md) · [Changelog](CHANGELOG.md)

**Version 0.0.2** builds as `skirl_0.0.2.fwsc` (on the `build` branch; a tagged release: `skirl-0.0.2.fwsc`). The
host tests and the sound check pass.

## Build

SKIRL builds like [Dinghy](https://github.com/zvenson/dinghy), the platform it is written on: Python 3 with Pillow,
the JieLi toolchain (`tools/get_toolchain.sh`) and three files of the JieLi AC79 SDK, then `sh build.sh` (macOS:
through Docker). `sh tests/run_host.sh` runs SKIRL on your computer: the screens as PNG, the sound as WAV;
`python3 tests/sound_check.py` checks the tuning, the grace notes, the bag, every sound and the worst case. Every push to
`main` builds the package on GitHub and leaves it on the `build` branch.

## Credits

SKIRL is written on [Dinghy](https://github.com/zvenson/dinghy) by zvenson (its platform, MIDI clock sync, MIDI,
mirror and backup kit), which carries the [Felucca](https://github.com/hugelton/Felucca) and
[SLOOP](https://github.com/isod89/sloop-fm1) platform work, as [LARSEN](https://github.com/jaak-stjaaques/Larsen) has
it. The scales, the ARP, the SEQ, the motion lanes and the look of the pages come from LARSEN,
[SINEFX](https://github.com/jaak-stjaaques/SineFx), [SWELL](https://github.com/jaak-stjaaques/Swell),
[LOOPHEADS](https://github.com/jaak-stjaaques/LOOPHEADS-public) and [BUOY](https://github.com/jaak-stjaaques/BUOY). The
screen font is [IBM Plex Mono](https://github.com/IBM/plex). The ideas are the pipers': the drones, the bag, the grace
notes, tuning by ear until the beating stops.

The firmware is distributed under [GPL-3.0-only](LICENSE). The [full credits](LICENSING.md) keep the upstream notices
and list the separately licensed assets.
