// Made for OS 1.7.3. The pack `insert`, version 17: a chain of four effect slots (A to D) on each of the tape tracks 1 to
// 4, and 5 to 8 where Faust's `8 tracks` (version 18 on) runs.
//
// The owner, in tape mode: a short press of the help key opens the chain page of the selected track, and closes it. Held,
// the help key shows the firmware's overlay as ever. T1 to T4 pick the track as ever, on every page of insert (with 8
// tracks, tape held and T1 to T4 pick 5 to 8, as 8 tracks has it).
// The chain page: one knob a slot (blue A, ochre B, grey C, red D); what each gesture does is the table CONTROLS (see
// "the controls of the chain page"), and the page's hints are made from it. As agreed with the owner (2026-12-10):
//   every knob, its slot   turn: amount; press + turn: the list, a click picks; click: the slot's own page;
//                          shift + click: bypass; hold (1 s): the slot alone (solo), again: all; shift + press + turn: the
//                          slot moves a place left or right
//   shift + turn           red: the chain's amount
//   shift + hold           ochre: every amount back to the most; grey: print (twice); red: the chain on and off
// A slot's own page: the unit's own page for one of its effects (its knobs are the effect's, as on a sound), or for
// insert's own effects (low-pass, level) a page insert draws, blue and ochre their two values. A help tap goes back to
// the chain page. While any chain plays, the tape screen shows FX and the tracks beside the selected track's number.
// Everything is kept with the tape but the solo. Nothing is done and nothing written while every chain is silent.
//
// op1f_insert_block runs on the audio thread once a tape block (insert.s), after the resampler wrote each track's own
// output and the stereo sums, and before the firmware's mixer filters the sums. A track's output is after its level and
// pan and is exactly what the sums hold of it. The firmware adds the four outputs in order, saturating after each, so
// where nothing clips adding (wet - dry) to the sums is exact, and cheap. A block in which any sample of the sums or of
// a wet output is within 6 dB of full scale is made the long way: the saturated sum twice, of the dry outputs and with
// the wet ones in their places, and the sums become the wet one plus whatever they held beside the four tracks (8 tracks
// adds its own). The track's own output (dry) is only read.
//
// Tracks 5 to 8 (8 tracks 18 on, its three names op1f_ext_share*, weak here): 8 tracks adds each played track's share
// (after its strip and the tape level, as stock's outputs of 1 to 4) into a sum of its own, track 5 first, saturating,
// and that into the sums, before the firmware's mixer where insert's hook sits. A share is this block's when its block
// number is 8 tracks' count; else the track added nothing (its dry output is silence here). So 5 to 8 are taken as 1
// to 4 are: (wet - dry) into the sums, or the long way with 8 tracks' own order of adds.
//
// A track's chain: slot A works on the dry output and is mixed with it by its amount, slot B works on that and is mixed
// with it by its own amount, and so on to D; the chain's amount mixes the result with the dry output. A slot bypassed,
// or not the one alone, passes the sound. Amounts move a step a sample.
//
// The valve. Blocks are 581,000 cycles apart; one is late past 590,000. The processor is overloaded when the blocks are
// behind by more than 3 blocks (4.4 ms) net: each block's lateness added, each early one's taken off, so a late start
// that the next blocks catch up with (the firmware's buffer has room for it) counts for nothing. (A count of late gaps,
// tried first, faded slots with no dropout: the emulator's timed soaks have hundreds of gaps past 800,000 cycles that
// are caught up at once.) Before version 14 the net lateness had to pass 32 blocks (46 ms), which a mild overload took
// 1,200 blocks to reach, or when they came late by more than 32 blocks in all (46 ms), net of the others. Then the most
// costly slot still playing glides off (OVERLOAD on its card), and if the blocks keep coming late the next one, until
// the owner turns a knob of the page. It gives back what this pack costs and no more. (Before version 14 only the net
// lateness counted and every chain went off at once: a mild overload, each block a little late, took 1,200 blocks to
// close it; seen in a timed soak on the emulator, 2026-12-05.)
//
// The unit's own effects are built and run as fx train builds its wagons (Faust's `fx train`, MIT): see "The unit's own
// effects" below. Their pages are the unit's own, shown in tape mode through five hooks (insert.s). The packs' effects
// run through the base's rack (level 8): see "The packs' effects" below; their page is one insert draws.

#include "build_r6e_card.h"
#include "fx.h"
#include "fx_lowpass.h"
#include "fx_level.h"

