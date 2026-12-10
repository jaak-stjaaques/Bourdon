/* SPDX-License-Identifier: GPL-3.0-only */
/* SKIRL: an FM-1 firmware on Dinghy. A synth played like a bagpipe, but not sounding like one: a chanter (the melody,
 * one note at a time, with grace notes in front of its notes) over three drones tuned the way pipes from around the
 * world tune them. SEL fills the bag: the drones strike in. The scale comes last, and can be switched off.
 *
 *   HOME  the pipe: PIPE (13 traditions: their drones, their chanter scale, their way of playing), DRONES, CHANTER,
 *         ORNAMENT
 *   EDIT  three pages (EDIT again, or SELECT): CHANTER (ENGINE, two of its own, PARTNER), DRONES (ENGINE, two of its own,
 *         BAG), TUNING (DRONE 1, 2, 3, BEAT)
 *   ENV   the chanter: ATTACK, RELEASE, GRACE (how long a grace note lasts), LET GO (STOP, HOLD, GROUND)
 *   FX    SPACE, REVERB, ECHO TIME, ECHO
 *   LFO   TARGET, RATE, DEPTH, SHAPE. LFO again: on / off
 *   ARP   PATTERN, RATE, RANGE, GATE. ARP again: on / off
 *   SEQ   32 steps of notes, and MOTION (4 lanes of recorded knob moves). RATE, GATE, LENGTH, MOTION
 *   GLO   KEY, SCALE, SCALE ON / OFF, PURE (GLO again: TEMPO, CONCERT, MIDI CH, SYNC)
 *   SEL   the BAG: fill it (the drones strike in) or empty it (they wail out)
 *   SELECT the EDIT page.  ALGORITHM the engine of the part on it.  PRESETS the sounds.  SAVE into a USER slot
 *
 * The files: skirl.h (the chanter, the drones, the engines, the space, the limiter; the audio interrupt), scale.h
 * (the scales), this file (the pipes, the keys, the sounds, the motion lanes, the pages). platform.c and the kit_*.h
 * are Dinghy's. */
#include <stdint.h>
#define APP_NAME "SKIRL"
static void app_idle(void);
static void clock_rt(uint32_t st);
#define LCD_IDLE app_idle                       /* while the screen's DMA runs: MIDI in */
#define MIDI_RT_HOOK(st) clock_rt(st)           /* clock and transport as they arrive: kit_clock.h */
#define LCD_MIRROR 1                            /* FM-1 Mirror: kit_mirror.h */
#define CV_MAX (240u * 150u)
#define BACKUP_TAG0 'B'
#define BACKUP_TAG1 'D'
#include "platform.c"
#if BOARD_SMK37
#include "smk_wheel.h"
#endif

#include "kit_clock.h"
#include "skirl.h"
#include "scale.h"

static void live_note(uint32_t on, uint32_t note, uint32_t vel);
static void live_panic(void);
static void midi_program(uint32_t p);
static void midi_cc(uint32_t n, uint32_t v);
#define MIDI_NOTE(on, note, vel) live_note(on, note, vel)
#define MIDI_PANIC() live_panic()
#define MIDI_PROGRAM(p) midi_program(p)
#define MIDI_CC(n, v) midi_cc(n, v)
#include "kit_midi.h"

static void app_audio(int32_t *out, uint32_t frames)
{
    clock_audio(frames);
    skirl_block(out, frames);
    int32_t vol = midi_vol_q15();
    for (uint32_t i = 0; i < 2u * frames; i++) out[i] = (out[i] * (vol >> 2)) >> 13;
}

#include "kit_mirror.h"
#define BACKUP_STOP() (live_panic(), clock_stop())
#include "kit_backup.h"

/* ---------------------------------------------------------------------------------------------- settings
 * How you play, not the sound: the key, the scale, the tempo... SAVE keeps them with the MIDI settings. */
#define LONG_MS 700u
#define SET_VER 1u
static struct {
    uint8_t ver, ch, sync_int, tempo, key, scale, snap, pure;
    int8_t octave, concert;                     /* OCT- / OCT+; CONCERT: the whole instrument, in cents */
    uint8_t pad[2];
} set = {SET_VER, 0, 0, 100, 10, 0, 1, 1, 0, 45, {0, 0}};

static char *put_num(char *p, int32_t v, int sign)
{
    char tmp[12];
    uint32_t n = 0, u = (uint32_t)(v < 0 ? -v : v);
    if (v < 0) *p++ = '-';
    else if (sign && v > 0) *p++ = '+';
    do { tmp[n++] = (char)('0' + u % 10u); u /= 10u; } while (u);
    while (n) *p++ = tmp[--n];
    *p = 0;
    return p;
}

static char *put_str(char *p, const char *s)
{
    while (*s) *p++ = *s++;
    *p = 0;
    return p;
}

static const char *const pc_names[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};

/* ---------------------------------------------------------------------------------------------- the pipes
 * Each a tradition: its key and how far off the piano's pitch it stands (CONCERT), its chanter scale with its own
 * cents (the scale PIPE'S OWN), its three drones (semitones from the tonic; OFF: none), and how it is played: its
 * ornament, what happens when you let go, a second chanter. These are approximations of each tradition's sound: real
 * pipes differ from maker to maker and player to player. */
#define OFF_D (-128)
typedef struct {
    const char *name, *from;
    uint8_t tonic;
    int8_t concert;
    uint16_t steps;
    int8_t cents[12];
    int8_t drone[3];
    uint8_t orn, letgo, partner;
} pipe_t;
#define PIPES 13u
static const pipe_t pipes[PIPES] = {
    {"HIGHLAND", "SCOTLAND", 10, 45, 0x6b5u, {0, 0, 4, 0, -14, -2, 0, 2, 0, -16, -20, 0}, {-12, -12, -24}, OR_GRACE, LG_GROUND, PA_OFF},
    {"UILLEANN", "IRELAND", 2, 0, 0xab5u, {0, 0, 4, 0, -14, -2, 0, 2, 0, -16, 0, -12}, {0, -12, -24}, OR_CUT, LG_STOP, PA_OFF},
    {"GAITA", "GALICIA", 0, 0, 0xab5u, {0, 0, 0, 0, -25, 0, 0, 0, 0, 0, 0, -30}, {-24, -12, OFF_D}, OR_TAP, LG_HOLD, PA_OFF},
    {"GAIDA", "BULGARIA", 7, 0, 0x5abu, {0, 50, 0, 0, 0, 0, 0, 0, 50, 0, 0, 0}, {-24, OFF_D, OFF_D}, OR_ROLL, LG_HOLD, PA_OFF},
    {"ZAMPOGNA", "ITALY", 7, 0, 0xab5u, {0, 0, 4, 0, -14, -2, 0, 2, 0, -16, 0, -12}, {-12, -5, -24}, OR_TAP, LG_HOLD, PA_THIRD},
    {"SMALLPIPES", "NORTHUMBRIA", 7, 0, 0xab5u, {0, 0, 4, 0, -14, -2, 0, 2, 0, -16, 0, -12}, {-12, -5, -24}, OR_CLOSED, LG_STOP, PA_OFF},
    {"MUSETTE", "FRANCE", 0, 0, 0xab5u, {0, 0, 4, 0, -14, -2, 0, 2, 0, -16, 0, -12}, {-12, -5, -24}, OR_CUT, LG_STOP, PA_OFF},
    {"SACKPIPA", "SWEDEN", 9, 0, 0x6b5u, {0, 0, 0, 0, -40, 0, 0, 0, 0, 0, 0, 0}, {-12, OFF_D, OFF_D}, OR_TAP, LG_HOLD, PA_OFF},
    {"DUDY", "BOHEMIA", 3, 0, 0xab5u, {0, 0, 4, 0, -14, -2, 0, 2, 0, -16, 0, -12}, {-24, OFF_D, OFF_D}, OR_OFF, LG_HOLD, PA_OFF},
    {"GAJDY", "SLOVAKIA", 5, 0, 0xad5u, {0, 0, 4, 0, -14, 0, -10, 2, 0, -16, 0, -12}, {-24, -12, OFF_D}, OR_GRACE, LG_HOLD, PA_OFF},
    {"MASHAK", "PUNJAB", 1, 0, 0xab5u, {0, 0, 4, 0, -14, -2, 0, 2, 0, -16, 0, -12}, {-12, -5, OFF_D}, OR_CUT, LG_HOLD, PA_OFF},
    {"MEZWED", "TUNISIA", 2, 0, 0x5abu, {0, 50, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0}, {OFF_D, OFF_D, OFF_D}, OR_ROLL, LG_HOLD, PA_UNISON},
    {"TSAMBOUNA", "AEGEAN", 9, 0, 0x6adu, {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0}, {OFF_D, OFF_D, OFF_D}, OR_ROLL, LG_HOLD, PA_TONIC},
};

/* the drones' intervals: OFF, then from the tonic three octaves down to the fifth above it */
#define DRONE_IVS 21u
static const int8_t drone_semis[DRONE_IVS] = {OFF_D, -36, -33, -32, -31, -29, -24, -21, -20, -19, -17,
                                              -12, -9, -8, -7, -5, 0, 3, 4, 5, 7};
static uint8_t drone_iv_of(int8_t semis)
{
    for (uint8_t i = 0; i < DRONE_IVS; i++) if (drone_semis[i] == semis) return i;
    return 0;
}
static const char *iv_kind(int32_t semis)
{
    switch ((semis % 12 + 12) % 12) {
    case 0: return "TONIC";
    case 3: return "MIN 3RD";
    case 4: return "3RD";
    case 5: return "4TH";
    default: return "5TH";
    }
}

/* PURE: each degree of the key as a pure interval against the drones (5-limit; the minor 7th 9:5), in cents */
static const int8_t pure_cents[12] = {0, 12, 4, 16, -14, -2, -10, 2, 14, -16, 18, -12};

static void pipe_scale(uint8_t p)               /* PIPE'S OWN (scale 0) becomes this pipe's chanter scale */
{
    const pipe_t *pp = &pipes[p % PIPES];
    scales[0].steps = pp->steps;
    for (uint32_t i = 0; i < 12u; i++) scales[0].cents[i] = pp->cents[i];
}

static void scale_apply(void)
{
    scale_select(set.scale);
    scale_now.transpose = (int8_t)set.key;
}

/* a pitch with the scale's own cents in it -> PURE (where the scale has none of its own) and CONCERT */
static int32_t finish_pitch(int32_t p)
{
    int32_t pc = (((p + 128) >> 8) - (SCALE_BASE + set.key) + 1200) % 12;
    if (set.pure && (!set.snap || !scales[scale_now.scale].cents[pc])) p += pure_cents[pc] * 256 / 100;
    return p + set.concert * 256 / 100;
}
/* a played note -> the pitch that sounds: SCALE ON, the nearest note of the scale; SCALE OFF, the key as it is */
static int32_t snap_pitch(int32_t note)
{
    if (!set.snap) return finish_pitch(note * 256);
    return finish_pitch(scale_step_pitch(scale_note_step(note)));
}
static int8_t xpose;                            /* GLO: the keys moved the key by this (the SEQ and the ARP follow) */
static int32_t seq_pitch_of(uint8_t note) { return snap_pitch(note + xpose); }
/* (the ISR: an ornament's graces, the partner) STEPS of the scale from a note; always in the scale, even with it off */
static int32_t step_pitch_from(uint8_t note, int32_t steps) { return finish_pitch(scale_step_pitch(scale_note_step(note) + steps)); }
static int32_t tonic_ref(void) { return (60 + set.key) * 256 + set.concert * 256 / 100; }   /* the tonic: C4 .. B4 */
static int32_t tonic_below(int32_t pitch)       /* the tonic under a pitch (an octave down if it is the tonic) */
{
    int32_t r = tonic_ref();
    return r + 3072 * floor_div(pitch - 128 - r, 3072);
}
static int32_t lowest_note(void) { return 53 + 12 * set.octave; }   /* F3 (the lowest key), by OCT- / OCT+ */

/* ---------------------------------------------------------------------------------------------- the sound
 * Every setting of a sound is one byte in pat.v[]: the pages, SAVE, the motion lanes all work on it by number. */
