/* SPDX-License-Identifier: GPL-3.0-only */
/* BOURDON's sound. Everything here runs in the audio interrupt (or is set up for it by the main loop).
 *
 *   THE CHANTER   the melody: one voice, as on a real chanter (the newest key wins; the keys underneath come back when
 *                 you let go). Every new note can come with an ORNAMENT: short grace notes in the scale, played before
 *                 the note, the way a piper separates notes on an instrument that never stops sounding.
 *                 LET GO says what happens with no key held: STOP (silence), HOLD (the last note goes on) or GROUND
 *                 (it falls to the tonic, as an open chanter does).
 *   THE PARTNER   a second chanter under the first (as on the zampogna, the gaida's double chanters, the mezwed): in
 *                 unison a little out of tune, a third, a fifth, a sixth, an octave below, on the tonic, or on the
 *                 note you played before.
 *   THE DRONES    three, each on an interval of the tonic (the PIPE sets them, the TUNING page changes them). They
 *                 only sound when the BAG is full: SEL fills it (the drones strike in one after the other, rising into
 *                 tune) and empties it (they sag and wail out).
 *   THE ENGINES   not a bagpipe's reed: FOLD (a sine folded back on itself), FORMANT (a buzz with a vowel in it), SWARM
 *                 (five saws a little apart), FM (two operators). The chanter has one, the drones another.
 *   THE SPACE     a reverb (a hall to a glen) and a tempo echo, in parallel after the voices.
 *   THE LIMITER   last: a DC blocker, a peak limiter, a soft ceiling.
 *
 * Every number is an integer (no FPU): pitches in 1/256 semitone (Q8), levels Q15 (32768 = 1.0). The control rate is a
 * block of 16 frames; the voices run at the full 44.1 kHz. */
#include "bourdon_tables.h"

#define SUB 16u
#define Q15 32767
#define NV 5u                                   /* voices: 0 the chanter, 1 the partner, 2 3 4 the drones */
#define ND 3u
#define ECHO_N 65536u                           /* 1.49 s */
#define NSAW 5u

#ifdef DINGHY_HOST
#define POOL
#else
#define POOL __attribute__((section(".pool")))
#endif

static inline int32_t sinq(uint32_t ph)         /* 2^32 a cycle -> -32767..32767 */
{
    uint32_t i = ph >> 22, f = (ph >> 6) & 0xFFFFu;
    int32_t a = sine1k[i], b = sine1k[i + 1u];
    return a + (((b - a) * (int32_t)f) >> 16);
}
static inline int32_t clampi(int32_t v, int32_t lo, int32_t hi) { return v < lo ? lo : v > hi ? hi : v; }
static inline int32_t mul15(int32_t a, int32_t b) { return (int32_t)(((int64_t)a * b) >> 15); }
static inline int32_t softq(int32_t v)          /* tanh-like, Q15 in (+-4.0 = +-131072) -> Q15 out (+-32767) */
{
    v = clampi(v, -131072, 131071) + 131072;
    uint32_t i = (uint32_t)v >> 8, f = (uint32_t)v & 255u;
    int32_t a = soft_tab[i], b = soft_tab[i + 1u];
    return a + (((b - a) * (int32_t)f) >> 8);
}
static uint32_t rnd_next(uint32_t *s) { *s = *s * 1664525u + 1013904223u; return *s >> 16; }   /* 0..65535 */

static uint32_t pitch_inc(int32_t p)            /* a pitch (Q8 semitones) -> the phase step a 44.1 kHz frame */
{
    p = clampi(p, 0, 135 * 256);
    uint32_t oct = (uint32_t)p / 3072u, r = (uint32_t)p - oct * 3072u, i = r >> 2, f = r & 3u;
    uint32_t a = exp2_q30[i], ratio = a + (((exp2_q30[i + 1u] - a) * f) >> 2);
    return (uint32_t)(((uint64_t)INC_NOTE0 * ratio) >> 30) << oct;
}
static uint32_t pitch_hz_q8(int32_t p)          /* a pitch -> Hz (Q8) */
{
    p = clampi(p, 0, 127 * 256 + 255);
    uint32_t n = (uint32_t)p >> 8, f = (uint32_t)p & 255u;
    return (uint32_t)(((uint64_t)hz_q8[n] * exp2_q30[f >> 2]) >> 30);
}
static int32_t lpk_at(int32_t p)                /* a cutoff (Q8 pitch) -> a one-pole low-pass's coefficient (Q16) */
{
    p = clampi(p, 0, 136 * 256 - 1);
    uint32_t i = (uint32_t)p >> 6, f = (uint32_t)p & 63u;
    int32_t a = (int32_t)lp_k[i], b = (int32_t)lp_k[i + 1u];
    return a + (((b - a) * (int32_t)f) >> 6);
}