// The effects by number: a tape keeps an effect by its number here, so add new ones at the end. LIST is the order the
// owner sees them in.
static const Effect EFFECTS[] = {
    { "OFF", 0, 0, 0, 0, 0, 0, 0, 0, -1 },
    { "LOW-PASS", "CUTOFF", "RES", LP_CUT - 1, LP_CUT - 1, LP_RES - 1, 0, lowpass_hz, lowpass_run, -1 },   // starts open
    { "LEVEL", "LEVEL", 0, 64, 64, 0, 0, level_percent, level_run, -1 },
    { "DELAY", 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { "GRID", 0, 0, 0, 0, 0, 0, 0, 0, 1 },
    { "PUNCH", 0, 0, 0, 0, 0, 0, 0, 0, 2 },
    { "PHONE", 0, 0, 0, 0, 0, 0, 0, 0, 3 },
    { "NITRO", 0, 0, 0, 0, 0, 0, 0, 0, 6 },
    { "CWO", 0, 0, 0, 0, 0, 0, 0, 0, 7 },
    { "TERMINAL", 0, 0, 0, 0, 0, 0, 0, 0, 9 },
    { "SPRING", 0, 0, 0, 0, 0, 0, 0, 0, 4 },            // only with fx train (its region words)
    { "MOTHER", 0, 0, 0, 0, 0, 0, 0, 0, 5 },            // only with fx train (its region words)
    { "FAZER", 0, 0, 0, 0, 0, 0, 0, 0, 10 },            // only while the unit shows fazer (unlocked)
};
enum { EFFECT_COUNT = sizeof EFFECTS / sizeof EFFECTS[0] };
static const unsigned char LIST[] = { 0, 3, 4, 5, 6, 10, 11, 7, 8, 9, 12, 1, 2 };     // off, the unit's own, insert's own
enum { LIST_COUNT = sizeof LIST };

static const char LOG_FILE[] = "op1f/insert.cpp";
static const char KEPT[] = "insert_fx";
enum { PERIOD_MS = 10000, TRACKS = 8, STOCK_TRACKS = 4, EXT_TRACKS = TRACKS - STOCK_TRACKS, SLOT_SHIFT = 2, SLOTS = 1 << SLOT_SHIFT, PLACES = TRACKS * SLOTS,
       WORDS = 8, FULL = 1024, TRACK_WORDS = 128, AMOUNT_MOST = 64 };
// Kept with the tape (see "kept with the tape"): version 4 holds only the places with an effect, each in as many numbers
// as its kind needs, so 32 places stay within the base's OP1F_VALUE_MOST (2,048 bytes) for one value. Versions 1 to 3
// were made with two slots a track (OLD_SLOTS) and are read into slots A and B.
enum { KEPT_VERSION = 4, OLD_SLOTS = 2, KEPT_PLACE = 5 + WORDS, KEPT_V1_WORDS = 1 + STOCK_TRACKS * 4,
       KEPT_V2_WORDS = 1 + STOCK_TRACKS * 2 + STOCK_TRACKS * OLD_SLOTS * KEPT_PLACE, KEPT_V3_WORDS = 1 + TRACKS * 2 + TRACKS * OLD_SLOTS * KEPT_PLACE,
       KEPT_V4_PLACE_MOST = 9, KEPT_WORDS = 1 + TRACKS * 2 + PLACES * KEPT_V4_PLACE_MOST };
static_assert(KEPT_WORDS >= KEPT_V3_WORDS, "the numbers' room holds a version 3 tape too");
enum { BLOCK_CYCLES = 590000, LATE_MOST = 32 * BLOCK_CYCLES, LATE_SHED = 3 * BLOCK_CYCLES, SHED_REST = 32, GAP = 8 * BLOCK_CYCLES, NEAR_CLIP = 1 << 30 };
enum { KEY_HELP = 0, MODE_TAPE = 2, SCREEN_TAPE = 27, TAP_MS = 350, KNOBS = 4, PRESS0 = 61, CLICK0 = 54, SAVE_MS = 400, OPEN_MS = 40, OPEN_MOST_MS = 1000 };
enum { BLUE_K = 0, OCHRE_K = 1, GREY_K = 2, RED_K = 3, STEP = 1024, LIST_DETENTS = 1, AMOUNT_COARSE = 2 };

typedef i32* (*TrackOutputFn)(int track);               // the address of a track's output: 64 left words, 64 right words
#define STOCK_TRACK_OUTPUT ((TrackOutputFn)0x8f01e3ecu)
#define SUM_LEFT ((i32*)0x119027a0u)
#define SUM_RIGHT ((i32*)0x119028a0u)
#define SELECTED_TRACK (*(volatile int*)0x11905a08u)    // 0 to 3; 4 to 7 are tracks 5 to 8 of 8 tracks

// 8 tracks 18's shares of tracks 5 to 8 (its build_b_play.cpp, before op1f_mixer_ext, gives the contract): weak, so
// insert loads without it, and then only tracks 1 to 4 are offered.
extern "C" i32 __attribute__((weak)) op1f_ext_share[EXT_TRACKS][TRACK_WORDS] asm("op1f_ext_share");
extern "C" volatile u32 __attribute__((weak)) op1f_ext_share_blocks asm("op1f_ext_share_blocks");
extern "C" volatile u32 __attribute__((weak)) op1f_ext_share_at[EXT_TRACKS] asm("op1f_ext_share_at");
static inline int tracks_here() { return &op1f_ext_share_blocks && &op1f_ext_share_at && &op1f_ext_share ? TRACKS : STOCK_TRACKS; }
// A place is track x SLOTS + slot (A 0 to D 3).
static inline int track_of(int p) { return p >> SLOT_SHIFT; }
static inline int slot_in(int p) { return p & (SLOTS - 1); }
static inline int letter(int p) { return 'A' + slot_in(p); }
static inline int place_here(int p) { return track_of(p) < tracks_here(); }

extern "C" const Op1fCard op1f_card_insert OP1F_NAMED("op1f_card_insert");
extern "C" void op1f_insert_block() OP1F_NAMED("op1f_insert_block");
extern "C" void insert_frame(const Op1fFrame* now) OP1F_NAMED("insert_frame");
extern "C" int insert_input(const Op1fInput* e) OP1F_NAMED("insert_input");
extern "C" void insert_changed(unsigned where, unsigned which, unsigned how) OP1F_NAMED("insert_changed");

// A slot as the owner set it (a place: track x SLOTS + slot, A 0 to D 3), and a track's chain: written by the frame
// function, read by the audio thread, single words. words: a unit's effect's eight values, as its page sets them. solo:
// the slot + 1 heard alone on the track (the others pass the sound), 0 none; not kept with the tape.
struct Want { volatile int type, a, b, amount, bypass; volatile u32 words[WORDS]; };
struct Chain { volatile int amount, on, solo; };
static Want want[PLACES];
static Chain chain[TRACKS];

// Whether the slot at p is heard when its chain plays: not bypassed, and no other slot of its track alone.
static inline int heard(int p) {
    int solo = chain[track_of(p)].solo;
    return !want[p].bypass && (!solo || solo == slot_in(p) + 1);
}

static inline int held_to(int v, int most_) { return v < 0 ? 0 : v > most_ ? most_ : v; }
static inline int effect_of(int type) { return type < 0 || type >= (int)EFFECT_COUNT ? 0 : type; }

// ---------------------------------------------------------------- the packs' effects
//
// A slot's type PACK0 + id is the base's effect `id` (an entry of op1f_rack_list): made ready at insert's place (the
// slot's place, 0 to rack_places() - 1) by the frame function each frame, run on the audio thread by op1f_rack_run on
// the slot's buffers with its values in its own numbers. A place where it cannot run (memory being made ready, refused,
// switched off for its cost) passes the sound as it came. Its values are kept as words (value - low) << 16 in words 0
// to 3, and word 4 holds a 16-bit sum of its name: a tape finds its effect by number while the name still matches, else
// by name (ids move when packs come and go), else the slot is off. Layers (OP1F_EFFECT_LAYER) are not offered.
enum { PACK0 = 1000, PACK_IDS = 256, PACK_VALUES = OP1F_EFFECT_VALUES_MOST, NAME_WORD = 4 };
static inline int is_pack(int type) { return type >= PACK0 && type < PACK0 + PACK_IDS; }
static inline int slot_type(int type) { return is_pack(type) ? type : effect_of(type); }
extern "C" const Op1fCard op1f_card_insert OP1F_NAMED("op1f_card_insert");

// Other packs' effects: INSERT_PACKS 1 (from version 14; off in the release, version 11, which needs level 7 only and
// lists the unit's own effects and insert's). With it the card's level is 8 in recipe.json.
#ifndef INSERT_PACKS
#define INSERT_PACKS 1
#endif
static const Op1fRackEntry* rack_list(unsigned* count) {
#if INSERT_PACKS
    return op1f_rack_list(&op1f_card_insert, count);
#else
    *count = 0;
    return 0;
#endif
}

// The base's entries by id, made once a frame (make_list, which walks the list anyway): the list's rows asked for an
// entry many times a row (its name, whether it is offered, what each other place costs), each a walk of the base's
// list from its start: about 70,000 cycles of a frame with the list open (the frame timer, emulator 2026-12-14).
// Display thread only, as every caller.
static const Op1fRackEntry* rack_by_id[PACK_IDS];
static int rack_by_id_ok;
static const Op1fRackEntry* rack_entry(unsigned id) {
    if (rack_by_id_ok) return id < (unsigned)PACK_IDS ? rack_by_id[id] : 0;
    unsigned count = 0;
    const Op1fRackEntry* e = rack_list(&count);
    for (unsigned i = 0; e && i < count; ++i, e = (const Op1fRackEntry*)((const char*)e + e->bytes))
        if (e->id == id) return e;
    return 0;
}

static u32 name_sum(const char* s) {                    // FNV-1a folded to 16 bits
    u32 h = 2166136261u;
    for (int i = 0; i < 16 && s[i]; ++i) { h ^= (unsigned char)s[i]; h *= 16777619u; }
    return (h ^ (h >> 16)) & 0xffffu;
}

// Whether an effect declares wagons (base 44): only those have a page a host can show (op1f_rack_page_show).
static int has_wagons(const Op1fEffect* fx) {
    return fx && fx->head.bytes >= (unsigned)OP1F_EFFECT_HOSTED_BYTES && *(const unsigned*)((const char*)fx + OP1F_EFFECT_HOSTED_AT) == (unsigned)OP1F_HOSTED_WAGONS;
}

static int pack_usable(const Op1fRackEntry* e) {
    return e && e->effect && !(e->effect->head.flags & OP1F_EFFECT_LAYER) && e->effect->count >= 1 && e->effect->count <= (unsigned)PACK_VALUES;
}

// The base gives a host OP1F_RACK_PLACES places (8; 32 from base 81, rack_places), and insert has a slot for each of 32 places. A slot holding a
// pack's effect takes a free rack place (pack_slot: the rack place + 1, 0 none) and keeps it while it holds one; with
// none free it passes the sound (NO PLACE). Written by the frame function, read once a block by the audio thread.
static volatile int pack_slot[PLACES];
// The audio thread: the place's pack effect was switched off by the base for its cost (op1f_rack_run answered
// OP1F_NOT_HERE while ready: base 76's guard; it names it on the settings' PERFS page). The slot shows SWITCHED OFF and
// passes the sound; the base decides when it runs again. Cleared when the place gives its rack place back.
static volatile unsigned char pack_off[PLACES];

// An instance's own kept text (base 44: an effect that declares wagons keeps settings beyond its four values in a JSON
// object of at most OP1F_HOSTED_KEPT_MOST bytes, op1f_value_set with OP1F_KEEP_HOSTED). Insert asks for it once a frame
// (op1f_rack_kept), keeps it with the tape under KEPT_TEXTS ({"q<place>": the object, ...}) and hands it back
// (op1f_rack_place, before op1f_rack_ready) whenever the instance at a rack place changes: a pick, a load, a swap, a
// rack place taken again. A new pick starts with none. Weak: a base before 44 offers neither, and nothing is kept.
extern "C" int op1f_rack_place(const Op1fCard* card, unsigned which, unsigned place, const char* kept) __attribute__((weak));
extern "C" int op1f_rack_kept(const Op1fCard* card, unsigned which, char* out, unsigned room) __attribute__((weak));
extern "C" const unsigned op1f_hosted_1 __attribute__((weak));
static const char KEPT_TEXTS[] = "insert_kept";
static char kept_text[PLACES][OP1F_HOSTED_KEPT_MOST + 1];
enum { KEPT_SAY_MS = 2000 };
static unsigned char kept_said_wait[PLACES];         // the frame function: a kept text changed since its last line
static u32 kept_said_ms[PLACES];
static int placed_key[PLACES];                          // (type << 5 | rack place) + 1 handed with op1f_rack_place last, 0 none

// Base 81: a host may run effects at op1f_rack_places places of its own (32) instead of OP1F_RACK_PLACES (8): places 0
// to 7 every pack's, 8 on for the first four packs that ask past 7, until the unit starts again. A fifth pack's ask past
// 7 answers OP1F_TOO_LARGE: insert then keeps to 8 (rack_cap) and the slots past it show NO PLACE. Weak: an older base
// has no such name, and 8 it is. Insert never needs more than its 32 slots.
extern "C" const unsigned __attribute__((weak)) op1f_rack_places asm("op1f_rack_places");   // named so on any header (0.52's has none)
static int rack_cap = -1;                               // the places insert uses: -1 not yet asked
static int rack_places() {
    if (rack_cap < 0) {
        unsigned n = &op1f_rack_places ? op1f_rack_places : (unsigned)OP1F_RACK_PLACES;
        if (n < (unsigned)OP1F_RACK_PLACES) n = OP1F_RACK_PLACES;
        if (n > (unsigned)PLACES) n = PLACES;
        rack_cap = (int)n;
    }
    return rack_cap;
}
static u32 rack_used() {
    u32 used = 0;
    for (int p = 0; p < PLACES; ++p) if (pack_slot[p]) used |= 1u << (pack_slot[p] - 1);
    return used;
}
static u32 rack_all() { int n = rack_places(); return n >= 32 ? 0xffffffffu : (1u << n) - 1u; }

// Whether place p could hold a pack's effect now.
static int pack_room(int p) { return pack_slot[p] || (rack_used() & rack_all()) != rack_all(); }

static int list_types[LIST_COUNT + OP1F_EFFECTS_MOST];   // the list the owner picks from (make_list)
static int list_count;

static const char* name_of(int type) {                  // a pack's name in capitals, as the unit's are shown (four at a time)
    if (is_pack(type)) {
        const Op1fRackEntry* e = rack_entry((unsigned)(type - PACK0));
        if (!e || !e->effect) return "GONE";
        static char upper[4][16];
        static int next;
        char* u = upper[next];
        next = (next + 1) & 3;
        int i = 0;
        for (; i < 15 && e->effect->head.name[i]; ++i) { char ch = e->effect->head.name[i]; u[i] = ch >= 'a' && ch <= 'z' ? (char)(ch - 32) : ch; }
        u[i] = 0;
        return u;
    }
    return EFFECTS[effect_of(type)].name;
}

// ---------------------------------------------------------------- the unit's own effects
//
// As fx train builds its wagons (Faust's `fx train`, build_r6c_chain.cpp, MIT): the type's constructor into memory of
// our own, its init (vtable + 0xc)(this, 0), and on the audio thread its process (vtable + 8)(this, left, right, words),
// the eight words each a value shifted left by sixteen. State the types keep outside their object is pointed at the
// place's own region around our call and put back after, so the unit's own instances never see ours: delay's and cwo's
// pointer-table entry 0, nitro's three static words, spring's and mother's region words (fx train's, below), and the
// effects' meter table (every type keeps its levels there for its page).
typedef unsigned char u8;
typedef void (*StockCtorFn)(void* storage);
typedef void (*StockInitFn)(void* self, int index);
typedef void (*StockProcessFn)(void* self, i32* left, i32* right, void* words);
typedef void (*StockArrayCtorFn)(void* storage, int count, int size, void* ctor, void* dtor);
typedef void* (*StockMallocFn)(int heap, u32 bytes);
typedef void (*StockRegionCtorFn)(void* region);
static const u32 STOCK_CTOR[11] = { 0x8d5061fcu, 0x8d508984u, 0x8d50f8f0u, 0x8d511ac8u, 0x8d517c84u, 0x11a071bau, 0x8d50822cu, 0x8d50256cu, 0, 0, 0x8d510616u };   // fx train's
static const unsigned short STOCK_DEFAULT[11][WORDS] = {
    { 8000, 8000, 8000, 8000, 0, 0, 0, 0 }, { 8000, 8000, 18000, 18000, 8000, 8000, 8000, 8000 }, { 6000, 15000, 20000, 28000, 8000, 8000, 8000, 8000 },
    { 8000, 8000, 8000, 16000, 8000, 8000, 8000, 8000 }, { 8000, 15000, 2000, 20000, 8000, 8000, 8000, 8000 }, { 17000, 0, 17000, 17000, 0, 0, 0, 0 },
    { 500, 0, 10500, 16000, 0, 0, 0, 0 }, { 5000, 8192, 16384, 32767, 0, 0, 0, 0 }, { 16384, 16384, 16384, 11253, 0, 0, 0, 0 },
    { 18203, 13235, 8091, 32767, 0, 0, 0, 0 }, { 7802, 20560, 9322, 21695, 0, 0, 0, 0 } };
enum { STOCK_TERMINAL = 9, STOCK_SPRING = 4, STOCK_MOTHER = 5, STOCK_FAZER = 10, STOCK_OBJ_WORDS = 128, STOCK_REGION = 512 * 1024, REGIONS = 8,
       KIND_NONE = 0, KIND_DELAY = 1, KIND_CWO = 2, KIND_NITRO = 3, KIND_SPRING = 4, KIND_MOTHER = 5, SPRING_BYTES = 58272, METER_WORDS = 32 };
#define STOCK_DELAY_TABLE ((volatile u32*)0x84ad0700u)
#define STOCK_CWO_TABLE ((volatile u32*)0x84ad06f8u)
#define STOCK_NITRO_STATIC ((volatile u32*)0x080266e8u)
#define STOCK_MALLOC ((StockMallocFn)0x8fcc5a68u)
#define METER_TABLE ((volatile u32*)0x119047d4u)            // 16 entries of 8 bytes: the levels effects keep for their pages
#define MOTHER_REGION_CTOR ((StockRegionCtorFn)0x8d507338u)   // a mother region as the boot makes stock's (fx train's)
#define FAZER_SHOWN (*(volatile u8*)0x8401f0f4u)               // not 0 while the unit shows fazer (unlocked; fx train reads it)

// Spring and mother compute their state's address from an immediate in their process (spring 0x84ab3fb0 + 58,272 x
// index, mother 0x8402960c + 0x42318 x index). fx train replaces the three loads with stubs that read its words
// op1f_spring_base / op1f_mother_base (build_h_regions.s). Insert asks for the two names weakly; until fx train exports
// them it finds them through fx train's patch: at 0x8d517dfe its absolute call (0xde00, target high, target low) goes
// to its stub op1f_spring_base_p4 (P4.H = hi; P4.L = lo; P4 = [P4]; RTS), and two stubs on (+0x1c) is op1f_mother_base_p4
// in the same shape. Any word that does not match: nothing found, and spring and mother are not offered. Read only.
extern "C" volatile u32 __attribute__((weak)) op1f_spring_base asm("op1f_spring_base");
extern "C" volatile u32 __attribute__((weak)) op1f_mother_base asm("op1f_mother_base");
static volatile u32* spring_word;
static volatile u32* mother_word;
static volatile u32* stub_word(u32 stub) {
    const volatile unsigned short* h = (const volatile unsigned short*)stub;
    if (h[0] != 0xe14cu || h[2] != 0xe10cu || h[4] != 0x9164u || h[5] != 0x0010u) return 0;
    return (volatile u32*)(((u32)h[1] << 16) | h[3]);
}
static void find_region_words() {
    if (&op1f_spring_base && &op1f_mother_base) { spring_word = &op1f_spring_base; mother_word = &op1f_mother_base; return; }
    const volatile unsigned short* site = (const volatile unsigned short*)0x8d517dfeu;
    if (site[0] != 0xde00u) return;
    u32 stub = ((u32)site[1] << 16) | site[2];
    if (stub < 0x85000000u || stub >= 0x86000000u) return;         // in the packs' pool
    volatile u32* s = stub_word(stub);
    volatile u32* m = stub_word(stub + 0x1cu);
    if (!s || !m) return;
    spring_word = s;
    mother_word = m;
}

struct Stock {
    void* volatile obj;                                 // the audio thread reads it once a block; 0 while none is built
    volatile int kind;                                  // written before obj
    int type;                                           // the type built, -1 none, -2 waiting a frame for the audio thread to leave the old one
    u32 which;
    u32 buf[2][STOCK_OBJ_WORDS];
    u8* region;
    u32 nitro[3];
    u32 words[WORDS];                                   // the eight words its process reads
    u32 meter[METER_WORDS];                             // its own copy of the effects' meter table, swapped in around its process
    void* pending;                                      // built, not yet published: its first blocks run on silence first (warm)
    int warm_left;
};
// Grid, spring and mother do about twice their work in their first 16 blocks of process after they are built (grid and
// mother 16 blocks, spring fewer; measured 2026-12-04 with the emulator's unit timing: grid and mother about 75,000
// cycles a block, then 36,000 and 34,000), and only then: a replay after a stop does not. Several such instances built
// together and first heard together made the unit's audio block late as play started. So they run their first
// WARM_BLOCKS blocks on silence on the display thread, one a frame with interrupts masked (their fixed state is shared
// with the sound's own instances), while the tape stands; while it plays they are published at once (one at a time is
// within budget). The others showed no such start.
enum { WARM_BLOCKS = 18 };
static inline int needs_warm(int type) { return type == 1 || type == 4 || type == 5; }
static volatile int print_busy;                          // the print (print_engine.h) holds the tape's chains: the audio thread's hook does nothing
static volatile u32 blocks;                             // tape blocks since the start (the audio thread counts them)
static void stock_warm(Stock* k);
static Stock stock[PLACES];
static volatile u32 stock_calls, stock_builds;
static int stock_regions;
// Delay, cwo, spring and mother keep state in a region of 512 KiB (4 MB for all eight, heap 0, made once). A place takes
// one when such an instance is built and gives it back when the place holds no instance any more (its old one left by
// the audio thread a frame before). The budget lets about five of them play at once; past eight such effects kept in the
// places (32), the ninth is not built and passes the sound.
static u8* region_pool[REGIONS];
static int region_place[REGIONS];                       // the place holding each region, -1 none
static int region_take(int p) {
    for (int r = 0; r < REGIONS; ++r) if (region_place[r] == p) return 1;
    for (int r = 0; r < REGIONS; ++r) if (region_place[r] < 0 && region_pool[r]) { region_place[r] = p; stock[p].region = region_pool[r]; return 1; }
    return 0;
}
static void region_give(int p) {
    for (int r = 0; r < REGIONS; ++r) if (region_place[r] == p) region_place[r] = -1;
    stock[p].region = 0;
}

// The unit's effect a type stands for, if it can be built here now; else -1.
static int stock_of(int type) {
    int st = EFFECTS[effect_of(type)].stock;
    if (st < 0 || (st != STOCK_TERMINAL && !STOCK_CTOR[st])) return -1;
    if (st == STOCK_SPRING && !spring_word) return -1;          // no fx train: no region word to point
    if (st == STOCK_MOTHER && !mother_word) return -1;
    if (st == STOCK_FAZER && !FAZER_SHOWN) return -1;
    return st;
}

// Whether the owner may pick a type here now.
static int offered(int type) { if (is_pack(type)) return pack_usable(rack_entry((unsigned)(type - PACK0))); return EFFECTS[effect_of(type)].stock < 0 || stock_of(type) >= 0; }

// ---------------------------------------------------------------- the budget
//
// Insert keeps the cycles of all its slots under BUDGET a block (25 % of a block of 581,000 cycles). A slot costs what
// its effect was measured to take at most (the unit's own, 2026-12-04, emulator and unit), what a pack's effect
// declares, and SLOT_COST for insert's copy and mix around it. Only a slot that plays counts: its chain on, the slot not
// bypassed, both amounts above zero (the audio thread runs nothing else). Slots that played last frame keep their room
// first; a slot that starts to play (a bypass taken off, a chain switched on) gets what room is left, else it is OVER
// BUDGET and passes the sound until room is made. A pick that would go over is refused (greyed in the list); a tape
// whose chains cost more is taken in place order (track 1 A, 1 B, 2 A...) until the budget, and the slots past it pass
// the sound (OVER BUDGET) and stay kept as they are. On the unit, insert at about 31 % in steady play made no
// late block; at about 40 % with picks and tape loads, it did. With 8 tracks, one budget for all eight tracks. Places of
// tracks 5 to 8 without 8 tracks cost nothing (they are kept, not played).
// From base 77 the limit is the unit's own room, not BUDGET: op1f_sound_free() is what the settings' PERFS page shows
// as FREE, per mille of a block under the base's guard line, measured every four seconds with what runs now. Insert's
// limit is what its slots took when the unit last measured plus that free room: a pick is refused only when the unit
// cannot take it, and the base's guard switches off what grows past the block. What its slots took is what insert
// spent of late (recent_most), never more than they declare: with the tape stopped they run nothing and the free room
// already holds theirs, so it is not counted twice (the emulator, 2026-12-14). The base measures every four seconds,
// so a reading is taken only while insert's slots work on the sound (the tape plays) and both their cost and that have
// stayed the same for SETTLE_MS, two of the base's measures: else a pick made since, or the moment the tape started,
// would be counted wrong (on the unit, 2026-12-14: a reading as the tape started counted the stopped tape's free room
// and insert's new work both, the limit went to 400K, a late block came and slots were shed 3 s later). While the tape
// is stopped a pick keeps to the stopped room less what play adds (see limit_frame).
// Before the first reading, and on an older base (the weak mark 0), the limit is BUDGET; it is never more than
// LIMIT_MOST.
enum { BUDGET = 145000, SLOT_COST = 5000, LIMIT_MOST = 400000, SETTLE_MS = 8500 };
extern "C" const unsigned __attribute__((weak)) op1f_sound_free_1 asm("op1f_sound_free_1");
extern "C" unsigned op1f_sound_free() asm("op1f_sound_free") __attribute__((weak));
static int limit = BUDGET;                              // the frame function: a new pick may bring insert's slots to this
static int limit_shed = 1 << 30;                        // and the slots that play are let go (OVER BUDGET) past this
static int limit_sum = -1, limit_free = -1;             // insert's cost and the unit's free room at the last reading
static u32 limit_settled_ms;                            // when insert's cost last changed
static int limit_logged;
static const int STOCK_COST[11] = { 22000, 53000, 83000, 47000, 40000, 40000, 41000, 45000, 0, 36000, 18000 };
static volatile int over[PLACES];                       // the frame function: the place is past the budget and passes the sound

static volatile u32 recent_most;                        // insert's cycles a block, the most of late, decaying (for a pick's room)
static u8 counted[PLACES];                              // the place played within the budget last frame: it keeps its room first

// The place plays: its track is here, its chain on, the slot not bypassed, both amounts above zero, an effect in it.
static int in_use(int p) {
    const Chain* c = &chain[track_of(p)];
    return place_here(p) && want[p].type && c->on && c->amount > 0 && heard(p) && want[p].amount > 0;
}

static int cost_of(int type) {
    if (!type) return 0;
    if (is_pack(type)) {
        const Op1fRackEntry* e = rack_entry((unsigned)(type - PACK0));
        return (pack_usable(e) ? (int)e->effect->cycles : 0) + SLOT_COST;
    }
    int t = effect_of(type);
    int st = EFFECTS[t].stock;
    if (st >= 0) return STOCK_COST[st] + SLOT_COST;
    return (t == 1 ? 8000 : 3000) + SLOT_COST;          // insert's own: low-pass, level
}

// What the places cost now, the place `except` left out, and those past the budget too.
// While the page is painted nothing changes, so the cost of each place is added up once (cost_hold) and every row of
// the list asks that, not all 32 places again.
static int cost_held, cost_held_all, cost_held_each[PLACES];
static void cost_hold(int on) {
    cost_held = 0;
    if (!on) return;
    int sum = 0;
    for (int p = 0; p < PLACES; ++p) { int c = !over[p] && in_use(p) ? cost_of(want[p].type) : 0; cost_held_each[p] = c; sum += c; }
    cost_held_all = sum;
    cost_held = 1;
}
static int cost_now(int except) {
    if (cost_held) return cost_held_all - (except >= 0 && except < PLACES ? cost_held_each[except] : 0);
    int sum = 0;
    for (int p = 0; p < PLACES; ++p) if (p != except && !over[p] && in_use(p)) sum += cost_of(want[p].type);
    return sum;
}
// A pick fits when the other places' cost, as declared or as insert has run of late (whichever is more), and the new
// effect's stay within the budget: a running chain that costs more than it declares leaves less room.
static int fits(int p, int type) {
    const Chain* c = &chain[track_of(p)];
    if (!c->on || c->amount <= 0 || !heard(p) || want[p].amount <= 0) return 1;   // it does not play yet: it counts when it does
    int others = cost_now(p);
    int seen = (int)recent_most - (!over[p] && in_use(p) ? cost_of(want[p].type) : 0);
    if (seen > others) others = seen;
    return others + cost_of(type) <= limit;
}

// Once a frame: which places are past the budget, in place order.
static int cost_seen = -1;                              // insert's cost a block at the last frame (budget_frame)
static volatile u32 work_blocks;                       // the audio thread: blocks insert's slots worked on
// With the tape stopped the base measures too, but its free room then holds what play will add (the tape's own play,
// and what wakes with it), so a pick while stopped keeps back RESERVE for it: the stopped room less the reserve. The
// reserve is learned at each reading made playing (the stopped room before less what insert and the base then found),
// RESERVE_FIRST until one is made: on the unit, the stopped room was 314K-387K and the limits made playing 233K-304K,
// and the reserve learned there 51K-78K (2026-12-14; the owner chose 80K to start). Until the base has measured stopped, picks keep to BUDGET (at a boot, a few seconds). Owner's report
// (2026-12-14): with the stopped tape held to BUDGET, no pick was possible at a boot whose chains declared more.
enum { RESERVE_FIRST = 80000, RESERVE_LEAST = 20000, RESERVE_MOST = 300000 };
static int stop_free = -1, reserve = RESERVE_FIRST, reserve_learned, limit_known;
static void limit_frame(u32 ms) {
    int sum = cost_seen;
    if (!&op1f_sound_free_1 || !op1f_sound_free) { limit = limit_shed = BUDGET; limit_known = 1; return; }   // an older base: insert's own rule
    if (sum < 0) { limit = BUDGET; limit_shed = 1 << 30; return; }
    static u32 print_end_ms;                            // a print's own work is load the base measures: the limit stays during it
    static int printed;                                 // and for two measures after (emulator, 2026-12-16: a stopped reading of 126K mid-print)
    if (print_busy) { printed = 1; print_end_ms = ms; return; }
    int after_print = printed && (u32)(ms - print_end_ms) < 9000u;
    static int had = -1, ran_was = -1;
    static u32 blocks_had;
    u32 b = work_blocks;
    int running = b != blocks_had;                      // a block is 1.45 ms, a frame longer: playing, each frame has some
    blocks_had = b;

    if (sum != had || running != ran_was) { had = sum; ran_was = running; limit_settled_ms = ms; }
    // A reading only when the base has measured anew (its figure moved, every four seconds), with what insert ran at its
    // most since the last one: recent_most rises and falls with each block, and read each frame it moved the limit by
    // 10K about every second (the unit, 2026-12-14). Insert's most and the base's measure then cover the same seconds.
    static unsigned free_had = ~0u, stop_had = ~0u;
    static u32 ran_peak;
    u32 rm = recent_most;
    if (!running) ran_peak = 0;
    else if (rm > ran_peak) ran_peak = rm;
    unsigned f = op1f_sound_free();
    int free_ = (int)(f * 580u + (f >> 1));             // per mille of 580,498 cycles, with no division
    if (running && (u32)(ms - limit_settled_ms) >= (u32)SETTLE_MS && (f != free_had || limit_sum < 0)) {
        int ran = (int)ran_peak;
        limit_sum = ran < sum ? ran : sum; limit_free = free_;
        free_had = f;
        ran_peak = rm;                                  // the next period starts from what runs now
        if (stop_free >= 0) {                           // what play added, as this unit has it
            int r = stop_free - (limit_sum + limit_free);
            if (r < RESERVE_LEAST) r = RESERVE_LEAST;   // never nothing: a stopped figure read in a busy moment learned 0 (the unit, 2026-12-16)
            if (r > RESERVE_MOST) r = RESERVE_MOST;
            if (!reserve_learned || r - reserve > 10000 || reserve - r > 10000)
                op1f_log(3, LOG_FILE, 44, "insert budget: play takes %d cycles a block of the stopped room (%d stopped, insert %d and %d free playing)", r, stop_free, limit_sum, limit_free);
            reserve = r; reserve_learned = 1;
        }
    }
    // The stopped room, taken only before anything of insert has played since the boot. After play the base's stopped
    // figure stays low (emulator, 2026-12-14: 11 s after a stop it read 204K, against 431K before play: its parts keep
    // their heaviest moment longer than a measure). After play the stopped limit is that room less the reserve learned
    // playing, which is the last reading made playing. Before the base's first measure it answers 900.
    static int ever_ran;
    if (running) ever_ran = 1;
    if (!running && !ever_ran && !after_print && f < 900u && (f != stop_had || stop_free < 0)) {
        stop_free = free_; stop_had = f;
    }
    int l;
    if (running && limit_sum >= 0) {                    // playing, measured: the reading holds, and lets slots go past it
        l = limit_sum + limit_free;
        if (l > LIMIT_MOST) l = LIMIT_MOST;
        if (l < sum && limit_sum >= sum) l = sum;      // what plays and was measured playing keeps playing
        limit = limit_shed = l;
        limit_known = 1;
    } else {                                            // stopped, or playing not yet measured: nothing is let go
        limit_shed = 1 << 30;
        if (stop_free >= 0) { l = stop_free - reserve; if (l < BUDGET) l = BUDGET; if (l > LIMIT_MOST) l = LIMIT_MOST; limit_known = 1; }
        else if (limit_sum >= 0) { l = limit_sum + limit_free; if (l > LIMIT_MOST) l = LIMIT_MOST; limit_known = 1; }
        else { l = BUDGET; limit_known = 0; }
        limit = l;
    }
    int d = limit - limit_logged;
    if (d > 10000 || d < -10000) {
        limit_logged = limit;
        op1f_log(3, LOG_FILE, 42, "insert budget: the limit now %d cycles a block, %s (insert ran %d of its %d, the unit's free room %d; stopped %d, play's reserve %d)",
                 limit, running && limit_sum >= 0 ? "playing" : "stopped", limit_sum, sum, limit_free, stop_free, reserve);
    }
}

static void budget_frame() {
    int sum = 0, verdict[PLACES];
    for (int pass = 0; pass < 2; ++pass)                // first the places that played last frame, then those that start
        for (int p = 0; p < PLACES; ++p) {
            int use = in_use(p);
            if (pass == 0) verdict[p] = 0;
            if (!use || (pass == 0) != (counted[p] != 0)) continue;
            int cost = cost_of(want[p].type);
            if (sum + cost > limit_shed) verdict[p] = 1;
            else sum += cost;
        }
    sum = 0;
    for (int p = 0; p < PLACES; ++p) {
        int cost = in_use(p) ? cost_of(want[p].type) : 0;
        int was = over[p], now = verdict[p];
        counted[p] = (u8)(cost && !now);
        if (cost && !now) sum += cost;
        if (now != was) {
            over[p] = now;
            op1f_log(3, LOG_FILE, 26, "insert budget: track %d slot %c %s (%d cycles; %d of %d before it)", track_of(p) + 1, letter(p),
                     now ? "past the budget: passes the sound" : "within the budget again", cost, sum - (now ? 0 : cost), limit_shed);
        }
    }    cost_seen = sum;
}

// Once a frame, after the budget: each place holding a pack's effect keeps its rack place or takes a free one.
static void pack_off_say() {                            // the frame function: a line when the base switches a slot's effect off or on
    static u8 said[PLACES];
    for (int p = 0; p < PLACES; ++p) {
        u8 now = pack_off[p];
        if (now == said[p]) continue;
        said[p] = now;
        op1f_log(3, LOG_FILE, 46, "insert packs: track %d slot %c %s by the base (its cost, see PERFS)", track_of(p) + 1, letter(p), now ? "switched off" : "running again");
    }
}
static void pack_places_frame() {
    pack_off_say();
    for (int p = 0; p < PLACES; ++p)
        if (pack_slot[p] && (!is_pack(want[p].type) || over[p] || !place_here(p) || pack_slot[p] > rack_places())) {
            pack_slot[p] = 0;
            placed_key[p] = 0;
            pack_off[p] = 0;
            op1f_log(3, LOG_FILE, 28, "insert packs: track %d slot %c gives its rack place back", track_of(p) + 1, letter(p));
        }
    u32 used = rack_used();
    int n = rack_places();
    for (int p = 0; p < PLACES; ++p) {
        if (pack_slot[p] || !is_pack(want[p].type) || over[p] || !place_here(p)) continue;
        for (int w = 0; w < n; ++w)
            if (!(used & (1u << w))) {
                used |= 1u << w;
                pack_slot[p] = w + 1;
                op1f_log(3, LOG_FILE, 29, "insert packs: track %d slot %c takes rack place %d", track_of(p) + 1, letter(p), w);
                break;
            }
    }
}

static void stock_construct(void* storage, int type) {
    if (type == STOCK_TERMINAL) {                       // the factory's own sequence (fx train's construct)
        u8* b = (u8*)storage;
        *(u32*)b = 0x840ae684u;
        StockArrayCtorFn arr = (StockArrayCtorFn)0x8fcc76bcu;
        arr(b + 0x0c, 4, 8, (void*)0x8f011052u, 0);
        arr(b + 0x2c, 4, 8, (void*)0x8f011052u, 0);
        arr(b + 0x4c, 2, 8, (void*)0x8f011052u, 0);
        arr(b + 0x64, 2, 16, (void*)0x8f011038u, 0);
        arr(b + 0x84, 2, 16, (void*)0x8f011038u, 0);
        return;
    }
    ((StockCtorFn)STOCK_CTOR[type])(storage);
}

// The display thread: the instance each place wants. Another type is built at the frame after the old one was
// unpublished (a frame is 17 ms, a block 1.45 ms), into the other buffer, with the place's own words.
static void stock_frame() {
    if (!stock_regions) {
        stock_regions = -1;
        u8* pool = (u8*)STOCK_MALLOC(0, (u32)STOCK_REGION * REGIONS + 32);
        for (int r = 0; r < REGIONS; ++r) region_place[r] = -1;
        if (pool) {
            u32 base = ((u32)pool + 31u) & ~31u;
            for (int r = 0; r < REGIONS; ++r) region_pool[r] = (u8*)(base + (u32)STOCK_REGION * r);
            stock_regions = 1;
        }
        for (int p = 0; p < PLACES; ++p) stock[p].type = -1;
        find_region_words();
        op1f_log(3, LOG_FILE, 20, "insert stock: regions %s at %p; spring's region word %p, mother's %p (%s); fazer shown %d", stock_regions > 0 ? "made" : "REFUSED", pool,
                 spring_word, mother_word, &op1f_spring_base ? "fx train's names" : "found through fx train's patch", (int)FAZER_SHOWN);
    }
    static u32 blocks_seen;
    u32 b_now = blocks;
    int moving = b_now != blocks_seen;                  // the tape moved since the last frame
    blocks_seen = b_now;
    for (int p = 0; p < PLACES; ++p) {
        Stock* k = &stock[p];
        int wanted = over[p] || !place_here(p) ? -1 : stock_of(want[p].type);
        if (k->type == wanted && k->pending) {          // warm a block, or publish
            if (!moving && k->warm_left > 0) { stock_warm(k); --k->warm_left; }
            if (moving || k->warm_left <= 0) {
                void* b = k->pending;
                k->pending = 0;
                asm volatile("" ::: "memory");
                k->obj = b;
                op1f_log(3, LOG_FILE, 23, "insert stock: track %d slot %c type %d published (%d warm blocks left)", track_of(p) + 1, letter(p), wanted, k->warm_left);
            }
            continue;
        }
        if (k->type == wanted) continue;
        k->pending = 0;
        if (k->obj) { k->obj = 0; k->type = -2; continue; }
        if (wanted < 0) { k->type = -1; region_give(p); continue; }
        int kind = wanted == 0 ? KIND_DELAY : wanted == 7 ? KIND_CWO : wanted == 6 ? KIND_NITRO : wanted == STOCK_SPRING ? KIND_SPRING : wanted == STOCK_MOTHER ? KIND_MOTHER : KIND_NONE;
        int regional = kind == KIND_DELAY || kind == KIND_CWO || kind == KIND_SPRING || kind == KIND_MOTHER;
        if (!regional) region_give(p);
        else if (stock_regions <= 0 || !region_take(p)) {
            k->type = -1;
            static int said_none;
            if (!said_none) { said_none = 1; op1f_log(2, LOG_FILE, 22, "insert stock: no region free for track %d slot %c", track_of(p) + 1, letter(p)); }
            continue;
        }
        if (kind == KIND_DELAY || kind == KIND_CWO) { u32* r = (u32*)k->region; for (u32 i = 0; i < 262144u / 4; ++i) r[i] = 0; }
        if (kind == KIND_SPRING) { u32* r = (u32*)k->region; for (u32 i = 0; i < (u32)SPRING_BYTES / 4; ++i) r[i] = 0; }
        if (kind == KIND_MOTHER) MOTHER_REGION_CTOR(k->region);
        k->nitro[0] = k->nitro[1] = k->nitro[2] = 0;
        u32 which = k->which ^ 1u;
        u32* b = k->buf[which];
        for (int i = 0; i < STOCK_OBJ_WORDS; ++i) b[i] = 0;
        stock_construct(b, wanted);
        ((StockInitFn)(*(u32**)b)[3])(b, 0);
        for (int i = 0; i < WORDS; ++i) k->words[i] = want[p].words[i];
        for (int i = 0; i < METER_WORDS; ++i) k->meter[i] = 0;
        k->which = which;
        k->type = wanted;
        k->kind = kind;
        ++stock_builds;
        if (needs_warm(wanted)) { k->pending = b; k->warm_left = WARM_BLOCKS; }
        else { asm volatile("" ::: "memory"); k->obj = b; }
        op1f_log(3, LOG_FILE, 21, "insert stock: track %d slot %c built type %d (kind %d) at %p", track_of(p) + 1, letter(p), wanted, kind, b);
    }
}

// The instance's process on the two buffers in place, its fixed state pointed at its region.
static void stock_call(Stock* k, void* obj, i32* left, i32* right) {
    StockProcessFn process = (StockProcessFn)(*(u32**)obj)[2];
    u32 theirs[METER_WORDS];                            // the sound's meters out, the place's in, and back after
    for (int i = 0; i < METER_WORDS; ++i) { theirs[i] = METER_TABLE[i]; METER_TABLE[i] = k->meter[i]; }
    switch (k->kind) {
    case KIND_DELAY: { u32 saved = STOCK_DELAY_TABLE[0]; STOCK_DELAY_TABLE[0] = (u32)k->region; process(obj, left, right, k->words); STOCK_DELAY_TABLE[0] = saved; break; }
    case KIND_CWO: { u32 saved = STOCK_CWO_TABLE[0]; STOCK_CWO_TABLE[0] = (u32)k->region; process(obj, left, right, k->words); STOCK_CWO_TABLE[0] = saved; break; }
    case KIND_NITRO: {
        u32 saved[3];
        for (int i = 0; i < 3; ++i) { saved[i] = STOCK_NITRO_STATIC[i]; STOCK_NITRO_STATIC[i] = k->nitro[i]; }
        process(obj, left, right, k->words);
        for (int i = 0; i < 3; ++i) { k->nitro[i] = STOCK_NITRO_STATIC[i]; STOCK_NITRO_STATIC[i] = saved[i]; }
        break;
    }
    case KIND_SPRING: { u32 saved = *spring_word; *spring_word = (u32)k->region; process(obj, left, right, k->words); *spring_word = saved; break; }
    case KIND_MOTHER: { u32 saved = *mother_word; *mother_word = (u32)k->region; process(obj, left, right, k->words); *mother_word = saved; break; }
    default: process(obj, left, right, k->words); break;
    }
    for (int i = 0; i < METER_WORDS; ++i) { k->meter[i] = METER_TABLE[i]; METER_TABLE[i] = theirs[i]; }
}

// The audio thread: a published instance.
static void stock_run(int p, int type, i32* left, i32* right) {
    Stock* k = &stock[p];
    void* obj = k->obj;
    if (!obj || k->type != type) return;                // not built yet: the buffers stay as they came
    stock_call(k, obj, left, right);
    ++stock_calls;
}

// The display thread: one warm block of a pending instance, on silence, with interrupts masked.
static i32 warm_room[2][SAMPLES];
static void stock_warm(Stock* k) {
    for (int i = 0; i < SAMPLES; ++i) warm_room[0][i] = warm_room[1][i] = 0;
    u32 mask;
    asm volatile("cli %0;" : "=d"(mask) : : "memory");
    stock_call(k, k->pending, warm_room[0], warm_room[1]);
    asm volatile("sti %0;" : : "d"(mask) : "memory");
}

// ---------------------------------------------------------------- the audio thread

struct Slot { int type; i32 amount; i32 state[2][FX_STATE]; };      // what plays at a place: the effect, its amount (0 to FULL), its memory
static volatile int pack_ready[PLACES];                 // the frame function: the place's pack effect is ready (op1f_rack_ready answered 0)
static volatile int pack_values[PLACES][PACK_VALUES];   // the frame function: its values in its own numbers
static volatile u32 pack_runs, pack_refused;
static Slot slot[PLACES];
static i32 chain_now[TRACKS];                           // a chain's amount as it plays (0 to FULL)
static i32 room[TRACKS][SLOTS][2][SAMPLES];             // a track's slots' outputs, left and right
static volatile u32 most, total, timed, exact, trips, worst_gap, clear;
static volatile int tripped;                            // a slot is faded out by the valve (the frame function keeps it)
static volatile int shed[PLACES];                       // the valve faded this place out: the frame function sets and clears it
static volatile u32 shed_asked;                         // the audio thread: one more slot should go
static volatile i32 late_most;                          // the most net lateness since the last gap line
static volatile u32 gaps_over[5];                       // blocks whose gap passed 590K, 610K, 640K, 700K, 800K cycles, since the last line
static int shed_rest;
static u32 last_start;
static i32 late;

static inline u32 cycles() {
    u32 r;
    asm volatile("%0 = CYCLES;" : "=d"(r));
    return r;
}

// The amount a block later.
static inline i32 glide(i32 a, i32 target) {
    if (a < target) return a + SAMPLES > target ? target : a + SAMPLES;
    return a - SAMPLES < target ? target : a - SAMPLES;
}

// wet becomes dry + amount x (wet - dry), the amount moving a step a sample. Answers the OR of the magnitudes, to see a
// wet output near full scale.
static i32 blend(i32* wet, const i32* dry, i32 a, i32 target) {
    i32 all = 0;
    if (a == FULL && target == FULL) {
        for (int i = 0; i < SAMPLES; ++i) all |= wet[i] ^ (wet[i] >> 31);
        return all;
    }
    for (int i = 0; i < SAMPLES; ++i) {
        if (a < target) ++a;
        else if (a > target) --a;
        i32 w = a == FULL ? wet[i] : add_s(dry[i], mult_t(sub_s(wet[i], dry[i]), a << 21));
        wet[i] = w;
        all |= w ^ (w >> 31);
    }
    return all;
}

// The OR of the magnitudes of the sums.
static i32 sums_all() {
    const i32 *l = SUM_LEFT, *r = SUM_RIGHT;
    i32 all = 0;
    for (int i = 0; i < SAMPLES; ++i) all |= (l[i] ^ (l[i] >> 31)) | (r[i] ^ (r[i] >> 31));
    return all;
}

// (wet - dry) of one channel of one track into the sums.
static void add(i32* sum, const i32* dry, const i32* wet) {
    for (int i = 0; i < SAMPLES; ++i) sum[i] = add_s(sum[i], sub_s(wet[i], dry[i]));
}

// The sums made again: the saturated sum of the wet outputs, and what the sums held beside the dry ones. In the
// firmware's order: tracks 1 to 4 added one by one, saturating after each; then 8 tracks' own sum of 5 to 8 (from 0,
// track 5 first, saturating after each) added to that once.
static void mix(i32* sum, const i32* const* dry, const i32* const* wet, int here) {
    const i32 *d0 = dry[0], *d1 = dry[1], *d2 = dry[2], *d3 = dry[3];
    const i32 *w0 = wet[0], *w1 = wet[1], *w2 = wet[2], *w3 = wet[3];
    if (here <= STOCK_TRACKS) {
        for (int i = 0; i < SAMPLES; ++i) {
            i32 d = add_s(add_s(add_s(d0[i], d1[i]), d2[i]), d3[i]);
            i32 w = add_s(add_s(add_s(w0[i], w1[i]), w2[i]), w3[i]);
            sum[i] = add_s(w, sub_s(sum[i], d));
        }
        return;
    }
    const i32 *d4 = dry[4], *d5 = dry[5], *d6 = dry[6], *d7 = dry[7];
    const i32 *w4 = wet[4], *w5 = wet[5], *w6 = wet[6], *w7 = wet[7];
    for (int i = 0; i < SAMPLES; ++i) {
        i32 d = add_s(add_s(add_s(add_s(d0[i], d1[i]), d2[i]), d3[i]), add_s(add_s(add_s(d4[i], d5[i]), d6[i]), d7[i]));
        i32 w = add_s(add_s(add_s(add_s(w0[i], w1[i]), w2[i]), w3[i]), add_s(add_s(add_s(w4[i], w5[i]), w6[i]), w7[i]));
        sum[i] = add_s(w, sub_s(sum[i], d));
    }
}
static i32 silence[TRACK_WORDS];                        // the dry output of a track 5 to 8 that added nothing this block

static void forget(Slot* s) {
    for (int k = 0; k < FX_STATE; ++k) s->state[0][k] = s->state[1][k] = 0;
}

// The valve: how late the blocks come, net. A wide gap is a stopped tape: answers 1, and the effects forget the sound before.
static int watch(u32 now) {
    u32 gap = now - last_start;
    last_start = now;
    if (gap > (u32)GAP) { late = 0; return 1; }
    if (gap > worst_gap) worst_gap = gap;
    late += (i32)gap - (i32)BLOCK_CYCLES;
    if (late < 0) late = 0;
    if (gap > 590000u) { gaps_over[0] = gaps_over[0] + 1;
        if (gap > 610000u) { gaps_over[1] = gaps_over[1] + 1;
            if (gap > 640000u) { gaps_over[2] = gaps_over[2] + 1;
                if (gap > 700000u) { gaps_over[3] = gaps_over[3] + 1; if (gap > 800000u) gaps_over[4] = gaps_over[4] + 1; } } } }
    if (late > late_most) late_most = late;
    if (shed_rest) --shed_rest;                         // a slot is gliding off: let it go before asking again
    else if (late > (i32)LATE_SHED) {
        shed_asked = shed_asked + 1;
        late = 0; shed_rest = SHED_REST;
    }
    return 0;
}

extern "C" void op1f_insert_block() {
    ++blocks;
    if (print_busy) { u32 r = recent_most; recent_most = r - (r >> 10); return; }   // the print holds the chains: nothing runs here
    u32 start = cycles();
    int fresh = watch(start);
    int target[PLACES], chain_target[TRACKS], work = 0;
    int here = tracks_here();
    for (int t = 0; t < TRACKS; ++t) {
        if (t >= here) chain_now[t] = 0;                // no 8 tracks: tracks 5 to 8 are not played
        chain_target[t] = t < here && chain[t].on ? held_to(chain[t].amount, AMOUNT_MOST) << 4 : 0;
        int live = chain_target[t] || chain_now[t];
        for (int s = 0; s < SLOTS; ++s) {
            int p = t * SLOTS + s;
            Slot* sl = &slot[p];
            int type = over[p] || t >= here ? 0 : slot_type(want[p].type);
            if (sl->amount == 0 && sl->type != type) { sl->type = type; forget(sl); }     // swapped only while nothing is heard of it
            target[p] = live && sl->type == type && type != 0 && heard(p) && !shed[p] ? held_to(want[p].amount, AMOUNT_MOST) << 4 : 0;
            if (live && sl->type != 0 && (sl->amount || target[p])) work = 1;
            if (fresh) forget(sl);
        }
    }
    if (!work) {                                        // all silent: nothing is written; the chains' amounts settle
        for (int t = 0; t < TRACKS; ++t) chain_now[t] = chain_target[t];
        u32 r = recent_most;                            // and insert's most of late decays as it does after a block of work
        recent_most = r - (r >> 10);
        return;
    }
    const i32* out = STOCK_TRACK_OUTPUT(0);
    const i32 *dry[2][TRACKS], *wet[2][TRACKS];
    i32 loud = 0;
    u32 ext_block = here > STOCK_TRACKS ? op1f_ext_share_blocks : 0;
    for (int t = 0; t < here; ++t) {
        const i32* src = t < STOCK_TRACKS ? out + t * TRACK_WORDS
                       : op1f_ext_share_at[t - STOCK_TRACKS] == ext_block ? op1f_ext_share[t - STOCK_TRACKS] : silence;
        const i32* d[2] = { src, src + SAMPLES };
        i32* x[2] = { 0, 0 };                           // the chain's sound so far, once a slot played (else the dry output)
        int live = chain_target[t] || chain_now[t];
        for (int s = 0; s < SLOTS; ++s) {
            int p = t * SLOTS + s;
            Slot* sl = &slot[p];
            int pack = is_pack(sl->type);
            const Effect* fx = &EFFECTS[pack ? 0 : sl->type];
            int on = live && (pack || fx->run != 0 || fx->stock >= 0) && (sl->amount || target[p]);
            if (!on) { if (sl->type != 0) forget(sl); continue; }          // not run: it starts from silence when it is heard again
            i32* y[2] = { room[t][s][0], room[t][s][1] };
            const i32* in[2] = { x[0] ? x[0] : d[0], x[1] ? x[1] : d[1] };
            if (pack) {                                 // a pack's effect, through the base's rack, in place
                for (int i = 0; i < SAMPLES; ++i) { y[0][i] = in[0][i]; y[1][i] = in[1][i]; }
                int which = pack_slot[p] - 1;
                if (pack_ready[p] && which >= 0) {
                    int v[PACK_VALUES];
                    for (int i = 0; i < PACK_VALUES; ++i) v[i] = pack_values[p][i];
                    Op1fRackRun run = { (unsigned)sizeof(Op1fRackRun), (unsigned)(sl->type - PACK0), (unsigned)OP1F_RACK_VALUES, (unsigned)SAMPLES,
                                        y[0], y[1], v, 1u, fresh ? 1u : 0u };
#if INSERT_PACKS
                    int ra = op1f_rack_run(&op1f_card_insert, (unsigned)which, &run);
                    if (ra == 0) { ++pack_runs; if (pack_off[p]) pack_off[p] = 0; }
                    else { ++pack_refused; if (ra == OP1F_NOT_HERE && !pack_off[p]) pack_off[p] = 1; }
#else
                    (void)run;
#endif
                }
            } else if (fx->stock >= 0) {                // the unit's own effect works on both sides at once, in place
                for (int i = 0; i < SAMPLES; ++i) { y[0][i] = in[0][i]; y[1][i] = in[1][i]; }
                stock_run(p, fx->stock, y[0], y[1]);
            } else {
                int a = held_to(want[p].a, fx->most_a), b = held_to(want[p].b, fx->most_b);
                for (int side = 0; side < 2; ++side) fx->run(sl->state[side], in[side], y[side], a, b);
            }
            for (int side = 0; side < 2; ++side) { blend(y[side], in[side], sl->amount, target[p]); x[side] = y[side]; }
            sl->amount = glide(sl->amount, target[p]);
        }
        for (int side = 0; side < 2; ++side) {
            dry[side][t] = wet[side][t] = d[side];
            if (!x[side]) continue;                     // no slot played: the track is dry
            loud |= blend(x[side], d[side], chain_now[t], chain_target[t]);
            wet[side][t] = x[side];
        }
        chain_now[t] = glide(chain_now[t], chain_target[t]);
    }
    if ((loud | sums_all()) >= (i32)NEAR_CLIP) {
        ++exact;
        mix(SUM_LEFT, dry[0], wet[0], here);
        mix(SUM_RIGHT, dry[1], wet[1], here);
    } else {
        for (int t = 0; t < here; ++t) {
            if (wet[0][t] == dry[0][t]) continue;
            add(SUM_LEFT, dry[0][t], wet[0][t]);
            add(SUM_RIGHT, dry[1][t], wet[1][t]);
        }
    }
    asm volatile("CSYNC;");                             // open-field's emulator/docs/FREEZE-ADVISORY.md: free, and may help
    u32 spent = cycles() - start;
    if (clear) { clear = 0; most = 0; }
    if (spent > most) most = spent;
    u32 r = recent_most;
    recent_most = spent > r ? spent : r - (r >> 10);
    total += spent;
    ++timed;
    work_blocks = work_blocks + 1;
}

// ---------------------------------------------------------------- the unit's own page for a slot, in tape mode
//
// The tape's controller answers the screen the firmware shows through the word +0x24 of its table (0x8401023c:
// 0x8c0c1ac8, screen 27). While a slot's page is wanted, our function in that word answers the effect's screen
// (screen_of 0x8fc273f0) instead, and the firmware's request (0x8c0b2554, with interrupts masked) shows it. The page's
// update reads a sound slot's words, type and meters: five hooks (insert.s) point those reads at the place's own.
typedef u32 (*ScreenGetFn)(void* self);
typedef u32 (*ScreenOfFn)(u32 type);
typedef void (*RequestFn)();
typedef u32 (*KnobMoveFn)(u32 delta, u32 row, u32* word);   // 0x8d511d24: moves a word by the knob row of its effect
#define TAPE_VTABLE_SCREEN ((volatile u32*)(0x8401023cu + 0x24u))
#define STOCK_KNOB_MOVE ((KnobMoveFn)0x8d511d24u)
#define STOCK_KNOB_ROWS 0x840afe60u                      // 48 bytes a type, 6 a knob
static volatile u32 tape_screen_orig;                   // what stood in the word before ours
static volatile int fxpage_screen;                      // the screen to answer, 0: the tape's own
static int fxpage_place = -1;
extern "C" volatile u32 op1f_insert_fxread_synth OP1F_NAMED("op1f_insert_fxread_synth");
extern "C" volatile u32 op1f_insert_fxread_drum OP1F_NAMED("op1f_insert_fxread_drum");
extern "C" volatile u32 op1f_insert_fxtype_synth OP1F_NAMED("op1f_insert_fxtype_synth");
extern "C" volatile u32 op1f_insert_fxtype_drum OP1F_NAMED("op1f_insert_fxtype_drum");
extern "C" volatile u32 op1f_insert_fxmeter OP1F_NAMED("op1f_insert_fxmeter");
extern "C" volatile u32 op1f_insert_fxon OP1F_NAMED("op1f_insert_fxon");     // not 0: the sounds' "is the effect on" answer on, so a track's page never shows FX OFF (insert.s)
static volatile u32 fxpage_type;                        // the place's type, for the page's read of a slot's type

extern "C" u32 insert_tape_screen(void* self) OP1F_NAMED("insert_tape_screen");
extern "C" u32 insert_tape_screen(void* self) {
    int s = fxpage_screen;
    if (s) return (u32)s;
    return ((ScreenGetFn)tape_screen_orig)(self);
}

static void fxpage_request() {
    u32 mask;
    asm volatile("cli %0;" : "=d"(mask) : : "memory");
    ((RequestFn)0x8c0b2554u)();
    asm volatile("sti %0;" : : "d"(mask) : "memory");
}

static void fxpage_hook() {
    if (tape_screen_orig) return;
    u32 now = *TAPE_VTABLE_SCREEN;
    tape_screen_orig = now;
    *TAPE_VTABLE_SCREEN = (u32)&insert_tape_screen;
    op1f_log(3, LOG_FILE, 30, "insert fxpage: the tape's screen word held %08x, ours now", now);
}

// The unit's page of place p, if it holds a unit's effect whose instance is built: answers 1.
static int fxpage_open(int p) {
    if (p < 0 || p >= PLACES) return 0;
    int st = stock_of(want[p].type);
    if (st < 0 || stock[p].type != st) return 0;
    fxpage_hook();
    op1f_insert_fxread_synth = (u32)stock[p].words - 0x119036e0u;
    op1f_insert_fxread_drum = (u32)stock[p].words - 0x119039e0u;
    fxpage_type = (u32)st;
    op1f_insert_fxtype_synth = ((u32)&fxpage_type - 0x11904794u) >> 2;
    op1f_insert_fxtype_drum = ((u32)&fxpage_type - 0x119047b4u) >> 2;
    op1f_insert_fxmeter = (u32)stock[p].meter - 0x119047d4u;
    op1f_insert_fxon = 1;
    u32 scr = ((ScreenOfFn)0x8fc273f0u)((u32)st);
    fxpage_place = p;
    fxpage_screen = (int)scr;
    fxpage_request();
    op1f_log(3, LOG_FILE, 31, "insert fxpage: track %d slot %c type %d: screen %u asked", track_of(p) + 1, letter(p), st, scr);
    return 1;
}

static void fxpage_end() {
    op1f_insert_fxread_synth = 0;
    op1f_insert_fxread_drum = 0;
    op1f_insert_fxtype_synth = 0;
    op1f_insert_fxtype_drum = 0;
    op1f_insert_fxmeter = 0;
    op1f_insert_fxon = 0;
    fxpage_screen = 0;
    fxpage_place = -1;
    fxpage_request();
    op1f_log(3, LOG_FILE, 32, "insert fxpage: back to the tape's screen");
}

// ---------------------------------------------------------------- keys and knobs, on the key thread
//
// The key thread keeps the help key's taps and hands every knob event on insert's page to the frame function through a
// ring (it writes an entry, then the count); the frame function does the rest, in order. Turns over a unit's page go to
// that page's knobs.
struct KnobEvent { u32 what, key, shift; int turn; };
enum { EVENTS = 64 };
static KnobEvent ring[EVENTS];
static volatile u32 written;
static volatile int taps;                               // short presses of the help key over the tape or insert's page
static volatile int page_ends;                          // short presses of the help key over a unit's page
static volatile int fx_turn[2][KNOBS];                  // turns over a unit's page: [0] plain, [1] with shift; 1024 a step
static u32 tap_ms;
static int tap;                                         // the help key is down and may be a short press

// A knob's event: a turn names the knob (0 to 3); a key's down or up names the key, where 2 to 5 are the mode keys (synth,
// drum, tape, mixer), never a knob. Before version 14 a down of synth or drum was taken as a knob's: the mode keys did
// nothing over insert's pages.
static inline int knob_key(u32 what, u32 key) {
    if (what == (u32)OP1F_TURN) return key < (u32)KNOBS;
    return (key >= (u32)CLICK0 && key < (u32)(CLICK0 + KNOBS)) || (key >= (u32)PRESS0 && key < (u32)(PRESS0 + KNOBS));
}

extern "C" int insert_input(const Op1fInput* e) {
    if (e->bytes < 36u) return 0;
    if (e->what == (u32)OP1F_DOWN && e->key == (u32)KEY_HELP) {
        tap = e->mode == (u32)MODE_TAPE || e->mine;
        tap_ms = op1f_ms();
        if (e->mine) return 1;                          // over insert's page: insert's (the frame function answers the tap)
        return tap ? OP1F_SEEN : 0;                     // the firmware gets it too: its overlay while the key is held
    }
    if (e->what == (u32)OP1F_UP && e->key == (u32)KEY_HELP) {
        if (tap && op1f_ms() - tap_ms < (u32)TAP_MS) {
            if (fxpage_screen) page_ends = page_ends + 1;
            else taps = taps + 1;                       // the frame function answers it: the mode is the overlay's still
        }
        tap = 0;
        return 0;
    }
    if (e->what != (u32)OP1F_UP) tap = 0;               // another key or knob while help is held: not a short press
    if (fxpage_screen && e->what == (u32)OP1F_TURN && e->key < (u32)KNOBS) {
        int f = e->shift ? 1 : 0;
        fx_turn[f][e->key] = fx_turn[f][e->key] + e->turn;
        return 1;
    }
    if (!e->mine || !knob_key(e->what, e->key)) return 0;
    u32 n = written;
    KnobEvent* r = &ring[n % EVENTS];
    r->what = e->what; r->key = e->key; r->shift = e->shift; r->turn = e->turn;
    asm volatile("" ::: "memory");
    written = n + 1;
    return 1;
}

// ---------------------------------------------------------------- kept with the tape
//
// "insert_fx": [4, then each of the eight tracks' chain amount and on, then for each place holding an effect: the place
// (0 to 31), type, amount, bypass, and what its kind needs: insert's own a and b; a unit's effect its words 0 to 3 (the
// four its page sets; 4 to 7 are its first values); a pack's effect its words 0 to 3 and the sum of its name].
// Version 3 (two slots a track: the chains, then each of the 16 places' type, a, b, amount, bypass and eight words) and
// version 2 (the same for four tracks) are read into slots A and B, version 1 (one slot a track: type, a, b, amount)
// into slot A. Tracks 5 to 8 are kept with the tape whether 8 tracks runs or not.

static volatile u32 load_told;                          // 1 a tape to read, 2 a new one

extern "C" void insert_changed(unsigned where, unsigned which, unsigned how) {
    if (where != (unsigned)OP1F_KEEP_TAPE) return;
    if (how == (unsigned)OP1F_KEPT_LOADED || how == (unsigned)OP1F_KEPT_START) load_told = 1;
    if (how == (unsigned)OP1F_KEPT_MADE) load_told = 2;
}

static char text[OP1F_VALUE_MOST];
static int numbers[KEPT_WORDS];
static int have_tape, dirty;
static u32 dirty_ms;

// The whole numbers of "[1,2,...]", 0 to 65535: answers how many, or -1 for anything else.
static int read_numbers(const char* p, int* out, int room_) {
    int n = 0;
    if (*p++ != '[') return -1;
    for (;;) {
        while (*p == ' ') ++p;
        int v = 0, digits = 0;
        while (*p >= '0' && *p <= '9') { if (v > 6553) return -1; v = v * 10 + (*p++ - '0'); ++digits; }
        if (!digits || v > 65535 || n >= room_) return -1;
        out[n++] = v;
        while (*p == ' ') ++p;
        if (*p == ']') return n;
        if (*p++ != ',') return -1;
    }
}

static char* put_number(char* p, u32 v) {
    static const u32 TENS[5] = { 10000, 1000, 100, 10, 1 };
    int begun = 0;
    for (int k = 0; k < 5; ++k) {
        u32 d = 0;
        while (v >= TENS[k] && d < 9) { v -= TENS[k]; ++d; }
        if (d || begun || k == 4) { *p++ = (char)('0' + d); begun = 1; }
    }
    *p = 0;
    return p;
}

// A place set to an effect at its first values.
static void set_effect(int p, int type) {
    Want* w = &want[p];
    kept_text[p][0] = 0;                                // a new effect starts with no kept text of its own
    placed_key[p] = 0;                                  // and the base is handed that at its next ready
    if (is_pack(type)) {
        const Op1fRackEntry* e = rack_entry((unsigned)(type - PACK0));
        if (pack_usable(e)) {
            const Op1fEffect* f = e->effect;
            w->a = w->b = 0;
            for (int i = 0; i < WORDS; ++i) w->words[i] = 0;
            for (unsigned i = 0; i < f->count; ++i) w->words[i] = (u32)(f->params[i].start - f->params[i].low) << 16;
            w->words[NAME_WORD] = name_sum(f->head.name) << 16;
            w->type = type;
            return;
        }
        type = 0;
    }
    type = effect_of(type);
    const Effect* fx = &EFFECTS[type];
    w->a = fx->first_a;
    w->b = fx->first_b;
    int st = fx->stock;
    for (int i = 0; i < WORDS; ++i) w->words[i] = st >= 0 ? (u32)STOCK_DEFAULT[st][i] << 16 : 0;
    w->type = type;
}

// A unit's effect's words from a tape, held to what its page can set: words 0 to 3 through the unit's own knob function
// with no turn (as a knob of its page moves them), words 4 to 7 (no knob of the page moves them) its first values. A
// word out of range (a tape edited by hand, or damaged) made the unit's delay stop the unit as play started (emulator,
// 2026-12-05: "bad DssdSize", in version 11 too).
typedef u32 (*KnobMoveFn)(u32 delta, u32 row, u32* word);
static void load_words(int p, const int* kept) {
    int st = EFFECTS[want[p].type].stock;
    int moved = 0;
    for (int i = 0; i < WORDS; ++i) {
        u32 x = i < KNOBS ? (u32)kept[i] << 16 : (u32)STOCK_DEFAULT[st][i] << 16;
        if (i < KNOBS) ((KnobMoveFn)0x8d511d24u)(0u, 0x840afe60u + (u32)st * 48u + (u32)i * 6u, &x);
        if (x != (u32)kept[i] << 16) moved = 1;
        want[p].words[i] = x;
    }
    if (moved)
        op1f_log(2, LOG_FILE, 6, "insert: track %d slot %c: the tape's words %d %d %d %d %d %d %d %d held to %d %d %d %d %d %d %d %d", track_of(p) + 1, letter(p),
                 kept[0], kept[1], kept[2], kept[3], kept[4], kept[5], kept[6], kept[7],
                 (int)(want[p].words[0] >> 16), (int)(want[p].words[1] >> 16), (int)(want[p].words[2] >> 16), (int)(want[p].words[3] >> 16),
                 (int)(want[p].words[4] >> 16), (int)(want[p].words[5] >> 16), (int)(want[p].words[6] >> 16), (int)(want[p].words[7] >> 16));
}

static void all_off() {
    for (int p = 0; p < PLACES; ++p) { set_effect(p, 0); want[p].amount = AMOUNT_MOST; want[p].bypass = 0; }
    for (int t = 0; t < TRACKS; ++t) { chain[t].amount = AMOUNT_MOST; chain[t].on = 1; chain[t].solo = 0; }
}

// The kept texts of a tape: {"q<place>": an object, ...} ("p<place>" before version 4, two slots a track). Each member whose value is an object of at most
// OP1F_HOSTED_KEPT_MOST bytes goes to its place's text; anything else is passed over.
static char kept_all[PLACES * (OP1F_HOSTED_KEPT_MOST + 8) + 8];

static const char* json_end(const char* c) {           // past one JSON value at c (an object, a list, a text or a word)
    int depth = 0, in_text = 0;
    for (; *c; ++c) {
        char ch = *c;
        if (in_text) { if (ch == '\\' && c[1]) ++c; else if (ch == '"') { in_text = 0; if (!depth) return c + 1; } continue; }
        if (ch == '"') { in_text = 1; continue; }
        if (ch == '{' || ch == '[') ++depth;
        else if (ch == '}' || ch == ']') { if (--depth <= 0) return c + 1; }
        else if (!depth && (ch == ',' || ch == ' ')) return c;
    }
    return c;
}

static void read_kept_texts(const char* c) {
    while (*c && *c != '{') ++c;
    if (!*c) return;
    ++c;
    for (;;) {
        while (*c == ' ' || *c == ',' || *c == '\n') ++c;
        if (*c != '"') return;
        ++c;
        int place = -1;
        if (*c == 'p' || *c == 'q') {                   // "p<place>": two slots a track (before version 4); "q<place>": SLOTS a track
            place = 0;
            const char* d = c + 1;
            if (*d < '0' || *d > '9') place = -1;
            for (; *d >= '0' && *d <= '9'; ++d) place = place * 10 + (*d - '0');
            if (*d != '"') place = -1;
            if (place >= 0 && *c == 'p') place = place < TRACKS * OLD_SLOTS ? (place / OLD_SLOTS) * SLOTS + place % OLD_SLOTS : -1;
        }
        while (*c && *c != '"') ++c;
        if (!*c) return;
        ++c;
        while (*c == ' ' || *c == ':') ++c;
        const char* e = json_end(c);
        int n = (int)(e - c);
        if (place >= 0 && place < PLACES && *c == '{' && n <= (int)OP1F_HOSTED_KEPT_MOST) {
            for (int i = 0; i < n; ++i) kept_text[place][i] = c[i];
            kept_text[place][n] = 0;
        }
        if (!*e || e == c) return;
        c = e;
    }
}

// A line for each track whose chain holds an effect: its chain, solo, and each slot's type/amount/bypass. Only when
// the track's line changed since it was said, unless `all`.
static void say_chains(const char* head, int all) {
    static u32 said_sum[TRACKS];
    for (int t = 0; t < TRACKS; ++t) {
        int any = 0;
        u32 sum = 2166136261u;
        for (int s = 0; s < SLOTS; ++s) {
            const Want* w = &want[t * SLOTS + s];
            any |= w->type != 0;
            sum = (sum ^ (u32)w->type) * 16777619u; sum = (sum ^ (u32)w->amount) * 16777619u; sum = (sum ^ (u32)w->bypass) * 16777619u;
        }
        sum = (sum ^ (u32)chain[t].amount) * 16777619u; sum = (sum ^ (u32)chain[t].on) * 16777619u; sum = (sum ^ (u32)chain[t].solo) * 16777619u;
        if (!any && !said_sum[t]) continue;
        if (!all && sum == said_sum[t]) continue;
        said_sum[t] = any ? sum : 0;
        const Want* w = &want[t * SLOTS];
        op1f_log(3, LOG_FILE, 15, "%s %d: chain %d %s, solo %d; A %d/%d/%d B %d/%d/%d C %d/%d/%d D %d/%d/%d (type/amount/bypass)", head, t + 1, chain[t].amount, chain[t].on ? "on" : "off", chain[t].solo,
                 w[0].type, w[0].amount, w[0].bypass, w[1].type, w[1].amount, w[1].bypass, w[2].type, w[2].amount, w[2].bypass, w[3].type, w[3].amount, w[3].bypass);
    }
}
static_assert(SLOTS == 4, "say_chains names four slots");

// One place from a tape, in version 3's form: type, a, b, amount, bypass, eight words.
static void load_place(int p, const int* w) {
    if (is_pack(w[0])) {                                // a pack's effect: by number while its name matches, else by name
        u32 sum = (u32)w[5 + NAME_WORD];
        const Op1fRackEntry* e = rack_entry((unsigned)(w[0] - PACK0));
        int type = 0;
        if (pack_usable(e) && name_sum(e->effect->head.name) == sum) type = w[0];
        else {
            unsigned count = 0;
            const Op1fRackEntry* f = rack_list(&count);
            for (unsigned i = 0; f && i < count; ++i, f = (const Op1fRackEntry*)((const char*)f + f->bytes))
                if (pack_usable(f) && name_sum(f->effect->head.name) == sum) { type = PACK0 + (int)f->id; break; }
        }
        set_effect(p, type);
        if (type) {
            const Op1fEffect* fe = rack_entry((unsigned)(type - PACK0))->effect;
            for (unsigned i = 0; i < fe->count; ++i) {
                int span = fe->params[i].high - fe->params[i].low;
                want[p].words[i] = (u32)held_to(w[5 + i], span) << 16;
            }
        }
        want[p].amount = held_to(w[3], AMOUNT_MOST);
        want[p].bypass = w[4] != 0;
        return;
    }
    set_effect(p, w[0] < (int)EFFECT_COUNT ? w[0] : 0);
    want[p].a = held_to(w[1], EFFECTS[want[p].type].most_a);
    want[p].b = held_to(w[2], EFFECTS[want[p].type].most_b);
    want[p].amount = held_to(w[3], AMOUNT_MOST);
    want[p].bypass = w[4] != 0;
    if (EFFECTS[want[p].type].stock >= 0) load_words(p, w + 5);
}

static void tape_load() {
    u32 told = load_told;
    if (!told) return;
    int got = op1f_value_get(&op1f_card_insert, OP1F_KEEP_TAPE, 0, KEPT, text, sizeof text);
    if (got == OP1F_NOT_NOW) return;                    // asked again at the next frame
    if (load_told == told) load_told = 0;
    int* v = numbers;
    int n = got >= 0 ? read_numbers(text, v, KEPT_WORDS) : -1;
    all_off();
    have_tape = got >= 0 || got == OP1F_NO_FILE;
    dirty = 0;
    if (n == KEPT_V1_WORDS && v[0] == 1)
        for (int t = 0; t < STOCK_TRACKS; ++t) {
            const int* w = v + 1 + 4 * t;
            int p = t * SLOTS;
            set_effect(p, w[0] < (int)EFFECT_COUNT ? w[0] : 0);         // an effect of a later version: off
            want[p].a = held_to(w[1], EFFECTS[want[p].type].most_a);
            want[p].b = held_to(w[2], EFFECTS[want[p].type].most_b);
            want[p].amount = held_to(w[3], AMOUNT_MOST);
        }
    int tracks = n == KEPT_V3_WORDS && v[0] == 3 ? TRACKS : n == KEPT_V2_WORDS && v[0] == 2 ? STOCK_TRACKS : n >= 1 + 2 * TRACKS && v[0] == KEPT_VERSION ? TRACKS : 0;
    for (int t = 0; t < tracks; ++t) {
        chain[t].amount = held_to(v[1 + 2 * t], AMOUNT_MOST);
        chain[t].on = v[2 + 2 * t] != 0;
    }
    if (tracks && v[0] < KEPT_VERSION)                  // two slots a track: old place q is track q / 2, slot q % 2
        for (int q = 0; q < tracks * OLD_SLOTS; ++q) load_place((q / OLD_SLOTS) * SLOTS + q % OLD_SLOTS, v + 1 + 2 * tracks + KEPT_PLACE * q);
    if (tracks && v[0] == KEPT_VERSION) {
        int i = 1 + 2 * TRACKS, bad = 0;
        while (i + 4 <= n) {                            // each place in the numbers its kind needs, made into version 3's form
            int p = v[i], type = v[i + 1], w[KEPT_PLACE];
            int extra = is_pack(type) ? 5 : type < (int)EFFECT_COUNT && EFFECTS[type].stock >= 0 ? 4 : 2;
            if (p >= PLACES || i + 4 + extra > n) { bad = 1; break; }
            for (int k = 0; k < KEPT_PLACE; ++k) w[k] = 0;
            w[0] = type; w[3] = v[i + 2]; w[4] = v[i + 3];
            const int* x = v + i + 4;
            if (extra == 2) { w[1] = x[0]; w[2] = x[1]; }
            else {
                for (int k = 0; k < 4; ++k) w[5 + k] = x[k];
                if (extra == 5) w[5 + NAME_WORD] = x[4];
                else for (int k = 4; k < WORDS; ++k) w[5 + k] = STOCK_DEFAULT[EFFECTS[type].stock][k];
            }
            load_place(p, w);
            i += 4 + extra;
        }
        if (bad || i != n) op1f_log(2, LOG_FILE, 39, "insert: the tape's chains end oddly at number %d of %d: the places after it are off", i, n);
    }
    for (int p = 0; p < PLACES; ++p) shed[p] = 0;      // another tape: the valve opens
    tripped = 0;
    for (int p = 0; p < PLACES; ++p) placed_key[p] = 0;   // every instance is handed its text again (set_effect cleared them)
    int kg = op1f_value_get(&op1f_card_insert, OP1F_KEEP_TAPE, 0, KEPT_TEXTS, kept_all, sizeof kept_all);
    if (kg > 0) read_kept_texts(kept_all);
    int texts = 0;
    for (int p = 0; p < PLACES; ++p) {
        if (kept_text[p][0] && !is_pack(want[p].type)) kept_text[p][0] = 0;   // a text with no pack's effect under it
        texts += kept_text[p][0] != 0;
    }
    if (kg > 0 || texts) op1f_log(3, LOG_FILE, 37, "insert: the tape's kept texts (answer %d): %d places", kg, texts);
    op1f_log(3, LOG_FILE, 2, "insert: a tape's chains (answer %d, %d numbers, version %d)", got, n, n > 0 ? v[0] : -1);
    limit_sum = limit_free = -1;                        // other chains: the room is read again once they play steadily
    say_chains("insert: tape's track", 1);
}

static void tape_keep(u32 ms) {
    if (!dirty || !have_tape || load_told || ms - dirty_ms < (u32)SAVE_MS) return;
    char* p = text;
    *p++ = '[';
    p = put_number(p, KEPT_VERSION);
    for (int t = 0; t < TRACKS; ++t) {
        *p++ = ','; p = put_number(p, (u32)chain[t].amount);
        *p++ = ','; p = put_number(p, chain[t].on ? 1u : 0u);
    }
    for (int q = 0; q < PLACES; ++q) {
        const Want* w = &want[q];
        int type = slot_type(w->type);
        if (!type) continue;                            // an empty place is not written: it loads empty
        *p++ = ','; p = put_number(p, (u32)q);
        *p++ = ','; p = put_number(p, (u32)type);
        *p++ = ','; p = put_number(p, (u32)w->amount);
        *p++ = ','; p = put_number(p, w->bypass ? 1u : 0u);
        if (is_pack(type) || EFFECTS[type].stock >= 0) {
            for (int i = 0; i < 4; ++i) { *p++ = ','; p = put_number(p, w->words[i] >> 16); }
            if (is_pack(type)) { *p++ = ','; p = put_number(p, w->words[NAME_WORD] >> 16); }
        } else {
            *p++ = ','; p = put_number(p, (u32)w->a);
            *p++ = ','; p = put_number(p, (u32)w->b);
        }
    }
    *p++ = ']';
    *p = 0;
    {   // the kept texts first: a NOT_NOW leaves both for the next frame
        char* k = kept_all;
        *k++ = '{';
        for (int q = 0; q < PLACES; ++q) {
            if (!kept_text[q][0] || !is_pack(want[q].type)) continue;
            if (k[-1] != '{') *k++ = ',';
            *k++ = '"'; *k++ = 'q'; k = put_number(k, (u32)q); *k++ = '"'; *k++ = ':';
            for (const char* t = kept_text[q]; *t; ++t) *k++ = *t;
        }
        *k++ = '}';
        *k = 0;
        int ka = op1f_value_set(&op1f_card_insert, OP1F_KEEP_TAPE, 0, KEPT_TEXTS, kept_all);
        if (ka == OP1F_NOT_NOW) return;
        if (ka != 0) op1f_log(2, LOG_FILE, 38, "insert: the kept texts could not be kept with the tape (answer %d): %s", ka, kept_all);
    }
    int answer = op1f_value_set(&op1f_card_insert, OP1F_KEEP_TAPE, 0, KEPT, text);
    if (answer == OP1F_NOT_NOW) return;
    dirty = 0;
    if (answer != 0) op1f_log(2, LOG_FILE, 3, "insert: the chains could not be kept with the tape (answer %d)", answer);
    else op1f_log(3, LOG_FILE, 4, "insert: the chains handed to the base for the tape (%d bytes)", (int)(p - text));
}

static void changed(u32 ms) { dirty = 1; dirty_ms = ms; }

// The chain page's controls, a table (see "the controls of the chain page" below).
enum { G_TURN, G_SHIFT_TURN, G_PRESS_TURN, G_SHIFT_PRESS_TURN, G_CLICK, G_SHIFT_CLICK, G_HOLD, G_SHIFT_HOLD, GESTURES };
enum { A_NONE, A_AMOUNT, A_CHAIN_AMOUNT, A_PICK, A_MOVE, A_PAGE, A_BYPASS, A_SOLO, A_FULL, A_PRINT, A_CHAIN_ON, ACTIONS };
enum { HOLD_MS = 1000 };
static const unsigned char CONTROLS[GESTURES][KNOBS] = {
    //                    blue (A)        ochre (B)       grey (C)        red (D)
    /* turn */          { A_AMOUNT,       A_AMOUNT,       A_AMOUNT,       A_AMOUNT },
    /* shift + turn */  { A_NONE,         A_NONE,         A_NONE,         A_CHAIN_AMOUNT },
    /* press + turn */  { A_PICK,         A_PICK,         A_PICK,         A_PICK },
    /* shift + press + turn */ { A_MOVE,  A_MOVE,         A_MOVE,         A_MOVE },
    /* click */         { A_PAGE,         A_PAGE,         A_PAGE,         A_PAGE },
    /* shift + click */ { A_BYPASS,       A_BYPASS,       A_BYPASS,       A_BYPASS },
    /* hold */          { A_SOLO,         A_SOLO,         A_SOLO,         A_SOLO },
    /* shift + hold */  { A_NONE,         A_FULL,         A_PRINT,        A_CHAIN_ON },
};
static const char* const GESTURE_NAME[GESTURES] = { "TURN", "SHIFT+TURN", "PRESS+TURN", "SHIFT+PRESS+TURN", "CLICK", "SHIFT+CLICK", "HOLD", "SHIFT+HOLD" };
static const char* const ACTION_NAME[ACTIONS] = { "", "AMOUNT", "CHAIN AMOUNT", "PICK", "MOVE", "PAGE", "BYPASS", "SOLO", "ALL 100", "PRINT", "CHAIN ON/OFF" };
static inline int is_turn_action(int a) { return a == A_AMOUNT || a == A_CHAIN_AMOUNT || a == A_PICK || a == A_MOVE; }


// ---------------------------------------------------------------- the pages insert draws

static const unsigned BLUE = OP1F_COLOUR(0x3c, 0x60, 0x87), OCHRE = OP1F_COLOUR(0x8a, 0x65, 0x3c), GREY = OP1F_COLOUR(0xa2, 0xa4, 0xa6);
static const unsigned RED = OP1F_COLOUR(0xe5, 0x28, 0x17), LIGHT = OP1F_COLOUR(0xcd, 0xd0, 0xc2), DARK = OP1F_COLOUR(0x37, 0x3d, 0x42);
static const unsigned FAINT = OP1F_COLOUR(0x1e, 0x22, 0x26);
static const int COLUMN[KNOBS] = { 60, 180, 300, 420 };
enum { MARK_X = 44, MARK_Y = 8 };
enum { VIEW_CHAIN = 0, VIEW_OWN = 1 };                  // insert's page: the chain, or a place's page for insert's own effect

static int view, view_place;                            // VIEW_OWN: which place
// The list (the owner, 2026-12-05: press and turn was only comfortable for about 3/4 of a turn): a press and turn of
// blue or ochre opens it and it stays open after the knob is let go; turns of that knob, held or not, move one effect a
// detent over the effects that can be picked now (those over the budget or with no rack place are drawn greyed and
// passed over); a click of that knob picks, help or a click of another knob closes it with nothing changed, as does
// another track.
static int list_knob = -1, list_at, list_rest, list_moved, list_track = -1;
static int held[KNOBS], held_shift[KNOBS];

static int width_of(const char* s, int scale) { int n = 0; while (s[n]) ++n; return n ? (6 * n - 1) * scale : 0; }

// ---------------------------------------------------------------- the page's words, in the unit's own letters
//
// insert's page is its picture insert.svg (insert.svg.make, made by gen_picture.py): a black ground, pools of text
// placeholders by size and colour (the base writes a text in the unit's own letters into a placeholder,
// op1f_text_set: its stroke is the text's colour and its height the letters' size), and two kinds of shapes that lie
// behind text: the list's highlight bars (hl0 to hl3, one a knob's colour) and the print's panel, with its own pools
// over it. Each frame the page's texts take placeholders of their size and colour in order and are moved to their
// place (op1f_move: a matrix moves a text, it does not scale its letters); a placeholder used last frame and not in
// this one is emptied. Boxes, bars and frames are still painted on the frame's canvas, over it all. A size is given as
// the base font's scale, 1 to 4 (small words, names, the chain's amount, the track numbers). Without the picture (a
// base that cannot make it), or with a pool used up, the base's own font paints as before.
enum { AL_LEFT, AL_CENTRE, AL_RIGHT };
enum { TEXT_COLOURS = 6, TEXT_SIZES = 4, POOL_MOST = 14, TEXT_MOST_ROOM = 40 };
static const unsigned* const TEXT_COLOUR[TEXT_COLOURS] = { &LIGHT, &GREY, &DARK, &BLUE, &OCHRE, &RED };
static const char TEXT_LETTER[TEXT_COLOURS] = { 'l', 'g', 'd', 'b', 'o', 'r' };
static const unsigned char POOL_COUNT[2][TEXT_SIZES][TEXT_COLOURS] = {          // gen_picture.py's POOLS, PANEL_POOLS
    { { 4, 10, 14, 4, 4, 6 }, { 8, 10, 8, 2, 2, 2 }, { 3, 2, 8, 1, 1, 1 }, { 1, 0, 8, 0, 0, 0 } },
    { { 2, 2, 2, 0, 0, 2 }, { 1, 0, 0, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0 } } };
// For each size: the letters' top below the placeholder's top, and a letter's width as a guess (in 16ths of a pixel)
// for a layout made before a text is set. Read from the emulator's shots (2026-12-10).
static const unsigned char TEXT_TOP[TEXT_SIZES] = { 1, 1, 2, 2 };
static const unsigned short TEXT_CHAR16[TEXT_SIZES] = { 156, 224, 330, 450 };   // capitals as measured 2026-12-13 (the first guesses ran a third short)
struct TextPart { void* node; int x, y, width; char said[TEXT_MOST_ROOM]; };   // width: as measured when `said` was set, -1 not yet
static TextPart parts[2][TEXT_SIZES][TEXT_COLOURS][POOL_MOST];
static int part_next[2][TEXT_SIZES][TEXT_COLOURS], part_last[2][TEXT_SIZES][TEXT_COLOURS];
static void* page_doc;                                  // insert.svg, made at the first frame; 0: the base's font
static int text_live, text_layer, text_short_said;      // live: the page shows page_doc this frame; layer 1: the panel's
static int panel_on, panel_was, hl_on = -1, hl_was = -1, hl_x, hl_y;
// The chain page's signal line as shapes of the picture (gen_picture.py): what this frame wants and what shows. A
// node: 0 hidden, else 1 | 2 when it works on the sound | its disc's radius in eighths of a pixel << 2 (0: no disc).
// The wire: 0 hidden, 1 grey, 2 dark. Only a change moves or shows a shape: the firmware draws them with the page.
enum { LINE_Y = 104 };
static int node_want[4], node_was[4], wire_want, wire_was;

// A part's matrix: moved to (x, y). Set word by word (an initialiser made a call to memset).
static void matrix(volatile int* m, int x, int y) {
    m[0] = 1024; m[1] = 0; m[2] = 0; m[3] = 0; m[4] = 1024; m[5] = 0; m[6] = x << 10; m[7] = y << 10; m[8] = 1024;
}

static void part_name(char* n, int layer, int z, int c, int i) {
    n[0] = layer ? 'u' : 't'; n[1] = (char)('0' + z); n[2] = TEXT_LETTER[c];
    if (i >= 10) { int tens = 0; while (i >= 10) { i -= 10; ++tens; } n[3] = (char)('0' + tens); n[4] = (char)('0' + i); n[5] = 0; }
    else { n[3] = (char)('0' + i); n[4] = 0; }
}

static inline int size_of(int scale) { return scale <= 1 ? 0 : scale >= 4 ? 3 : scale - 1; }

// One placeholder of the pool (layer, size z, colour c) takes the text s (at most TEXT_MOST characters): answers the
// part's number and its width in *w, or -1 when the pool is used up.
enum { TEXT_MOST = 39 };                                 // the base keeps 39 characters a text (build_r6d_text.cpp, TEXT_KEPT)
// The frame's cost by part, in cycles (the frame's own clock), said every PERIOD_MS with the other lines (say): to find
// on the unit where a frame's time goes (2026-12-14: a frame ~1 ms with the tape stopped, 0.14 ms with the old page).
static u32 fc_frames, fc_text, fc_paint, fc_print, fc_apply, fc_rest, fc_most;
static int text_put_(int layer, int z, int c, const char* s, int n, int* w);
static void text_place_(int layer, int z, int c, int i, int x, int y);
static int text_put(int layer, int z, int c, const char* s, int n, int* w) {
    u32 t0 = cycles(); int r = text_put_(layer, z, c, s, n, w); fc_text += cycles() - t0; return r;
}
static void text_place(int layer, int z, int c, int i, int x, int y) {
    u32 t0 = cycles(); text_place_(layer, z, c, i, x, y); fc_text += cycles() - t0;
}
static int text_put_(int layer, int z, int c, const char* s, int n, int* w) {
    int i = part_next[layer][z][c];
    if (i >= POOL_COUNT[layer][z][c]) return -1;
    part_next[layer][z][c] = i + 1;
    TextPart* t = &parts[layer][z][c][i];
    char name[8];
    part_name(name, layer, z, c, i);
    int same = 1;
    for (int k = 0; k < n; ++k) if (t->said[k] != s[k]) { same = 0; break; }
    if (same && t->said[n]) same = 0;
    if (!same) {
        for (int k = 0; k < n; ++k) t->said[k] = s[k];
        t->said[n] = 0;
        op1f_text_set(page_doc, name, t->said, 0, OP1F_LEFT);
        t->width = -1;
    }
    if (!t->node) t->node = op1f_text_node(page_doc, name);
    if (t->width < 0) { int width = op1f_text_width(page_doc, name); t->width = width < 0 ? 0 : width; }   // measured once a text:
    *w = t->width;                                      // each frame it cost about 0.4 ms (the frame timer, emulator 2026-12-14)
    return i;
}

static void text_place_(int layer, int z, int c, int i, int x, int y) {
    TextPart* t = &parts[layer][z][c][i];
    if (!t->node || (t->x == x && t->y == y)) return;
    int m[9];
    matrix(m, x, y);
    op1f_move(t->node, m);
    t->x = x; t->y = y;
}

// A text at (x, y), y the top of its capitals, in the size of the base font's scale; answers its width. A text longer
// than TEXT_MOST is cut at spaces into pieces laid side by side.
static int say_text(void* canvas, int x, int y, const char* s, unsigned colour, int scale, int align) {
    int c = 0, z = size_of(scale), layer = text_layer;
    for (int k = 0; k < TEXT_COLOURS; ++k) if (*TEXT_COLOUR[k] == colour) c = k;
    enum { PIECES = 4 };
    int part[PIECES], width[PIECES], pieces = 0, total = 0, gap = (TEXT_CHAR16[z] * 11) >> 7;   // a space of the letters
    const char* p = s;
    while (text_live && *p && pieces < PIECES) {
        int n = 0, cut = 0;
        while (p[n] && n < TEXT_MOST) { if (p[n] == ' ') cut = n; ++n; }
        if (p[n] && cut > 0) n = cut;                   // cut at the last space that fits
        int w = 0, i = text_put(layer, z, c, p, n, &w);
        if (i < 0) { pieces = -1; break; }
        part[pieces] = i; width[pieces] = w; total += (pieces ? gap : 0) + w; ++pieces;
        p += n;
        while (*p == ' ') ++p;
    }
    if (!text_live || pieces < 0 || *p) {               // the base's own font: no picture, or a pool used up
        if (text_live && !text_short_said) { text_short_said = 1; op1f_log(2, LOG_FILE, 41, "insert page: the pool of size %d colour %c is used up: the base's font for '%s'", z, TEXT_LETTER[c], s); }
        int w = width_of(s, scale);
        op1f_paint_text(canvas, align == AL_RIGHT ? x - w : align == AL_CENTRE ? x - (w >> 1) : x, y, s, colour, scale);
        return w;
    }
    int X = align == AL_RIGHT ? x - total : align == AL_CENTRE ? x - (total >> 1) : x;
    for (int k = 0; k < pieces; ++k) { text_place(layer, z, c, part[k], X, y - TEXT_TOP[z]); X += width[k] + gap; }
    return total;
}

// The width a text would take, before it is set: a guess (the unit's letters are not all as wide).
static int text_width_guess(const char* s, int scale) {
    if (!text_live) return width_of(s, scale);
    int n = 0; while (s[n]) ++n;
    return (n * TEXT_CHAR16[size_of(scale)]) >> 4;
}

static void text_begin(int live) {
    text_live = live && page_doc;
    text_layer = 0;
    panel_on = 0; hl_on = -1; wire_want = 0;
    for (int k = 0; k < 4; ++k) node_want[k] = 0;
    for (int l = 0; l < 2; ++l) for (int z = 0; z < TEXT_SIZES; ++z) for (int c = 0; c < TEXT_COLOURS; ++c) part_next[l][z][c] = 0;
}

// Placeholders used before and not this frame are emptied; the panel and the highlight shown as asked.
static void text_end() {
    if (!text_live) return;
    char name[8];
    for (int l = 0; l < 2; ++l)
        for (int z = 0; z < TEXT_SIZES; ++z)
            for (int c = 0; c < TEXT_COLOURS; ++c) {
                for (int i = part_next[l][z][c]; i < part_last[l][z][c]; ++i) {
                    TextPart* t = &parts[l][z][c][i];
                    if (!t->said[0]) continue;
                    t->said[0] = 0;
                    part_name(name, l, z, c, i);
                    op1f_text_set(page_doc, name, "", 0, OP1F_LEFT);
                }
                part_last[l][z][c] = part_next[l][z][c] > part_last[l][z][c] ? part_next[l][z][c] : part_last[l][z][c];
            }
    if (panel_on != panel_was) { void* n = op1f_node(page_doc, "panel"); if (n) op1f_show(n, panel_on); panel_was = panel_on; }
    for (int k = 0; k < 4; ++k) {
        if (k != hl_on && k != hl_was) continue;
        char hn[4] = { 'h', 'l', (char)('0' + k), 0 };
        void* n = op1f_node(page_doc, hn);
        if (!n) continue;
        if (k == hl_on) { int m[9]; matrix(m, hl_x, hl_y); op1f_move(n, m); }
        op1f_show(n, k == hl_on);
    }
    hl_was = hl_on;
    if (wire_want != wire_was) {
        void* g = op1f_node(page_doc, "wg"); void* d = op1f_node(page_doc, "wd");
        if (g) op1f_show(g, wire_want == 1);
        if (d) op1f_show(d, wire_want == 2);
        wire_was = wire_want;
    }
    for (int k = 0; k < 4; ++k) {
        int w = node_want[k];
        if (w == node_was[k]) continue;
        node_was[k] = w;
        int lit = (w >> 1) & 1, r8 = w >> 2;
        char rn[3] = { 'r', (char)('0' + k), 0 }, dn[3] = { 'd', (char)('0' + k), 0 };
        char Rn[3] = { 'R', (char)('0' + k), 0 }, Dn[3] = { 'D', (char)('0' + k), 0 };
        void* ring_lit = op1f_node(page_doc, rn); void* disc_lit = op1f_node(page_doc, dn);
        void* ring_dark = op1f_node(page_doc, Rn); void* disc_dark = op1f_node(page_doc, Dn);
        void* ring = lit ? ring_lit : ring_dark;
        void* disc = lit ? disc_lit : disc_dark;
        int m[9];
        if (ring_lit) op1f_show(ring_lit, 0);
        if (ring_dark) op1f_show(ring_dark, 0);
        if (disc_lit) op1f_show(disc_lit, 0);
        if (disc_dark) op1f_show(disc_dark, 0);
        if (!w) continue;
        if (ring) { matrix(m, COLUMN[k], LINE_Y); op1f_move(ring, m); op1f_show(ring, 1); }
        if (disc && r8) {                               // drawn 64 pixels round: r8 eighths of a pixel are r8 x 2 1024ths of it
            matrix(m, COLUMN[k], LINE_Y); m[0] = m[4] = r8 << 1;
            op1f_move(disc, m); op1f_show(disc, 1);
        }
    }
}

// The picture's parts as they start: every placeholder empty (each becomes a text: none shows its mark), shapes hidden.
static void text_start_page() {
    char name[8];
    for (int l = 0; l < 2; ++l)
        for (int z = 0; z < TEXT_SIZES; ++z)
            for (int c = 0; c < TEXT_COLOURS; ++c)
                for (int i = 0; i < POOL_COUNT[l][z][c]; ++i) {
                    TextPart* t = &parts[l][z][c][i];
                    part_name(name, l, z, c, i);
                    t->said[0] = 0;
                    t->x = t->y = -10000;
                    t->width = -1;
                    op1f_text_set(page_doc, name, "", 0, OP1F_LEFT);
                    t->node = op1f_text_node(page_doc, name);
                }
    void* n = op1f_node(page_doc, "panel");
    if (n) op1f_show(n, 0);
    for (int k = 0; k < 4; ++k) { char hn[4] = { 'h', 'l', (char)('0' + k), 0 }; void* h = op1f_node(page_doc, hn); if (h) op1f_show(h, 0); }
    static const char SHAPE[4] = { 'r', 'd', 'R', 'D' };
    for (int k = 0; k < 4; ++k) for (int j = 0; j < 4; ++j) { char sn[3] = { SHAPE[j], (char)('0' + k), 0 }; void* h = op1f_node(page_doc, sn); if (h) op1f_show(h, 0); node_was[k] = 0; }
    { void* g = op1f_node(page_doc, "wg"); if (g) op1f_show(g, 0); void* d = op1f_node(page_doc, "wd"); if (d) op1f_show(d, 0); wire_was = 0; }
    panel_was = 0; hl_was = -1;
}

// The print's panel and the list's highlight: shapes of the picture behind text (painted, they would cover it).
static void panel_show(void* canvas, unsigned colour) {
    if (text_live) panel_on = 1;
    else op1f_paint_box(canvas, 0, 48, 480, 168, colour);   // gen_picture.py's PANEL
}
static void highlight(void* canvas, int knob, int x, int y, unsigned colour) {
    if (text_live) { hl_on = knob & 3; hl_x = x; hl_y = y; }
    else op1f_paint_box(canvas, x, y, 180, 20, colour);
}

static void words(void* canvas, int middle, int y, const char* s, unsigned colour, int scale) {
    say_text(canvas, middle, y, s, colour, scale, AL_CENTRE);
}

static int under_panel;                                 // the print's panel lies over the chain page: its boxes are not painted

static void bar_at(void* canvas, int x, int y, int wide, int value, int most_, unsigned colour) {
    if (under_panel) return;
    int fill = 0;
    op1f_paint_box(canvas, x, y, wide, 6, DARK);
    for (int acc = value * wide; most_ > 0 && acc >= most_; acc -= most_) ++fill;     // value x wide / most, with no division
    if (fill > 0) op1f_paint_box(canvas, x, y, fill, 6, colour);
}

static int track_on(int t) {
    if (!chain[t].on) return 0;
    for (int s = 0; s < SLOTS; ++s) { int p = t * SLOTS + s; if (want[p].type && heard(p)) return 1; }
    return 0;
}

// The tracks: the selected one light, a mark where a chain plays. Four as ever; with 8 tracks eight, smaller, a gap
// between 4 and 5 (the owner agreed the mockup, 2026-12-05).
static void track_numbers(void* canvas, int track) {
    char n[2];
    int here = tracks_here();
    for (int t = 0; t < here; ++t) {
        int x = here > STOCK_TRACKS ? 14 + t * 24 + (t >= STOCK_TRACKS ? 14 : 0) : 20 + t * 34;
        n[0] = (char)('1' + t); n[1] = 0;
        words(canvas, x, here > STOCK_TRACKS ? 12 : 8, n, t == track ? LIGHT : DARK, here > STOCK_TRACKS ? 3 : 4);
        int half = here > STOCK_TRACKS ? 5 : 6;
        op1f_paint_box(canvas, x - half, 40, 2 * half, 3, !track_on(t) ? FAINT : tripped ? DARK : t == track ? RED : OCHRE);
    }
}

static const unsigned* const SLOT_COLOUR[SLOTS] = { &BLUE, &OCHRE, &GREY, &RED };   // a slot takes its knob's colour

// The chain page draws the chain as a signal line (the owner's pick of five layouts, 2026-12-14): a wire from IN to OUT
// across the page, and on it a round node a slot under that slot's knob (COLUMN), the knob's colour. The ring is the
// slot; the disc inside grows with its amount. The wire is cut by a node only where an effect works on the sound: an
// empty slot, a bypassed one or one left out by a solo lets the wire run through it, dark. Above a node its effect's
// name, below it its letter and amount, and under those what keeps it from being heard (bypass, solo, over budget).
// The round shapes are cover masks made once (the ring) or when a slot's amount moves (its disc); a node's pixels,
// black around it, are mixed from them only when its look changes and copied each frame as one block
// (op1f_paint_block): laying the masks over the page every frame cost about 2.5 ms a frame (emulator, 2026-12-14).
enum { NODE = 48, NODE_HALF = 24, NODE_R8 = 176, NODE_RING8 = 152, WIRE_Y = LINE_Y, NODE_NAME_Y = 58, NODE_TEXT_Y = 136 };
static unsigned char node_ring[NODE * NODE], node_disc[SLOTS][NODE * NODE];
static unsigned short node_px[SLOTS][NODE * NODE];
static int node_made, node_disc_r8[SLOTS], node_px_key[SLOTS];
static unsigned shift_now;                              // shift held, from the frame: the page's hints show the shift gestures

// Cover of a round shape: 4 by 4 samples a pixel, each in if its distance from the middle (in eighths of a pixel) is
// under `out8` and not under `in8`. No division: 16 samples in give 255.
static void node_mask(unsigned char* m, int out8, int in8) {
    int out2 = out8 * out8, in2 = in8 * in8;
    for (int y = 0; y < NODE; ++y)
        for (int x = 0; x < NODE; ++x) {
            int n = 0;
            for (int j = 0; j < 4; ++j) {
                int dy = y * 8 + j * 2 + 1 - NODE_HALF * 8;
                for (int i = 0; i < 4; ++i) {
                    int dx = x * 8 + i * 2 + 1 - NODE_HALF * 8;
                    int d2 = dx * dx + dy * dy;
                    if (d2 < out2 && d2 >= in2) ++n;
                }
            }
            m[y * NODE + x] = (unsigned char)(n >= 16 ? 255 : n * 16);
        }
}

static void node_shapes() {
    if (node_made) return;
    node_mask(node_ring, NODE_R8, NODE_RING8);          // a ring 22 pixels out, 3 wide
    for (int s = 0; s < SLOTS; ++s) { node_disc_r8[s] = -1; node_px_key[s] = -1; }
    node_made = 1;
}

static void node(void* canvas, int p) {
    int s = slot_in(p), cx = COLUMN[s];
    unsigned colour = *SLOT_COLOUR[s];
    const Want* w = &want[p];
    int type = slot_type(w->type);
    const char* name = name_of(type);
    int solo = chain[track_of(p)].solo;
    int works = w->type && heard(p) && !over[p] && !shed[p] && !(is_pack(type) && (!pack_slot[p] || pack_off[p]));
    int lit = works && chain[track_of(p)].on;
    say_text(canvas, cx, NODE_NAME_Y, name, !w->type ? DARK : works ? LIGHT : GREY, text_width_guess(name, 2) <= 112 ? 2 : 1, AL_CENTRE);
    char t[12] = { (char)letter(p), 0 };
    if (w->type) { t[1] = ' '; put_number(t + 2, (u32)((w->amount * 100) >> 6)); }
    say_text(canvas, cx, NODE_TEXT_Y, t, colour, 1, AL_CENTRE);
    const char* why = 0;
    if (w->type) {
        if (w->bypass) why = "BYPASS";
        else if (solo == s + 1) why = "SOLO";
        if (is_pack(type) && !pack_ready[p]) why = "NOT READY";
        if (is_pack(type) && !pack_slot[p] && !over[p]) why = "NO PLACE";
        if (over[p]) why = "OVER BUDGET";
        if (shed[p]) why = "OVERLOAD";
        if (is_pack(type) && pack_slot[p] && pack_off[p]) why = "SWITCHED OFF";
    }
    if (why) say_text(canvas, cx, NODE_TEXT_Y + 14, why, solo == s + 1 ? LIGHT : GREY, 1, AL_CENTRE);
    int r8 = w->type ? 16 + w->amount * 2 : 0;         // the disc: 2 to 18 pixels, none for an empty slot
    if (text_live) { node_want[s] = 1 | (lit << 1) | (r8 << 2); return; }   // the picture's shapes (text_end)
    if (under_panel) return;
    int x = cx - NODE_HALF, y = WIRE_Y - NODE_HALF;
    int key = (r8 << 1) | lit;
    if (key != node_px_key[s]) {
        if (r8 && r8 != node_disc_r8[s]) { node_mask(node_disc[s], r8, 0); node_disc_r8[s] = r8; }
        unsigned c = lit ? colour : DARK;
        int cr = (int)(c >> 11) & 31, cg = (int)(c >> 5) & 63, cb = (int)c & 31;
        for (int i = 0; i < NODE * NODE; ++i) {
            int cover = node_ring[i] + (r8 ? node_disc[s][i] : 0);   // the two never overlap
            if (cover > 255) cover = 255;
            int k = cover + (cover >> 7);
            node_px[s][i] = (unsigned short)((((cr * k) >> 8) << 11) | (((cg * k) >> 8) << 5) | ((cb * k) >> 8));
        }
        node_px_key[s] = key;
    }
    op1f_paint_block(canvas, x, y, NODE, NODE, node_px[s], NODE, -1);
    if (!lit) op1f_paint_line(canvas, x, WIRE_Y, x + NODE - 1, WIRE_Y, 2, chain[track_of(p)].on ? GREY : DARK);   // the sound runs past it
}

// The hints at the foot of the page, made from CONTROLS: the gestures without shift, or with shift while it is held.
// A gesture that does the same on every knob: "GESTURE: ACTION" items in rows across, as many as fit. A gesture that
// differs: a row of its own, its name at the left and each knob's action under the knob's node, in the knob's colour.
// Each hint takes its placeholder first (in the same order every frame, so no text is laid out again), and is placed
// from the width it measures.
struct Hint { int c, part, w; unsigned colour; char s[40]; };
static void hint_put(Hint* h, const char* s, unsigned colour) {
    int m = 0;
    for (; s[m] && m < 39; ++m) h->s[m] = s[m];
    h->s[m] = 0;
    h->colour = colour;
    h->c = 0;
    for (int k = 0; k < TEXT_COLOURS; ++k) if (*TEXT_COLOUR[k] == colour) h->c = k;
    h->part = text_live ? text_put(0, 0, h->c, h->s, m, &h->w) : -1;
    if (h->part < 0) h->w = width_of(h->s, 1);
}
static void hint_place(void* canvas, const Hint* h, int x, int y) {
    if (h->part >= 0) text_place(0, 0, h->c, h->part, x, y - TEXT_TOP[0]);
    else op1f_paint_text(canvas, x, y, h->s, h->colour, 1);
}
static inline int gesture_shifted(int g) { return g == G_SHIFT_TURN || g == G_SHIFT_PRESS_TURN || g == G_SHIFT_CLICK || g == G_SHIFT_HOLD; }
static void control_hints(void* canvas) {
    enum { HINT_GAP = 24, HINT_LINE = 15, HINT_Y = 168 };
    int shifted = shift_now ? 1 : 0;
    Hint items[GESTURES + 1];
    int n = 0, y = HINT_Y;
    for (int g = 0; g < GESTURES; ++g) {
        if (gesture_shifted(g) != shifted) continue;
        int a = CONTROLS[g][0], same = 1;
        for (int k = 1; k < KNOBS; ++k) same &= CONTROLS[g][k] == a;
        if (!same || a == A_NONE) continue;
        char t[40];
        int m = 0;
        for (const char* c = GESTURE_NAME[g]; *c && m < 37; ) t[m++] = *c++;
        t[m++] = ':'; t[m++] = ' ';
        for (const char* c = ACTION_NAME[a]; *c && m < 39; ) t[m++] = *c++;
        t[m] = 0;
        hint_put(&items[n++], t, DARK);
    }
    if (!shifted) hint_put(&items[n++], "SHIFT: MORE", GREY);
    for (int first = 0; first < n; ) {                  // a row: as many items as fit in 464 pixels, centred
        int last = first, total = items[first].w;
        while (last + 1 < n && total + HINT_GAP + items[last + 1].w <= 464) total += HINT_GAP + items[++last].w;
        int x = 240 - (total >> 1);
        for (int k = first; k <= last; ++k) { hint_place(canvas, &items[k], x, y); x += items[k].w + HINT_GAP; }
        y += HINT_LINE;
        first = last + 1;
    }
    for (int g = 0; g < GESTURES; ++g) {
        if (gesture_shifted(g) != shifted) continue;
        int same = 1, any = 0;
        for (int k = 1; k < KNOBS; ++k) same &= CONTROLS[g][k] == CONTROLS[g][0];
        for (int k = 0; k < KNOBS; ++k) any |= CONTROLS[g][k] != A_NONE;
        if (same || !any) continue;
        char t[24];
        int m = 0;
        for (const char* c = GESTURE_NAME[g]; *c && m < 22; ) t[m++] = *c++;
        t[m++] = ':'; t[m] = 0;
        Hint head, act_[KNOBS];
        hint_put(&head, t, DARK);
        for (int k = 0; k < KNOBS; ++k) if (CONTROLS[g][k] != A_NONE) hint_put(&act_[k], ACTION_NAME[CONTROLS[g][k]], *SLOT_COLOUR[k]);
        hint_place(canvas, &head, 8, y);
        int right = 8 + head.w + 8;
        for (int k = 0; k < KNOBS; ++k) {
            if (CONTROLS[g][k] == A_NONE) continue;
            int x = COLUMN[k] - (act_[k].w >> 1);
            if (x < right) x = right;                    // clear of the row's name
            if (x + act_[k].w > 474) x = 474 - act_[k].w;
            hint_place(canvas, &act_[k], x, y);
            right = x + act_[k].w + 8;
        }
        y += HINT_LINE;
    }
}

static void paint_chain(void* canvas, int track) {
    track_numbers(canvas, track);
    if (track < 0 || track >= tracks_here()) { words(canvas, 240, 100, "TRACKS 1 TO 4 ONLY", GREY, 2); return; }
    char n[8];
    const Chain* c = &chain[track];
    say_text(canvas, 468, 6, "CHAIN", c->on ? RED : GREY, 1, AL_RIGHT);
    if (c->on) put_number(n, (u32)((c->amount * 100) >> 6));
    else { n[0] = 'O'; n[1] = 'F'; n[2] = 'F'; n[3] = 0; }
    say_text(canvas, 468, 21, n, c->on ? LIGHT : GREY, 3, AL_RIGHT);
    if (tripped) words(canvas, 300, 22, "OVERLOAD: TURN A KNOB", RED, 1);   // some slot faded out by the valve
    {   // the budget: what all tracks' slots cost, in thousands of cycles a block
        char line[32], *q = line;
        const char* head = "COST ";
        while (*head) *q++ = *head++;
        int k_now = 0;
        for (int acc = cost_now(-1); acc >= 1000; acc -= 1000) ++k_now;      // thousands, with no division
        q = put_number(q, (u32)k_now);
        *q++ = 'K'; *q++ = ' '; *q++ = '/'; *q++ = ' ';
        int unmeasured = !limit_known;                  // nothing measured yet: "?" for the room
        if (unmeasured) *q++ = '?';
        else {
            int k_most = 0;
            for (int acc = limit; acc >= 1000; acc -= 1000) ++k_most;
            q = put_number(q, (u32)k_most);
            *q++ = 'K';
        }
        *q = 0;
        say_text(canvas, 396, 6, line, !unmeasured && cost_now(-1) > limit - 20000 ? RED : GREY, 1, AL_RIGHT);
    }
    if (!text_live) node_shapes();                      // the painted way, without the picture
    say_text(canvas, 6, WIRE_Y + 8, "IN", DARK, 1, AL_LEFT);           // under the wire at its ends, clear of A's and D's rings
    say_text(canvas, 474, WIRE_Y + 8, "OUT", c->on ? GREY : DARK, 1, AL_RIGHT);
    if (text_live) wire_want = c->on ? 1 : 2;
    else if (!under_panel) op1f_paint_line(canvas, 6, WIRE_Y, 473, WIRE_Y, 2, c->on ? GREY : DARK);
    for (int s = 0; s < SLOTS; ++s) node(canvas, track * SLOTS + s);
    control_hints(canvas);
}

// The list over the page while a knob's slot is picked (press and turn): eight names around the cursor.
static const unsigned FAINT_ON_GREY = OP1F_COLOUR(0x37, 0x3d, 0x42);   // DARK, the pool's dark letters
static void paint_list(void* canvas, int track) {
    track_numbers(canvas, track);
    unsigned colour = *SLOT_COLOUR[list_knob & (SLOTS - 1)];
    char head[8] = { 'S', 'L', 'O', 'T', ' ', (char)('A' + (list_knob & (SLOTS - 1))), 0 };
    say_text(canvas, 468, 4, head, colour, 1, AL_RIGHT);
    int x0 = tracks_here() > STOCK_TRACKS ? 212 : 150;  // eight track numbers end near 205: the list starts right of them (version 14 ran over 6-8's marks)
    for (int row = -3; row <= 3; ++row) {               // seven rows 24 apart, from 24 down to 168 (20 apart ran the names together)
        int i = list_at + row;
        if (i < 0 || i >= list_count) continue;
        int type = list_types[i];
        int y = 96 + row * 24;
        const Effect* fx = &EFFECTS[is_pack(type) ? 0 : type];
        int base = track * SLOTS + (list_knob & (SLOTS - 1));
        int room_ = !is_pack(type) || type == want[base].type || pack_room(base);
        int can = offered(type) && fits(base, type) && room_;
        unsigned c = !can ? DARK : row == 0 ? (colour == GREY ? FAINT_ON_GREY : LIGHT) : GREY;   // light on grey C's bar did not read
        if (row == 0) highlight(canvas, list_knob, x0, y - 2, colour);
        say_text(canvas, x0 + 10, y, name_of(type), c, 2, AL_LEFT);
        const char* group = !type ? "" : !offered(type) ? "NOT HERE" : !fits(base, type) ? "OVER BUDGET" : !room_ ? "NO PLACE" : is_pack(type) ? "PACK" : fx->stock >= 0 ? "UNIT" : "INSERT";
        say_text(canvas, 474, y + 4, group, DARK, 1, AL_RIGHT);        // to the right edge: with 8 tracks x0 + 190 ran OVER BUDGET off it
    }
    words(canvas, 240, 198, "CLICK: PICK   HELP: BACK", GREY, 1);
}

// "SLOT A" to "SLOT D" at the top right of a slot's page, in its knob's colour.
static void slot_label(void* canvas, int p) {
    char head[8] = { 'S', 'L', 'O', 'T', ' ', (char)letter(p), 0 };
    say_text(canvas, 468, 32, head, *SLOT_COLOUR[slot_in(p)], 1, AL_RIGHT);
}

// A place's page for insert's own effect: blue and ochre its two values.
static void paint_pack(void* canvas, int p) {
    const Want* w = &want[p];
    const Op1fRackEntry* en = rack_entry((unsigned)(w->type - PACK0));
    const char* name = name_of(w->type);
    say_text(canvas, 468, 10, name, LIGHT, 2, AL_RIGHT);
    slot_label(canvas, p);
    if (!pack_usable(en)) { words(canvas, 240, 100, "NOT ON THIS UNIT", GREY, 2); return; }
    static const unsigned* const KNOB_COLOUR[KNOBS] = { &BLUE, &OCHRE, &GREY, &RED };
    char n[8];
    for (unsigned i = 0; i < en->effect->count && i < (unsigned)KNOBS; ++i) {
        const Op1fParam* pa = &en->effect->params[i];
        int v = pa->low + (int)(w->words[i] >> 16);
        if (v < 0) { n[0] = '-'; put_number(n + 1, (u32)-v); } else put_number(n, (u32)v);
        unsigned colour = *KNOB_COLOUR[i];
        words(canvas, COLUMN[i], 86, n, colour, 2);
        char label[17];
        int j = 0;
        for (; j < 16 && pa->name[j]; ++j) { char ch = pa->name[j]; label[j] = ch >= 'a' && ch <= 'z' ? (char)(ch - 32) : ch; }
        label[j] = 0;
        words(canvas, COLUMN[i], 124, label, colour, 1);
        bar_at(canvas, COLUMN[i] - 48, 108, 96, (int)(w->words[i] >> 16), pa->high - pa->low, colour);
    }
    if (!pack_ready[p]) words(canvas, 240, 60, "NOT READY: PASSES THE SOUND", RED, 1);
}

static void paint_own(void* canvas, int track) {
    track_numbers(canvas, track);
    int p = view_place;
    if (is_pack(want[p].type)) { paint_pack(canvas, p); words(canvas, 240, 198, "HELP: BACK TO THE CHAIN", DARK, 1); return; }
    const Want* w = &want[p];
    const Effect* fx = &EFFECTS[effect_of(w->type)];
    say_text(canvas, 468, 10, fx->name, LIGHT, 2, AL_RIGHT);
    slot_label(canvas, p);
    char n[8];
    if (fx->label_a) {
        put_number(n, (u32)(fx->show_a ? fx->show_a(w->a) : w->a));
        words(canvas, COLUMN[0], 86, n, BLUE, 2);
        words(canvas, COLUMN[0], 124, fx->label_a, BLUE, 1);
        bar_at(canvas, COLUMN[0] - 48, 108, 96, w->a, fx->most_a, BLUE);
    }
    if (fx->label_b) {
        put_number(n, (u32)w->b);
        words(canvas, COLUMN[1], 86, n, OCHRE, 2);
        words(canvas, COLUMN[1], 124, fx->label_b, OCHRE, 1);
        bar_at(canvas, COLUMN[1] - 48, 108, 96, w->b, fx->most_b, OCHRE);
    }
    words(canvas, 240, 198, "HELP: BACK TO THE CHAIN", DARK, 1);
}

// The mark on the tape screen (27 in every tape style), right of the selected track's number, where nothing is drawn.
// FX and a box a track, lit where its chain plays, red for the selected track; only while a chain plays. With 8 tracks,
// two rows of four: 1 to 4 on top, 5 to 8 under them.
static void mark(void* canvas, int track) {
    int on = 0, here = tracks_here();
    for (int t = 0; t < here; ++t) on |= track_on(t);
    if (!on) return;
    op1f_paint_text(canvas, MARK_X, MARK_Y, "FX", tripped ? RED : GREY, 1);
    for (int t = 0; t < here; ++t) {
        unsigned c = !track_on(t) ? DARK : tripped ? DARK : t == track ? RED : OCHRE;
        op1f_paint_box(canvas, MARK_X + 16 + (t & 3) * 10, MARK_Y + (t >> 2) * 9, 7, 7, c);
    }
}

// ---------------------------------------------------------------- the frame function, on the display thread

static int started, said_taps, reopen;
static u32 said, said_ms, said_total, said_timed, said_exact, said_trips;

// The list the owner picks from: off, the unit's own effects, the packs' effects (the base's list, layers left out),
// insert's own. Made again each frame: the base's list never changes, the fazer byte and fx train's words may.
static void make_list() {
    {
        rack_by_id_ok = 0;
        for (int i = 0; i < PACK_IDS; ++i) rack_by_id[i] = 0;
        unsigned count = 0;
        const Op1fRackEntry* e = rack_list(&count);
        for (unsigned i = 0; e && i < count; ++i, e = (const Op1fRackEntry*)((const char*)e + e->bytes))
            if (e->id < (unsigned)PACK_IDS && !rack_by_id[e->id]) rack_by_id[e->id] = e;   // the first of an id, as the walk finds it
        rack_by_id_ok = 1;
    }
    int n = 0;
    for (int i = 0; i < (int)LIST_COUNT; ++i) if (EFFECTS[LIST[i]].stock >= 0 || LIST[i] == 0) list_types[n++] = LIST[i];
    unsigned count = 0;
    const Op1fRackEntry* e = rack_list(&count);
    for (unsigned i = 0; e && i < count && n < (int)(LIST_COUNT + OP1F_EFFECTS_MOST); ++i, e = (const Op1fRackEntry*)((const char*)e + e->bytes))
        if (pack_usable(e) && e->id < (unsigned)PACK_IDS) list_types[n++] = PACK0 + (int)e->id;
    for (int i = 0; i < (int)LIST_COUNT; ++i) if (EFFECTS[LIST[i]].stock < 0 && LIST[i] != 0) list_types[n++] = LIST[i];
    list_count = n;
}
static int list_index(int type) { for (int i = 0; i < list_count; ++i) if (list_types[i] == type) return i; return 0; }
static inline int has_own_page(int type) { return type && (is_pack(type) || EFFECTS[effect_of(type)].stock < 0); }

// Opens place p's own page: the unit's for its effects, insert's for its own. Answers 0 when it has none.
static int open_place(int p) {
    int type = slot_type(want[p].type);
    if (!type) return 0;
    if (!has_own_page(type)) {
        if (!fxpage_open(p)) return 0;
        op1f_page_close(&op1f_card_insert);
        view = VIEW_CHAIN;
        return 1;
    }
    view = VIEW_OWN;
    view_place = p;
    return 1;
}

// The valve's work on the display thread: the costliest slot still playing fades out at each ask of the audio thread.
static int none_said;

static void valve_frame() {
    static u32 seen;
    u32 asked = shed_asked;
    if (asked == seen) return;
    seen = asked;
    int best = -1, most_cost = 0;
    for (int p = 0; p < PLACES; ++p) {
        if (shed[p] || !want[p].type || !heard(p) || over[p] || !place_here(p) || !chain[track_of(p)].on) continue;
        if (is_pack(want[p].type) && !pack_slot[p]) continue;
        int c = cost_of(want[p].type);
        if (c > most_cost) { most_cost = c; best = p; }
    }
    ++trips;
    if (best < 0) {                                     // said once until a slot fades or the valve opens: overloads that are not insert's last
        if (!none_said) op1f_log(2, LOG_FILE, 7, "insert valve: the blocks come late, and no slot of insert's is left playing");
        none_said = 1;
        return;
    }
    none_said = 0;
    shed[best] = 1;
    tripped = 1;
    op1f_log(2, LOG_FILE, 7, "insert valve: the blocks come late: track %d slot %c %s faded out (%d cycles; insert most of late %u)", track_of(best) + 1, letter(best),
             name_of(want[best].type), most_cost, recent_most);
}

static void valve_open(u32 ms) {
    (void)ms;
    none_said = 0;
    if (!tripped) return;
    int n = 0;
    for (int p = 0; p < PLACES; ++p) { n += shed[p] != 0; shed[p] = 0; }
    tripped = 0;
    op1f_log(3, LOG_FILE, 8, "insert valve: open again, %d slot(s) back", n);
}

static int pickable(int p, int type) {
    if (!type || type == want[p].type) return 1;
    return offered(type) && fits(p, type) && (!is_pack(type) || pack_room(p));
}

static void list_move(int p, int detents) {
    for (; detents > 0; --detents) {
        int i = list_at + 1;
        while (i < list_count && !pickable(p, list_types[i])) ++i;
        if (i < list_count) list_at = i; else break;
    }
    for (; detents < 0; ++detents) {
        int i = list_at - 1;
        while (i >= 0 && !pickable(p, list_types[i])) --i;
        if (i >= 0) list_at = i; else break;
    }
}

static void list_pick(int base, int k, int track, u32 ms) {
    int type = list_types[list_at];
    Want* w = &want[base + k];
    list_knob = -1;
    if (type == w->type) return;
    if (offered(type) && is_pack(type) && !pack_room(base + k))
        op1f_log(3, LOG_FILE, 27, "insert packs: %s refused for track %d slot %c: the base's %d rack places are taken", name_of(type), track + 1, 'A' + k, (int)OP1F_RACK_PLACES);
    else if (offered(type) && !fits(base + k, type))
        op1f_log(3, LOG_FILE, 27, "insert budget: %s refused for track %d slot %c (%d + %d over %d)", name_of(type), track + 1, 'A' + k, cost_now(base + k), cost_of(type), limit);
    else if (offered(type) || !type) {
        set_effect(base + k, type);
        w->bypass = 0;
        changed(ms);
        op1f_log(3, LOG_FILE, 10, "insert: track %d slot %c now %s", track + 1, 'A' + k, name_of(type));
    }
}

// ---------------------------------------------------------------- the controls of the chain page
//
// One knob a slot: blue A, ochre B, grey C, red D. What each gesture of each knob does is the table CONTROLS (the owner,
// 2026-12-10): change the scheme there, the page's hints follow it. A turn's action moves by the turn's steps, the others
// act once. A hold is a press of HOLD_MS with no turn; the click the base sends when that knob is let go is then taken.
static int turned[KNOBS], hold_fired[KNOBS], moved[KNOBS];
static u32 held_ms[KNOBS];

// Two places of a track change places: effect, values, instance, kept text, and the solo goes with its slot.
static void swap_places(int a, int b) {
    Want* A = &want[a];
    Want* B = &want[b];
    int ta = A->type, aa = A->a, ba = A->b, ma = A->amount, ya = A->bypass;
    u32 wa[WORDS];
    for (int i = 0; i < WORDS; ++i) wa[i] = A->words[i];
    A->type = B->type; A->a = B->a; A->b = B->b; A->amount = B->amount; A->bypass = B->bypass;
    for (int i = 0; i < WORDS; ++i) A->words[i] = B->words[i];
    B->type = ta; B->a = aa; B->b = ba; B->amount = ma; B->bypass = ya;
    for (int i = 0; i < WORDS; ++i) B->words[i] = wa[i];
    int ka = pack_slot[a]; pack_slot[a] = pack_slot[b]; pack_slot[b] = ka;           // a pack's instance goes with its effect
    int pk = placed_key[a]; placed_key[a] = placed_key[b]; placed_key[b] = pk;
    char kt[sizeof kept_text[0]];
    for (unsigned i = 0; i < sizeof kt; ++i) { kt[i] = kept_text[a][i]; kept_text[a][i] = kept_text[b][i]; kept_text[b][i] = kt[i]; }
    int q[2] = { a, b };
    for (int j = 0; j < 2; ++j)                         // an instance of the same type stays: it takes the words it now has
        if (stock[q[j]].type >= 0 && stock[q[j]].type == stock_of(want[q[j]].type))
            for (int i = 0; i < WORDS; ++i) stock[q[j]].words[i] = want[q[j]].words[i];
    Chain* c = &chain[track_of(a)];
    if (c->solo == slot_in(a) + 1) c->solo = slot_in(b) + 1;
    else if (c->solo == slot_in(b) + 1) c->solo = slot_in(a) + 1;
}

static void pr_gesture(int track, int knob, u32 ms);    // print_engine.h: shift + hold grey (arm, then print)
static void pr_disarm();                                 // print_engine.h: an armed print is off
static int pr_panel_up();                                // print_engine.h: the print's panel shows (armed or running)

// What a gesture of knob k does on the chain page of `track`; steps for a turn's action.
static void act(int g, int k, int steps, int track, u32 ms) {
    int a = CONTROLS[g][k];
    int base = track * SLOTS, p = base + k;
    Want* w = &want[p];
    if (a != A_PRINT) pr_disarm();                      // any other control: an armed print is off
    switch (a) {
    case A_AMOUNT:
        if (w->type) { w->amount = held_to(w->amount + steps * AMOUNT_COARSE, AMOUNT_MOST); changed(ms); }
        break;
    case A_CHAIN_AMOUNT:
        chain[track].amount = held_to(chain[track].amount + steps * AMOUNT_COARSE, AMOUNT_MOST);
        changed(ms);
        break;
    case A_PICK:                                        // the list opens; it stays open after the knob is let go
        list_knob = k; list_track = track; list_at = list_index(slot_type(w->type)); list_rest = 0;
        list_move(p, steps > 0 ? 1 : -1);
        list_moved = 1;
        break;
    case A_MOVE: {                                      // once a press: the slot goes a place left or right
        if (moved[k] || !steps) break;
        int j = k + (steps > 0 ? 1 : -1);
        if (j < 0 || j >= SLOTS) break;
        moved[k] = 1;
        swap_places(p, base + j);
        changed(ms);
        op1f_log(3, LOG_FILE, 11, "insert: track %d slot %c moved to %c: %c %s, %c %s", track + 1, 'A' + k, 'A' + j, 'A' + k, name_of(want[p].type), 'A' + j, name_of(want[base + j].type));
        break;
    }
    case A_PAGE:
        open_place(p);
        break;
    case A_BYPASS:
        if (!w->type) break;
        w->bypass = !w->bypass;
        changed(ms);
        op1f_log(3, LOG_FILE, 12, "insert: track %d slot %c %s", track + 1, 'A' + k, w->bypass ? "bypassed" : "back in");
        break;
    case A_SOLO:
        if (!w->type && chain[track].solo != k + 1) break;
        chain[track].solo = chain[track].solo == k + 1 ? 0 : k + 1;
        op1f_log(3, LOG_FILE, 14, "insert: track %d solo %c", track + 1, chain[track].solo ? 'A' + chain[track].solo - 1 : '-');
        break;
    case A_FULL:
        for (int s = 0; s < SLOTS; ++s) want[base + s].amount = AMOUNT_MOST;
        chain[track].amount = AMOUNT_MOST;
        changed(ms);
        op1f_log(3, LOG_FILE, 13, "insert: track %d amounts all back to the most", track + 1);
        break;
    case A_PRINT:
        pr_gesture(track, k, ms);
        break;
    case A_CHAIN_ON:
        chain[track].on = !chain[track].on;
        changed(ms);
        op1f_log(3, LOG_FILE, 13, "insert: track %d chain %s", track + 1, chain[track].on ? "on" : "off");
        break;
    default: break;
    }
}

// One knob event of insert's page, in order.
static int pr_input(const KnobEvent* e, int track, u32 ms);
static int print_paint(void* canvas, int track);
static void knob_event(const KnobEvent* e, int track, u32 ms) {
    if (pr_input(e, track, ms)) return;
    if (track < 0 || track >= tracks_here()) return;
    valve_open(ms);                                     // a knob opens the valve again
    int base = track * SLOTS;
    if (e->what == (u32)OP1F_TURN && e->key < (u32)KNOBS) {
        int k = (int)e->key, steps = e->turn / STEP;
        if (!steps) steps = e->turn > 0 ? 1 : e->turn < 0 ? -1 : 0;
        if (held[k]) turned[k] = 1;                     // a turn while pressed: no hold, no click
        if (view == VIEW_OWN && is_pack(want[view_place].type)) {     // a pack's effect: the four knobs its values
            Want* w = &want[view_place];
            const Op1fRackEntry* en = rack_entry((unsigned)(w->type - PACK0));
            if (!pack_usable(en) || k >= (int)en->effect->count) return;
            const Op1fParam* pa = &en->effect->params[k];
            int span = pa->high - pa->low, step = span >> 6;
            if (step < 1 || e->shift) step = 1;
            int v = (int)(w->words[k] >> 16) + steps * step;
            w->words[k] = (u32)held_to(v, span) << 16;
            changed(ms);
            return;
        }
        if (view == VIEW_OWN) {
            Want* w = &want[view_place];
            const Effect* fx = &EFFECTS[effect_of(w->type)];
            if (k == BLUE_K && fx->label_a) w->a = held_to(w->a + steps, fx->most_a);
            if (k == OCHRE_K && fx->label_b) w->b = held_to(w->b + steps, fx->most_b);
            changed(ms);
            return;
        }
        if (list_knob >= 0) {                           // the list is open: its knob moves it, the others do nothing
            if (k != list_knob) return;
            list_rest += steps;
            int d = 0;
            while (list_rest >= LIST_DETENTS) { list_rest -= LIST_DETENTS; ++d; }
            while (list_rest <= -LIST_DETENTS) { list_rest += LIST_DETENTS; --d; }
            list_move(base + k, d);
            list_moved = 1;
            return;
        }
        int g = held[k] ? (held_shift[k] ? G_SHIFT_PRESS_TURN : G_PRESS_TURN) : (e->shift ? G_SHIFT_TURN : G_TURN);
        act(g, k, steps, track, ms);
        return;
    }
    if (e->key >= (u32)PRESS0 && e->key < (u32)(PRESS0 + KNOBS)) {
        int k = (int)e->key - PRESS0;
        if (e->what == (u32)OP1F_DOWN || e->what == (u32)OP1F_DOWN_SHIFT) {
            held[k] = 1;
            held_shift[k] = e->what == (u32)OP1F_DOWN_SHIFT || e->shift;
            held_ms[k] = ms;
            turned[k] = hold_fired[k] = moved[k] = 0;
            list_moved = 0;
        } else if (e->what == (u32)OP1F_UP) {
            held[k] = 0;                                // let go: the list stays open
        }
        return;
    }
    if (e->key >= (u32)CLICK0 && e->key < (u32)(CLICK0 + KNOBS) && (e->what == (u32)OP1F_DOWN || e->what == (u32)OP1F_DOWN_SHIFT)) {
        int k = (int)e->key - CLICK0;
        int shifted = e->what == (u32)OP1F_DOWN_SHIFT || e->shift;
        if (hold_fired[k]) { hold_fired[k] = 0; return; }   // the click of a hold's let-go: the hold acted
        if (view == VIEW_OWN) return;
        if (list_knob >= 0) {                           // the list open: its knob's click picks, another's closes it
            if (k == list_knob && !shifted) list_pick(base, k, track, ms);
            else list_knob = -1;
            return;
        }
        act(shifted ? G_SHIFT_CLICK : G_CLICK, k, 0, track, ms);
    }
}

// Once a frame, after the knob events: a knob pressed HOLD_MS with no turn is a hold (the chain page, no list open).
static void holds_frame(int track, u32 ms, int on_page) {
    for (int k = 0; k < KNOBS; ++k) {
        if (!held[k] || turned[k] || hold_fired[k] || ms - held_ms[k] < (u32)HOLD_MS) continue;
        hold_fired[k] = 1;
        if (!on_page || view != VIEW_CHAIN || list_knob >= 0 || track < 0 || track >= tracks_here()) continue;
        valve_open(ms);
        act(held_shift[k] ? G_SHIFT_HOLD : G_HOLD, k, 0, track, ms);
    }
}

static void say(u32 ms) {
    u32 count = blocks, shut = trips;
    if (shut == said_trips && taps == said_taps && (ms - said_ms < (u32)PERIOD_MS || count == said)) return;
    said_ms = ms;
    {   // the blocks' gaps, a short line (the long one is cut in the unit's log)
        static u32 had[5];
        u32 g[5];
        for (int i = 0; i < 5; ++i) { u32 v = gaps_over[i]; g[i] = v - had[i]; had[i] = v; }
        i32 lm = late_most;
        late_most = 0;
        op1f_log(3, LOG_FILE, 9, "insert gaps: 590K %u 610K %u 640K %u 700K %u 800K %u widest %u net late most %d", g[0], g[1], g[2], g[3], g[4], worst_gap, (int)lm);
    }
    said_trips = shut;
    said_taps = taps;
    u32 m = most, all = total, n = timed, e = exact;    // only the audio thread writes these: the line says what was added
    clear = 1;
    op1f_log(3, LOG_FILE, 1, "insert: valve %s, closed %u times; %d taps; hook %u, %u since; %u blocks worked, %u the long way, %u cycles at most, %u in all; widest gap %u; packs ran %u, refused %u%s",
             tripped ? "closed" : "open", shut, said_taps, count, count - said, n - said_timed, e - said_exact, m, all - said_total, worst_gap, pack_runs, pack_refused,
             tracks_here() > STOCK_TRACKS ? "; 8 tracks here" : "");
    say_chains("insert: track", 0);
    if (fc_frames) {
        op1f_log(3, LOG_FILE, 43, "insert frame: %u frames, cycles in all: texts %u, painting %u, print %u, shapes and texts applied %u, the rest %u; the most a frame %u",
                 fc_frames, fc_text, fc_paint, fc_print, fc_apply, fc_rest, fc_most);
        fc_frames = fc_text = fc_paint = fc_print = fc_apply = fc_rest = fc_most = 0;
    }
    said_total = all;
    said_timed = n;
    said_exact = e;
    said = count;
    worst_gap = 0;
}

// ---------------------------------------------------------------- a pack's effect's own page (base 57)
//
// Base 57's op1f_rack_page_show puts the page of the instance at a rack place over insert's page, in any mode, with the
// four knobs routed to the effect's pack, for an effect that declares wagons (else OP1F_NOT_HERE: insert draws its four
// values itself). Called once a frame while a slot's page shows a pack's effect; it ends at a frame without the call
// (help: insert's page takes the tap and goes back to the chain). Both names are weak: a base before 57 offers neither,
// and insert keeps its own page. The words in and out are the unit's knob words of the effect it stands on; insert
// keeps values as (value - low) << 16, so they are carried each way as the base carries them (value_of / word_of in
// open-field's build_r6d_effects.cpp, with the knob rows of the unit's effect at STOCK_KNOB_ROWS).
extern "C" int op1f_rack_page_show(const Op1fCard* card, unsigned which, int* words) __attribute__((weak));
extern "C" const unsigned op1f_hosted_2 __attribute__((weak));
enum { STOCK_TYPES = 11 };

static u32 divided(u32 n, u32 d) {                      // no division on the core: the base's own way
    u32 q = 0, r = 0;
    for (int bit = 31; bit >= 0; --bit) {
        r = (r << 1) | ((n >> bit) & 1u);
        if (r >= d) { r -= d; q |= 1u << bit; }
    }
    return q;
}
static void ratio(u32 to, u32 from, u32* q, u32* f) {
    *q = divided(to, from);
    u32 rest = to - *q * from;
    *f = divided((rest << 16) + from - 1u, from);
}

// The knob row of value i of a pack's effect: answers 0 when its value has no span there (the base holds it fixed).
static int knob_row(const Op1fRackEntry* en, unsigned i, int* lo, int* hi) {
    if (en->rides >= (unsigned)STOCK_TYPES || i >= 4u) return 0;
    u32 row = STOCK_KNOB_ROWS + 48u * en->rides + 6u * i;
    *lo = (int)*(volatile short*)row;
    *hi = (int)*(volatile unsigned short*)(row + 2u);
    return *hi > *lo;
}

// A value (in the effect's numbers) as the knob's word, and back: as the base maps them.
static int word_of_value(const Op1fRackEntry* en, unsigned i, int value) {
    const Op1fParam* pa = &en->effect->params[i];
    int lo = 0, hi = 0;
    if (value < pa->low) value = pa->low;
    if (value > pa->high) value = pa->high;
    if (!knob_row(en, i, &lo, &hi)) return (int)((u32)lo << 16);
    u32 q, f;
    ratio((u32)(hi - lo), (u32)(pa->high - pa->low), &q, &f);
    u32 d = (u32)(value - pa->low);
    int v = lo + (int)(d * q + ((d * f) >> 16));
    if (v > hi) v = hi;
    return (int)((u32)v << 16);
}
static int value_of_word(const Op1fRackEntry* en, unsigned i, u32 word) {
    const Op1fParam* pa = &en->effect->params[i];
    int lo = 0, hi = 0;
    if (!knob_row(en, i, &lo, &hi)) return -1;          // fixed: the caller keeps the value it has
    int v = lo < 0 ? ((int)word >> 16) : (int)(word >> 16);
    if (v < lo) v = lo;
    if (v > hi) v = hi;
    u32 q, f;
    ratio((u32)(pa->high - pa->low), (u32)(hi - lo), &q, &f);
    u32 d = (u32)(v - lo);
    int out = pa->low + (int)(d * q + ((d * f) >> 16));
    return out > pa->high ? pa->high : out;
}

static int hosted_up;                                   // the effect's own page is on the screen (insert's knobs do not come)
static int hosted_place = -1;                           // the place whose effect's page was asked last frame
static int hosted_said;

// Once a frame from the frame function: the effect's own page for place p while its slot's page is wanted, or -1.
static void hosted_page(int p, u32 ms) {
    if (p < 0 || !op1f_rack_page_show || !&op1f_hosted_2 || !is_pack(want[p].type) || !pack_slot[p] || !pack_ready[p]) {
        hosted_said = 1;
        if (hosted_place >= 0) op1f_log(3, LOG_FILE, 34, "insert hosted: the page of track %d slot %c ends", track_of(hosted_place) + 1, letter(hosted_place));
        hosted_up = 0; hosted_place = -1;
        return;
    }
    const Op1fRackEntry* en = rack_entry((unsigned)(want[p].type - PACK0));
    if (!pack_usable(en)) { hosted_up = 0; hosted_place = -1; return; }
    int words[4];
    unsigned count = en->effect->count < 4u ? en->effect->count : 4u;
    for (unsigned i = 0; i < 4u; ++i)
        words[i] = i < count ? word_of_value(en, i, en->effect->params[i].low + (int)(want[p].words[i] >> 16)) : 0;
    int answer = op1f_rack_page_show(&op1f_card_insert, (unsigned)(pack_slot[p] - 1), words);
    if (answer >= 0) {
        for (unsigned i = 0; i < count; ++i) {
            if (!(answer & (1 << i))) continue;
            int v = value_of_word(en, i, (u32)words[i]);
            if (v < 0) continue;
            want[p].words[i] = (u32)(v - en->effect->params[i].low) << 16;
            changed(ms);
        }
    }
    int up = answer >= 0 && (answer & OP1F_HOSTED_PAGE_UP);
    static int last_p = -1;
    int state = answer < 0 ? answer : (answer & (OP1F_HOSTED_PAGE_UP | OP1F_HOSTED_PAGE_READY));   // words changed: not logged
    if (p != last_p || state != hosted_said) {
        last_p = p;
        op1f_log(3, LOG_FILE, 33, "insert hosted: track %d slot %c %s (rack place %d): page_show answers %d", track_of(p) + 1, letter(p),
                 en->effect->head.name, pack_slot[p] - 1, answer);
        hosted_said = state;
    }
    hosted_place = answer >= 0 ? p : -1;
    hosted_up = up;
}

#include "print_engine.h"

extern "C" void insert_frame(const Op1fFrame* now) {
    if (now->bytes < 40u) return;
    u32 fc0 = cycles(), fc_text0 = fc_text, fca = 0, fcb = 0, fcc = 0, fcd = 0;
    if (!started) { started = 1; all_off(); }
    {   // the page's picture (the unit's own letters): asked at the first frames until the base makes it
        static int tries;
        if (!page_doc && tries < 60) {
            ++tries;
            page_doc = op1f_picture(&op1f_card_insert, "insert.svg");
            if (page_doc) text_start_page();
            if (page_doc || tries == 60) op1f_log(page_doc ? 3 : 2, LOG_FILE, 40, "insert page: insert.svg %s (try %d)", page_doc ? "made: the unit's own letters" : "not made: the base's font", tries);
        }
    }
    // A short press opens the chain page. While the help key's overlay goes, the mode is the overlay's, and the base
    // drops an open whose mode changes before its next frame: so it is asked again every OPEN_MS until the page is up.
    // A tap over insert's page goes from a place's page back to the chain, and closes the chain page.
    static int seen_taps, seen_reopen, wish;
    static u32 wish_ms, asked_ms;
    int t_now = taps, r_now = reopen;
    if (t_now != seen_taps || r_now != seen_reopen) {
        int by_tap = t_now != seen_taps;
        seen_taps = t_now;
        seen_reopen = r_now;
        if (by_tap && now->page == &op1f_card_insert) {
            if (list_knob >= 0) list_knob = -1;         // help over the list: back to the chain, nothing changed
            else if (view == VIEW_OWN) view = VIEW_CHAIN;
            else op1f_page_close(&op1f_card_insert);
        } else if (now->page != &op1f_card_insert) {
            if (by_tap) view = VIEW_CHAIN;              // a reopen by the frame function keeps the view it set
            wish = 1; wish_ms = now->ms; asked_ms = now->ms;
        }
    }
    if (wish && (now->page == &op1f_card_insert || now->ms - wish_ms > (u32)OPEN_MOST_MS)) wish = 0;
    if (wish && now->mode == (u32)MODE_TAPE && now->ms - asked_ms >= (u32)OPEN_MS) {
        asked_ms = now->ms;
        op1f_page_show(&op1f_card_insert, page_doc, 0); // insert's picture (else the base's blank page), painted each frame
    }
    if (now->page != &op1f_card_insert) {               // the page is away: nothing is held, no list
        for (int k = 0; k < KNOBS; ++k) held[k] = 0;
        list_knob = -1;
    }
    tape_load();
    limit_frame(now->ms);
    budget_frame();
    valve_frame();
    pack_places_frame();
    stock_frame();
    print_frame(now);
    make_list();
    {   // the packs' effects: each place's instance ready, its values in its own numbers
        static int said_list, last_answer[PLACES];
        if (!said_list) {
            said_list = 1;
            unsigned count = 0;
            const Op1fRackEntry* e = rack_list(&count);
            int usable = 0;
            char paged[96];
            int n = 0, wagons = 0;
            paged[0] = 0;
            for (unsigned i = 0; e && i < count; ++i, e = (const Op1fRackEntry*)((const char*)e + e->bytes)) {
                usable += pack_usable(e);
                if (!pack_usable(e) || !has_wagons(e->effect)) continue;
                ++wagons;
                for (int c = 0; e->effect->head.name[c] && c < 16 && n < (int)sizeof paged - 2; ++c) paged[n++] = e->effect->head.name[c];
                if (n < (int)sizeof paged - 2) paged[n++] = ' ';
                paged[n] = 0;
            }
            op1f_log(3, LOG_FILE, 24, "insert packs: the base lists %u effects, %d offered (layers left out); %d with a page of their own: %s", count, usable, wagons, paged);
        }
        for (int p = 0; p < PLACES; ++p) {
            int type = want[p].type;
            if (!is_pack(type) || over[p] || !pack_slot[p]) { pack_ready[p] = 0; last_answer[p] = 1; continue; }
            const Op1fRackEntry* en = rack_entry((unsigned)(type - PACK0));
            if (!pack_usable(en)) { pack_ready[p] = 0; continue; }
            for (unsigned i = 0; i < (unsigned)PACK_VALUES; ++i) {
                const Op1fParam* pa = &en->effect->params[i < en->effect->count ? i : 0];
                pack_values[p][i] = i < en->effect->count ? pa->low + held_to((int)(want[p].words[i] >> 16), pa->high - pa->low) : 0;
            }
            unsigned which = (unsigned)(pack_slot[p] - 1);
            int key = ((type - PACK0) << 5 | (int)which) + 1;   // the rack place in 5 bits: up to 32 (base 81)
            int hosted = has_wagons(en->effect) && op1f_rack_place && op1f_rack_kept && &op1f_hosted_1;
            if (hosted && placed_key[p] != key) {
                int pa = op1f_rack_place(&op1f_card_insert, which, (unsigned)OP1F_PLACE_NONE, kept_text[p][0] ? kept_text[p] : 0);
                op1f_log(3, LOG_FILE, 35, "insert packs: track %d slot %c %s at rack place %u handed its kept text '%s': answers %d", track_of(p) + 1, letter(p),
                         en->effect->head.name, which, kept_text[p], pa);
                if (pa != OP1F_NOT_NOW) placed_key[p] = key;
            }
#if INSERT_PACKS
            int answer = op1f_rack_ready(&op1f_card_insert, which, (unsigned)(type - PACK0));
#else
            int answer = OP1F_NOT_HERE;
#endif
            if (answer == OP1F_TOO_LARGE && which >= (unsigned)OP1F_RACK_PLACES && rack_cap > OP1F_RACK_PLACES) {
                rack_cap = OP1F_RACK_PLACES;            // four other packs hold places past 7: insert keeps to 8
                op1f_log(2, LOG_FILE, 45, "insert packs: the base has no places past 7 for insert (four packs hold them): 8 rack places, the slots past them show NO PLACE");
            }
            pack_ready[p] = answer == 0;
            if (hosted && answer == 0 && placed_key[p] == key) {
                char got[sizeof kept_text[0]];
                int n = op1f_rack_kept(&op1f_card_insert, which, got, sizeof got);
                if (n > 0) {
                    int same = 1;
                    for (int i = 0; i <= n && i < (int)sizeof got; ++i) if (kept_text[p][i] != got[i]) { same = 0; break; }
                    if (!same) {
                        for (unsigned i = 0; i < sizeof got; ++i) kept_text[p][i] = got[i];
                        changed(now->ms);
                        kept_said_wait[p] = 1;
                    }
                }
                // A line at most every KEPT_SAY_MS a place, with the text as it is then: turning a shift knob on an
                // effect's page changes it every step (the unit, 2026-12-16: 202 lines in a few seconds).
                if (kept_said_wait[p] && (u32)(now->ms - kept_said_ms[p]) >= (u32)KEPT_SAY_MS) {
                    kept_said_wait[p] = 0;
                    kept_said_ms[p] = now->ms;
                    op1f_log(3, LOG_FILE, 36, "insert packs: track %d slot %c %s kept text now '%s'", track_of(p) + 1, letter(p), en->effect->head.name, kept_text[p]);
                }
            }
            if (answer != last_answer[p]) {
                last_answer[p] = answer;
                op1f_log(3, LOG_FILE, 25, "insert packs: track %d slot %c %s (id %d, %u cycles declared): ready answers %d", track_of(p) + 1, letter(p),
                         en->effect->head.name, type - PACK0, en->effect->cycles, answer);
            }
        }
    }
    int track = SELECTED_TRACK;
    {   // the unit's page of a place
        static int seen_ends;
        int ends = page_ends;
        if (ends != seen_ends) { seen_ends = ends; if (fxpage_screen) { fxpage_end(); view = VIEW_CHAIN; ++reopen; } }   // help: back to the chain
        if (fxpage_screen && now->mode != (u32)MODE_TAPE) fxpage_end();   // another mode: the page ends there
        static int seen_turn[2][KNOBS];
        int p = fxpage_place;
        for (int f = 0; f < 2; ++f)
            for (int k = 0; k < KNOBS; ++k) {
                int v = fx_turn[f][k], d = v - seen_turn[f][k];
                seen_turn[f][k] = v;
                if (!d || !fxpage_screen || p < 0 || stock[p].type < 0) continue;
                short d16 = (short)d;
                if (f) d16 = (short)(d16 >> 4);                 // shift: the fine turn, as the sound's controller makes it
                u32* w = &stock[p].words[k];
                STOCK_KNOB_MOVE((u32)(unsigned short)d16, STOCK_KNOB_ROWS + (u32)stock[p].type * 48u + (u32)k * 6u, w);
                want[p].words[k] = *w;
                changed(now->ms);
            }
        // T1 to T4 still reach the tape's controller over a place's page: the page follows the selected track, to the
        // same slot's page of that track (the unit's or insert's), else to the chain page.
        if (fxpage_screen && track != track_of(fxpage_place)) {
            int s = slot_in(fxpage_place);
            int q = track >= 0 && track < tracks_here() ? track * SLOTS + s : -1;
            if (!(q >= 0 && fxpage_open(q))) {
                fxpage_end();
                int type = q >= 0 ? slot_type(want[q].type) : 0;
                if (has_own_page(type)) { view = VIEW_OWN; view_place = q; }
                else view = VIEW_CHAIN;
                ++reopen;
            }
        }
    }
    // A pack's effect's own page over insert's (base 57) counts as insert's page: the frame names the effect's card then.
    int ours = now->page == &op1f_card_insert || (view == VIEW_OWN && hosted_place >= 0 && hosted_place == view_place && now->mode == (u32)MODE_TAPE);
    if (ours && view == VIEW_OWN && track != track_of(view_place)) {    // insert's own page follows too
        int s = slot_in(view_place);
        int q = track >= 0 && track < tracks_here() ? track * SLOTS + s : -1;
        int type = q >= 0 ? slot_type(want[q].type) : 0;
        if (has_own_page(type)) view_place = q;
        else if (type && fxpage_open(q)) { op1f_page_close(&op1f_card_insert); view = VIEW_CHAIN; }
        else view = VIEW_CHAIN;
    }
    if (list_knob >= 0 && track != list_track) list_knob = -1;   // another track: the list closes, nothing changed
    {   // the knob events of insert's page, in order
        static u32 read;
        u32 n = written;
        if (n - read > (u32)EVENTS) read = n - EVENTS;
        for (; read != n; ++read) knob_event(&ring[read % EVENTS], track, now->ms);
    }
    holds_frame(track, now->ms, now->page == &op1f_card_insert);
    if (view == VIEW_OWN && now->page == &op1f_card_insert && !slot_type(want[view_place].type)) view = VIEW_CHAIN;
    hosted_page(view == VIEW_OWN && ours && now->mode == (u32)MODE_TAPE ? view_place : -1, now->ms);
    tape_keep(now->ms);
    if (now->page == &op1f_card_insert && now->canvas) {
        fca = cycles();
        text_begin(1);
        under_panel = page_doc && pr_panel_up();
        shift_now = now->shift;
        cost_hold(1);
        if (view == VIEW_OWN) paint_own(now->canvas, track);
        else if (list_knob >= 0) paint_list(now->canvas, track);
        else paint_chain(now->canvas, track);
        text_layer = 1;                                 // the print's panel and its words lie over the page
        cost_hold(0);
        fcb = cycles();
        print_paint(now->canvas, track);
        fcc = cycles();
        text_layer = 0;
        under_panel = 0;
        text_end();
        fcd = cycles();
    } else if (!now->page && now->canvas && now->mode == (u32)MODE_TAPE && now->screen == (u32)SCREEN_TAPE) mark(now->canvas, track);
    say(now->ms);
    u32 fce = cycles(), all = fce - fc0;
    ++fc_frames;
    if (all > fc_most) fc_most = all;
    if (fca) {                                          // the page shows: its parts (texts counted apart, wherever they ran)
        u32 tx = fc_text - fc_text0;
        u32 pa = fcb - fca, pr = fcc - fcb;
        fc_paint += pa > tx ? pa - tx : 0;              // texts are laid out mostly while painting
        fc_print += pr;
        fc_apply += fcd - fcc;
        fc_rest += all - (fcd - fca);
    } else fc_rest += all;
}