enum {
    PR_PIPE = 0, PR_DRONES, PR_CHANTER, PR_ORN,
    PR_ENG, PR_TIMBRE = PR_ENG + 2, PR_COLOUR = PR_TIMBRE + 2,   /* two each: the chanter, the drones */
    PR_PARTNER = PR_COLOUR + 2, PR_BAG,
    PR_DRONE1, PR_DRONE2, PR_DRONE3, PR_BEAT,
    PR_ATK, PR_REL, PR_GRACE, PR_LETGO,
    PR_SPACE, PR_REVERB, PR_ECHO_TIME, PR_ECHO,
    PR_LFO_TGT, PR_LFO_RATE, PR_LFO_DEPTH, PR_LFO_SHAPE, PR_LFO_ON,
    PR_ARP_PAT, PR_ARP_RATE, PR_ARP_OCT, PR_ARP_GATE, PR_ARP_ON, PR_ARP_LATCH,
    NPARAM
};
static const char *const echo_time_names[] = {"1/16", "1/8", "1/8 D", "1/4", "1/4 D", "1/2"};
static const uint16_t echo_quarters_q8[] = {64, 128, 192, 256, 384, 512};
#define ECHO_TIMES 6u
typedef struct { uint8_t lo, hi, step; } pdef_t;
static const pdef_t pdef[NPARAM] = {
    {0, PIPES - 1, 1}, {0, 100, 2}, {0, 100, 2}, {0, ORNAMENTS - 1, 1},
    {0, ENGINES - 1, 1}, {0, ENGINES - 1, 1}, {0, 100, 2}, {0, 100, 2}, {0, 100, 2}, {0, 100, 2},
    {0, PARTNERS - 1, 1}, {0, 100, 2},
    {0, DRONE_IVS - 1, 1}, {0, DRONE_IVS - 1, 1}, {0, DRONE_IVS - 1, 1}, {0, 100, 2},
    {0, 100, 2}, {0, 100, 2}, {0, 100, 2}, {0, LET_GOS - 1, 1},
    {0, 100, 2}, {0, 100, 2}, {0, ECHO_TIMES - 1, 1}, {0, 100, 2},
    {0, LFO_TARGETS - 1, 1}, {0, 100, 2}, {0, 100, 2}, {0, LFO_SHAPES - 1, 1}, {0, 1, 1},
    {0, ARP_PATTERNS - 1, 1}, {0, ARP_RATES - 1, 1}, {1, 3, 1}, {5, 100, 5}, {0, 1, 1}, {0, 1, 1},
};
static uint8_t param_discrete(uint8_t id) { return pdef[id].hi - pdef[id].lo < 25u; }

typedef struct { uint8_t v[NPARAM]; uint8_t pad[48 - NPARAM]; } patch_t;
static patch_t pat;

static const uint8_t defaults[NPARAM] = {
    0, 66, 74, OR_GRACE,
    E_FORMANT, E_SWARM, 40, 36, 30, 46,
    PA_OFF, 60,
    11, 11, 6, 20,
    6, 22, 30, LG_GROUND,
    50, 30, 3, 0,
    LT_VIBRATO, 50, 12, LS_SINE, 0,
    AP_UP, 4, 1, 60, 0, 0,
};

#define FACTORY 8u
#define USERS 8u
static const char *const factory_names[FACTORY] = {
    "FIRST LIGHT", "PEAT SMOKE", "COPPER BEE", "TWO REEDS", "NIGHT FERRY", "HONEY GLASS", "OLD STONE", "SALT MARSH"
};
/* a factory sound: the defaults, then these settings changed (number, value; 0xFF ends it). A sound's PIPE sets its
 * drones, ornament, LET GO and partner as the pipe has them, before these */
static const uint8_t factory_diff[FACTORY][40] = {
    {0xFF},
    {PR_PIPE, 1, PR_ENG, E_FM, PR_TIMBRE, 34, PR_COLOUR, 10, PR_ENG + 1, E_FOLD, PR_TIMBRE + 1, 20, PR_COLOUR + 1, 10,
     PR_SPACE, 70, PR_REVERB, 40, PR_REL, 40, 0xFF},
    {PR_PIPE, 3, PR_ENG, E_FOLD, PR_TIMBRE, 56, PR_COLOUR, 30, PR_ENG + 1, E_FOLD, PR_TIMBRE + 1, 40, PR_COLOUR + 1, 50,
     PR_LFO_ON, 1, PR_LFO_TGT, LT_TIMBRE, PR_LFO_RATE, 30, PR_LFO_DEPTH, 30, PR_GRACE, 16, 0xFF},
    {PR_PIPE, 11, PR_ENG, E_FORMANT, PR_TIMBRE, 60, PR_COLOUR, 60, PR_CHANTER, 80, PR_ECHO, 20, PR_ECHO_TIME, 1, 0xFF},
    {PR_PIPE, 4, PR_ENG, E_SWARM, PR_TIMBRE, 30, PR_COLOUR, 40, PR_ENG + 1, E_FM, PR_TIMBRE + 1, 24, PR_COLOUR + 1, 30,
     PR_ECHO, 40, PR_ECHO_TIME, 4, PR_SPACE, 80, PR_REVERB, 46, PR_ATK, 30, PR_REL, 50, 0xFF},
    {PR_PIPE, 6, PR_ENG, E_FM, PR_TIMBRE, 50, PR_COLOUR, 66, PR_ENG + 1, E_FM, PR_TIMBRE + 1, 30, PR_COLOUR + 1, 10,
     PR_REL, 46, PR_SPACE, 60, PR_REVERB, 44, PR_DRONES, 50, 0xFF},
    {PR_PIPE, 10, PR_ENG, E_FORMANT, PR_TIMBRE, 24, PR_COLOUR, 20, PR_ENG + 1, E_SWARM, PR_TIMBRE + 1, 60, PR_COLOUR + 1, 30,
     PR_LFO_ON, 1, PR_LFO_TGT, LT_BEAT, PR_LFO_RATE, 16, PR_LFO_DEPTH, 60, PR_DRONES, 76, 0xFF},
    {PR_PIPE, 2, PR_ENG, E_SWARM, PR_TIMBRE, 20, PR_COLOUR, 56, PR_ENG + 1, E_FORMANT, PR_TIMBRE + 1, 16, PR_COLOUR + 1, 70,
     PR_LFO_ON, 1, PR_LFO_TGT, LT_SQUEEZE, PR_LFO_SHAPE, LS_RANDOM, PR_LFO_RATE, 40, PR_LFO_DEPTH, 40, 0xFF},
};

static struct { uint32_t magic; patch_t user[USERS]; } store;
#define PRESET_MAGIC 0x314E4442u                /* "BDN1" */
#define PRESET_BLOB 0u
static uint8_t preset, last_user = FACTORY;

static void preset_name(uint8_t p, char *b)
{
    if (p < FACTORY) { put_str(b, factory_names[p]); return; }
    put_str(b, "USER ");
    b[5] = (char)('1' + p - FACTORY);
    b[6] = 0;
}

static int patch_ok(const patch_t *s)           /* a sound read from flash, checked value by value */
{
    for (uint32_t i = 0; i < NPARAM; i++) if (s->v[i] < pdef[i].lo || s->v[i] > pdef[i].hi) return 0;
    return 1;
}

static void pipe_into(patch_t *p, uint8_t pipe)  /* a pipe's drones and its way of playing, into a sound */
{
    const pipe_t *pp = &pipes[pipe % PIPES];
    p->v[PR_PIPE] = pipe % PIPES;
    for (uint32_t i = 0; i < 3u; i++) p->v[PR_DRONE1 + i] = drone_iv_of(pp->drone[i]);
    p->v[PR_ORN] = pp->orn;
    p->v[PR_LETGO] = pp->letgo;
    p->v[PR_PARTNER] = pp->partner;
}

static void factory_patch(uint8_t i, patch_t *p)
{
    for (uint32_t k = 0; k < sizeof p->pad; k++) p->pad[k] = 0;
    for (uint32_t k = 0; k < NPARAM; k++) p->v[k] = defaults[k];
    const uint8_t *d = factory_diff[i % FACTORY];
    for (uint32_t k = 0; k + 1u < sizeof factory_diff[0] && d[k] != 0xFF; k += 2) if (d[k] == PR_PIPE) pipe_into(p, d[k + 1]);
    if (!(i % FACTORY)) pipe_into(p, 0);
    for (uint32_t k = 0; k + 1u < sizeof factory_diff[0] && d[k] != 0xFF; k += 2) if (d[k] < NPARAM && d[k] != PR_PIPE) p->v[d[k]] = d[k + 1];
}

static uint8_t pipe_sent = 0xFF;
static void preset_load(uint8_t p)
{
    if (p >= FACTORY + USERS) p = 0;
    preset = p;
    patch_t next;
    if (p < FACTORY) factory_patch(p, &next);
    else { next = store.user[p - FACTORY]; if (!patch_ok(&next)) factory_patch(p % FACTORY, &next); }
    pat = next;
    if (p >= FACTORY) last_user = p;
    pipe_sent = 0xFF;
}

static void presets_init(void)
{
    if (blob_load(PRESET_BLOB, &store, sizeof store) < 0 || store.magic != PRESET_MAGIC) {
        store.magic = PRESET_MAGIC;
        for (uint32_t i = 0; i < USERS; i++) factory_patch((uint8_t)i, &store.user[i]);
    }
    for (uint32_t i = 0; i < USERS; i++) if (!patch_ok(&store.user[i])) factory_patch((uint8_t)i, &store.user[i]);
}

static void held_publish(void);
static void pipe_choose(uint8_t p)              /* PIPE turned by hand: the pipe's drones, playing, key and pitch */
{
    pipe_into(&pat, p);
    set.key = pipes[p % PIPES].tonic;
    set.concert = pipes[p % PIPES].concert;
    pipe_scale(p);
    pipe_sent = (uint8_t)(p % PIPES);
    scale_apply();
    held_publish();
}

static void midi_program(uint32_t p) { preset_load((uint8_t)(p % (FACTORY + USERS))); }

static const char *say_glo_key(char *msg);
static void glo_key(uint8_t note)               /* a key on the GLO page: the new KEY; the SEQ and the ARP move with it */
{
    int32_t pc = note % 12, d = (pc - (int32_t)set.key + 18) % 12 - 6;   /* (the nearest way: -6 .. +5) */
    set.key = (uint8_t)pc;
    xpose = (int8_t)(xpose + d);
    if (xpose > 12) xpose -= 12;                /* (within an octave either way) */
    if (xpose < -12) xpose += 12;
    scale_apply();
    held_publish();
}
static const char *say_glo_key(char *unused)    /* "KEY E  SEQ ARP +4" */
{
    static char m[32];
    (void)unused;
    char *p = put_str(put_str(m, "KEY "), pc_names[set.key % 12u]);
    if (xpose) put_num(put_str(p, "  SEQ ARP "), xpose, 1);
    return m;
}

/* ------------------------------------------------------------------------------------- the derived settings */
static uint32_t blocks_of(uint32_t ms) { uint32_t b = ms * 2756u / 1000u; return b ? b : 1u; }
static uint32_t lfo_mhz(void)                   /* 0.02 .. 10 Hz, in thousandths */
{
    uint32_t e = pat.v[PR_LFO_RATE] * 9u * 768u / 100u, oct = e / 768u;
    return ((20u * (exp2_q30[e % 768u] >> 14)) >> 16) << oct;
}
static uint32_t bpm_now(void) { uint32_t b = (clock_bpm10() + 5u) / 10u; return b < 30u ? 30u : b > 300u ? 300u : b; }
static uint32_t grace_ms(void) { return 8u + pat.v[PR_GRACE] * 72u / 100u; }
static uint32_t bag_ms(void) { return time_ms[20u + pat.v[PR_BAG] * 60u / 100u]; }   /* a drone's air: 26 ms .. 3.8 s */
static const uint8_t seq_div_ix[] = {2, 4, 6};  /* SEQ RATE: 1/8, 1/16, 1/32 (arp_div's) */
static const char *const seq_rate_names[] = {"1/8", "1/16", "1/32"};
enum { MO_OFF, MO_HALF, MO_ONE, MO_DOUBLE, MO_BACK, MOTION_SPEEDS };
static const char *const motion_names[MOTION_SPEEDS] = {"OFF", "HALF", "AS RECORDED", "DOUBLE", "BACKWARDS"};
static struct { uint8_t rate, gate, motion, pad; } seqset = {1, 60, MO_ONE, 0};
static uint32_t echo_samples(void)
{
    uint32_t s = 2646000u / bpm_now() * echo_quarters_q8[pat.v[PR_ECHO_TIME] % ECHO_TIMES] >> 8;   /* 44100 x 60 */
    return s > ECHO_N - 8u ? ECHO_N - 8u : s;
}
static int32_t drone_pitch(uint32_t i)          /* a drone's pitch (Q8), its BEAT in it (-1: off) */
{
    int32_t s = drone_semis[pat.v[PR_DRONE1 + i] % DRONE_IVS];
    if (s == OFF_D) return -1;
    int32_t p = tonic_ref() + s * 256;
    if (set.pure) p += pure_cents[(s + 120) % 12] * 256 / 100;
    int32_t beat = pat.v[PR_BEAT] * 77 / 100;   /* (up to 30 cents) */
    return p + (i == 1u ? beat : i == 2u ? -beat / 2 : 0);
}