/* ============================================================================ the main loop's settings (published) */
enum { E_FOLD, E_FORMANT, E_SWARM, E_FM, ENGINES };
static const char *const engine_names[ENGINES] = {"FOLD", "FORMANT", "SWARM", "FM"};
static const char *const timbre_names[ENGINES] = {"FOLDS", "VOWEL", "SPREAD", "DEPTH"};
static const char *const colour_names[ENGINES] = {"TILT", "NARROW", "BRIGHT", "RATIO"};
#define FM_RATIOS 10u
static const uint16_t fm_ratio_q8[FM_RATIOS] = {128, 256, 384, 512, 640, 768, 896, 1024, 1280, 1792};
static const char *const fm_ratio_names[FM_RATIOS] = {"1:0.5", "1:1", "1:1.5", "1:2", "1:2.5", "1:3", "1:3.5", "1:4", "1:5", "1:7"};

enum { OR_OFF, OR_GRACE, OR_DOUBLING, OR_CUT, OR_TAP, OR_ROLL, OR_BIRL, OR_CLOSED, OR_RANDOM, ORNAMENTS };
static const char *const ornament_names[ORNAMENTS] = {"OFF", "GRACE", "DOUBLING", "CUT", "TAP", "ROLL", "BIRL", "CLOSED", "RANDOM"};
#define GAP 99                                  /* (a silence, not a note: CLOSED) */
#define SELF 0                                  /* (the note itself, short, inside an ornament) */
static const int8_t ornament_steps[ORNAMENTS][4] = {   /* scale steps from the note, before it; 127 ends */
    {127}, {5, 127}, {5, SELF, 1, 127}, {1, 127}, {-1, 127}, {1, SELF, -1, 127}, {-2, -1, -2, 127}, {GAP, 127}, {127},
};
static uint8_t orn_has_self(uint32_t o, uint32_t k) { return k > 0u && ornament_steps[o][k] == SELF; }

enum { LG_STOP, LG_HOLD, LG_GROUND, LET_GOS };
static const char *const letgo_names[LET_GOS] = {"STOP", "HOLD", "GROUND"};

enum { PA_OFF, PA_UNISON, PA_THIRD, PA_FIFTH, PA_SIXTH, PA_OCTAVE, PA_TONIC, PA_LAST, PARTNERS };
static const char *const partner_names[PARTNERS] = {"OFF", "UNISON", "3RD BELOW", "5TH BELOW", "6TH BELOW",
                                                     "OCTAVE BELOW", "TONIC", "LAST NOTE"};

enum { LT_VIBRATO, LT_TIMBRE, LT_DRONES, LT_BEAT, LT_SQUEEZE, LFO_TARGETS };
static const char *const lfo_target_names[LFO_TARGETS] = {"VIBRATO", "TIMBRE", "DRONES", "BEAT", "SQUEEZE"};
enum { LS_SINE, LS_TRIANGLE, LS_SQUARE, LS_RANDOM, LFO_SHAPES };
static const char *const lfo_shape_names[LFO_SHAPES] = {"SINE", "TRIANGLE", "SQUARE", "RANDOM"};

/* the two parts: 0 the chanter (and its partner), 1 the drones */
static volatile uint32_t part_eng[2] = {E_FORMANT, E_SWARM};
static volatile int32_t part_timbre[2] = {12000, 12000}, part_colour[2] = {16000, 16000};
static volatile int32_t chanter_lvl = 24000, partner_lvl = 16000, drone_lvl = 20000;
static volatile uint32_t ornament = OR_GRACE, letgo = LG_STOP, partner = PA_OFF;
static volatile uint32_t grace_frames = 1100;
static volatile int32_t atk_step = 4000, rel_step = 400;
static volatile int32_t ground_pitch = 57 * 256;   /* GROUND: the tonic in the chanter's register */
static volatile int32_t drone_target[ND] = {-1, -1, -1};   /* Q8 (-1: that drone is off) */
static volatile uint32_t bag_on;
static volatile int32_t bag_step = 60;           /* how fast a drone's air comes and goes, Q15 a block */
static volatile int32_t sag_q8 = 1536;           /* how far a drone sags when its air goes: up to 6 semitones */
static volatile uint32_t lfo_inc, lfo_on_now;
static volatile int32_t lfo_depth_q15, lfo_target, lfo_shape;
static volatile int32_t rev_size_q15 = 16000, rev_mix_q15 = 9000;
static volatile int32_t echo_len = 22050, echo_fb_q15, echo_mix_q15;
static volatile int32_t level_q15 = 26000;
static volatile uint32_t fx_bpm = 120;

/* for the screen */
static volatile int32_t chanter_pub = -1;        /* the chanter's pitch now (-1: silent), graces too */
static volatile uint32_t chanter_grace_pub;      /* 1 while an ornament plays */
static volatile int32_t chanter_lev_pub, partner_pub = -1;
static volatile int32_t drone_air_pub[ND], drone_pitch_pub[ND];
static volatile int32_t out_lev_pub, lim_pub = Q15;
static volatile uint32_t lfo_ph_pub;

