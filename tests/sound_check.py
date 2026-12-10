#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""SKIRL's sound check: the firmware on the computer (the host build), driven through the FM-1's panel.

  python3 tests/sound_check.py

  PITCH     every key, the chanter a plain sine (FM, DEPTH 0), no ornament, the scale and PURE off, CONCERT 0: the
            pitch against the key, in cents. Then PURE on and CONCERT +45 on a few keys: the pure interval and the
            concert pitch must be in it.
  GRACE     a note with the GRACE ornament: its first milliseconds higher than the note, then the note
  BAG       SEL fills the bag: the drones sound; SEL again: they wail out and fall silent
  SOUNDS    every factory sound, the bag full: a phrase of notes. LEVEL (RMS while it plays), PEAK, DC
  WORST     everything up: the levels, the folds, the partner, the space, the echo, the LFO on the bag; a fast arp
  LATCH     hold ARP: the arpeggio goes on once the keys are let go
  TRANSPOSE a key pressed on the GLO page moves the KEY, and the SEQ with it
A scenario FAILS when PEAK > 17500 (the soft ceiling sits at 16000), the DC > 300, a pitch is off by more than 4 cents,
a sound is silent, or the drones do not come and go with the bag. The WAVs: build/host/check/."""
import array
import math
import subprocess
import sys
import wave
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
OUT = ROOT / "build/host/check"
BIN = OUT / "dinghy"
FS = 44100

OCT_DN, OCT_UP, FX, SEL, ENV, LFO, EDIT, GLO, HOME, SAVE, ARP, SEQ, PLAY, REC = range(14)
E_SEL, E_ALG, K1, K2, K3, K4, E_PRE = range(7)
FACTORY = ["FIRST LIGHT", "PEAT SMOKE", "COPPER BEE", "TWO REEDS", "NIGHT FERRY", "HONEY GLASS", "OLD STONE", "SALT MARSH"]
PURE = [0, 12, 4, 16, -14, -2, -10, 2, 14, -16, 18, -12]
fails = []


def build():
    OUT.mkdir(parents=True, exist_ok=True)
    subprocess.run(["cc", "-O2", "-Wall", "-Wno-unused-function", "-DDINGHY_HOST", '-DAPP_VER="check"',
                    "-Ifirmware/hal", "-Ifirmware/src", "-Ifirmware/gen", "-o", str(BIN), "firmware/src/dinghy.c"],
                   cwd=ROOT, check=True)


def run(name, lines, end):
    script = OUT / f"{name}.txt"
    script.write_text("\n".join(lines + [f"{end} end"]) + "\n")
    subprocess.run([str(BIN), str(OUT / name), str(script)], cwd=ROOT, check=True, capture_output=True, text=True)
    with wave.open(str(OUT / f"{name}.wav")) as w:
        a = array.array("h", w.readframes(w.getnframes()))
    return a[0::2]


def rms(x):
    return math.sqrt(sum(v * v for v in x) / len(x)) if x else 0.0


def seg(a, t0, t1):
    return a[int(t0 * FS):int(t1 * FS)]


def freq(x):
    """The frequency of a clean tone: upward zero crossings, interpolated."""
    c = []
    for i in range(1, len(x)):
        if x[i - 1] < 0 <= x[i]:
            c.append(i - 1 + (-x[i - 1]) / (x[i] - x[i - 1]))
    return (len(c) - 1) * FS / (c[-1] - c[0]) if len(c) > 2 else 0.0


def cents(f, midi):
    return 1200 * math.log2(f / (440 * 2 ** ((midi - 69) / 12))) if f > 0 else 9999.0


def check(ok, what):
    print(("  ok    " if ok else "  FAIL  ") + what)
    if not ok:
        fails.append(what)


# the plain chanter: FM, DEPTH 0, no ornament, LET GO STOP; the scale, PURE off; CONCERT 0
PLAIN = [f"100 {'enc'} {E_ALG} 2", "150 btn 6", f"200 enc {K2} -50", "250 btn 8", f"300 enc {K4} -10",
         "350 btn 4", f"400 enc {K4} -5", "450 btn 7", f"500 enc {K3} -1", f"550 enc {K4} -1", "600 btn 7",
         f"650 enc {K2} -45", "700 btn 8"]


def pitch():
    print("PITCH")
    lines, t = list(PLAIN), 1000
    for k in range(27):
        lines += [f"{t} keys {1 << k}", f"{t + 400} keys 0"]
        t += 500
    a = run("pitch", lines, t + 200)
    worst = 0.0
    for k in range(27):
        t0 = 1.0 + k * 0.5
        c = cents(freq(seg(a, t0 + 0.12, t0 + 0.38)), 53 + k)
        worst = max(worst, abs(c))
        if abs(c) > 4:
            print(f"    key {k}: {c:+.1f} cents")
    check(worst <= 4, f"27 keys F3..G5 within {worst:.1f} cents of the piano (scale off, PURE off)")
    # PURE on, CONCERT +45; the key is the pipe's (A# for HIGHLAND), so the degrees count from A#
    lines = [ln for ln in PLAIN if "550 enc" not in ln and "650 enc" not in ln]
    t = 1000
    keys = [5, 9, 12, 16, 19]                   # A#3, D4, F4, A4, C5
    for k in keys:
        lines += [f"{t} keys {1 << k}", f"{t + 400} keys 0"]
        t += 500
    a = run("pure", lines, t + 200)
    worst = 0.0
    for i, k in enumerate(keys):
        t0 = 1.0 + i * 0.5
        midi = 53 + k
        want = PURE[(midi - 10) % 12] + 45
        c = cents(freq(seg(a, t0 + 0.12, t0 + 0.38)), midi) - want
        worst = max(worst, abs(c))
    check(worst <= 4, f"PURE and CONCERT +45: the degrees within {worst:.1f} cents of their pure intervals")


def grace():
    print("GRACE")
    lines = [ln for ln in PLAIN if f"enc {K4} -10" not in ln]   # (the ORNAMENT left at GRACE)
    lines += [f"1000 keys {1 << 12}", "1600 keys 0"]
    a = run("grace", lines, 2000)
    early = freq(seg(a, 1.003, 1.024))
    late = freq(seg(a, 1.2, 1.5))
    check(early > late * 1.2, f"a GRACE before the note: {early:.0f} Hz for its first ms, then the note at {late:.0f} Hz")


def bag():
    print("BAG")
    a = run("bag", ["500 btn 3", "5000 btn 3"], 12000)
    before, full, gone = rms(seg(a, 0.1, 0.45)), rms(seg(a, 3.5, 4.8)), rms(seg(a, 10.5, 11.8))
    check(before < 5 and full > 500 and gone < 30,
          f"no drones before, drones with the bag full (RMS {full:.0f}), silence once it is empty (RMS {gone:.0f})")


def measure(name, a, t0, t1):
    s = seg(a, t0, t1)
    lev, peak, dc = rms(s), max(abs(v) for v in a), sum(s) / max(1, len(s))
    ok = peak <= 17500 and abs(dc) <= 300 and lev > 300
    check(ok, f"{name:12s} LEVEL {lev:6.0f}  PEAK {peak:6d}  DC {dc:+5.0f}")


def sounds():
    print("SOUNDS")
    phrase = [0x20000, 0x80000, 0x200000, 0x100000, 0x80000, 0x20, 0x20000]
    for i, name in enumerate(FACTORY):
        lines = [f"100 enc {E_PRE} {i}", "300 btn 3"] if i else ["300 btn 3"]
        t = 2500
        for k in phrase:
            lines += [f"{t} keys {k}"]
            t += 350
        lines += [f"{t} keys 0"]
        a = run(f"sound{i}", lines, t + 2500)
        measure(name, a, 2.5, t / 1000)


def worst():
    print("WORST")
    lines = ["200 btn 3", f"300 enc {K2} 30", f"350 enc {K3} 30", f"400 enc {K4} 1",
             "450 btn 6", f"500 enc {E_ALG} -3", f"550 enc {K2} 50", f"600 enc {K3} 50", f"650 enc {K4} 1",
             "700 btn 6", f"750 enc {K1} -3", f"800 enc {K2} 50", f"850 enc {K3} 50",
             "900 btn 2", f"950 enc {K1} 50", f"1000 enc {K2} 50", f"1050 enc {K4} 50",
             "1100 btn 5", "1150 btn 5", f"1200 enc {K1} 4", f"1250 enc {K3} 50", f"1300 enc {K2} 30",
             "1400 btn 10", "1450 btn 10", "1500 keys 0x2284A0"]
    a = run("worst", lines + ["9000 keys 0", "9100 btn 3"], 14000)
    measure("EVERYTHING", a, 2.0, 9.0)


def peak_hz(x, lo=200, hi=700):
    """The strongest frequency between lo and hi (Goertzel, 1 Hz apart, the peak interpolated; no numpy)."""
    x = list(x)
    n = len(x)
    w = [0.5 - 0.5 * math.cos(2 * math.pi * i / (n - 1)) for i in range(n)]
    x = [v * wi for v, wi in zip(x, w)]

    def power(f):
        c = 2 * math.cos(2 * math.pi * f / FS)
        s1 = s2 = 0.0
        for v in x:
            s1, s2 = v + c * s1 - s2, s1
        return s1 * s1 + s2 * s2 - c * s1 * s2

    best = max(range(lo, hi), key=power)
    y0, y1, y2 = (math.log(power(best + d) + 1e-9) for d in (-1, 0, 1))
    return best + 0.5 * (y0 - y2) / (y0 - 2 * y1 + y2)


def latch():
    print("LATCH")
    base = PLAIN + ["1000 btn 10", "1050 btn 10"]
    on = run("latch", base + ["1100 btndown 10", "1900 btnup 10", f"2000 keys {1 << 12}", "2300 keys 0"], 4500)
    off = run("nolatch", base + [f"2000 keys {1 << 12}", "2300 keys 0"], 4500)
    a, b = rms(seg(on, 3.0, 4.2)), rms(seg(off, 3.0, 4.2))
    check(a > 300 and b < a / 50, f"hold ARP: the ARP plays on after the keys are let go (RMS {a:.0f}; unlatched, only the reverb tail: {b:.0f})")


def transpose():
    print("TRANSPOSE")
    lines = PLAIN + ["900 btn 11", f"950 enc {K2} 10", "1000 btn 13", f"1100 keys {1 << 12}", "1200 keys 0",
                     "1300 btn 13", "1400 btn 12", "3000 btn 7", f"3100 keys {1 << 21}", "3200 keys 0"]
    a = run("transpose", lines, 5200)
    f0, f1 = peak_hz(seg(a, 2.2, 2.6)), peak_hz(seg(a, 4.2, 4.6))
    c = 1200 * math.log2(f1 / f0)
    check(abs(c - 400) < 10, f"a key on GLO (D, the key was A#): the SEQ from {f0:.1f} Hz to {f1:.1f} Hz, {c:+.0f} cents (want +400)")


build()
pitch()
grace()
bag()
sounds()
worst()
latch()
transpose()
print("\n" + ("ALL PASSED" if not fails else f"{len(fails)} FAILED"))
sys.exit(1 if fails else 0)