static void sound_publish(void)
{
    if (pat.v[PR_PIPE] != pipe_sent) { pipe_sent = pat.v[PR_PIPE]; pipe_scale(pipe_sent); scale_apply(); held_publish(); }
    for (uint32_t i = 0; i < 2u; i++) {
        part_eng[i] = pat.v[PR_ENG + i];
        part_timbre[i] = pat.v[PR_TIMBRE + i] * 327;
        part_colour[i] = pat.v[PR_COLOUR + i] * 327;
    }
    drone_lvl = pat.v[PR_DRONES] * 327;
    chanter_lvl = pat.v[PR_CHANTER] * 327;
    partner_lvl = 22000;
    ornament = pat.v[PR_ORN];
    partner = pat.v[PR_PARTNER];
    letgo = pat.v[PR_LETGO];
    grace_frames = grace_ms() * 441u / 10u;
    atk_step = (int32_t)(32767u / blocks_of(time_ms[pat.v[PR_ATK] * 80u / 100u]));
    rel_step = (int32_t)(32767u / blocks_of(time_ms[pat.v[PR_REL] * 80u / 100u]));
    if (!atk_step) atk_step = 1;
    if (!rel_step) rel_step = 1;
    ground_pitch = tonic_ref() + 3072 * set.octave;
    for (uint32_t i = 0; i < ND; i++) drone_target[i] = drone_pitch(i);
    bag_step = (int32_t)(32767u / blocks_of(bag_ms()));
    if (!bag_step) bag_step = 1;
    sag_q8 = 1536;
    lfo_inc = lfo_mhz() * 97392u / 1000u;
    lfo_on_now = pat.v[PR_LFO_ON];
    lfo_depth_q15 = pat.v[PR_LFO_DEPTH] * 327;
    lfo_target = pat.v[PR_LFO_TGT];
    lfo_shape = pat.v[PR_LFO_SHAPE];
    rev_size_q15 = pat.v[PR_SPACE] * 327;
    rev_mix_q15 = pat.v[PR_REVERB] * 327;
    echo_len = (int32_t)echo_samples();
    echo_mix_q15 = pat.v[PR_ECHO] * 327;
    echo_fb_q15 = 6000 + pat.v[PR_ECHO] * 180;  /* (the more echo, the more repeats: 0.18 .. 0.73) */
    level_q15 = 26000;
    arp_on = pat.v[PR_ARP_ON];
    arp_pattern = pat.v[PR_ARP_PAT];
    arp_rate = pat.v[PR_ARP_RATE];
    arp_octaves = pat.v[PR_ARP_OCT];
    arp_gate_q8 = pat.v[PR_ARP_GATE] * 256u / 100u;
    seq_rate = seq_div_ix[seqset.rate % 3u];
    seq_gate_q8 = seqset.gate * 256u / 100u;
    fx_bpm = bpm_now();
}

/* ---------------------------------------------------------------------------------------------- playing
 * The keys and MIDI go to the chanter (ARP off) or into the held list the ARP plays from (ARP on). */
static uint8_t held_note[HELD_MAX], held_n;
static uint8_t rec_on;
static uint8_t sel = 0;                         /* the EDIT page: 0 CHANTER, 1 DRONES, 2 TUNING (SELECT) */
static uint8_t bag_full;

static void held_publish(void)
{
    held_pub.n = 0;                             /* (the ISR may see it half done: a note short for a block) */
    for (uint8_t i = 0; i < held_n; i++) { held_pub.note[i] = held_note[i]; held_pub.pitch[i] = (int16_t)snap_pitch(held_note[i] + xpose); }
    held_pub.n = held_n;
    held_seq++;
}
static void held_add(uint8_t note)
{
    for (uint8_t i = 0; i < held_n; i++) if (held_note[i] == note) return;
    if (held_n < HELD_MAX) held_note[held_n++] = note;
    held_publish();
}
static void held_remove(uint8_t note)
{
    for (uint8_t i = 0; i < held_n; i++)
        if (held_note[i] == note) { for (uint8_t j = i; j + 1u < held_n; j++) held_note[j] = held_note[j + 1u]; held_n--; break; }
    held_publish();
}

/* The notes down right now (the keys and MIDI). With the ARP LATCHed, letting go keeps the notes in the ARP; the first
 * note after all are up starts a new set. */
static uint8_t down_map[128 / 8];
static uint32_t down_count(void)
{
    uint32_t n = 0;
    for (uint32_t i = 0; i < sizeof down_map; i++) for (uint8_t b = down_map[i]; b; b &= (uint8_t)(b - 1u)) n++;
    return n;
}
static void arp_take(uint8_t on, uint8_t note)
{
    uint8_t was_down = (down_map[note / 8u] >> (note % 8u)) & 1u;
    if (on && pat.v[PR_ARP_LATCH] && !down_count()) { held_n = 0; held_publish(); }
    if (on) down_map[note / 8u] |= (uint8_t)(1u << (note % 8u));
    else down_map[note / 8u] &= (uint8_t)~(1u << (note % 8u));
    if (on) held_add(note);
    else if (was_down && !pat.v[PR_ARP_LATCH]) held_remove(note);
}
static void arp_unlatch(void)                   /* LATCH off: the notes no longer held go */
{
    uint8_t keep[HELD_MAX], n = 0;
    for (uint8_t i = 0; i < held_n; i++) if ((down_map[held_note[i] / 8u] >> (held_note[i] % 8u)) & 1u) keep[n++] = held_note[i];
    for (uint8_t i = 0; i < n; i++) held_note[i] = keep[i];
    held_n = n;
    held_publish();
}

static void seq_record(uint8_t note);
static void play(uint8_t on, uint8_t note)      /* a key or MIDI, through the ARP when it is on */
{
    uint32_t ch_out = midi_out_ch();
    if (on) midi_send(0x90u | ch_out, note, 100u);
    else midi_send(0x80u | ch_out, note, 0);
    if (pat.v[PR_ARP_ON]) arp_take(on, note);
    else note_send(on, note, snap_pitch(note), 0);
    if (on && rec_on) seq_record(note);
}

static void all_off(void)
{
    held_n = 0;
    for (uint32_t i = 0; i < sizeof down_map; i++) down_map[i] = 0;
    held_publish();
    note_send(2, 0, 0, 0);
}

static const char *message;
static uint32_t message_at;
static void say(const char *text) { message = text; message_at = fm1_ms; }

static void bag_set(uint8_t full)
{
    bag_full = full;
    bag_on = full;
    say(full ? "THE BAG FILLS: DRONES IN" : "THE BAG EMPTIES");
}

/* ---------------------------------------------------------------------------------------------------- SEQ */
static uint8_t rec_fresh;
static void seq_record(uint8_t note)            /* (0: a rest) stopped: the next step; playing: the step now */
{
    if (clk_run && seq.n && seq_step_pub >= 0) { seq.note[seq_step_pub % seq.n] = note; return; }
    if (rec_fresh) { seq.n = 0; rec_fresh = 0; }
    if (seq.n < SEQ_MAX) { seq.note[seq.n] = note; seq.n++; }
}

/* ---------------------------------------------------------------------------------------------- MOTION
 * Four lanes, each one setting's moves over the loop (the SEQ's length, or two bars with no SEQ): 64 points, played
 * back in straight lines between them (a setting of a few choices: from choice to choice). A knob turned with REC on
 * and PLAY running is written into a lane (its own, or a free one); turned without REC, the lane lets go of it until
 * the loop comes round again. */
#define LANES 4u
#define PTS 64u
static struct { uint8_t id, suspended, pad[2]; uint8_t pt[PTS]; } lane[LANES] = {{0xFF}, {0xFF}, {0xFF}, {0xFF}};
static uint8_t writing = 0xFF;
static uint32_t writing_at, write_last;
static int32_t motion_pos_prev = -1;

static uint32_t motion_loop_ticks(void) { return seq.n ? seq.n * (uint32_t)arp_div[seq_rate % ARP_RATES] : 192u; }
static int32_t motion_pos(void)                 /* where the loop is: 0 .. PTS x 256 - 1 (-1: stopped or OFF) */
{
    if (!clk_run || seqset.motion == MO_OFF) return -1;
    uint32_t L = motion_loop_ticks(), t = clk_tick;
    if (seqset.motion == MO_HALF) L *= 2u;
    if (seqset.motion == MO_DOUBLE) t *= 2u;
    int32_t p = (int32_t)((t % L) * PTS * 256u / L);
    return seqset.motion == MO_BACK ? (int32_t)(PTS * 256u) - 1 - p : p;
}
static uint32_t lanes_used(void) { uint32_t n = 0; for (uint32_t i = 0; i < LANES; i++) n += lane[i].id != 0xFF; return n; }

static void motion_touch(uint8_t id, uint8_t before)
{
    int32_t pos = motion_pos();
    uint32_t i;
    for (i = 0; i < LANES; i++) if (lane[i].id == id) break;
    if (!(rec_on && pos >= 0)) {
        if (i < LANES && pos >= 0) lane[i].suspended = 1;
        return;
    }
    if (i == LANES) {
        for (i = 0; i < LANES; i++) if (lane[i].id == 0xFF) break;
        if (i == LANES) { say("MOTION: 4 LANES FULL (HOLD REC: CLEAR)"); return; }
        lane[i].id = id;
        for (uint32_t k = 0; k < PTS; k++) lane[i].pt[k] = before;
    }
    if (writing != i) write_last = (uint32_t)pos >> 8;
    writing = (uint8_t)i;
    writing_at = fm1_ms;
    lane[i].suspended = 0;
}

static void motion_clear(void)
{
    for (uint32_t i = 0; i < LANES; i++) { lane[i].id = 0xFF; lane[i].suspended = 0; }
    writing = 0xFF;
}

static void motion_poll(uint32_t now)
{
    int32_t pos = motion_pos();
    if (pos < 0) { writing = 0xFF; motion_pos_prev = -1; return; }
    uint8_t wrapped = motion_pos_prev >= 0 && (seqset.motion == MO_BACK ? pos > motion_pos_prev : pos < motion_pos_prev);
    motion_pos_prev = pos;
    if (wrapped) for (uint32_t i = 0; i < LANES; i++) lane[i].suspended = 0;
    if (writing != 0xFF && (!rec_on || now - writing_at > 500u)) writing = 0xFF;
    uint32_t at = (uint32_t)pos >> 8;
    if (writing != 0xFF) {
        uint8_t v = pat.v[lane[writing].id];
        uint32_t k = write_last;
        for (uint32_t n = 0; n < PTS && k != at; n++) { k = seqset.motion == MO_BACK ? (k + PTS - 1u) % PTS : (k + 1u) % PTS; lane[writing].pt[k] = v; }
        lane[writing].pt[at] = v;
        write_last = at;
    }
    for (uint32_t i = 0; i < LANES; i++) {
        if (lane[i].id == 0xFF || lane[i].suspended || i == writing) continue;
        int32_t a = lane[i].pt[at], b = lane[i].pt[(at + 1u) % PTS], f = pos & 255;
        if (seqset.motion == MO_BACK) b = lane[i].pt[(at + PTS - 1u) % PTS], f = 255 - f;
        int32_t v = a + (((b - a) * f + 128) >> 8);
        if (param_discrete(lane[i].id)) v = f < 128 ? a : b;
        pat.v[lane[i].id] = (uint8_t)clampi(v, pdef[lane[i].id].lo, pdef[lane[i].id].hi);
    }
}