/* ======================================================================================= the notes (queue) */
enum { EV_OFF, EV_ON, EV_ALL_OFF };
typedef struct { uint8_t type, note; int16_t pitch; } nev_t;   /* pitch Q8 (the scale already in it) */
#define NQ 64u
static nev_t nq[NQ];
static volatile uint32_t nq_w, nq_r;
static void ev_send(uint8_t type, uint8_t note, int32_t pitch)   /* (the main loop) */
{
    if (nq_w - nq_r >= NQ) return;
    nev_t e = {type, note, (int16_t)pitch};
    nq[nq_w % NQ] = e;
    nq_w++;
}
static void note_send(uint8_t on, uint8_t note, int32_t pitch, int32_t vel)   /* (on 2 = all off) */
{
    (void)vel;
    ev_send(on == 2u ? EV_ALL_OFF : on ? EV_ON : EV_OFF, note, pitch);
}

/* the scale, for an ornament's graces and the partner (dinghy.c: the scale's steps, PURE in them) */
static int32_t step_pitch_from(uint8_t note, int32_t steps);
static int32_t tonic_below(int32_t pitch);

/* ============================================================================================== the voices */
typedef struct {
    uint32_t ph[NSAW];                          /* the phases (FOLD, FORMANT, FM: ph[0]; FM's modulator ph[1]) */
    int32_t lp1, lp2;
    int32_t pitch, target;                      /* Q8: where it is, where it glides to */
    int32_t amp;                                /* Q15, as last block left it */
} voice_t;
static voice_t vo[NV];

/* ---- the chanter: one voice, the newest key on top of the held ones */
static struct {
    uint8_t gate, note, sounding, gr_n, gr_i, gr_orn, pad[2];
    int32_t target, last;                       /* the note now, the one before it (the partner's LAST NOTE) */
    int32_t gr_pitch[4];                        /* the ornament before the note (-1: a gap) */
    uint32_t gr_left;
    int32_t env;                                /* Q15 */
} chs;
static uint8_t stack[16], stack_n;
static int16_t stack_pitch[128];
static uint32_t orn_rnd = 0x51ED270Bu;

static void chanter_go(uint8_t note, int32_t pitch, uint8_t ornamented)
{
    pitch = clampi(pitch, 12 * 256, 116 * 256);
    if (chs.target != pitch) chs.last = chs.target;
    uint32_t o = ornament;
    if (o == OR_RANDOM) o = OR_GRACE + rnd_next(&orn_rnd) % 5u;   /* (GRACE .. ROLL) */
    chs.gr_n = 0;
    chs.gr_i = 0;
    chs.gr_orn = (uint8_t)o;
    if (ornamented && o != OR_OFF)
        for (uint32_t k = 0; k < 4u && ornament_steps[o][k] != 127; k++) {
            int32_t s = ornament_steps[o][k];
            if (s == GAP) { if (chs.sounding) chs.gr_pitch[chs.gr_n++] = -1; continue; }
            chs.gr_pitch[chs.gr_n++] = orn_has_self(o, k) ? pitch : clampi(step_pitch_from(note, s), 12 * 256, 120 * 256);
        }
    chs.gr_left = grace_frames;
    chs.target = pitch;
    chs.note = note;
    chs.gate = 1;
}

static void chanter_let_go(void)
{
    if (letgo == LG_HOLD) return;
    if (letgo == LG_GROUND) { if (chs.target != ground_pitch) chanter_go(0, ground_pitch, 0); return; }
    chs.gate = 0;
}

static void stack_remove(uint8_t note)
{
    for (uint8_t i = 0; i < stack_n; i++)
        if (stack[i] == note) { for (uint8_t j = i; j + 1u < stack_n; j++) stack[j] = stack[j + 1u]; stack_n--; return; }
}

static void chan_note_on(uint8_t note, int32_t pitch)
{
    note &= 127u;
    stack_remove(note);
    if (stack_n < 16u) stack[stack_n++] = note;
    stack_pitch[note] = (int16_t)pitch;
    chanter_go(note, pitch, 1);
}

static void chan_note_off(uint8_t note)
{
    note &= 127u;
    uint8_t was_top = stack_n && stack[stack_n - 1u] == note;
    stack_remove(note);
    if (!was_top) return;
    if (stack_n) { uint8_t n = stack[stack_n - 1u]; chanter_go(n, stack_pitch[n], 0); return; }   /* (back down: no grace) */
    chanter_let_go();
}

static void chan_all_off(void)
{
    stack_n = 0;
    chs.gate = 0;
    chs.gr_n = 0;
}

