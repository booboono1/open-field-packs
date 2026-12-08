// eg (EG): an ADSR envelope as one more shape of the unit's own value LFO, for open-field on OS 1.7.3. Through three places of
// the firmware (profile.json: the entry of the value LFO's oscillator, 0x8d50d3fa, hooked by eg.s, and the value LFO's
// note-on in two method tables) and the base: the notes heard (docs/level-5.md), values kept with the sound
// (docs/level-7.md), painting and the base's blank page (docs/level-4.md). It asks no sound stage: the envelopes step
// in the oscillator's hook, on the processor's cycle counter.
//
// What the owner meets:
//   On the value LFO's page (T4 on a sound whose LFO is value), a click of blue steps through the shapes as on the
//   unit (sine, square, the two saws), and after the last of them comes adsr: a mark of an envelope stands where the
//   shape's picture was. The next click goes on to the first of the unit's shapes. The value LFO takes adsr as it
//   takes its own shapes: times its amount (ochre), to its destination (grey) and parameter (red). So it reaches all
//   that the value LFO reaches: the unit's engines, the envelope, the effect, and so on. Its speed does nothing then.
//   Every note the sound's instrument is asked to play (keys, MIDI, sequencers) starts the attack again from where the
//   envelope is: up to the top, down to the sustain, held while any note is held, released after the last note.
//   Shift and a click of blue, on adsr, opens the ADSR page: the envelope's shape, where it is now, and its settings on
//   the four knobs, attack, decay, sustain and release (1 ms to 10 s, 0 to 100%). A click of blue or T4 goes back.
//   Poly, mono retrig or mono legato, a click of red on the ADSR page, in that order: poly, one envelope for each voice,
//   started by the voice's note and released when that note ends; mono retrig, one envelope for the instrument, started
//   again from nothing by every note; mono legato, one envelope for the instrument, started only by a note played while
//   no other is held (a note played over a held one goes on where the envelope is). The effect and a
//   value LFO set to FREE have no voice of their own: they follow the instrument's one envelope in both.
//   Each sound keeps its settings, whether it is on adsr and its mode as `eg_env`, in its file and on its slot. The file keeps
//   the value LFO with the shape of the unit's own it had (the last one), so without the pack it plays that.
//
// The firmware we rely on, OS 1.7.3 (read from the owner's own image, eg/VALUE-LFO.md; the object model is the one the
// `lfo` pack of open-field-packs mapped):
//   0x8d50d3fa  int osc(u32* phase, const u32* words): the value LFO's oscillator, on the audio thread. Our stub runs
//               first; the caller takes the low half of the answer, the amount times the shape (Q15 by Q15).
//   0x119037e0, 0x11903ae0  + 32 x slot: a synth's, a drum's slot's eight LFO words, each in its upper half: word 1
//               the amount, word 4 the shape in its top 3 bits (0 to 3).
//   0x119035a0, 0x119035c0  + 4 x slot: the slot's LFO kind (1 is value).
//   0x11904704, 0x11904708  the synth's, the drum's slot on the screen.
//   0x84a01524, 0x84a01528  the synth's, the drum's slot the audio thread plays.
//   0x8fc275e4  u32 lfo_screen_of(u32 kind): the screen of an LFO kind's page (docs/firmware-interfaces.md). The
//               display thread, once at the first frame.
//   0x840ae390, 0x840ae3ac  in the method tables of the value LFO's object for a synth voice and a drum voice: the
//               word of the note-on, void note_on(self, const u32* words) (0x8d50d2ce), which the instrument calls for
//               a voice it has just given a note, while the sound's LFO is on, right after it heard the note. Ours
//               (profile.json, word form) notes the voice and calls the firmware's.
//   0x84a03c90, 0x84a03ca8  + 4 x voice: the LFO object of each of the synth's 6 voices and of the drum's 8. The
//               oscillator is handed a voice's object + 4 as its phase; 0x08026a14 when the LFO runs free.
// The input function and the frame read those words; nothing of ours writes any of them.
//
// Threads: the notes come on any thread, the audio thread too; the oscillator's hook on the audio
// thread; the input on the key thread; `changed` and the frame on the display thread. They share single words only,
// each written by one thread. On the audio thread nothing allocates, logs, waits, divides or multiplies in 64 bits.

#include "build_r6e_card.h"
#include "adsr_env.h"

enum { ASK_NOTES = 0, ASK_KEEPS = 1 };
enum { PLACES = 16, HOSTS = 2, SLOTS = 8, KNOBS = 4, SETTINGS = 6 };
enum { S_ATTACK = 0, S_DECAY = 1, S_SUSTAIN = 2, S_RELEASE = 3, S_ON = 4, S_MODE = 5 };
// The modes, as kept (0 and 1 as the first build kept mono and poly; that mono played as legato does now).
enum { MODE_LEGATO = 0, MODE_POLY = 1, MODE_RETRIG = 2, MODES = 3 };
enum { SYNTH_VOICES = 6, DRUM_VOICES = 8, VOICES = SYNTH_VOICES + DRUM_VOICES };
enum { FRAME_LEVEL_4 = 40, INPUT_LEVEL_4 = 40, NOTE_LEVEL_5 = 24, SAID_MOST = 64, KEPT_ROOM = 64 };
enum { MODE_SYNTH = 0, MODE_DRUM = 1, KEY_T4 = 9, KEY_CLICK_BLUE = 54, KEY_CLICK_RED = 57, KEY_CLICK_FIRST = 54, KEY_CLICK_LAST = 57,
       KEY_PRESS_FIRST = 61, KEY_PRESS_LAST = 64 };