/* ---------------------------------------------------------------------------------------------- MIDI in */
static uint8_t midi_held[128 / 8];
static void live_note(uint32_t on, uint32_t note, uint32_t vel)
{
    (void)vel;
    note &= 127u;
    if (on) midi_held[note / 8u] |= (uint8_t)(1u << (note % 8u));
    else midi_held[note / 8u] &= (uint8_t)~(1u << (note % 8u));
    if (pat.v[PR_ARP_ON]) arp_take((uint8_t)on, (uint8_t)note);
    else note_send((uint8_t)on, (uint8_t)note, snap_pitch((int32_t)note), 0);
    if (on && rec_on) seq_record((uint8_t)note);
}
static void live_panic(void)
{
    for (uint32_t i = 0; i < sizeof midi_held; i++) midi_held[i] = 0;
    all_off();
}
static void midi_cc(uint32_t n, uint32_t v)
{
    if (n == 1u) { pat.v[PR_LFO_DEPTH] = (uint8_t)(v * 100u / 127u); if (v) pat.v[PR_LFO_ON] = 1; }   /* the mod wheel */
    if (n == 20u) pat.v[PR_DRONES] = (uint8_t)(v * 100u / 127u);
    if (n == 21u) pat.v[PR_CHANTER] = (uint8_t)(v * 100u / 127u);
    if (n == 80u && (v >= 64u) != bag_full) bag_set(v >= 64u);                  /* CC 80: the bag */
}

/* -------------------------------------------------------------------------------------------- the screen
 * As LOOPHEADS, BUOY, SWELL, SINEFX, LARSEN: IBM Plex Mono, the title and the battery on top, the SOUND LINE under it on
 * every page, a picture, the four knobs numbered underneath, a hint at the bottom. SKIRL's colours: honey for the
 * instrument, a colour each for the drones, sky for the chanter, moss for its partner. */
#include "ui_font.h"
#include "skirl_boot_logo.h"

#define C_BG RGB(17, 21, 29)
#define C_INK RGB(236, 230, 214)
#define C_INK_DIM RGB(120, 118, 112)
#define C_HONEY RGB(246, 190, 64)
#define C_HONEY_DIM RGB(110, 86, 36)
#define C_SKY RGB(126, 196, 240)
#define C_MOSS RGB(120, 212, 160)
#define C_RED RGB(255, 92, 72)
#define C_OFF RGB(136, 142, 158)
#define C_RULE RGB(40, 46, 64)
#define C_GRAPH RGB(28, 34, 46)
#define UI_LEFT 15u
#define UI_WIDTH 210u
#define UI_FOOTER_Y 218u
#define UI_BATTERY_WIDTH 27u
#define LINE_Y 46u
#define PIC_Y 66u
#define PIC_H 64u
#define ROW_Y 136u
#define ROW_H 19u
#define BOOT_LOGO_MS 1800u

static const uint16_t drone_colour[ND] = {RGB(255, 214, 120), RGB(236, 150, 92), RGB(196, 132, 226)};
enum { P_HOME, P_FX, P_EDIT, P_ENV, P_LFO, P_ARP, P_SEQ, P_GLO };
static uint8_t glo_page2;
static const char *const part_names[3] = {"CHANTER", "DRONES", "TUNING"};

static void ui_text(uint32_t x, uint32_t y, uint32_t width, const felucca_font_t *font, const char *text, uint16_t color, int align)
{
    draw_text_box_bg(x, y, width, font, text, color, align, C_BG);
}
static void ui_divider(uint32_t y, uint16_t color) { lcd_fill(UI_LEFT, y, UI_WIDTH, 1, color); }
static void ui_footer(const char *hint, uint16_t color) { ui_text(UI_LEFT, UI_FOOTER_Y, UI_WIDTH, &UI_SMALL, hint, color, 1); }

static void ui_row(uint32_t knob, const char *label, const char *value, uint16_t value_colour)
{
    char n[3] = {(char)('1' + knob), ' ', 0};
    cv_begin(UI_WIDTH, UI_BODY.h, C_BG);
    if (*label || *value) {                     /* (no label: a long value, the whole row its own) */
        int32_t x = cv_text(0, 0, &UI_BODY, n, C_OFF, C_BG);
        if (*label) x = cv_text(x, 0, &UI_BODY, label, C_INK, C_BG);
        int32_t w = text_w(&UI_BODY, value);
        if (w <= (int32_t)UI_WIDTH - x) cv_text((int32_t)UI_WIDTH - w, 0, &UI_BODY, value, value_colour, C_BG);
        else cv_text((int32_t)UI_WIDTH - text_w(&UI_SMALL, value), ((int32_t)UI_BODY.h - (int32_t)UI_SMALL.h) / 2, &UI_SMALL, value, value_colour, C_BG);
    }
    cv_blit(UI_LEFT, ROW_Y + knob * ROW_H);
}

#if !BOARD_SMK37
static uint8_t read_battery_level(uint32_t now)
{
    static uint32_t last_read;
    static int32_t average;
    static uint8_t level = UINT8_MAX;
    if (now - last_read >= 250u) {
        last_read = now;
        int32_t raw = fm1_adc_read(FM1_ADC_BATT);
        if (raw > 0) {
            average = average ? average + (raw * 16 - average) / 4 : raw * 16;
            level = average >= 591 * 16 ? 3 : average >= 561 * 16 ? 2 : average >= 531 * 16 ? 1 : 0;
        }
    }
    return level;
}

static void draw_battery(uint8_t level)
{
    uint16_t outline = level == UINT8_MAX ? C_RULE : C_OFF;
    cv_begin(UI_BATTERY_WIDTH, 12, C_BG);
    cv_rect(0, 0, 24, 12, outline);
    cv_rect(1, 1, 22, 10, C_BG);
    cv_rect(24, 4, 3, 4, outline);
    if (level != UINT8_MAX)
        for (uint32_t i = 0; i < level; i++) cv_rect(3 + i * 6, 3, 5, 6, C_HONEY);
    cv_blit(UI_LEFT + UI_WIDTH - UI_BATTERY_WIDTH, 17);
}
#endif

static void draw_boot_logo(void)
{
    lcd_fill(0, 0, 240, 240, C_BG);
    uint32_t run = 0, remaining = 0;
    uint16_t color = 0;
    for (uint32_t y = 0; y < BOOT_LOGO_HEIGHT; y += cv_h) {
        cv_begin(BOOT_LOGO_WIDTH, BOOT_LOGO_HEIGHT - y, C_BG);
        uint16_t *pixel = cv_px;
        uint32_t pixels = cv_w * cv_h;
        while (pixels) {
            if (!remaining) {
                remaining = boot_logo_runs[run++];
                color = swap16(boot_logo_runs[run++]);
            }
            uint32_t count = remaining < pixels ? remaining : pixels;
            remaining -= count;
            pixels -= count;
            while (count--) *pixel++ = color;
        }
        cv_blit(BOOT_LOGO_X, BOOT_LOGO_Y + y);
    }
    ui_text(UI_LEFT, 214, UI_WIDTH, &UI_SMALL, "v" APP_VER, C_OFF, 1);
}

static void fmt(char *b, int32_t v, const char *unit) { put_str(put_num(b, v, 0), unit); }
static void fmt_ms(char *b, uint32_t ms)
{
    if (ms < 1000u) { fmt(b, (int32_t)ms, " MS"); return; }
    char *p = put_num(b, (int32_t)(ms / 1000u), 0);
    if (ms < 10000u && ms % 1000u) { *p++ = '.'; *p++ = (char)('0' + ms % 1000u / 100u); }
    put_str(p, " S");
}
static void fmt_hz(char *b, uint32_t mhz)
{
    char *p;
    if (mhz < 1000u) { p = put_str(b, "0."); *p++ = (char)('0' + mhz / 100u); *p++ = (char)('0' + mhz / 10u % 10u); put_str(p, " HZ"); return; }
    p = put_num(b, (int32_t)(mhz / 1000u), 0);
    *p++ = '.'; *p++ = (char)('0' + mhz % 1000u / 100u);
    put_str(p, " HZ");
}
static char *put_note(char *b, int32_t pitch)   /* "A3" (the nearest note, CONCERT taken out) */
{
    int32_t n = (pitch - set.concert * 256 / 100 + 128) >> 8;
    if (n < 0) n = 0;
    char *p = put_str(b, pc_names[n % 12]);
    return put_num(p, n / 12 - 1, 0);
}

static void cv_disc(int32_t cx, int32_t cy, int32_t r, uint16_t c)
{
    for (int32_t dy = -r; dy <= r; dy++)
        for (int32_t dx = -r; dx <= r; dx++)
            if (dx * dx + dy * dy <= r * r + r / 2) cv_pset(cx + dx, cy + dy, c);
}
static void cv_ring(int32_t cx, int32_t cy, int32_t r, uint16_t c)
{
    for (int32_t dy = -r; dy <= r; dy++)
        for (int32_t dx = -r; dx <= r; dx++) {
            int32_t d = dx * dx + dy * dy;
            if (d <= r * r + r && d >= (r - 1) * (r - 1)) cv_pset(cx + dx, cy + dy, c);
        }
}
static uint32_t isqrt32(uint32_t v)
{
    uint32_t r = 0, b = 1u << 30;
    while (b > v) b >>= 2;
    while (b) { if (v >= r + b) { v -= r + b; r = (r >> 1) + b; } else r >>= 1; b >>= 2; }
    return r;
}
static uint16_t blend(uint16_t a, uint16_t b, int32_t t)   /* RGB565: a .. b, t 0 .. 256 */
{
    int32_t ra = a >> 11, ga = (a >> 5) & 63, ba = a & 31, rb = b >> 11, gb = (b >> 5) & 63, bb = b & 31;
    return (uint16_t)(((ra + (rb - ra) * t / 256) << 11) | ((ga + (gb - ga) * t / 256) << 5) | (ba + (bb - ba) * t / 256));
}

/* --- values as words */
static void fmt_drone(char *b, uint8_t iv)
{
    int32_t s = drone_semis[iv % DRONE_IVS];
    if (s == OFF_D) { put_str(b, "OFF"); return; }
    char *p = put_note(b, tonic_ref() + s * 256);
    *p++ = ' ';
    put_str(p, iv_kind(s));
}
static void fmt_param(char *b, uint8_t id)
{
    uint8_t v = pat.v[id];
    switch (id) {
    case PR_PIPE: put_str(b, pipes[v % PIPES].name); return;
    case PR_ORN: put_str(b, ornament_names[v % ORNAMENTS]); return;
    case PR_ENG: case PR_ENG + 1: put_str(b, engine_names[v % ENGINES]); return;
    case PR_COLOUR: case PR_COLOUR + 1:
        if (pat.v[PR_ENG + id - PR_COLOUR] == E_FM) { put_str(b, fm_ratio_names[v * 327u * FM_RATIOS / 32768u % FM_RATIOS]); return; }
        fmt(b, v, "%");
        return;
    case PR_PARTNER: put_str(b, partner_names[v % PARTNERS]); return;
    case PR_BAG: fmt_ms(b, bag_ms()); return;
    case PR_DRONE1: case PR_DRONE2: case PR_DRONE3: fmt_drone(b, v); return;
    case PR_BEAT: if (!v) put_str(b, "IN TUNE"); else fmt(b, v * 30 / 100, " CENTS"); return;
    case PR_ATK: case PR_REL: fmt_ms(b, time_ms[v * 80u / 100u]); return;
    case PR_GRACE: fmt(b, (int32_t)grace_ms(), " MS"); return;
    case PR_LETGO: put_str(b, letgo_names[v % LET_GOS]); return;
    case PR_ECHO_TIME: put_str(b, echo_time_names[v % ECHO_TIMES]); return;
    case PR_LFO_TGT: put_str(b, lfo_target_names[v % LFO_TARGETS]); return;
    case PR_LFO_RATE: fmt_hz(b, lfo_mhz()); return;
    case PR_LFO_SHAPE: put_str(b, lfo_shape_names[v % LFO_SHAPES]); return;
    case PR_ARP_PAT: put_str(b, arp_pattern_names[v % ARP_PATTERNS]); return;
    case PR_ARP_RATE: put_str(b, arp_rate_names[v % ARP_RATES]); return;
    case PR_ARP_OCT: fmt(b, v, v == 1u ? " OCTAVE" : " OCTAVES"); return;
    default: fmt(b, v, "%"); return;
    }
}
static const char *param_label(uint8_t id)
{
    switch (id) {
    case PR_PIPE: return "PIPE";
    case PR_DRONES: return "DRONES";
    case PR_CHANTER: return "CHANTER";
    case PR_ORN: return "ORNAMENT";
    case PR_ENG: case PR_ENG + 1: return "ENGINE";
    case PR_TIMBRE: case PR_TIMBRE + 1: return timbre_names[pat.v[PR_ENG + id - PR_TIMBRE] % ENGINES];
    case PR_COLOUR: case PR_COLOUR + 1: return colour_names[pat.v[PR_ENG + id - PR_COLOUR] % ENGINES];
    case PR_PARTNER: return "PARTNER";
    case PR_BAG: return "BAG";
    case PR_DRONE1: return "DRONE 1";
    case PR_DRONE2: return "DRONE 2";
    case PR_DRONE3: return "DRONE 3";
    case PR_BEAT: return "BEAT";
    case PR_ATK: return "ATTACK";
    case PR_REL: return "RELEASE";
    case PR_GRACE: return "GRACE";
    case PR_LETGO: return "LET GO";
    case PR_SPACE: return "SPACE";
    case PR_REVERB: return "REVERB";
    case PR_ECHO_TIME: return "ECHO TIME";
    case PR_ECHO: return "ECHO";
    case PR_LFO_TGT: return "TARGET";
    case PR_LFO_RATE: case PR_ARP_RATE: return "RATE";
    case PR_LFO_DEPTH: return "DEPTH";
    case PR_LFO_SHAPE: return "SHAPE";
    case PR_LFO_ON: return "LFO";
    case PR_ARP_PAT: return "PATTERN";
    case PR_ARP_OCT: return "RANGE";
    case PR_ARP_GATE: return "GATE";
    default: return "ARP";
    }
}