/* (the ARP and the SEQ call these) */
static void voice_on(uint8_t note, int32_t pitch, int32_t vel) { (void)vel; chan_note_on(note, pitch); }
static void voice_off(uint8_t note) { chan_note_off(note); }

/* ---- the ARP (in the ISR: on the clock's ticks while it runs, else on its own grid at the tempo) */
enum { AP_UP, AP_DOWN, AP_UPDOWN, AP_RANDOM, AP_ORDER, ARP_PATTERNS };
static const char *const arp_pattern_names[ARP_PATTERNS] = {"UP", "DOWN", "UP DOWN", "RANDOM", "AS PLAYED"};
static const uint8_t arp_div[] = {24, 16, 12, 8, 6, 4, 3};      /* ticks of 24 a quarter */
static const char *const arp_rate_names[] = {"1/4", "1/4 T", "1/8", "1/8 T", "1/16", "1/16 T", "1/32"};
#define ARP_RATES (sizeof arp_div)
#define HELD_MAX 16u
static struct { uint8_t note[HELD_MAX]; int16_t pitch[HELD_MAX]; uint8_t n; } held_pub;   /* as played (main loop) */
static volatile uint32_t held_seq;
static volatile uint32_t arp_on, arp_pattern, arp_rate = 4, arp_octaves = 1, arp_gate_q8 = 128;
static uint32_t arp_pos, arp_rnd = 0x2545F491u, arp_grid, arp_last_clk = ~0u, arp_gate_left;
static uint8_t arp_note_on, arp_sounding;
static volatile int32_t arp_step_pub = -1;

static void arp_fire(void)
{
    uint8_t n = held_pub.n;
    if (arp_note_on) { voice_off(arp_sounding); arp_note_on = 0; }
    if (!n) return;
    uint8_t idx[HELD_MAX];                      /* the held notes, low to high (or as played) */
    for (uint8_t i = 0; i < n; i++) idx[i] = i;
    if (arp_pattern != AP_ORDER)
        for (uint8_t i = 1; i < n; i++) { uint8_t t = idx[i]; int8_t j = (int8_t)i - 1;
            while (j >= 0 && held_pub.pitch[idx[j]] > held_pub.pitch[t]) { idx[j + 1] = idx[j]; j--; } idx[j + 1] = t; }
    uint32_t oct = arp_octaves ? arp_octaves : 1u, len = n * oct, i;
    switch (arp_pattern) {
    case AP_DOWN: i = len - 1u - arp_pos % len; break;
    case AP_UPDOWN: { uint32_t per = len > 1u ? 2u * len - 2u : 1u, p = arp_pos % per; i = p < len ? p : per - p; break; }
    case AP_RANDOM: i = rnd_next(&arp_rnd) % len; break;
    default: i = arp_pos % len; break;
    }
    arp_pos++;
    uint8_t k = idx[i % n];
    int32_t pitch = held_pub.pitch[k] + (int32_t)(i / n) * 3072;
    arp_sounding = (uint8_t)clampi(held_pub.note[k] + (int32_t)(i / n) * 12, 0, 127);
    voice_on(arp_sounding, pitch, 0);
    arp_note_on = 1;
    arp_step_pub = (int32_t)i;
}

/* ---- the SEQ: 32 steps, a note each (0 = a rest), played while the transport runs */
#define SEQ_MAX 32u
static struct { uint8_t note[SEQ_MAX]; uint8_t n; } seq;   /* (the main loop writes; the ISR reads) */
static volatile uint32_t seq_rate = 4, seq_gate_q8 = 160;
static volatile int32_t seq_step_pub = -1;
static uint8_t seq_note_on, seq_sounding;
static uint32_t seq_gate_left, seq_last_step = ~0u;
static int32_t seq_pitch_of(uint8_t note);      /* (the scale: dinghy.c) */