enum { KIND_VALUE = 1, SHAPE_LAST = 3, WORDS_BYTES = 32 };

static const u32 SYNTH_WORDS = 0x119037e0u, DRUM_WORDS = 0x11903ae0u;
static const u32 SYNTH_KIND = 0x119035a0u, DRUM_KIND = 0x119035c0u;
static const u32 SYNTH_SHOWN = 0x11904704u, DRUM_SHOWN = 0x11904708u;
static const u32 SYNTH_PLAYED = 0x84a01524u, DRUM_PLAYED = 0x84a01528u;
static const u32 SYNTH_VOICE_OBJECTS = 0x84a03c90u;     // + 4 x voice: each synth voice's LFO object, 6 voices
static const u32 DRUM_VOICE_OBJECTS = 0x84a03ca8u;      // + 4 x voice: each drum voice's, 8 voices
static const u32 FREE_PHASE = 0x08026a14u;               // the phase all voices share while the value LFO runs free
typedef u32 (*ScreenOfFn)(u32 kind);
typedef void (*NoteOnFn)(void* self, const u32* words);
#define STOCK_LFO_SCREEN_OF ((ScreenOfFn)0x8fc275e4u)
#define STOCK_VALUE_NOTE_ON ((NoteOnFn)0x8d50d2ceu)

static inline u32 rd32(u32 address) { return *(volatile const u32*)address; }
static inline const u32* words_of(u32 place) {
    return (const u32*)((place >= (u32)SLOTS ? DRUM_WORDS : SYNTH_WORDS) + (u32)WORDS_BYTES * (place & 7u));
}

extern "C" const Op1fCard op1f_card_eg OP1F_NAMED("op1f_card_eg");

static const char LOG_FILE[] = "op1f/eg.cpp";              // the log shows "eg"
static const char KEPT[] = "eg_env";

// The first settings of a sound: attack 10 ms, decay 250 ms, sustain 50%, release 250 ms, not on adsr, poly.
static const int FIRST[SETTINGS] = { 25, 60, 50, 60, 0, 1 };
static const int LEAST[SETTINGS] = { 0, 0, 0, 0, 0, 0 };
static const int MOST[SETTINGS] = { ADSR_KNOB_MOST, ADSR_KNOB_MOST, ADSR_KNOB_MOST, ADSR_KNOB_MOST, 1, MODES - 1 };

// ---------------------------------------------------------------- shared words

// The notes heard, for each instrument (0 the synth, 1 the drum): the notes held as 128 bits, and how many began.
static volatile u32 held[HOSTS][4];
static volatile u32 begins[HOSTS];
static volatile u32 alone_begins[HOSTS];                // notes that began while no other was held (legato's triggers)
static volatile u32 last_note[HOSTS];                   // the note that began last, for the voice the instrument gives it

// Each voice (0 to 5 the synth's, 6 to 13 the drum's): the note it plays and how many times it began, written by the
// note-on hook; its envelope's level, by the oscillator's hook.
static volatile u32 voice_note[VOICES], voice_begins[VOICES], voice_level[VOICES];
static volatile u32 note_ons;

// What each place is set to, as the audio thread uses it: written by the frame. adsr_on_mask has a bit for each place
// on adsr; eg.s reads it first, and while it is 0 the firmware's oscillator runs with no call of ours at all.
static volatile u32 a_on[PLACES], a_mode[PLACES];
extern "C" volatile u32 adsr_on_mask asm("adsr_on_mask");
volatile u32 adsr_on_mask;
static volatile u32 a_rise[PLACES], a_decay[PLACES], a_sustain[PLACES], a_release[PLACES];

// The audio thread's, read by the frame: the envelope of each instrument, 2^24ths.
static volatile u32 env_level[HOSTS];

// The frame's, read by the input: the screen of the value LFO's page, and the place whose value LFO page is up
// (0xff none).
static volatile u32 value_screen = 0xffffffffu, value_place = 0xffu;
static volatile u32 editing;                             // the ADSR page is up (or asked for)

// The input's, read by the frame: knob turns on the ADSR page (raw, 1024 a detent), counts of presses, and the last
// switch asked for: 0 none, else 1 + place * 2 + on.
static volatile int turned[KNOBS];
static volatile u32 want_edit, want_back, want_mode, switch_asked, switch_count;
static volatile u32 clicks_seen, click_shape;            // for the log: blue clicks on the value page, and the shape before the last

// ---------------------------------------------------------------- the notes, on any thread

extern "C" void adsr_note(const Op1fNote* n) OP1F_NAMED("adsr_note");
extern "C" void adsr_note(const Op1fNote* n) {
    if (n->bytes < (u32)NOTE_LEVEL_5 || n->host >= (u32)HOSTS || n->note > 127u) return;
    u32 h = n->host, w = n->note >> 5, bit = 1u << (n->note & 31u);
    if (n->what == (u32)OP1F_NOTE_BEGINS) {
        if ((held[h][0] | held[h][1] | held[h][2] | held[h][3]) == 0) alone_begins[h] = alone_begins[h] + 1u;
        held[h][w] = held[h][w] | bit;
        last_note[h] = n->note;
        begins[h] = begins[h] + 1u;
    } else {
        held[h][w] = held[h][w] & ~bit;
    }
}