/* --- the SOUND LINE, on every page: the sound's name, the pipe, the bag and the output level */
static void draw_sound_line(void)
{
    char b[32];
    cv_begin(UI_WIDTH, 16, C_BG);
    preset_name(preset, b);
    int32_t x = cv_text(0, 1, &UI_SMALL, b, C_INK, C_BG);
    cv_text(x + 8, 1, &UI_SMALL, pipes[pat.v[PR_PIPE] % PIPES].name, C_HONEY, C_BG);
    int32_t air = 0;
    for (uint32_t i = 0; i < ND; i++) if (drone_air_pub[i] > air) air = drone_air_pub[i];
    if (bag_full || air) cv_disc((int32_t)UI_WIDTH - 52, 8, 3, bag_full ? C_HONEY : C_INK_DIM);   /* (the bag) */
    int32_t w = 44, x0 = (int32_t)UI_WIDTH - w, lv = clampi(out_lev_pub * w / 20000, 0, w);
    cv_rect(x0, 6, w, 5, C_GRAPH);
    cv_rect(x0, 6, lv, 5, lim_pub < 30000 ? C_RED : C_HONEY_DIM);
    cv_rect(x0 + 12000 * w / 20000, 3, 1, 11, C_OFF);
    cv_blit(UI_LEFT, LINE_Y);
}

/* --- HOME: the pipe. Three drones standing (the lower, the longer), filled with air as the bag fills, each its note;
 * the pipe's name and where it comes from; the chanter: the note it plays, its partner's, and its finger holes, the
 * holes closed from the top down to the note's degree, as on a chanter */
static int32_t scale_degree(int32_t pitch)      /* 0 .. size-1 (the nearest note's place in the scale) */
{
    int32_t n = (pitch + 128) >> 8, st = scale_note_step(n), sz = scale_now.size;
    return ((st % sz) + sz) % sz;
}
static void draw_home_pic(void)
{
    cv_begin(224, PIC_H, C_BG);
    char b[24];
    for (uint32_t i = 0; i < ND; i++) {
        int32_t x = (int32_t)i * 24 + 6, t = drone_pitch(i);
        if (t < 0) { cv_text(x - 2, 0, &UI_SMALL, "-", C_INK_DIM, C_BG); cv_rect(x, PIC_H - 3, 10, 2, C_RULE); continue; }
        int32_t h = clampi(18 + (72 * 256 - t) / 64, 14, 48);
        int32_t air = drone_air_pub[i];
        uint16_t c = blend(C_GRAPH, drone_colour[i], air >> 7);
        cv_rect(x, PIC_H - h, 10, h, c);
        cv_rect(x - 2, PIC_H - h - 3, 14, 4, air ? drone_colour[i] : C_OFF);   /* the stock at the top */
        cv_rect(x + 3, PIC_H - h + 4, 4, 1, C_BG);
        put_note(b, t);
        cv_text(x - 2, 0, &UI_SMALL, b, air ? drone_colour[i] : C_INK_DIM, C_BG);
    }
    const pipe_t *pp = &pipes[pat.v[PR_PIPE] % PIPES];
    int32_t x0 = 84;
    int32_t xn = cv_text(x0, 0, &UI_SMALL, pp->name, C_HONEY, C_BG);
    (void)xn;
    cv_text(x0, 13, &UI_SMALL, pp->from, C_OFF, C_BG);
    int32_t cp = chanter_pub, pp_ = partner_pub;
    if (cp >= 0) {
        put_note(b, cp);
        int32_t x = cv_text(x0 + 70, 0, &UI_LARGE, b, chanter_grace_pub ? C_HONEY : C_SKY, C_BG);
        if (pp_ >= 0) { put_note(b, pp_); cv_text(x + 4, 10, &UI_SMALL, b, C_MOSS, C_BG); }
    } else cv_text(x0 + 70, 4, &UI_SMALL, "-", C_INK_DIM, C_BG);
    /* the chanter: a tube, a hole for each note of the scale (to 8) */
    int32_t ty = 44, tw = 132, n = scale_now.size < 8 ? scale_now.size : 8;
    cv_rect(x0, ty - 5, tw, 11, C_GRAPH);
    cv_rect(x0 + tw, ty - 7, 6, 15, C_GRAPH);   /* (the bell) */
    int32_t deg = cp >= 0 ? scale_degree(cp) : -1;
    for (int32_t k = 0; k < n; k++) {
        int32_t hx = x0 + 10 + k * (tw - 20) / (n > 1 ? n - 1 : 1);
        uint8_t closed = deg >= 0 && k < n - 1 - (deg < n ? deg : n - 1);
        if (closed) cv_disc(hx, ty, 3, C_SKY);
        else cv_ring(hx, ty, 3, deg >= 0 ? C_INK : C_OFF);
    }
    cv_blit(8, PIC_Y);
}

static void param_row(uint32_t knob, uint8_t id, uint16_t colour)
{
    char v[24];
    fmt_param(v, id);
    ui_row(knob, param_label(id), v, colour);
}

static void draw_home_rows(void)
{
    param_row(0, PR_PIPE, C_HONEY);
    param_row(1, PR_DRONES, drone_colour[0]);
    param_row(2, PR_CHANTER, C_SKY);
    param_row(3, PR_ORN, pat.v[PR_ORN] ? C_HONEY : C_OFF);
}

/* --- EDIT: the engine's wave (two cycles, as the engine makes it), and for the drones their air; TUNING: the drones
 * on a line of pitches, the scale's notes as ticks, the chanter's range */
static void draw_wave(uint32_t part, int32_t w, int32_t top, int32_t h, uint16_t c)
{
    voice_t v;
    for (uint32_t i = 0; i < sizeof v / 4u; i++) ((uint32_t *)&v)[i] = 0;
    v.pitch = 17457;                            /* (420 Hz: 105 samples a cycle, two across 210 pixels) */
    v.amp = Q15;
    vblock_t vb;
    voice_setup(&vb, &v, pat.v[PR_ENG + part], pat.v[PR_TIMBRE + part] * 327, pat.v[PR_COLOUR + part] * 327, Q15);
    for (uint32_t i = 0; i < 420u; i++) (void)voice_sample(&vb, &v);   /* (the filters settle) */
    for (uint32_t i = 0; i < NSAW; i++) v.ph[i] = 0;
    v.ph[1] = 0;
    int32_t prev = 0, mid = top + h / 2;
    for (int32_t x = 0; x < w; x++) {
        int32_t y = mid - clampi(voice_sample(&vb, &v), -32767, 32767) * (h / 2 - 1) / 32768;
        if (x) cv_line(x - 1, prev, x, y, c);
        prev = y;
    }
}
static void draw_edit_pic(void)
{
    cv_begin(UI_WIDTH, PIC_H, C_BG);
    if (sel < 2u) {
        cv_rect(0, PIC_H / 2 + 4, UI_WIDTH, 1, C_RULE);
        draw_wave(sel, (int32_t)UI_WIDTH - (sel ? 34 : 0), 8, PIC_H - 8, sel ? drone_colour[0] : C_SKY);
        cv_text(0, 0, &UI_SMALL, engine_names[pat.v[PR_ENG + sel] % ENGINES], sel ? drone_colour[0] : C_SKY, C_BG);
        if (sel)
            for (uint32_t i = 0; i < ND; i++) {
                int32_t x = (int32_t)UI_WIDTH - 26 + (int32_t)i * 9, hh = drone_air_pub[i] * (PIC_H - 10) / 32768;
                cv_rect(x, 8, 6, PIC_H - 10, C_GRAPH);
                cv_rect(x, PIC_H - 2 - hh, 6, hh, drone_colour[i]);
            }
        else if (pat.v[PR_PARTNER]) cv_text((int32_t)UI_WIDTH - text_w(&UI_SMALL, "+ PARTNER"), 0, &UI_SMALL, "+ PARTNER", C_MOSS, C_BG);
        cv_blit(UI_LEFT, PIC_Y);
        return;
    }
    /* TUNING: C1 .. C7 across */
    int32_t W = (int32_t)UI_WIDTH, y0 = 30, lo = 24 * 256, span = 72 * 256;
    cv_rect(0, y0, W, 1, C_RULE);
    for (int32_t o = 0; o <= 6; o++) {
        int32_t x = o * 12 * 256 * (W - 1) / span;
        char b[4] = {'C', (char)('1' + o), 0};
        cv_rect(x, y0 - 3, 1, 7, C_OFF);
        cv_text(x + 2, y0 + 6, &UI_SMALL, b, C_INK_DIM, C_BG);
    }
    for (int32_t n = 24; n < 96; n++)          /* the scale's notes */
        if (scale_contains((uint8_t)(n % 12))) cv_rect((n * 256 - lo) * (W - 1) / span, y0 - 1, 1, 3, C_INK);
    int32_t kl = lowest_note() * 256 - lo, kh = (lowest_note() + 26) * 256 - lo;   /* the keys' range */
    cv_rect(kl * (W - 1) / span, y0 + 22, (kh - kl) * (W - 1) / span, 3, C_SKY);
    for (uint32_t i = 0; i < ND; i++) {
        int32_t t = drone_pitch(i);
        if (t < 0) continue;
        int32_t x = clampi((t - lo) * (W - 1) / span, 3, W - 4);
        cv_disc(x, y0 - 12 + (int32_t)i * 4 - 4, 3, drone_colour[i]);
        cv_rect(x, y0 - 8 + (int32_t)i * 4 - 4, 1, 12 - (int32_t)i * 4 + 4, drone_colour[i]);
    }
    if (chanter_pub >= 0) cv_disc(clampi((chanter_pub - lo) * (W - 1) / span, 3, W - 4), y0 + 23, 3, C_INK);
    cv_blit(UI_LEFT, PIC_Y);
}

static void draw_edit_rows(void)
{
    if (sel == 2u) { for (uint32_t k = 0; k < 3u; k++) param_row(k, (uint8_t)(PR_DRONE1 + k), drone_colour[k]); param_row(3, PR_BEAT, C_HONEY); return; }
    uint16_t c = sel ? drone_colour[0] : C_SKY;
    param_row(0, (uint8_t)(PR_ENG + sel), c);
    param_row(1, (uint8_t)(PR_TIMBRE + sel), c);
    param_row(2, (uint8_t)(PR_COLOUR + sel), c);
    param_row(3, sel ? PR_BAG : PR_PARTNER, sel ? C_HONEY : C_MOSS);
}