static void seq_arp_block(uint32_t n)
{
    uint32_t bpm = fx_bpm ? fx_bpm : 120u;
    uint32_t step_frames = 110250u * arp_div[arp_rate % ARP_RATES] / bpm;   /* 44100 x 60 / 24 / bpm x ticks */
    uint8_t tick = 0;
    if (clk_run) {
        uint32_t t = clk_tick / arp_div[arp_rate % ARP_RATES];
        if (t != arp_last_clk) { arp_last_clk = t; tick = 1; arp_grid = 0; } else arp_grid += n;
    } else {
        arp_last_clk = ~0u;
        arp_grid += n;
        if (arp_grid >= step_frames) { arp_grid -= step_frames; if (arp_grid >= step_frames) arp_grid = 0; tick = 1; }
    }
    static uint8_t had_notes;
    uint8_t notes = held_pub.n != 0 && arp_on;
    if (notes && !had_notes) { arp_pos = 0; arp_fire(); arp_gate_left = step_frames * arp_gate_q8 >> 8; tick = 0; }
    if (!notes && had_notes && arp_note_on) { voice_off(arp_sounding); arp_note_on = 0; arp_step_pub = -1; }
    had_notes = notes;
    if (notes && tick) { arp_fire(); arp_gate_left = step_frames * arp_gate_q8 >> 8; }
    if (arp_note_on) { if (arp_gate_left > n) arp_gate_left -= n; else { voice_off(arp_sounding); arp_note_on = 0; } }

    /* the SEQ */
    if (clk_run && seq.n) {
        uint32_t per = arp_div[seq_rate % ARP_RATES], abs = clk_tick / per, s = abs % seq.n;
        if (abs != seq_last_step) {
            seq_last_step = abs;
            if (seq_note_on) { voice_off(seq_sounding); seq_note_on = 0; }
            seq_step_pub = (int32_t)s;
            if (seq.note[s]) {
                seq_sounding = seq.note[s];
                voice_on(seq_sounding, seq_pitch_of(seq_sounding), 0);
                seq_note_on = 1;
                seq_gate_left = 110250u * per / bpm * seq_gate_q8 >> 8;
            }
        }
        if (seq_note_on) { if (seq_gate_left > n) seq_gate_left -= n; else { voice_off(seq_sounding); seq_note_on = 0; } }
    } else {
        if (seq_note_on) { voice_off(seq_sounding); seq_note_on = 0; }
        seq_step_pub = -1;
        seq_last_step = ~0u;
    }
}

/* ============================================================================================== the LFO */
static uint32_t lfo_ph, lfo_rnd = 0x1234567u;
static int32_t lfo_hold, lfo_prev_half;
static int32_t lfo_value(uint32_t ph)           /* -32767 .. 32767 */
{
    switch (lfo_shape) {
    case LS_TRIANGLE: { int32_t t = (int32_t)(ph >> 16); return t < 32768 ? t * 2 - 32767 : (65535 - t) * 2 - 32767; }
    case LS_SQUARE: return ph < 0x80000000u ? 32767 : -32767;
    case LS_RANDOM:
        if ((int32_t)(ph >> 31) != lfo_prev_half) { lfo_prev_half = (int32_t)(ph >> 31); lfo_hold = (int32_t)rnd_next(&lfo_rnd) - 32768; }
        return lfo_hold;
    default: return sinq(ph);
    }
}

/* ============================================================================================== the engines
 * A voice's numbers for one block (worked out once a block), then one sample at a time. */
typedef struct {
    uint32_t inc[NSAW];
    uint32_t mod_inc, ratio_q8;
    int32_t a, b, k;                            /* the engine's own: FOLD drive and tilt; FORMANT narrowness; FM depth */
    int32_t amp0, amp_step;
    uint8_t eng;
} vblock_t;

static void voice_setup(vblock_t *vb, voice_t *v, uint32_t eng, int32_t timbre, int32_t colour, int32_t amp)
{
    int32_t p = v->pitch;
    uint32_t inc = pitch_inc(p);
    vb->eng = (uint8_t)eng;
    vb->inc[0] = inc;
    timbre = clampi(timbre, 0, Q15);
    colour = clampi(colour, 0, Q15);
    switch (eng) {
    case E_FOLD:                                /* the sine's gain into the folder: 0.9 .. 6; TILT: an offset (even) */
        vb->a = 29491 + (int32_t)(((int64_t)timbre * timbre * 5) >> 15);
        vb->b = colour >> 1;
        vb->k = lpk_at(p + 7 * 256 + timbre * 60 / 256);   /* (a little smoothing over the folds) */
        break;
    case E_FORMANT: {                           /* VOWEL: a formant 1 .. 12 times the pitch; NARROW: the window */
        uint32_t r = 256u + (uint32_t)timbre * 11u / 128u;     /* (Q8: 256 .. 3072) */
        uint32_t fhz = pitch_hz_q8(p) * (r >> 4) >> 4;           /* (keep the formant under ~5 kHz) */
        if (fhz > 5000u * 256u) r = r * (5000u * 256u) / fhz;   /* (fits 32 bits: r <= 3072) */
        vb->ratio_q8 = r < 256u ? 256u : r;
        vb->b = colour;
        break;
    }
    case E_SWARM: {                             /* five saws, SPREAD up to +-25 cents; BRIGHT: the low-pass */
        static const int8_t at[NSAW] = {0, -2, 2, -4, 4};
        int32_t spread = timbre * 16 / 32768;   /* (Q8 of a quarter: up to 0.25 semitone at the edges) */
        for (uint32_t i = 1; i < NSAW; i++) vb->inc[i] = pitch_inc(p + at[i] * spread);
        vb->k = lpk_at(p + 6 * 256 + (int32_t)(((int64_t)colour * 60 * 256) >> 15));
        break;
    }
    default: {                                  /* FM: DEPTH 0 .. 4 radians; RATIO the modulator's */
        uint32_t ri = (uint32_t)colour * FM_RATIOS / 32768u;
        vb->mod_inc = (uint32_t)(((uint64_t)inc * fm_ratio_q8[ri % FM_RATIOS]) >> 8);
        vb->a = (int32_t)(((int64_t)timbre * timbre) >> 15);   /* (DEPTH squared: gentle at the start) */
        break;
    }
    }
    vb->amp0 = v->amp;
    vb->amp_step = (amp - v->amp) / (int32_t)SUB;
    v->amp = amp;
}