// ---------------------------------------------------------------- finding a voice by its LFO object

// The voice whose LFO object `object` is, on `host`'s instrument: 0 to 5 a synth voice, 6 to 13 a drum voice, VOICES
// none (the effect's object, another pack's own LFOs). The firmware's tables are read once and kept in voice_object;
// a hit is checked against the firmware's own word (one load), so an object made anew is found again. The one object of
// each instrument that is no voice (the effect's) is remembered too, so it costs no scan either.
static u32 voice_object[VOICES], not_voice[HOSTS];

static u32 voice_refill(u32 host, u32 object) __attribute__((noinline));

static inline u32 voice_lookup(u32 host, u32 object) {
    u32 first = host ? (u32)SYNTH_VOICES : 0u, count = host ? (u32)DRUM_VOICES : (u32)SYNTH_VOICES;
    u32 table = host ? DRUM_VOICE_OBJECTS : SYNTH_VOICE_OBJECTS;
    for (u32 i = 0; i < count; ++i)
        if (voice_object[first + i] == object && rd32(table + 4u * i) == object) return first + i;
    if (object == not_voice[host]) return (u32)VOICES;
    return voice_refill(host, object);
}

static u32 voice_refill(u32 host, u32 object) {          // a miss: the firmware's table again
    u32 first = host ? (u32)SYNTH_VOICES : 0u, count = host ? (u32)DRUM_VOICES : (u32)SYNTH_VOICES;
    u32 table = host ? DRUM_VOICE_OBJECTS : SYNTH_VOICE_OBJECTS;
    u32 found = (u32)VOICES;
    for (u32 i = 0; i < count; ++i) {
        u32 o = rd32(table + 4u * i);
        voice_object[first + i] = o;
        if (o == object) found = first + i;
    }
    if (found == (u32)VOICES) not_voice[host] = object;
    return found;
}

// ---------------------------------------------------------------- a voice's note-on, on the instrument's thread

// In the value LFO's method tables in place of its note-on: the voice began with the note heard last on its instrument.
extern "C" void adsr_value_note_on(void* self, const u32* words) asm("adsr_value_note_on");
extern "C" void adsr_value_note_on(void* self, const u32* words) {
    u32 host = (u32)words - DRUM_WORDS < (u32)(SLOTS * WORDS_BYTES) ? 1u : 0u;
    u32 v = voice_lookup(host, (u32)self);
    if (v < (u32)VOICES) {
        voice_note[v] = last_note[host];
        voice_begins[v] = voice_begins[v] + 1u;
        note_ons = note_ons + 1u;
    }
    STOCK_VALUE_NOTE_ON(self, words);
}

// ---------------------------------------------------------------- the envelopes and their clock, on the audio thread

// The clock is the processor's cycle counter: a tick is 2^19 cycles, 1.31 ms at the unit's 400 MHz (a block of 64
// frames is about 580,000 cycles: the base's figure), and the tables count in ticks. The envelopes of an instrument step
// in the first call of the oscillator's hook in each tick, as many ticks as went by (TICKS_MOST at most, after a gap
// in which no value LFO of the instrument ran); every other call only reads. So nothing runs for adsr in a block where
// no value LFO on adsr plays, and the base's budget of sound stages is not touched.
enum { TICK_SHIFT = 19, TICKS_MOST = 16 };

static inline u32 cycles_now() {
    u32 c;
    __asm__ volatile("%0 = CYCLES;" : "=d"(c));
    return c;
}

// `quiet`: every envelope of the instrument is idle and no note is held, so every answer is 0 until a note begins; the
// hook then answers at once, reading only the count of notes begun.
struct HostState {                                       // the audio thread's alone, one an instrument
    AdsrEnv env;
    u32 last_tick, seen_begins, seen_alone, place, quiet;
};
static HostState hosts[HOSTS] = { { { 0, 0 }, 0, 0, 0, 0xffu, 0 }, { { 0, 0 }, 0, 0, 0, 0xffu, 0 } };
static AdsrEnv voice_env[VOICES];
static u32 voice_seen[VOICES];
static volatile u32 ticks[HOSTS];                        // ticks stepped, for the log (about 763 a second)