/* --- ENV: what a new note does: its ornament's graces (short, above or below), then the note; the envelope's shape */
static void draw_env_pic(void)
{
    cv_begin(UI_WIDTH, PIC_H, C_BG);
    uint8_t o = pat.v[PR_ORN] % ORNAMENTS;
    int32_t mid = 38, x = 0, gw = 10 + pat.v[PR_GRACE] / 4, W = (int32_t)UI_WIDTH;
    cv_rect(0, mid, W, 1, C_RULE);
    if (o == OR_RANDOM) cv_text(0, 0, &UI_SMALL, "ANY OF FIVE, EVERY NOTE", C_HONEY, C_BG);
    else if (o == OR_OFF) cv_text(0, 0, &UI_SMALL, "NO ORNAMENT", C_OFF, C_BG);
    else {
        cv_text(0, 0, &UI_SMALL, ornament_names[o], C_HONEY, C_BG);
        for (uint32_t k = 0; k < 4u && ornament_steps[o][k] != 127; k++) {
            int32_t s = ornament_steps[o][k];
            if (s == GAP) { x += gw; continue; }
            int32_t y = mid - (orn_has_self(o, k) ? 0 : s) * 3 - 2;
            cv_rect(x, y, gw - 2, 5, orn_has_self(o, k) ? C_SKY : C_HONEY);
            x += gw;
        }
    }
    /* the note itself: its attack, then on; its release */
    int32_t xa = x + 2 + pat.v[PR_ATK] * 30 / 100, xr = W - 4 - pat.v[PR_REL] * 60 / 100;
    if (xr < xa + 10) xr = xa + 10;
    for (int32_t xx = x; xx < W; xx++) {
        int32_t a = xx < xa ? (xx - x) * 32 / (xa - x ? xa - x : 1) : xx < xr - 30 ? 32 : xx < xr ? (xr - xx) * 32 / 30 : 0;
        if (pat.v[PR_LETGO] != LG_STOP && xx >= xr - 30) a = 32;
        if (a) cv_rect(xx, mid - 2, 1, 5, blend(C_GRAPH, C_SKY, a * 8));
        cv_rect(xx, PIC_H - 2 - a / 2, 1, 1, C_INK_DIM);
    }
    static const char *const after[LET_GOS] = {"THEN SILENCE", "THEN IT GOES ON", "THEN THE TONIC"};
    cv_text(W - text_w(&UI_SMALL, after[pat.v[PR_LETGO] % LET_GOS]), 0, &UI_SMALL, after[pat.v[PR_LETGO] % LET_GOS], C_OFF, C_BG);
    cv_blit(UI_LEFT, PIC_Y);
}

static void draw_env_rows(void)
{
    param_row(0, PR_ATK, C_SKY);
    param_row(1, PR_REL, C_SKY);
    param_row(2, PR_GRACE, C_HONEY);
    param_row(3, PR_LETGO, C_INK);
}

/* --- FX: the space (an arch, wider for a bigger SPACE, filled by REVERB) and the echo's repeats */
static void draw_fx_pic(void)
{
    cv_begin(UI_WIDTH, PIC_H, C_BG);
    int32_t base = PIC_H - 4, W = (int32_t)UI_WIDTH;
    int32_t r = 14 + pat.v[PR_SPACE] * 28 / 100, cx = 50;
    uint16_t c = blend(C_GRAPH, C_HONEY, 60 + pat.v[PR_REVERB] * 196 / 100);
    for (int32_t dx = -r; dx <= r; dx++) {
        int32_t hgt = (int32_t)isqrt32((uint32_t)(r * r - dx * dx));
        cv_rect(cx + dx, base - hgt, 1, 2, c);
    }
    cv_rect(0, base, W, 1, C_RULE);
    int32_t step = 10 + pat.v[PR_ECHO_TIME] * 5, x = 108, h = 26;
    cv_rect(x, base - h, 5, h, C_INK);
    x += step;
    h = 4 + 22 * pat.v[PR_ECHO] / 100;
    int32_t fb = 6000 + pat.v[PR_ECHO] * 180;
    for (uint32_t k = 0; k < 12u && x < W - 5 && h > 1 && pat.v[PR_ECHO]; k++) {
        cv_rect(x, base - h, 5, h, C_HONEY);
        x += step;
        h = h * fb >> 15;
    }
    cv_text(0, 0, &UI_SMALL, "SPACE", C_OFF, C_BG);
    cv_text(108, 0, &UI_SMALL, "ECHO", C_OFF, C_BG);
    cv_blit(UI_LEFT, PIC_Y);
}

/* --- LFO: its shape, a dot where it is */
static int32_t lfo_shape_at(uint32_t ph, uint8_t shape)
{
    switch (shape) {
    case LS_TRIANGLE: { int32_t t = (int32_t)(ph >> 16); return t < 32768 ? t * 2 - 32767 : (65535 - t) * 2 - 32767; }
    case LS_SQUARE: return ph < 0x80000000u ? 32767 : -32767;
    case LS_RANDOM: { uint32_t s = (ph >> 29) * 2654435761u; return (int32_t)(s >> 16) - 32768; }
    default: return sinq(ph);
    }
}
static void draw_lfo_pic(void)
{
    cv_begin(UI_WIDTH, PIC_H, C_BG);
    uint8_t shape = pat.v[PR_LFO_SHAPE];
    int32_t mid = PIC_H / 2, depth = pat.v[PR_LFO_ON] ? pat.v[PR_LFO_DEPTH] : 0, prev = mid, amp = depth ? 4 + depth * 24 / 100 : 14;
    uint16_t c = depth ? C_INK : C_INK_DIM;
    for (uint32_t x = 0; x < UI_WIDTH; x++) {
        int32_t y = mid - lfo_shape_at(x * (0xFFFFFFFFu / UI_WIDTH), shape) * amp / 32768;
        if (x) cv_line((int32_t)x - 1, prev, (int32_t)x, y, c);
        prev = y;
    }
    uint32_t ph = lfo_ph_pub;
    int32_t x = (int32_t)((ph >> 16) * UI_WIDTH >> 16);
    cv_disc(x, mid - lfo_shape_at(ph, shape) * amp / 32768, 3, C_HONEY);
    cv_blit(UI_LEFT, PIC_Y);
}

/* --- ARP: the held notes as a row of steps, the one sounding lit */
static void draw_arp_pic(void)
{
    cv_begin(UI_WIDTH, PIC_H, C_BG);
    uint32_t n = held_n, oct = pat.v[PR_ARP_OCT], len = n * oct;
    if (!pat.v[PR_ARP_ON]) cv_text(0, 20, &UI_SMALL, "ARP: START (THEN HOLD KEYS)", C_HONEY, C_BG);
    else if (!n) cv_text(0, 20, &UI_SMALL, "HOLD SOME KEYS", C_OFF, C_BG);
    else {
        if (len > 24u) len = 24u;
        int32_t cw = (int32_t)UI_WIDTH / (int32_t)(len ? len : 1u);
        if (cw > 24) cw = 24;
        int32_t lo = 999, hi = -999;
        for (uint32_t i = 0; i < n; i++) { if (held_note[i] < lo) lo = held_note[i]; if (held_note[i] > hi) hi = held_note[i]; }
        hi += 12 * ((int32_t)oct - 1);
        uint8_t srt[HELD_MAX];
        for (uint32_t i = 0; i < n; i++) srt[i] = held_note[i];
        if (pat.v[PR_ARP_PAT] != AP_ORDER)
            for (uint32_t i = 1; i < n; i++) { uint8_t t = srt[i]; int32_t j = (int32_t)i - 1; while (j >= 0 && srt[j] > t) { srt[j + 1] = srt[j]; j--; } srt[j + 1] = t; }
        for (uint32_t i = 0; i < len; i++) {
            int32_t note = srt[i % n] + 12 * (int32_t)(i / n);
            int32_t y = PIC_H - 8 - (note - lo) * (PIC_H - 16) / (hi - lo ? hi - lo : 1);
            uint8_t cur = arp_step_pub == (int32_t)i;
            cv_rect((int32_t)i * cw + 1, y, cw - 2, 5, cur ? C_INK : C_HONEY_DIM);
        }
    }
    cv_blit(UI_LEFT, PIC_Y);
}

/* --- SEQ: the steps on top, the motion lanes under them */
static uint16_t lane_colour(uint8_t id)
{
    if (id == PR_DRONES || id == PR_BAG || id == PR_BEAT || (id >= PR_DRONE1 && id <= PR_DRONE3)) return drone_colour[0];
    if (id == PR_CHANTER || id == PR_ENG || id == PR_TIMBRE || id == PR_COLOUR || id == PR_ATK || id == PR_REL) return C_SKY;
    return C_HONEY;
}
static void draw_seq_pic(void)
{
    cv_begin(UI_WIDTH, PIC_H, C_BG);
    int32_t ntop = 0, nh = 30;
    if (!seq.n) {
        cv_text(0, 2, &UI_SMALL, rec_on ? "PLAY NOTES, ONE BY ONE" : "NOTES: REC, THEN KEYS", rec_on ? C_HONEY : C_OFF, C_BG);
        if (!lanes_used()) cv_text(0, 16, &UI_SMALL, "MOTION: PLAY, REC, TURN KNOBS", C_OFF, C_BG);
    } else {
        int32_t lo = 127, hi = 0;
        for (uint32_t i = 0; i < seq.n; i++) if (seq.note[i]) { if (seq.note[i] < lo) lo = seq.note[i]; if (seq.note[i] > hi) hi = seq.note[i]; }
        uint32_t shown = (seq.n + 7u) & ~7u;
        int32_t cw = (int32_t)UI_WIDTH / (int32_t)shown;
        for (uint32_t i = 0; i < shown; i++) {
            int32_t x = (int32_t)i * cw;
            uint8_t cur = seq_step_pub == (int32_t)i;
            if (i >= seq.n) { cv_rect(x + 1, ntop + nh - 2, cw - 2, 1, C_RULE); continue; }
            if (!seq.note[i]) { cv_rect(x + 1, ntop + nh - 2, cw - 2, 2, cur ? C_INK : C_OFF); continue; }
            int32_t y = ntop + nh - 7 - (seq.note[i] - lo) * (nh - 10) / (hi - lo ? hi - lo : 1);
            cv_rect(x + 1, y, cw - 2, 4, cur ? C_INK : C_SKY);
        }
    }
    int32_t ly = 34, lh = 28, W = (int32_t)UI_WIDTH;
    cv_rect(0, ly - 2, W, 1, C_RULE);
    for (uint32_t i = 0; i < LANES; i++) {
        if (lane[i].id == 0xFF) continue;
        const pdef_t *d = &pdef[lane[i].id];
        int32_t span = d->hi - d->lo ? d->hi - d->lo : 1, prev = 0;
        uint16_t c = lane[i].suspended ? C_INK_DIM : lane_colour(lane[i].id);
        for (int32_t x = 0; x < W; x++) {
            uint32_t k = (uint32_t)x * PTS / (uint32_t)W;
            int32_t y = ly + lh - 1 - (lane[i].pt[k] - d->lo) * (lh - 2) / span;
            if (x) cv_line(x - 1, prev, x, y, c);
            prev = y;
        }
    }
    int32_t pos = motion_pos();
    if (pos >= 0 && lanes_used()) cv_rect(pos * W / (int32_t)(PTS * 256u), ly, 1, lh, C_INK);
    cv_blit(UI_LEFT, PIC_Y);
}

static void draw_seq_rows(void)
{
    char v[16];
    ui_row(0, "RATE", seq_rate_names[seqset.rate % 3u], C_HONEY);
    fmt(v, seqset.gate, "%");
    ui_row(1, "GATE", v, C_HONEY);
    fmt(v, seq.n, seq.n == 1u ? " STEP" : " STEPS");
    ui_row(2, "LENGTH", seq.n ? v : "2 BARS", C_HONEY);
    ui_row(3, "MOTION", motion_names[seqset.motion % MOTION_SPEEDS], lanes_used() ? C_HONEY : C_OFF);
}

