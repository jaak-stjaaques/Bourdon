# SKIRL operator manual

## The idea in one minute

<p align="center"><img src="screenshots/boot.png" width="320" alt="The boot screen: three long steady lines in gold, copper and violet, above them one long honey note whose vibrato grows, breaking into dots that fade away"></p>

SKIRL is a synth you **play like a bagpipe**, without sounding like one. A bagpipe is two things at once: a
**chanter**, the pipe that plays the melody, one note at a time, and **drones**, pipes that hold one or more notes under
everything, as long as there is air in the bag. SKIRL keeps that way of playing and gives it synth engines instead
of reeds.

```
 keys / MIDI / ARP / SEQ ─► SCALE (on or off) ─► ORNAMENT (grace notes) ─► CHANTER ─┬─► SPACE (reverb) ─┐
                                                              └─► PARTNER ──────────┤                   ├─► LIMITER ─► out
                      SEL: the BAG ─► DRONE 1, 2, 3 (tuned to the key) ─────────────┴─► ECHO ───────────┘
```

*Skirl* is the old Scots word for the high, wailing sound of the pipes.

## What a bagpipe does that you might not expect

SKIRL copies these, because they are what make piping sound like piping:

- **It never stops.** The air goes on as long as the bag is full: a piper cannot stop a note to separate two notes. So
  pipers put **grace notes** in front of their notes: tiny, very short notes, usually higher, that make each new note
  speak. That is the **ORNAMENT**. Pipers also never really let go: the chanter falls back to its lowest note (**LET GO:
  GROUND**).
- **The drones are tuned to the chanter, not to a piano.** Pipers tune by ear until the drones and the chanter stop
  *beating* against each other. That only happens when the notes are **pure** intervals (a fifth exactly 3:2, a third
  exactly 5:4), not the piano's slightly-off ones. That is **PURE**. Out of tune, two drones **beat**: a slow wobble in
  the sound. That is **BEAT**.
- **The bag.** A piper fills the bag before playing: the drones **strike in** one after the other, a little flat until
  the air settles. Emptied, they **sag** and wail down. That is **SEL**.
- **Every tradition tunes differently.** The Highland pipes of Scotland stand about a semitone above the piano's A, with
  a flat seventh; the Bulgarian gaida has notes between the piano's keys; the Galician gaita has one bass drone two
  octaves down. That is the **PIPE**.
- **Some pipes have two chanters.** The Italian zampogna plays a second line under the melody; the Tunisian mezwed has
  two pipes in unison, slightly apart, which shimmer. That is the **PARTNER**.

## The first minute

1. Play a key: the chanter, with a short **grace note** in front of every note (ORNAMENT: GRACE). Let go: it falls to
   the tonic (LET GO: GROUND), as a real chanter does.
2. Tap **SEL**: the bag fills, the three **drones** strike in, one after the other. Play over them.
3. On **HOME**, turn knob 1 (**PIPE**): Highland, Uilleann, Gaita, Gaida... Each brings its drones, its scale, its key
   and its way of playing. Tap SEL again: the drones wail out.
4. Turn knob 4 (**ORNAMENT**): DOUBLING, CUT, ROLL, BIRL... Play a slow melody and listen to how each one shapes it.
5. Turn **ALGORITHM**: the chanter's engine. **PRESETS** browses the 8 sounds. **SAVE** keeps yours in a USER slot.

## The buttons