static void step(u32 host, u32 place, u32 now) __attribute__((noinline));
static void step(u32 host, u32 place, u32 now) {
    HostState* h = &hosts[host];
    u32 first = host ? (u32)SYNTH_VOICES : 0u, count = host ? (u32)DRUM_VOICES : (u32)SYNTH_VOICES;
    if (place != h->place) {                             // another sound, or adsr just switched on: from nothing
        h->place = place;
        h->last_tick = now;
        h->seen_begins = begins[host];
        h->seen_alone = alone_begins[host];
        h->env.level = 0;
        h->env.stage = ADSR_IDLE;
        env_level[host] = 0;
        for (u32 v = first; v < first + count; ++v) { voice_env[v].level = 0; voice_env[v].stage = ADSR_IDLE; voice_seen[v] = voice_begins[v]; voice_level[v] = 0; }
        h->quiet = 0;
        return;
    }
    if (h->quiet) {                                      // out of quiet: from this tick on, with no ticks to catch up
        h->quiet = 0;
        h->last_tick = now - (1u << TICK_SHIFT);
    }
    u32 n = (now - h->last_tick) >> TICK_SHIFT;
    if (n == 0) return;                                  // this tick stepped already
    h->last_tick += n << TICK_SHIFT;
    if (n > (u32)TICKS_MOST) n = TICKS_MOST;
    ticks[host] = ticks[host] + n;

    u32 bg = begins[host], ab = alone_begins[host];
    u32 begun = bg != h->seen_begins, alone = ab != h->seen_alone;
    h->seen_begins = bg;
    h->seen_alone = ab;
    u32 h0 = held[host][0], h1 = held[host][1], h2 = held[host][2], h3 = held[host][3];
    u32 gate = (h0 | h1 | h2 | h3) != 0;
    AdsrRates r = { a_rise[place], a_decay[place], a_sustain[place], a_release[place] };
    u32 mode = a_mode[place];
    if (mode == (u32)MODE_LEGATO) begun = alone;         // a note over a held one does not start it again
    else if (mode == (u32)MODE_RETRIG && begun) h->env.level = 0;   // every note starts it again from nothing
    for (u32 i = 0; i < n; ++i) adsr_block(&h->env, &r, i == 0 && begun, gate);
    env_level[host] = h->env.level;
    u32 idle = !gate && h->env.stage == ADSR_IDLE;
    if (mode != (u32)MODE_POLY) { h->quiet = idle; return; }
    u32 heldw[4] = { h0, h1, h2, h3 };
    for (u32 v = first; v < first + count; ++v) {        // poly: each voice's own, held while its note is
        u32 vb = voice_begins[v];
        u32 vbegun = vb != voice_seen[v];
        voice_seen[v] = vb;
        AdsrEnv* e = &voice_env[v];
        if (!vbegun && e->stage == ADSR_IDLE) continue;  // a silent voice: nothing to do
        u32 note = voice_note[v] & 127u;
        u32 vgate = (heldw[note >> 5] >> (note & 31u)) & 1u;
        for (u32 i = 0; i < n; ++i) adsr_block(e, &r, i == 0 && vbegun, vgate);
        voice_level[v] = e->level;
        if (e->stage != ADSR_IDLE) idle = 0;
    }
    h->quiet = idle;
}

// ---------------------------------------------------------------- the oscillator's hook, on the audio thread

static volatile u32 osc_calls, osc_cycles, osc_most;    // the hook's own cost, ours only, for the log

// Asked by eg.s before the firmware's oscillator, with its arguments. For the eight words of a synth or drum slot
// whose value LFO is on adsr: the amount times the envelope, with the top bit set (ours). For anything else (another
// pack's own LFO words, a slot not on adsr): 0, at once, and the firmware's oscillator runs.
extern "C" int adsr_osc(u32* phase, const u32* words) asm("adsr_osc");
extern "C" int adsr_osc(u32* phase, const u32* words) {
    u32 w = (u32)words, place;
    if (w - SYNTH_WORDS < (u32)(SLOTS * WORDS_BYTES)) place = (w - SYNTH_WORDS) >> 5;
    else if (w - DRUM_WORDS < (u32)(SLOTS * WORDS_BYTES)) place = ((w - DRUM_WORDS) >> 5) + (u32)SLOTS;
    else return 0;
    u32 host = place >> 3;
    if (!((adsr_on_mask >> place) & 1u)) {
        if (hosts[host].place == place) hosts[host].place = 0xffu;   // when it is on again: from nothing
        return 0;
    }
    u32 t0 = cycles_now();
    const HostState* h = &hosts[host];
    if (h->quiet && place == h->place && begins[host] == h->seen_begins) {   // nothing sounds and no note began: 0
        u32 spent = cycles_now() - t0;
        osc_calls = osc_calls + 1u;
        osc_cycles = osc_cycles + spent;
        return (int)0x80000000u;
    }
    if (place != h->place || ((t0 - h->last_tick) >> TICK_SHIFT) != 0) step(host, place, t0);   // a tick went by: step

    u32 level = env_level[host];
    if (a_mode[place] == (u32)MODE_POLY && (u32)phase != FREE_PHASE) {   // poly: a voice's own; the effect's object keeps the instrument's
        u32 v = voice_lookup(host, (u32)phase - 4u);
        if (v < (u32)VOICES) level = voice_level[v];
    }
    u32 e15 = level >> 9;                                // 2^24ths to 2^15ths
    if (e15 > 0x7fffu) e15 = 0x7fffu;
    int amount = (int)words[1] >> 16;                    // signed, as the firmware's shapes take it
    int out = (amount * (int)e15) >> 15;
    u32 spent = cycles_now() - t0;
    osc_calls = osc_calls + 1u;
    osc_cycles = osc_cycles + spent;
    if (spent > osc_most) osc_most = spent;
    return (int)(0x80000000u | ((u32)out & 0xffffu));
}

// ---------------------------------------------------------------- `changed` and the input

static u32 loads;                                        // display thread: places whose kept settings are to be read