/* --- GLO: the key, its scale on a keyboard (dimmed when the scale is off: every key plays as it is) */
static void draw_glo_pic(void)
{
    cv_begin(UI_WIDTH, PIC_H, C_BG);
    int32_t x = cv_text(0, 0, &UI_LARGE, pc_names[set.key % 12u], C_HONEY, C_BG);
    cv_text(x + 8, 4, &UI_SMALL, set.snap ? scales[scale_now.scale].name : "SCALE OFF: KEYS AS THEY ARE", set.snap ? C_INK : C_OFF, C_BG);
    static const uint8_t white[7] = {0, 2, 4, 5, 7, 9, 11}, black[5] = {1, 3, 6, 8, 10};
    static const uint8_t black_at[5] = {1, 2, 4, 5, 6};
    int32_t ww = 14, y = 26, kh = 34;
    for (uint32_t o = 0; o < 2u; o++)
        for (uint32_t i = 0; i < 7u; i++) {
            int32_t kx = (int32_t)(o * 7u + i) * (ww + 1);
            uint8_t in = !set.snap || scale_contains(white[i]), root = white[i] == set.key % 12u;
            cv_rect(kx, y, ww, kh, root ? C_HONEY : in ? C_INK : C_INK_DIM);
        }
    for (uint32_t o = 0; o < 2u; o++)
        for (uint32_t i = 0; i < 5u; i++) {
            int32_t kx = (int32_t)(o * 7u + black_at[i]) * (ww + 1) - 5;
            uint8_t in = !set.snap || scale_contains(black[i]), root = black[i] == set.key % 12u;
            cv_rect(kx, y, 9, 20, C_BG);
            cv_rect(kx + 1, y, 7, 19, root ? C_HONEY : in ? C_SKY : C_GRAPH);
        }
    if (set.pure) cv_text((int32_t)UI_WIDTH - text_w(&UI_SMALL, "PURE"), 13, &UI_SMALL, "PURE", C_HONEY, C_BG);
    cv_blit(UI_LEFT, PIC_Y);
}

static void draw_glo_rows(void)
{
    char v[24];
    if (glo_page2) {
        fmt(v, (int32_t)bpm_now(), clk_ext() ? " MIDI" : " BPM");
        ui_row(0, "TEMPO", v, C_INK);
        put_str(put_num(v, set.concert, 1), " CENTS");
        ui_row(1, "CONCERT", set.concert ? v : "A = 440", set.concert ? C_HONEY : C_INK);
        if (set.ch) fmt(v, set.ch, "");
        ui_row(2, "MIDI CH", set.ch ? v : "OMNI", C_INK);
        ui_row(3, "SYNC", set.sync_int ? "INTERNAL" : "AUTO", C_INK);
        return;
    }
    ui_row(0, "KEY", pc_names[set.key % 12u], C_HONEY);
    const char *sn = scales[scale_now.scale].name;
    uint32_t len = 0;
    while (sn[len]) len++;
    ui_row(1, len > 12u ? "" : "SCALE", sn, set.snap ? C_INK : C_INK_DIM);
    ui_row(2, "SCALE", set.snap ? "ON" : "OFF", set.snap ? C_HONEY : C_OFF);
    ui_row(3, "PURE", set.pure ? "ON" : "OFF", set.pure ? C_HONEY : C_OFF);
}

/* ------------------------------------------------------------------------------------- knobs and keys */
static int32_t step_clamp(int32_t v, int32_t d, int32_t lo, int32_t hi)
{
    v += d;
    return v < lo ? lo : v > hi ? hi : v;
}

static void param_turn(uint8_t id, int32_t d)   /* a knob on a setting of the sound: the motion lanes hear it */
{
    if (!d || id >= NPARAM) return;
    uint8_t before = pat.v[id];
    pat.v[id] = (uint8_t)step_clamp(before, d * pdef[id].step, pdef[id].lo, pdef[id].hi);
    if (id == PR_PIPE && pat.v[id] != before) pipe_choose(pat.v[id]);
    if (id == PR_LFO_DEPTH && d > 0) pat.v[PR_LFO_ON] = 1;
    motion_touch(id, before);
}

static int8_t knob_param(uint8_t page, uint32_t k)   /* the setting a knob turns on a page (-1: not a sound's) */
{
    switch (page) {
    case P_HOME: return (int8_t)(PR_PIPE + k);
    case P_FX: return (int8_t)(PR_SPACE + k);
    case P_EDIT:
        if (sel == 2u) return (int8_t)(PR_DRONE1 + k);
        return (int8_t)(k == 0 ? PR_ENG + sel : k == 1 ? PR_TIMBRE + sel : k == 2 ? PR_COLOUR + sel : sel ? PR_BAG : PR_PARTNER);
    case P_ENV: return (int8_t)(PR_ATK + k);
    case P_LFO: return (int8_t)(PR_LFO_TGT + k);
    case P_ARP: return (int8_t)(PR_ARP_PAT + k);
    default: return -1;
    }
}

static void edit_page(uint8_t page, const int32_t s[4])
{
    for (uint32_t k = 0; k < 4u; k++) {
        if (!s[k]) continue;
        int8_t id = knob_param(page, k);
        if (id >= 0) { param_turn((uint8_t)id, s[k]); continue; }
        if (page == P_SEQ) {
            if (k == 0) seqset.rate = (uint8_t)step_clamp(seqset.rate, s[k], 0, 2);
            if (k == 1) seqset.gate = (uint8_t)step_clamp(seqset.gate, s[k] * 5, 5, 100);
            if (k == 2 && seq.n) seq.n = (uint8_t)step_clamp(seq.n, s[k], 1, SEQ_MAX);
            if (k == 3) seqset.motion = (uint8_t)step_clamp(seqset.motion, s[k], 0, MOTION_SPEEDS - 1);
        } else if (glo_page2) {
            if (k == 0) { set.tempo = (uint8_t)step_clamp(set.tempo, s[k], 40, 240); clk_tempo = set.tempo; }
            if (k == 1) { set.concert = (int8_t)step_clamp(set.concert, s[k], -50, 50); held_publish(); }
            if (k == 2) { set.ch = (uint8_t)step_clamp(set.ch, s[k], 0, 16); midi_ch = set.ch; }
            if (k == 3) { set.sync_int = s[k] > 0; clock_set_sync(set.sync_int); }
        } else {
            if (k == 0) set.key = (uint8_t)((set.key + 120 + s[k]) % 12);
            if (k == 1) set.scale = (uint8_t)(((int32_t)set.scale + (int32_t)SCALE_COUNT * 4 + s[k]) % (int32_t)SCALE_COUNT);
            if (k == 2) set.snap = s[k] > 0;
            if (k == 3) set.pure = s[k] > 0;
            scale_apply();
            held_publish();
        }
    }
}

static uint8_t button_page(uint32_t button)
{
    switch (button) {
    case BTN_HOME: return P_HOME;
    case BTN_FX: return P_FX;
    case BTN_EDIT: return P_EDIT;
    case BTN_ENV: return P_ENV;
    case BTN_LFO: return P_LFO;
    case BTN_ARP: return P_ARP;
    case BTN_SEQ: return P_SEQ;
    case BTN_GLO: return P_GLO;
    default: return 0xFF;
    }
}

static const char *page_title(uint8_t page, char *b)
{
    switch (page) {
    case P_HOME: return "SKIRL";
    case P_FX: return "SPACE";
    case P_EDIT: put_str(put_str(b, "EDIT  "), part_names[sel % 3u]); return b;
    case P_ENV: return "ENV  CHANTER";
    case P_LFO: return pat.v[PR_LFO_ON] ? "LFO  ON" : "LFO  OFF";
    case P_ARP: return !pat.v[PR_ARP_ON] ? "ARP  OFF" : pat.v[PR_ARP_LATCH] ? "ARP  LATCH" : "ARP  ON";
    case P_SEQ: return rec_on ? "SEQ  REC" : clk_run ? "SEQ  >" : "SEQ";
    default: return glo_page2 ? "GLO  2" : "GLO";
    }
}

static uint16_t title_colour(uint8_t page)
{
    switch (page) {
    case P_HOME: return C_HONEY;
    case P_EDIT: return sel == 0u ? C_SKY : sel == 1u ? drone_colour[0] : C_HONEY;
    case P_SEQ: return rec_on ? C_RED : C_INK;
    default: return C_INK;
    }
}

static void draw_footer(uint8_t page)
{
    switch (page) {
    case P_HOME: ui_footer(bag_full ? "SEL: EMPTY THE BAG" : "SEL: FILL THE BAG (DRONES)", bag_full ? C_OFF : C_HONEY); break;
    case P_FX: ui_footer("SPACE: A ROOM TO A GLEN", C_OFF); break;
    case P_EDIT: ui_footer("EDIT: CHANTER DRONES TUNING", C_OFF); break;
    case P_ENV: ui_footer("GRACE: HOW LONG EACH GRACE IS", C_OFF); break;
    case P_LFO: ui_footer("LFO: ON / OFF", C_OFF); break;
    case P_ARP: ui_footer(pat.v[PR_ARP_LATCH] ? "HOLD ARP: LATCH OFF" : "ARP: ON/OFF  HOLD: LATCH", C_OFF); break;
    case P_SEQ:
        ui_footer(rec_on ? (clk_run ? "TURN KNOBS: MOTION" : "REC: DONE   SEL: A REST") :
                  seq.n || lanes_used() ? "PLAY, THEN REC: KNOBS" : "REC: RECORD NOTES", rec_on ? C_RED : C_OFF);
        break;
    default: ui_footer(glo_page2 ? "GLO: KEY AND SCALE" : "KEYS: THE KEY  GLO: PAGE 2", C_OFF); break;
    }
}

#define MIX(v) (h = (h ^ (uint32_t)(v)) * 16777619u)
static uint32_t page_state(uint8_t page)
{
    uint32_t h = 2166136261u;
    MIX(sel); MIX(set.key); MIX(set.scale); MIX(set.snap); MIX(set.pure); MIX(set.concert); MIX(set.octave);
    for (uint32_t i = 0; i < NPARAM; i++) MIX(pat.v[i]);
    switch (page) {
    case P_HOME: case P_EDIT:
        for (uint32_t i = 0; i < ND; i++) MIX(drone_air_pub[i] >> 11);
        MIX(chanter_pub >> 4); MIX(partner_pub >> 4); MIX(chanter_grace_pub);
        break;
    case P_LFO: MIX(lfo_ph_pub >> 25); break;
    case P_ARP: MIX(held_seq); MIX(arp_step_pub); break;
    case P_SEQ:
        MIX(seq.n); MIX(seq_step_pub); MIX(rec_on); for (uint32_t i = 0; i < seq.n; i++) MIX(seq.note[i]);
        MIX(motion_pos() >> 8);
        for (uint32_t i = 0; i < LANES; i++) { MIX(lane[i].id); MIX(lane[i].suspended); if (lane[i].id != 0xFF) for (uint32_t k = 0; k < PTS; k++) MIX(lane[i].pt[k]); }
        break;
    default: break;
    }
    return h;
}

static uint32_t row_state(uint8_t page)
{
    uint32_t h = 2166136261u;
    MIX(glo_page2); MIX(sel); MIX(set.key); MIX(set.concert);
    for (uint32_t i = 0; i < NPARAM; i++) MIX(pat.v[i]);
    if (page == P_SEQ) { MIX(seqset.rate); MIX(seqset.gate); MIX(seq.n); MIX(seqset.motion); MIX(lanes_used()); }
    if (page == P_GLO) { MIX(set.scale); MIX(set.snap); MIX(set.pure); MIX(set.tempo); MIX(set.ch); MIX(set.sync_int); MIX(bpm_now()); MIX(clk_ext()); }
    return h;
}
#undef MIX

static void draw_page(uint8_t page, uint8_t whole)
{
    switch (page) {
    case P_HOME: draw_home_pic(); if (whole) draw_home_rows(); break;
    case P_FX: draw_fx_pic(); if (whole) for (uint32_t k = 0; k < 4u; k++) param_row(k, (uint8_t)(PR_SPACE + k), C_HONEY); break;
    case P_EDIT: draw_edit_pic(); if (whole) draw_edit_rows(); break;
    case P_ENV: draw_env_pic(); if (whole) draw_env_rows(); break;
    case P_LFO: draw_lfo_pic(); if (whole) for (uint32_t k = 0; k < 4u; k++) param_row(k, (uint8_t)(PR_LFO_TGT + k), C_INK); break;
    case P_ARP: draw_arp_pic(); if (whole) for (uint32_t k = 0; k < 4u; k++) param_row(k, (uint8_t)(PR_ARP_PAT + k), C_HONEY); break;
    case P_SEQ: draw_seq_pic(); if (whole) draw_seq_rows(); break;
    default: draw_glo_pic(); if (whole) draw_glo_rows(); break;
    }
}

static uint32_t idle_ok;
static void app_idle(void) { if (idle_ok) midi_poll(1); }

