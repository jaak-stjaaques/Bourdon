# Changelog

## 0.0.2

The first release of SKIRL, tested on a real FM-1: a synth played like a bagpipe, not sounding like one. A chanter with
grace notes in front of its notes (GRACE, DOUBLING, CUT, TAP, ROLL, BIRL, CLOSED, RANDOM) over three drones; SEL fills
the bag and the drones strike in, one after the other, and wail out when it empties. 13 pipes from around the world
(HIGHLAND, UILLEANN, GAITA, GAIDA, ZAMPOGNA, SMALLPIPES, MUSETTE, SACKPIPA, DUDY, GAJDY, MASHAK, MEZWED, TSAMBOUNA) set the
drones, the key, the concert pitch and the chanter scale. Four engines (FOLD, FORMANT, SWARM, FM), a partner chanter,
PURE intonation, drone BEAT, 49 scales applied last (or off), a reverb and a tempo echo, an LFO, the ARP, a SEQ with
motion lanes, 8 sounds. See [the operator manual](docs/OPERATOR-MANUAL.md).

New since 0.0.1:

- **The keyboard on the GLO page chooses the KEY**: the drones retune, and the SEQ and the ARP move into the new key
  (the nearest way). The keys play no notes on GLO.
- **ARP LATCH**: hold ARP. Let go of the keys and the arpeggio goes on; the next notes start a new one. Saved with the
  sound.
- GLO: the scales with long names (UKRAINIAN DORIAN, HARMONIC MINOR...) no longer blank their row.
- The sound check: LATCH and the GLO keys too.

## 0.0.1

The first SKIRL, on Dinghy (taken from LARSEN 0.0.1's platform). Named BOURDON until its release: another FM-1
firmware already has that name, so it is SKIRL, with a new boot logo (a long held note fading into dots, no bumblebee).

- **A chanter over three drones**: the melody one note at a time (the newest key on top, the held ones come back), the
  drones tuned to the key. **SEL fills the bag**: the drones strike in one after the other, rising into tune; SEL again
  and they sag and wail out (BAG: how long).
- **13 pipes** on HOME: HIGHLAND, UILLEANN, GAITA, GAIDA, ZAMPOGNA, SMALLPIPES, MUSETTE, SACKPIPA, DUDY, GAJDY, MASHAK,
  MEZWED, TSAMBOUNA. Each sets its drones, key and concert pitch, its chanter scale with its own cents (the scale
  PIPE'S OWN), its ornament, LET GO and partner.
- **Ornaments**: GRACE, DOUBLING, CUT, TAP, ROLL, BIRL, CLOSED, RANDOM; grace notes in the scale before every new note.
  **LET GO**: STOP, HOLD, GROUND (the chanter falls to the tonic).
- **PARTNER**: a second chanter in unison (shimmering), a 3rd, 5th, 6th or octave below, on the tonic, or on the last
  note.
- **Four engines**, one for the chanter, one for the drones: FOLD, FORMANT, SWARM, FM.
- **TUNING**: each drone's note (the tonic, 3rds, 4th, 5th over four octaves, or OFF), BEAT (the drones out of tune
  against each other). **PURE**: the chanter and the drones in pure intervals. **CONCERT**: ±50 cents.
- **The scale at the end, ON or OFF** (OFF: every key exactly the note it is). 49 scales.
- SPACE (a reverb) and a tempo ECHO; an LFO on VIBRATO, TIMBRE, DRONES, BEAT or SQUEEZE (the bag); the ARP; the SEQ
  with 4 motion lanes; 8 sounds and 8 USER slots; MIDI (CC 80: the bag).
- The sound check: every key within 1.2 cents, PURE and CONCERT within 1 cent, the grace notes, the bag, every sound
  and everything turned up at once under the limiter.