extern "C" void adsr_changed(unsigned where, unsigned which, unsigned how) OP1F_NAMED("adsr_changed");
extern "C" void adsr_changed(unsigned where, unsigned which, unsigned how) {
    if (which > 7u || (how != (unsigned)OP1F_KEPT_LOADED && how != (unsigned)OP1F_KEPT_START)) return;
    if (where == (unsigned)OP1F_KEEP_SYNTH) loads |= 1u << which;
    else if (where == (unsigned)OP1F_KEEP_DRUM) loads |= 1u << (which + (u32)SLOTS);
}

extern "C" int adsr_input(const Op1fInput* e) OP1F_NAMED("adsr_input");
extern "C" int adsr_input(const Op1fInput* e) {
    if (e->bytes < (u32)INPUT_LEVEL_4) return 0;
    if (e->mine && editing) {                            // the ADSR page: its knobs, and the ways back
        if (e->what == (u32)OP1F_TURN) {
            if (e->key >= (u32)KNOBS) return 0;
            turned[e->key] = turned[e->key] + e->turn;
            return 1;
        }
        if ((e->what == (u32)OP1F_DOWN || e->what == (u32)OP1F_DOWN_SHIFT) && (e->key == (u32)KEY_T4 || e->key == (u32)KEY_CLICK_BLUE)) {
            want_back = want_back + 1u;
            return 1;
        }
        if (e->what == (u32)OP1F_DOWN && e->key == (u32)KEY_CLICK_RED) { want_mode = want_mode + 1u; return 1; }
        if ((e->key >= (u32)KEY_CLICK_FIRST && e->key <= (u32)KEY_CLICK_LAST) ||
            (e->key >= (u32)KEY_PRESS_FIRST && e->key <= (u32)KEY_PRESS_LAST)) return 1;   // nothing hidden changes under the page
        return 0;
    }
    // The unit's value LFO page: a click of blue steps the shape there; ours comes after the last.
    u32 place = value_place;
    if (place >= (u32)PLACES || e->key != (u32)KEY_CLICK_BLUE || e->screen != value_screen) return 0;
    if (e->mode != (place >= (u32)SLOTS ? (u32)MODE_DRUM : (u32)MODE_SYNTH)) return 0;
    u32 on = a_on[place];
    if (e->what == (u32)OP1F_DOWN_SHIFT) {
        if (!on) return 0;
        want_edit = want_edit + 1u;                      // shift and a click on adsr: the ADSR page
        return 1;
    }
    if (e->what != (u32)OP1F_DOWN) return 0;
    u32 shape = words_of(place)[4] >> 29;
    click_shape = shape;
    clicks_seen = clicks_seen + 1u;
    if (on) {                                            // adsr: off, and the unit steps on to its first shape
        switch_asked = 1u + place * 2u;
        switch_count = switch_count + 1u;
        return 0;
    }
    if (shape != (u32)SHAPE_LAST) return 0;              // the unit's own shapes, as they were
    switch_asked = 1u + place * 2u + 1u;                 // after the last: adsr, and the unit's shape stays
    switch_count = switch_count + 1u;
    return 1;
}

// ---------------------------------------------------------------- settings, on the display thread

static int setting[PLACES][SETTINGS];
static u32 dirty;                                        // places whose settings are to be kept

static void hand_over(u32 place) {
    const int* s = setting[place];
    a_rise[place] = ADSR_RISE[s[S_ATTACK]];
    a_decay[place] = ADSR_FALL[s[S_DECAY]];
    a_sustain[place] = ADSR_LEVEL[s[S_SUSTAIN]];
    a_release[place] = ADSR_FALL[s[S_RELEASE]];
    a_on[place] = (u32)s[S_ON];
    adsr_on_mask = s[S_ON] ? (adsr_on_mask | (1u << place)) : (adsr_on_mask & ~(1u << place));
    a_mode[place] = (u32)s[S_MODE];
}

static void set_first(u32 place) {
    for (u32 i = 0; i < (u32)SETTINGS; ++i) setting[place][i] = FIRST[i];
    hand_over(place);
}

static int held_to(int v, int least, int most) { return v < least ? least : v > most ? most : v; }

static void set_value(u32 place, u32 i, int v) {
    v = held_to(v, LEAST[i], MOST[i]);
    if (v == setting[place][i]) return;
    setting[place][i] = v;
    hand_over(place);
    dirty |= 1u << place;
}

// "[25,60,50,60,1,1]": six whole numbers, each held to its range. Answers 1 when six were there.
static int parse_kept(const char* text, int* out) {
    u32 n = 0;
    const char* p = text;
    while (*p && n < (u32)SETTINGS) {
        while (*p && *p != '-' && (*p < '0' || *p > '9')) ++p;
        if (!*p) break;
        int negative = 0;
        if (*p == '-') { negative = 1; ++p; }
        int v = 0;
        while (*p >= '0' && *p <= '9') { if (v < 100000) v = v * 10 + (*p - '0'); ++p; }
        out[n] = held_to(negative ? -v : v, LEAST[n], MOST[n]);
        ++n;
    }
    return n == (u32)SETTINGS;
}

// A whole number of -999 to 999 as text, with no division.
static u32 number_text(char* out, int value) {
    u32 at = 0, hundreds = 0, tens = 0;
    if (value < 0) { out[at++] = '-'; value = -value; }
    u32 n = (u32)value;
    while (n >= 100u) { n -= 100u; ++hundreds; }
    while (n >= 10u) { n -= 10u; ++tens; }
    if (hundreds) out[at++] = (char)('0' + hundreds);
    if (hundreds || tens) out[at++] = (char)('0' + tens);
    out[at++] = (char)('0' + n);
    out[at] = 0;
    return at;
}