| Button | What it does |
| --- | --- |
| **HOME** | The pipe: PIPE, DRONES (level), CHANTER (level), ORNAMENT. The picture: the drones filling with air, each its note; the chanter's note, its partner's, and its finger holes. |
| **EDIT** | Three pages (EDIT again to go round, or turn SELECT): **CHANTER** (its engine), **DRONES** (their engine), **TUNING** (the drones' notes and BEAT). |
| **ENV** | The chanter's ATTACK, RELEASE, GRACE (how long a grace note lasts), LET GO. |
| **FX** | SPACE (the size of the room), REVERB (how much), ECHO TIME, ECHO (how much, and how many repeats). |
| **LFO** | TARGET, RATE, DEPTH, SHAPE. LFO again: on / off. |
| **ARP** | PATTERN, RATE, RANGE, GATE. ARP again: on / off. **Hold ARP: LATCH**. The ornament plays on every arpeggio note. |
| **SEQ** | The sequencer and the motion lanes. Hold SEQ: clear the notes. |
| **GLO** | KEY, SCALE, SCALE ON / OFF, PURE. GLO again: TEMPO, CONCERT, MIDI CH, SYNC. On GLO, the keys choose the KEY. |
| **SEL** | **The BAG**: fill it (the drones strike in) or empty it (they wail out). The SEL light blinks while they come and go, and stays lit while the bag is full. While recording notes with the transport stopped: a rest. |
| **OCT− / OCT+** | The keyboard's octave (−2 .. +2). The drones stay where they are. |
| **PLAY** | Starts and stops the SEQ and the motion lanes. |
| **REC** | Records notes into the SEQ, and with PLAY running, knob moves into the motion lanes. Hold REC: clear the motion. |

| Encoder | |
| --- | --- |
| **SELECT** | The EDIT page: CHANTER, DRONES, TUNING |
| **ALGORITHM** | The engine of the part on the EDIT page (the chanter, or the drones) |
| **PRESETS** | The sounds: 8 factory, 8 USER |

## The pipes

<p align="center"><img src="screenshots/home.png" width="320" alt="HOME: three drones filling with air, each its note; the pipe's name and country; the chanter's note and its finger holes"></p>

Knob 1 on HOME. Turning it sets the **drones**, the **key** and **CONCERT** (the pipe's own pitch), the **ORNAMENT**, **LET
GO** and the **PARTNER** as that tradition has them, and the scale **PIPE'S OWN** becomes its chanter scale. Change any of
them afterwards. The tunings are approximations: real pipes differ from maker to maker and from player to player.

| PIPE | From | Drones | Its chanter | Played |
| --- | --- | --- | --- | --- |
| **HIGHLAND** | Scotland | two an octave under the tonic, one two octaves under | Mixolydian, pure, the 7th flat; about A♯, 45 cents up | GRACE, GROUND |
| **UILLEANN** | Ireland | the tonic, an octave and two octaves under | Major, pure (D) | CUT, STOP |
| **GAITA** | Galicia | two octaves and one octave under | Major, the 3rd and 7th a little low (C) | TAP, HOLD |
| **GAIDA** | Bulgaria | one, two octaves under the tonic | Phrygian with a neutral 2nd and 6th (between the keys) (G) | ROLL, HOLD |
| **ZAMPOGNA** | Southern Italy | the tonic and the fifth an octave under, the tonic two under | Major, pure (G) | TAP, HOLD, PARTNER a 3rd below |
| **SMALLPIPES** | Northumbria | the tonic and fifth an octave under, the tonic two under | Major, pure (G) | CLOSED (detached notes), STOP |
| **MUSETTE** | France | the tonic and fifth an octave under, the tonic two under | Major, pure (C) | CUT, STOP |
| **SACKPIPA** | Sweden | one, an octave under the tonic | Mixolydian, a neutral 3rd (A) | TAP, HOLD |
| **DUDY** | Bohemia | one big drone two octaves under | Major, pure (E♭) | none, HOLD |
| **GAJDY** | Slovakia | two and one octave under | Lydian, pure (F) | GRACE, HOLD |
| **MASHAK** | Punjab | Sa and Pa: the tonic and fifth an octave under | Major (Bilawal), pure (C♯) | CUT, HOLD |
| **MEZWED** | Tunisia | none | Maqam-like, a three-quarter-tone 2nd (D) | ROLL, HOLD, PARTNER in UNISON |
| **TSAMBOUNA** | Aegean islands | none | Dorian (A) | ROLL, HOLD, PARTNER on the TONIC |

## The scale, PURE and CONCERT (GLO)

<p align="center"><img src="screenshots/glo.png" width="320" alt="GLO: the key and the scale on a keyboard, PURE lit; KEY, SCALE, SCALE ON and PURE"> <img src="screenshots/glo2.png" width="320" alt="GLO 2: TEMPO, CONCERT, MIDI CH and SYNC"></p>

- **KEY**: the tonic. The drones are tuned to it.
- **The keyboard on GLO chooses the KEY** (on the GLO pages only: the keys play no notes there). Press E: the key is E.
  The drones retune to it, and the **SEQ and the ARP move with it**, by the nearest way (up to 5 semitones up or 6 down),
  as if you had played them in the new key. It makes little sense on a bagpipe, and it is fun: change the key while the
  SEQ runs or the ARP is latched. The footer says how far they moved (KEY E  SEQ ARP +4).
- **SCALE**: 49 scales. The first, **PIPE'S OWN**, is the chanter scale of the PIPE on HOME, with its own cents. The rest
  are BUOY's 48 (the classics, the modes, pentatonics, ragas, maqam-like, Japanese, just intonation...).
- **SCALE ON / OFF**: ON, every key plays the nearest note of the scale (no wrong notes), and the scale is the very last
  step: after the keys, MIDI, the ARP and the SEQ. **OFF: every key plays exactly the note it is**, so you can play any
  scale you like by hand. The grace notes and the partner still move in the scale you chose.
- **PURE**: each note tuned as a pure interval against the drones (where the scale does not already have its own
  cents), and the drones pure against the tonic: chanter and drones lock together without beating. OFF: the piano's
  tuning.
- **CONCERT** (GLO 2): the whole instrument up or down, −50 .. +50 cents. The pipes set it (HIGHLAND: +45).

## EDIT: CHANTER and DRONES

<p align="center"><img src="screenshots/edit.png" width="320" alt="EDIT CHANTER: two cycles of the chanter engine's wave; ENGINE, VOWEL, NARROW and PARTNER"> <img src="screenshots/drones.png" width="320" alt="EDIT DRONES: the drones' wave and their three levels; ENGINE, SPREAD, BRIGHT and BAG"></p>

The chanter (and its partner) has one engine, the drones another. ALGORITHM changes the engine of the part on the
page. None of them is a reed: they are synth sounds chosen to sit well over a drone.

| Engine | Knob 2 | Knob 3 | Sound |
| --- | --- | --- | --- |
| **FOLD** | FOLDS: how hard a sine is folded back on itself | TILT: an offset into the folder (even harmonics) | West-coast: round to glassy to snarling |
| **FORMANT** | VOWEL: where the formant sits (1 to 12 times the note) | NARROW: the formant's pulses, wide to thin | A buzz with a vowel in it: oo, aa, ee, nasal |
| **SWARM** | SPREAD: five saws apart, up to ±25 cents | BRIGHT: a low-pass that follows the note | Wide, shimmering, beating by itself |
| **FM** | DEPTH: how much the modulator bends the carrier | RATIO: 1:0.5 .. 1:7 | Bells, reeds, metal, hollow |

The picture shows two cycles of the wave the engine makes right now.

- **PARTNER** (CHANTER, knob 4): a second chanter under the melody. **UNISON** (12 cents up: it shimmers), **3RD**,
  **5TH**, **6TH BELOW** (in the scale), **OCTAVE BELOW**, **TONIC** (the tonic under the note, as a held reed), **LAST
  NOTE** (it keeps the note you played before, a counter-line by itself).
- **BAG** (DRONES, knob 4): how long each drone takes to strike in (26 ms to almost 4 s); they wail out at half that
  speed.

## EDIT: TUNING

<p align="center"><img src="screenshots/tuning.png" width="320" alt="EDIT TUNING: the drones on a line of pitches from C1 to C7, the scale as ticks, the keyboard's range; DRONE 1, 2, 3 and BEAT"></p>

**DRONE 1, 2, 3**: each drone's note, from the tonic three octaves down to the fifth above it: the tonic, the minor and
major third, the fourth, the fifth, in every octave, or OFF. The row shows the note and the interval. Changing it while
the drone sounds, it slides to its new note, as a piper's hands slide a drone's tuning slide. **BEAT**: drone 2 a little
sharp, drone 3 a little flat (up to 30 cents): the drones beat against each other, slower or faster. 0: in tune.

The picture: the drones on a line from C1 to C7, the scale's notes as ticks, the keyboard's range in blue, the chanter's
note on it.

## ENV and the ornaments

<p align="center"><img src="screenshots/env.png" width="320" alt="ENV CHANTER: a grace note, then the note; ATTACK, RELEASE, GRACE and LET GO"></p>

**ATTACK** and **RELEASE** of the chanter; **GRACE** (8 to 80 ms: how long each grace note lasts); **LET GO**: **STOP**
(silence), **HOLD** (the last note goes on), **GROUND** (it falls to the tonic and stays there).

The **ORNAMENT** (HOME, knob 4) plays in front of every new note you press, in the scale:

| | |
| --- | --- |
| **GRACE** | one high grace note (5 steps up) |
| **DOUBLING** | a high grace, the note, a grace a step above, then the note: a Scottish doubling |
| **CUT** | a grace a step above: the Irish cut |
| **TAP** | a grace a step below |
| **ROLL** | a step above, the note, a step below, then the note |
| **BIRL** | two steps down, one, two: a quick flick under the note |
| **CLOSED** | no grace, a short silence before each note: the closed fingering of the smallpipes |
| **RANDOM** | one of GRACE .. ROLL, a different one each note |

Falling back to a key you still hold has no ornament: only a new key does.

## FX, LFO

<p align="center"><img src="screenshots/fx.png" width="320" alt="SPACE: the room and the echo; SPACE, REVERB, ECHO TIME and ECHO"> <img src="screenshots/lfo.png" width="320" alt="LFO ON: the wave; TARGET, RATE, DEPTH and SHAPE"></p>

**SPACE**: a room to a glen (the reverb's size and its tail). **REVERB**: how much. **ECHO TIME** (1/16 to 1/2, at the
tempo) and **ECHO**: how much, and the more, the more repeats.

LFO **TARGET**: **VIBRATO** (the chanter, a semitone at most), **TIMBRE** (both engines' knob 2), **DRONES** (their level
swells and fades), **BEAT** (the drones drift in and out of tune against each other), **SQUEEZE** (the bag squeezed and
let go: everything a little flat and quieter on the squeeze). RATE 0.02–10 Hz, DEPTH, SHAPE (SINE, TRIANGLE, SQUARE,
RANDOM).

## ARP

<p align="center"><img src="screenshots/arp.png" width="320" alt="ARP ON: the pattern going up; PATTERN, RATE, RANGE and GATE"></p>

PATTERN, RATE, RANGE, GATE. **ARP again**: on / off. The ornament plays on every arpeggio note.

**Hold ARP: LATCH** (the title says ARP  LATCH; it also turns the ARP on). Let go of the keys: the arpeggio goes on, and
both your hands are free for the knobs. The next notes you play, once every key is up, start a new arpeggio; while you
still hold a key, new keys join it. Hold ARP again: LATCH off (the notes you no longer hold stop). LATCH is saved with the
sound.

## SEQ and the motion lanes

<p align="center"><img src="screenshots/seq.png" width="320" alt="SEQ: the notes and a motion lane; RATE, GATE, LENGTH and MOTION"></p>

As in LARSEN: **REC** with the transport stopped, then keys: notes, one step each (**SEL**: a rest). **PLAY**. With PLAY
running and REC on, every knob you turn is recorded into one of **4 motion lanes** and played back on every pass.
RATE (1/8, 1/16, 1/32), GATE, LENGTH (1–32), MOTION (OFF, HALF, AS RECORDED, DOUBLE, BACKWARDS). The SEQ and the motion
are not saved with the sound.

## The sounds

| | |
| --- | --- |
| **FIRST LIGHT** | HIGHLAND: a formant chanter with graces over a swarm of drones. |
| **PEAT SMOKE** | UILLEANN: an FM chanter, cuts, folded drones in a big room. |
| **COPPER BEE** | GAIDA: folded chanter and drone, rolls, the LFO moving the folds. |
| **TWO REEDS** | MEZWED: no drones, two chanters in unison shimmering, a short echo. |
| **NIGHT FERRY** | ZAMPOGNA: a swarm chanter with its partner a third below, FM drones, long echo and room. |
| **HONEY GLASS** | MUSETTE: FM bells over quiet FM drones. |
| **OLD STONE** | MASHAK: Sa and Pa drones beating slowly in and out (LFO on BEAT). |
| **SALT MARSH** | GAITA: a swarm chanter, formant drones, the bag squeezed at random. |

## Safe for your ears

The output goes through a DC blocker, a peak limiter and a soft ceiling at about −6 dB. The sound check
(`tests/sound_check.py`) plays everything turned up at once: the peak stays under the ceiling. The HOME light comes on
while the limiter is pulling hard.

## MIDI

Notes in (on MIDI CH) play the chanter; the keys go out. **CC 1** (mod wheel): LFO depth. **CC 20**: the drones' level.
**CC 21**: the chanter's level. **CC 80**: the bag (64 and up: full). CC 7: the volume. Program change: the sound. Clock
in: the tempo and the transport (SYNC AUTO).