/* ----------------------------------------------------------------------------------------------- the loop */
#define NBTN 18u
static void app_main(void)
{
    uint32_t held_since[NBTN] = {0};
    uint32_t long_done = 0, was_on_page = 0;
    uint8_t page = P_HOME, drawn_page = 0xFF;
    uint32_t prev_keys = 0, drawn_state = 0, drawn_rows = 0, drawn_footer = ~0u, title_state = ~0u, drawn_line = ~0u;
    static char msg[48];
#if !BOARD_SMK37
    uint8_t battery_drawn = UINT8_MAX;
#endif

    if (settings_load(&set, sizeof set) || set.ver != SET_VER) {
        set.ver = SET_VER; set.ch = 0; set.sync_int = 0; set.tempo = 100; set.key = pipes[0].tonic; set.scale = 0;
        set.snap = 1; set.pure = 1; set.octave = 0; set.concert = pipes[0].concert;
    }
    if (set.ch > 16u) set.ch = 0;
    if (set.tempo < 40u || set.tempo > 240u) set.tempo = 100;
    if (set.key > 11u) set.key = 0;
    if (set.scale >= SCALE_COUNT) set.scale = 0;
    if (set.octave < -2 || set.octave > 2) set.octave = 0;
    if (set.concert < -50 || set.concert > 50) set.concert = 0;
    set.sync_int &= 1u;
    set.snap &= 1u;
    set.pure &= 1u;
    midi_ch = set.ch;
    clk_tempo = set.tempo;
    clock_set_sync(set.sync_int);
    presets_init();
    preset_load(0);
    sound_publish();

    draw_boot_logo();
    uint32_t boot_started = fm1_ms;
    for (;;) {
        if (mirror_poll()) drawn_page = 0xFF;
        if (backup_poll()) { platform_poll(); continue; }
        platform_poll();
        clock_poll();
        uint32_t now = fm1_ms, rel;
        uint32_t b = fm1_input_edges(&rel);
        uint32_t held_b = fm1_in.buttons;

        /* ---- buttons: pages on press; holds; taps on release */
        for (uint32_t i = 0; i < NBTN; i++) {
            uint32_t bit = 1u << i;
            if (b & bit) {
                held_since[i] = now;
                long_done &= ~bit;
                uint8_t to = button_page(i);
                if (to != 0xFF) {
                    if (page == to) was_on_page |= bit; else was_on_page &= ~bit;
                    page = to;
                }
                if (i == BTN_OCT_DOWN || i == BTN_OCT_UP) {
                    set.octave = (int8_t)step_clamp(set.octave, i == BTN_OCT_UP ? 1 : -1, -2, 2);
                    char *p = put_str(msg, "OCTAVE ");
                    if (set.octave) put_num(p, set.octave, 1); else put_str(p, "0");
                    say(msg);
                }
            }
            if ((held_b & bit) && !(long_done & bit) && now - held_since[i] >= LONG_MS && !(b & bit)) {
                if (i == BTN_SEQ && page == P_SEQ) { long_done |= bit; seq.n = 0; say("SEQ NOTES CLEARED"); }
                if (i == BTN_REC) { long_done |= bit; motion_clear(); say("MOTION CLEARED"); }
                if (i == BTN_ARP) {
                    long_done |= bit;
                    pat.v[PR_ARP_LATCH] = !pat.v[PR_ARP_LATCH];
                    if (pat.v[PR_ARP_LATCH]) { pat.v[PR_ARP_ON] = 1; say("ARP LATCH: LET GO, IT PLAYS ON"); }
                    else { arp_unlatch(); say("ARP LATCH OFF"); }
                }
            }
            if ((rel & bit) && !(long_done & bit)) {
                if (i == BTN_EDIT && (was_on_page & bit)) sel = (uint8_t)((sel + 1u) % 3u);
                if (i == BTN_GLO && (was_on_page & bit)) glo_page2 = !glo_page2;
                if (i == BTN_LFO && (was_on_page & bit)) { pat.v[PR_LFO_ON] = !pat.v[PR_LFO_ON]; say(pat.v[PR_LFO_ON] ? "LFO ON" : "LFO OFF"); }
                if (i == BTN_ARP && (was_on_page & bit)) {
                    all_off();
                    pat.v[PR_ARP_ON] = !pat.v[PR_ARP_ON];
                    say(pat.v[PR_ARP_ON] ? "ARP ON" : "ARP OFF");
                }
                if (i == BTN_PLAY) clock_toggle();
                if (i == BTN_REC) {
                    rec_on = !rec_on;
                    rec_fresh = rec_on && !clk_run;
                    if (rec_on) page = P_SEQ;
                    say(rec_on ? (clk_run ? "REC: TURN KNOBS, PLAY KEYS" : "REC: PLAY THE NOTES") : "RECORDED");
                }
                if (i == BTN_SEL) {
                    if (rec_on && !clk_run) { seq_record(0); say("A REST"); }
                    else bag_set(!bag_full);
                }
            }
        }
        if (b & (1u << BTN_SAVE)) {             /* SAVE: the sound into a USER slot, and the settings */
            uint8_t slot = preset >= FACTORY ? preset : last_user;
            store.user[slot - FACTORY] = pat;
            store.magic = PRESET_MAGIC;
            note_send(2, 0, 0, 0);
            int ok = blob_save(PRESET_BLOB, &store, sizeof store) >= 0;
            settings_save(&set, sizeof set);
            preset = last_user = slot;
            char *p = put_str(msg, ok ? "SAVED TO " : "COULD NOT SAVE ");
            preset_name(slot, p);
            say(msg);
        }

        /* ---- encoders: SELECT the EDIT page; ALGORITHM its engine; PRESETS a sound */
        int32_t e = fm1_enc_take(ENC_SELECT);
        if (e) {
            sel = (uint8_t)step_clamp(sel, e, 0, 2);
            page = P_EDIT;
            say(part_names[sel]);
        }
        e = fm1_enc_take(ENC_ALGORITHM);
        if (e) {
            uint8_t part = sel ? 1u : 0u;
            param_turn((uint8_t)(PR_ENG + part), e);
            put_str(put_str(put_str(msg, part_names[part]), ": "), engine_names[pat.v[PR_ENG + part] % ENGINES]);
            say(msg);
        }
        e = fm1_enc_take(ENC_PRESETS);
        if (e) {
            all_off();
            preset_load((uint8_t)step_clamp(preset, e, 0, FACTORY + USERS - 1));
            preset_name(preset, msg);
            say(msg);
        }
        int32_t steps[4];
        for (uint32_t k = 0; k < 4; k++) steps[k] = fm1_enc_take(ENC_KNOB1 + k);
        if (steps[0] || steps[1] || steps[2] || steps[3]) edit_page(page, steps);

        /* ---- the keys: a note each, the scale in it */
        uint32_t keys = fm1_in.notes, down = keys & ~prev_keys, up = prev_keys & ~keys;
        prev_keys = keys;
        for (uint32_t k = 0; k < 27u; k++) {
            int32_t note = lowest_note() + (int32_t)k;
            if (up >> k & 1u) play(0, (uint8_t)note);
            if (down >> k & 1u) {
                if (page == P_GLO) { glo_key((uint8_t)note); say(say_glo_key(msg)); }   /* (GLO: the keys choose the KEY) */
                else play(1, (uint8_t)note);
            }
        }

        midi_poll(0);
        motion_poll(now);
        sound_publish();
        if (message && now - message_at > 1500u) message = 0;

        /* ---- LEDs: the keys held lit; the scale's notes glow (all of them with the scale off) */
        for (uint32_t k = 0; k < 27u; k++) {
            int32_t n = lowest_note() + (int32_t)k, pc = (n + 1200) % 12;
            fm1_led_key(KEY_LED(k), keys >> k & 1u);
            fm1_led_key_glow(KEY_LED(k), set.snap ? scale_contains((uint8_t)pc) : pc == set.key % 12u);
        }
        static uint32_t beat_seen, beat_t;
        if (clk_ui_beat != beat_seen) { beat_seen = clk_ui_beat; beat_t = now; }
        int32_t air = 0;
        for (uint32_t i = 0; i < ND; i++) if (drone_air_pub[i] > air) air = drone_air_pub[i];
        uint8_t filling = bag_full ? air < 32000 : air > 0;
        fm1_led_key(BTN_FX, page == P_FX);
        fm1_led_key_glow(BTN_FX, pat.v[PR_REVERB] || pat.v[PR_ECHO]);
        fm1_led_key(BTN_SEL, filling ? (now / 120u) % 2u == 0 : bag_full);
        fm1_led_key(BTN_OCT_UP, set.octave > 0);
        fm1_led_key(BTN_OCT_DOWN, set.octave < 0);
        fm1_led_key(BTN_PLAY, clk_run && now - beat_t > 90u);
        fm1_led_key(BTN_REC, rec_on && (now / 300u) % 2u == 0);
        fm1_led_key_glow(BTN_REC, lanes_used() != 0);
        fm1_led_key(BTN_HOME, page == P_HOME || lim_pub < 26000);
        fm1_led_key(BTN_SEQ, page == P_SEQ);
        fm1_led_key_glow(BTN_SEQ, seq.n != 0);
        fm1_led_key(BTN_EDIT, page == P_EDIT);
        fm1_led_key(BTN_ENV, page == P_ENV);
        fm1_led_key(BTN_LFO, page == P_LFO);
        fm1_led_key_glow(BTN_LFO, pat.v[PR_LFO_ON] && pat.v[PR_LFO_DEPTH]);
        fm1_led_key(BTN_ARP, page == P_ARP);
        fm1_led_key_glow(BTN_ARP, pat.v[PR_ARP_ON]);
        fm1_led_key(BTN_GLO, page == P_GLO);
        fm1_led_key(BTN_SAVE, message && message == msg && now - message_at < 1500u && preset >= FACTORY);

        /* ---- the screen */
        if (drawn_page == 0xFF && now - boot_started < BOOT_LOGO_MS && !b && !keys) continue;
        idle_ok = 1;
        uint8_t whole = page != drawn_page;
        if (whole) {
            lcd_fill(0, 0, 240, 240, C_BG);
            ui_divider(40, C_RULE);
            ui_divider(211, C_RULE);
            drawn_page = page;
            drawn_footer = drawn_line = title_state = ~0u;
#if !BOARD_SMK37
            battery_drawn = UINT8_MAX - 1u;
#endif
        }
        char tb[32];
        const char *title = page_title(page, tb);
        uint32_t ts = 2166136261u;
        for (const char *c = title; *c; c++) ts = (ts ^ (uint8_t)*c) * 16777619u;
        ts ^= (uint32_t)page << 24 ^ (uint32_t)title_colour(page) * 31u;
        if (ts != title_state) {
            lcd_fill(UI_LEFT, 10, UI_WIDTH - UI_BATTERY_WIDTH - 4u, 26, C_BG);
            ui_text(UI_LEFT, 13, UI_WIDTH - UI_BATTERY_WIDTH - 8u, &UI_LARGE, title, title_colour(page), 0);
            title_state = ts;
        }
        uint32_t ls = (uint32_t)(out_lev_pub >> 9) ^ (uint32_t)preset << 12 ^ (uint32_t)pat.v[PR_PIPE] << 17 ^
                      (uint32_t)bag_full << 21 ^ (uint32_t)(lim_pub < 30000) << 22 ^ (uint32_t)(air != 0) << 23 ^ (uint32_t)page << 26;
        if (ls != drawn_line) { draw_sound_line(); drawn_line = ls; }
        uint32_t ps = page_state(page), rs = row_state(page);
        if (whole || ps != drawn_state || rs != drawn_rows) {
            draw_page(page, whole || rs != drawn_rows);
            drawn_state = ps;
            drawn_rows = rs;
        }
        uint32_t fs = (uint32_t)(uintptr_t)message ^ message_at * 31u ^ (uint32_t)page << 3 ^ (uint32_t)pat.v[PR_ARP_ON] << 9 ^
                      (uint32_t)rec_on << 10 ^ (uint32_t)sel << 11 ^ (uint32_t)glo_page2 << 13 ^ (uint32_t)bag_full << 14 ^
                      (uint32_t)clk_run << 15 ^ (uint32_t)(seq.n != 0) << 16 ^ lanes_used() << 17;
        if (fs != drawn_footer) {
            if (message) ui_footer(message, C_INK); else draw_footer(page);
            drawn_footer = fs;
        }
#if !BOARD_SMK37
        uint8_t battery_level = read_battery_level(now);
        if (battery_drawn != battery_level) { draw_battery(battery_level); battery_drawn = battery_level; }
#endif
        idle_ok = 0;
    }
}