static inline int32_t voice_sample(const vblock_t *vb, voice_t *v)
{
    int32_t y;
    switch (vb->eng) {
    case E_FOLD: {
        v->ph[0] += vb->inc[0];
        int32_t x = mul15(sinq(v->ph[0]), vb->a) + vb->b;      /* (a folder: a triangle of the input) */
        uint32_t u = (uint32_t)(x + 32768) & 0x1FFFFu;
        y = u < 65536u ? (int32_t)u - 32768 : 98303 - (int32_t)u;
        v->lp1 += (int32_t)(((int64_t)(y - v->lp1) * vb->k) >> 16);
        y = v->lp1;
        break;
    }
    case E_FORMANT: {
        uint32_t old = v->ph[0];
        v->ph[0] += vb->inc[0];
        if (v->ph[0] < old) v->ph[1] = 0;       /* (a new period: the formant starts again from zero) */
        else v->ph[1] = (uint32_t)(((uint64_t)v->ph[0] * vb->ratio_q8) >> 8);
        int32_t w = 32767 - (int32_t)(v->ph[0] >> 17);           /* the window falls over the period */
        int32_t w2 = (w * w) >> 15;
        w += (int32_t)(((int64_t)(((w2 * w2) >> 15) - w) * vb->b) >> 15);   /* NARROW: towards w^4 */
        y = (sinq(v->ph[1]) * w) >> 15;
        y = y * 3 >> 1;
        break;
    }
    case E_SWARM: {
        int32_t s = 0;
        for (uint32_t i = 0; i < NSAW; i++) { v->ph[i] += vb->inc[i]; s += (int32_t)(v->ph[i] >> 16) - 32768; }
        s = s * 2 / 5;
        v->lp1 += (int32_t)(((int64_t)(s - v->lp1) * vb->k) >> 16);
        v->lp2 += (int32_t)(((int64_t)(v->lp1 - v->lp2) * vb->k) >> 16);
        y = v->lp2;
        break;
    }
    default: {
        v->ph[1] += vb->mod_inc;
        v->ph[0] += vb->inc[0];
        int32_t m = sinq(v->ph[1]);
        y = sinq(v->ph[0] + (uint32_t)(((int64_t)m * vb->a * 83443) >> 15));   /* (83443: 4 radians of phase / 32768) */
        break;
    }
    }
    return y;
}

/* ============================================================================================== the space */
#define RV_C 4u
#define RV_A 4u
static const uint16_t rv_comb_len[RV_C] = {3203, 3407, 2957, 3613};   /* (the longest, at SIZE 100) */
static const uint16_t rv_ap_len[RV_A] = {556, 441, 579, 337};
static int16_t rv_comb[RV_C][4096] POOL;
static int16_t rv_ap[RV_A][1024] POOL;
static uint32_t rv_w;
static int32_t rv_lp[RV_C];
static int16_t echo_buf[ECHO_N] POOL;
static uint32_t echo_w;
static int32_t echo_lp;

static inline int32_t allpass(uint32_t i, int32_t x)
{
    uint32_t L = rv_ap_len[i];
    int32_t d = rv_ap[i][(rv_w - L) & 1023u];
    int32_t v = x + (d >> 1);
    rv_ap[i][rv_w & 1023u] = (int16_t)clampi(v, -32767, 32767);
    return d - (v >> 1);
}

/* ================================================================================================ the block */
static int32_t out_dc[2], lim_env;
static uint32_t drone_rnd = 0xACE1u;
static int32_t drone_air[ND];
static uint32_t bag_t;                          /* blocks since the bag was filled */