static void kept_text(const int* s, char* out) {
    u32 at = 0;
    out[at++] = '[';
    for (u32 i = 0; i < (u32)SETTINGS; ++i) {
        if (i) out[at++] = ',';
        at += number_text(out + at, s[i]);
    }
    out[at++] = ']';
    out[at] = 0;
}

static u32 lines;                                        // lines written, at most SAID_MOST

static int saying() { return ++lines <= (u32)SAID_MOST; }

static const char* place_said(u32 place, char* out) {
    const char* host = place >= (u32)SLOTS ? "drum " : "synth ";
    u32 at = 0;
    while (host[at]) { out[at] = host[at]; ++at; }
    number_text(out + at, (int)(place & 7u) + 1);
    return out;
}

static void keep_where(u32 place, u32* where, u32* which) {
    *where = place >= (u32)SLOTS ? (u32)OP1F_KEEP_DRUM : (u32)OP1F_KEEP_SYNTH;
    *which = place & 7u;
}

static void read_kept(const Op1fFrame* now) {
    for (u32 place = 0; place < (u32)PLACES && loads; ++place) {
        if (!(loads & (1u << place))) continue;
        u32 where, which;
        keep_where(place, &where, &which);
        char text[KEPT_ROOM];
        int got = op1f_value_get(&op1f_card_eg, where, which, KEPT, text, sizeof text);
        if (got == OP1F_NOT_NOW) continue;               // asked again at the next frame
        loads &= ~(1u << place);
        dirty &= ~(1u << place);
        int s[SETTINGS];
        char said[16];
        if (got >= 0 && parse_kept(text, s)) {
            for (u32 i = 0; i < (u32)SETTINGS; ++i) setting[place][i] = s[i];
            hand_over(place);
            if (saying()) op1f_log(3, LOG_FILE, 1, "eg: %s keeps %s at %u ms", place_said(place, said), text, now->ms);
        } else {
            set_first(place);
            if (got != OP1F_NO_FILE && saying())
                op1f_log(3, LOG_FILE, 2, "eg: %s: its kept settings could not be read (answer %d): the first ones", place_said(place, said), got);
        }
    }
}

static void write_kept() {
    for (u32 place = 0; place < (u32)PLACES && dirty; ++place) {
        if (!(dirty & (1u << place)) || (loads & (1u << place))) continue;   // a load still to read wins
        u32 where, which;
        keep_where(place, &where, &which);
        char text[KEPT_ROOM];
        kept_text(setting[place], text);
        int answer = op1f_value_set(&op1f_card_eg, where, which, KEPT, text);
        if (answer == OP1F_NOT_NOW) continue;            // set at the next frame
        dirty &= ~(1u << place);
        char said[16];
        if (answer != 0 && saying()) op1f_log(3, LOG_FILE, 3, "eg: %s: its settings could not be kept (answer %d)", place_said(place, said), answer);
    }
}

static int turned_seen[KNOBS];

static void take_turns(int up, u32 place) {
    for (u32 k = 0; k < (u32)KNOBS; ++k) {
        int d = turned[k] - turned_seen[k];
        int steps = d >= 0 ? d >> 10 : -((-d) >> 10);    // whole detents, toward 0; what is left counts at the next frame
        turned_seen[k] += steps << 10;
        if (up && steps) set_value(place, k, setting[place][k] + steps);
    }
}

// ---------------------------------------------------------------- painting

static const unsigned KNOB_COLOUR[KNOBS] = { OP1F_COLOUR(0x3c, 0x60, 0x87), OP1F_COLOUR(0x8a, 0x65, 0x3c),
                                             OP1F_COLOUR(0xa2, 0xa4, 0xa6), OP1F_COLOUR(0xe5, 0x28, 0x17) };
static const unsigned LIGHT_GREY = OP1F_COLOUR(0xcd, 0xd0, 0xc2);
static const unsigned DARK_GREY = OP1F_COLOUR(0x40, 0x42, 0x44);
static const unsigned BLACK = OP1F_COLOUR(0x00, 0x00, 0x00);
static const unsigned WHITE = OP1F_COLOUR(0xff, 0xff, 0xff);
static const char* const NAMES[KNOBS] = { "attack", "decay", "sustain", "release" };
static const char* const MODE_NAMES[MODES] = { "mono legato", "poly", "mono retrig" };
enum { CURVE_X = 40, CURVE_TOP = 44, CURVE_BOTTOM = 128, PLATEAU = 64, METER_X = 452, METER_W = 8,
       COLUMN_FIRST = 60, COLUMN_PITCH = 120, VALUE_Y = 146, NAME_Y = 172 };
// Where the value page draws its shape's picture, above SPEED, and the envelope mark that stands there on adsr.
enum { SHAPE_X = 44, SHAPE_Y = 28, SHAPE_W = 70, SHAPE_H = 32 };

static int text_width(const char* text, int scale) {
    int n = 0;
    while (text[n]) ++n;
    return n ? (6 * n - 1) * scale : 0;
}

static void paint_centred(void* canvas, int middle, int y, const char* text, unsigned colour, int scale) {
    op1f_paint_text(canvas, middle - (text_width(text, scale) >> 1), y, text, colour, scale);
}