static void bourdon_block(int32_t *out, uint32_t frames)
{
    /* ---- the events from the main loop */
    while (nq_r != nq_w) {
        nev_t e = nq[nq_r % NQ];
        nq_r++;
        switch (e.type) {
        case EV_ON: chan_note_on(e.note, e.pitch); break;
        case EV_OFF: chan_note_off(e.note); break;
        default: chan_all_off(); break;
        }
    }

    for (uint32_t b = 0; b < frames; b += SUB) {
        uint32_t n = frames - b < SUB ? frames - b : SUB;
        seq_arp_block(n);
        if (!chs.gate && letgo == LG_GROUND && chs.env && !stack_n) chanter_let_go();   /* (GROUND chosen while silent) */

        /* ---- the LFO */
        lfo_ph += lfo_inc * n;
        lfo_ph_pub = lfo_ph;
        int32_t lfo = lfo_on_now ? mul15(lfo_value(lfo_ph), lfo_depth_q15) : 0;
        int32_t vib = 0, tim = 0, dtrem = Q15, beat = 0, squeeze = 0;
        switch (lfo_target) {
        case LT_VIBRATO: vib = (lfo * 256) >> 15; break;         /* (a semitone either way) */
        case LT_TIMBRE: tim = lfo >> 1; break;
        case LT_DRONES: dtrem = clampi(Q15 - ((lfo_depth_q15 - lfo) >> 1), 0, Q15); break;   /* (a swell, never louder) */
        case LT_BEAT: beat = (lfo * 20) >> 15; break;            /* (up to 8 cents) */
        default: squeeze = lfo > 0 ? lfo : 0; break;             /* (the bag squeezed: flat and quieter) */
        }

        /* ---- the chanter: its ornament, its envelope, its pitch */
        int32_t cp;
        if (chs.gr_i < chs.gr_n) {
            cp = chs.gr_pitch[chs.gr_i];
            if (chs.gr_left > n) chs.gr_left -= n; else { chs.gr_i++; chs.gr_left = grace_frames; }
        } else cp = chs.target;
        uint8_t gap = cp < 0;
        if (chs.gate && !gap) { chs.env += atk_step; if (chs.env > Q15) chs.env = Q15; }
        else { chs.env -= gap ? 3000 : rel_step; if (chs.env < 0) chs.env = 0; }
        chs.sounding = chs.env > 0 && chs.gate;
        if (!gap) vo[0].pitch = cp;
        chanter_pub = chs.env > 200 ? (gap ? -1 : cp) : -1;
        chanter_grace_pub = chs.gr_i < chs.gr_n;
        int32_t pp = -1;                        /* the partner */
        switch (partner) {
        case PA_UNISON: pp = chs.target + 31; break;               /* (12 cents: it beats) */
        case PA_THIRD: pp = step_pitch_from(chs.note, -2); break;
        case PA_FIFTH: pp = step_pitch_from(chs.note, -4); break;
        case PA_SIXTH: pp = step_pitch_from(chs.note, -5); break;
        case PA_OCTAVE: pp = chs.target - 3072; break;
        case PA_TONIC: pp = tonic_below(chs.target); break;
        case PA_LAST: pp = chs.last ? chs.last : chs.target; break;
        default: break;
        }
        if (chs.note == 0 && partner >= PA_THIRD && partner <= PA_SIXTH) pp = tonic_below(chs.target);   /* (GROUND) */
        if (pp >= 0) vo[1].pitch = clampi(pp, 12 * 256, 116 * 256);
        partner_pub = pp >= 0 && chs.env > 200 ? pp : -1;
        int32_t press = (int32_t)(((int64_t)squeeze * 20) >> 15);   /* (squeezed: up to 20 cents flat) */
        vo[0].pitch += vib - press;
        vo[1].pitch += vib - press;
        int32_t camp = mul15(mul15(chs.env, chs.env), chanter_lvl);
        camp = mul15(camp, Q15 - (squeeze >> 2));
        chanter_lev_pub = camp;

        /* ---- the drones and the bag */
        if (bag_on) bag_t++; else bag_t = 0;
        int32_t damp[ND];
        for (uint32_t i = 0; i < ND; i++) {
            voice_t *v = &vo[2 + i];
            int32_t t = drone_target[i];
            uint8_t on = bag_on && t >= 0 && bag_t * (uint32_t)bag_step > i * 26000u;   /* (one after the other) */
            if (on) drone_air[i] = clampi(drone_air[i] + bag_step, 0, Q15);
            else drone_air[i] = clampi(drone_air[i] - (t < 0 ? bag_step * 4 : bag_step / 2 + 1), 0, Q15);
            if (t >= 0) {
                if (v->target < 0 || !drone_air[i]) v->target = t;
                else { int32_t d = t - v->target; v->target += clampi(d, -3, 3); }   /* (a tuning change: it slides) */
            }
            int32_t air = drone_air[i], lack = Q15 - air;
            int32_t sag = (int32_t)(((int64_t)mul15(lack, lack) * sag_q8) >> 15);
            int32_t wob = ((int32_t)rnd_next(&drone_rnd) - 32768) >> 13;   /* (a breath of unsteadiness) */
            int32_t bt = i == 1u ? beat : i == 2u ? -beat : 0;
            v->pitch = v->target - sag + bt - (press >> 1) + (air < Q15 ? wob : 0);
            int32_t a = mul15(air, air);
            a = mul15(a, drone_lvl);
            a = mul15(a, dtrem);
            damp[i] = a / 2;                    /* (three drones together) */
            drone_air_pub[i] = air;
            drone_pitch_pub[i] = t >= 0 ? v->pitch : -1;
        }

        /* ---- each voice's numbers for this block */
        vblock_t vb[NV];
        voice_setup(&vb[0], &vo[0], part_eng[0], part_timbre[0] + tim, part_colour[0], camp);
        voice_setup(&vb[1], &vo[1], part_eng[0], part_timbre[0] + tim - 2000, part_colour[0],
                    pp >= 0 ? mul15(camp, partner_lvl) : 0);
        for (uint32_t i = 0; i < ND; i++)
            voice_setup(&vb[2 + i], &vo[2 + i], part_eng[1], part_timbre[1] + tim + (int32_t)i * 900, part_colour[1], damp[i]);
        uint8_t live[NV];
        for (uint32_t i = 0; i < NV; i++) live[i] = vb[i].amp0 != 0 || vo[i].amp != 0;

        int32_t rsize = rev_size_q15, rmix = rev_mix_q15;
        int32_t rfb = 22938 + (int32_t)(((int64_t)rsize * 8520) >> 15);   /* (0.70 .. 0.96) */
        int32_t rdamp = 9000 + (int32_t)(((int64_t)(Q15 - rsize) * 12000) >> 15);
        uint32_t rlen[RV_C];
        for (uint32_t c = 0; c < RV_C; c++) rlen[c] = 900u + (uint32_t)(((uint64_t)(rv_comb_len[c] - 900u) * (uint32_t)rsize) >> 15);
        uint32_t elen = (uint32_t)clampi(echo_len, 64, (int32_t)ECHO_N - 4);
        int32_t efb = echo_fb_q15, emix = echo_mix_q15, lvl = level_q15;

        for (uint32_t s = 0; s < n; s++) {
            int32_t sum = 0;
            for (uint32_t i = 0; i < NV; i++) {
                if (!live[i]) continue;
                int32_t a = vb[i].amp0 + vb[i].amp_step * (int32_t)s;
                sum += mul15(voice_sample(&vb[i], &vo[i]), a);
            }
            int32_t dry = (sum * 7) >> 5;            /* (everything at once, loud, stays under the limiter) */
            /* the reverb: four combs (damped), then two allpasses a side */
            int32_t rin = dry >> 2, racc = 0;
            for (uint32_t c = 0; c < RV_C; c++) {
                int32_t d = rv_comb[c][(rv_w - rlen[c]) & 4095u];
                rv_lp[c] += (int32_t)(((int64_t)(d - rv_lp[c]) * (Q15 - rdamp)) >> 15);
                rv_comb[c][rv_w & 4095u] = (int16_t)clampi(rin + mul15(rv_lp[c], rfb), -32767, 32767);
                racc += d;
            }
            racc >>= 1;
            int32_t rl = allpass(1, allpass(0, racc)), rr = allpass(3, allpass(2, racc));
            rv_w++;
            /* the echo */
            int32_t e = echo_buf[(echo_w - elen) & (ECHO_N - 1u)] * 2;
            echo_lp += (e - echo_lp) >> 2;
            e = echo_lp;
            echo_buf[echo_w & (ECHO_N - 1u)] = (int16_t)(softq(dry + mul15(e, efb)) >> 1);
            echo_w++;
            int32_t o[2];
            int32_t wet_e = mul15(e, emix);
            o[0] = dry + mul15(rl, rmix) * 2 + wet_e;
            o[1] = dry + mul15(rr, rmix) * 2 + wet_e;
            /* the end of the line: DC, the limiter (quick up, slow down), the soft ceiling */
            int32_t pk = 0;
            for (uint32_t c = 0; c < 2u; c++) {
                o[c] = mul15(o[c], lvl);
                out_dc[c] += o[c] - (out_dc[c] >> 9);
                o[c] -= out_dc[c] >> 9;
                int32_t a = o[c] < 0 ? -o[c] : o[c];
                if (a > pk) pk = a;
            }
            if (pk > lim_env) lim_env += (pk - lim_env) >> 1; else lim_env -= lim_env >> 12;
            int32_t lg = lim_env > 12000 ? (int32_t)(393216000u / (uint32_t)lim_env) : Q15;
            for (uint32_t c = 0; c < 2u; c++) {
                int32_t v = mul15(o[c], lg);
                out[2u * (b + s) + c] += mul15(softq(v * 2), 16000);
            }
        }
        /* ---- once in a while: the levels */
        static uint32_t win;
        win += n;
        if (win >= 2048u) {
            win = 0;
            out_lev_pub = lim_env;
            lim_pub = lim_env > 12000 ? (int32_t)(393216000u / (uint32_t)lim_env) : Q15;
        }
    }
}