static int segment(int knob) { return 12 + ((knob * 53) >> 6); }   // 12 to 94 pixels: the shape ends by x 386

// The ADSR page: the base's blank page, over the value page. The envelope's shape, where it is now, and its settings.
static void paint_edit(void* canvas, u32 place) {
    const int* s = setting[place];
    int height = CURVE_BOTTOM - CURVE_TOP;
    int x0 = CURVE_X, x1 = x0 + segment(s[S_ATTACK]), x2 = x1 + segment(s[S_DECAY]), x3 = x2 + PLATEAU, x4 = x3 + segment(s[S_RELEASE]);
    int ys = CURVE_BOTTOM - ((s[S_SUSTAIN] * 215) >> 8);  // 84 pixels at 100%
    op1f_paint_line(canvas, CURVE_X, CURVE_BOTTOM, METER_X - 36, CURVE_BOTTOM, 1, DARK_GREY);
    op1f_paint_line(canvas, x0, CURVE_BOTTOM, x1, CURVE_TOP, 2, KNOB_COLOUR[0]);
    op1f_paint_line(canvas, x1, CURVE_TOP, x2, ys, 2, KNOB_COLOUR[1]);
    op1f_paint_line(canvas, x2, ys, x3, ys, 2, KNOB_COLOUR[2]);
    op1f_paint_line(canvas, x3, ys, x4, CURVE_BOTTOM, 2, KNOB_COLOUR[3]);

    // Where the envelope is now: one bar in mono, one bar a voice in poly, right of the shape.
    u32 host = place >> 3, poly = s[S_MODE] == MODE_POLY;
    u32 bars = poly ? (host ? (u32)DRUM_VOICES : (u32)SYNTH_VOICES) : 1u;
    int pitch = poly ? 5 : METER_W + 2, wide = poly ? 3 : METER_W;
    for (u32 i = 0; i < bars; ++i) {
        u32 level = (poly ? voice_level[(host ? (u32)SYNTH_VOICES : 0u) + i] : env_level[host]) >> 16;   // 0 to 256
        int x = METER_X + METER_W - (int)(bars - i) * pitch + (pitch - wide);
        int tall = (int)((level * (u32)height) >> 8);
        op1f_paint_box(canvas, x, CURVE_TOP, wide, height, DARK_GREY);
        if (tall > 0) op1f_paint_box(canvas, x, CURVE_BOTTOM - tall, wide, tall, WHITE);
    }
    const char* mode = MODE_NAMES[s[S_MODE]];
    op1f_paint_text(canvas, 480 - 8 - text_width(mode, 2), 12, mode, KNOB_COLOUR[3], 2);

    char text[16];
    for (u32 i = 0; i < (u32)KNOBS; ++i) {
        int middle = COLUMN_FIRST + (int)i * COLUMN_PITCH;
        const char* value = text;
        if (i == (u32)S_SUSTAIN) {
            u32 at = number_text(text, s[S_SUSTAIN]);
            text[at++] = '%';
            text[at] = 0;
        } else {
            value = ADSR_TIME[s[i]];
        }
        paint_centred(canvas, middle, VALUE_Y, value, KNOB_COLOUR[i], 2);
        paint_centred(canvas, middle, NAME_Y, NAMES[i], LIGHT_GREY, 2);
    }
}

// On the unit's value page, for a sound on adsr: an envelope where the shape's picture was, in its light grey.
static void paint_mark(void* canvas) {
    int x = SHAPE_X + 8, bottom = SHAPE_Y + SHAPE_H - 8, top = SHAPE_Y + 4;
    op1f_paint_box(canvas, SHAPE_X, SHAPE_Y, SHAPE_W, SHAPE_H, BLACK);
    op1f_paint_line(canvas, x, bottom, x + 12, top, 2, LIGHT_GREY);
    op1f_paint_line(canvas, x + 12, top, x + 24, top + 9, 2, LIGHT_GREY);
    op1f_paint_line(canvas, x + 24, top + 9, x + 40, top + 9, 2, LIGHT_GREY);
    op1f_paint_line(canvas, x + 40, top + 9, x + 54, bottom, 2, LIGHT_GREY);
}

// ---------------------------------------------------------------- the frame

static u32 started, mode_was = 0xffffffffu;
static u32 want_edit_seen, want_back_seen, want_mode_seen, switch_seen, clicks_said;
static u32 edit_place, edit_frames;
static u32 begins_said[HOSTS], ours_said, period_ms;
static u32 period_calls, period_cycles, period_ticks[HOSTS], periods;
enum { PERIODS_MOST = 240 };                             // twenty minutes of reports

extern "C" void adsr_frame(const Op1fFrame* now) OP1F_NAMED("adsr_frame");
extern "C" void adsr_frame(const Op1fFrame* now) {
    if (now->bytes < (u32)FRAME_LEVEL_4) return;
    char said[16];
    if (!started) {
        started = 1;
        for (u32 p = 0; p < (u32)PLACES; ++p) set_first(p);
        for (u32 k = 0; k < (u32)KNOBS; ++k) turned_seen[k] = turned[k];
        want_edit_seen = want_edit;
        want_back_seen = want_back;
        want_mode_seen = want_mode;
        switch_seen = switch_count;
        value_screen = STOCK_LFO_SCREEN_OF((u32)KIND_VALUE);
        if (saying()) op1f_log(3, LOG_FILE, 4, "eg: ready: an envelope as a shape of the value LFO (its page is screen %u), no sound stage",
                               value_screen);
    }
    if (now->mode != mode_was) {                         // notes held over a change of mode are let go
        mode_was = now->mode;
        for (u32 h = 0; h < (u32)HOSTS; ++h)
            for (u32 w = 0; w < 4u; ++w) held[h][w] = 0;
    }
    read_kept(now);

    // The value LFO page of the sound on the screen, if that is what shows.
    u32 place = 0xffu;
    if ((now->mode == (u32)MODE_SYNTH || now->mode == (u32)MODE_DRUM) && now->screen == value_screen) {
        u32 drum = now->mode == (u32)MODE_DRUM;
        u32 slot = rd32(drum ? DRUM_SHOWN : SYNTH_SHOWN) & 7u;
        if (rd32((drum ? DRUM_KIND : SYNTH_KIND) + 4u * slot) == (u32)KIND_VALUE) place = slot + (drum ? (u32)SLOTS : 0u);
    }
    value_place = place;

    // adsr on or off, as a click asked.
    if (switch_count != switch_seen) {
        switch_seen = switch_count;
        u32 asked = switch_asked;
        if (asked) {
            u32 p = (asked - 1u) >> 1, on = (asked - 1u) & 1u;
            if (p < (u32)PLACES) {
                set_value(p, S_ON, (int)on);
                if (saying()) op1f_log(3, LOG_FILE, 5, "eg: %s's value LFO %s at %u ms", place_said(p, said), on ? "on adsr" : "back to its shapes", now->ms);
            }
        }
    }
    if (clicks_seen != clicks_said && saying()) {        // what the unit's shape was at a click, for the order of its shapes
        clicks_said = clicks_seen;
        op1f_log(3, LOG_FILE, 6, "eg: a click of blue on the value page, the shape %u before it", click_shape);
    }

    // The ADSR page: asked for with shift and a click on adsr, gone with a click, T4, or a mode.
    int mine = now->page == &op1f_card_eg;
    if (want_edit != want_edit_seen) {
        want_edit_seen = want_edit;
        if (place < (u32)PLACES && !editing && op1f_page_show(&op1f_card_eg, 0, 0)) { editing = 1; edit_place = place; edit_frames = 0; }
    }
    if (want_back != want_back_seen) {
        want_back_seen = want_back;
        if (editing) { op1f_page_close(&op1f_card_eg); editing = 0; }
    }
    if (editing && ++edit_frames > 3u && !mine) editing = 0;   // closed under us: a mode, another pack's page
    int edit_up = editing && mine;
    if (want_mode != want_mode_seen) {                   // a click of red on the ADSR page: poly, mono retrig, mono legato, poly ...
        want_mode_seen = want_mode;
        if (edit_up) {
            static const int NEXT[MODES] = { MODE_POLY, MODE_RETRIG, MODE_LEGATO };   // after legato poly, after poly retrig, after retrig legato
            set_value(edit_place, S_MODE, NEXT[setting[edit_place][S_MODE]]);
            if (saying()) op1f_log(3, LOG_FILE, 11, "eg: %s %s", place_said(edit_place, said), MODE_NAMES[setting[edit_place][S_MODE]]);
        }
    }
    take_turns(edit_up, edit_place);
    write_kept();

    for (u32 h = 0; h < (u32)HOSTS; ++h) {
        if (!begins_said[h] && begins[h]) { begins_said[h] = 1; if (saying()) op1f_log(3, LOG_FILE, 8, "eg: the %s's first note heard at %u ms", h ? "drum" : "synth", now->ms); }
    }
    if (!ours_said && osc_calls) { ours_said = 1; if (saying()) op1f_log(3, LOG_FILE, 9, "eg: the oscillator answered by adsr for the first time at %u ms", now->ms); }
    if (now->ms - period_ms >= 5000u) {                  // every five seconds while adsr answers: its cost and its clock
        period_ms = now->ms;
        u32 calls = osc_calls, spent = osc_cycles, most = osc_most, t0 = ticks[0], t1 = ticks[1];
        if (calls != period_calls && periods < (u32)PERIODS_MOST) {
            ++periods;
            op1f_log(3, LOG_FILE, 10, "eg: these 5 s: %u answers in %u cycles (the most %u), %u + %u ticks (763 a second at 400 MHz), %u voice note-ons; envelopes %u %u, voices %u %u %u %u %u %u",
                     calls - period_calls, spent - period_cycles, most, t0 - period_ticks[0], t1 - period_ticks[1], note_ons,
                     env_level[0] >> 16, env_level[1] >> 16, voice_level[0] >> 16, voice_level[1] >> 16, voice_level[2] >> 16,
                     voice_level[3] >> 16, voice_level[4] >> 16, voice_level[5] >> 16);
        }
        period_calls = calls;
        period_cycles = spent;
        period_ticks[0] = t0;
        period_ticks[1] = t1;
        osc_most = 0;
    }

    void* canvas = now->canvas;
    if (canvas == 0) return;
    if (edit_up) paint_edit(canvas, edit_place);
    else if (now->page == 0 && place < (u32)PLACES && a_on[place]) paint_mark(canvas);
}
