// The print (bounce in place): a track's chain made part of the track's own audio on the tape. Included into insert.cpp
// after every static the chain uses and before insert_frame.
//
// What the owner meets: on the chain page, shift + click of the grey knob arms a print of the selected track, a second one
// within 4 s starts it. The page shows the progress; any key, a mode key or help ends it and puts the tape back as it was.
// When it is done the track's chain is off (its sound is in the tape) and tape + undo brings the old audio back, and the
// chain with it.
//
// How, with the tape standing, a step a frame on the display thread (a frame's share is governed, below):
//   check   the track's chain can be printed here; or a reason, shown on the page
//   build   the track's stock instances are made anew (their memory zeroed), insert's own states cleared
//   commit  one snapshot, as the unit's own lift takes before it edits (so undo has the old audio)
//   per chunk of the track, in order, the mapped ones and the tail's:
//     read   the firmware's own chunk read (as its lift uses it) into the print's own buffer; no cache slot is assigned
//     run    its 256 blocks through the chain, the chain exactly as op1f_insert_block runs it with every amount settled; the
//            input is the stored words x the tape path's gain (2/pi, measured) x the strip's volume and mute, the output is
//            divided by that gain again, so that the unit's playback of the printed words gives what the chain gave
//     write  the firmware's own chunk write (copy on write onto a new block); cache slots holding that chunk marked stale
//   tail     after the last mapped chunk the chain goes on over silence until its output is silent, writes it into new
//            chunks and joins them onto the clip before them, as the firmware's own join does
//   end      the track's chain off; the snapshot's number kept, so that undo turns the chain on again
// Tracks 5 to 8 (8 tracks 21 or later): 8 tracks serves the same chunk read and write for them, and its strip is read
// from op1f_ext_params. A pack's effect runs through the base's rack; if the rack refuses a block the print stops and undoes.
// Performance rules (the unit shows these, the emulator's unit timing predicts them): a frame's DSP is capped by cycles and the
// cap halves when frames come later than 33 ms; a chunk's read and its write each take a frame of their own; interrupts are
// masked for one block of one effect at a time; the audio thread's hook returns at once (the tape stands).
//
// Threads: the display thread only (frame function, input events consumed there).

typedef i32 (*IntFn0)();
typedef void (*VoidFn0)();
typedef void (*CommitFn)(int min_free, int tag);
typedef unsigned short pr_u16;
typedef i32 (*TapeIoFn)(u32 track, u32 byte_offset, u32 length, void* buffer);
#define PRINT_TAPE_READ ((TapeIoFn)0x8fc21bacu)             // the firmware's own chunk read and write, as its lift and drop use them: no cache slot is touched
#define PRINT_TAPE_WRITE ((TapeIoFn)0x8fc21d1cu)
#define PRINT_COMMIT ((CommitFn)0x8fc23128u)               // stock take_snapshot_ex(min_free, tag): the lift's own first call
typedef void (*UndoFn)(void* first, void* second, int what);
#define PRINT_UNDO ((UndoFn)0x8fc231a4u)                   // stock undo, what tape + 36 calls: (a scratch struct, the next 20 bytes on, 5), seen in the emulator
#define PRINT_TAPE_INDEX ((IntFn0)0x8fc219a8u)
#define PRINT_COUNT_FREE ((IntFn0)0x8fc22804u)             // chunks nothing references
#define PRINT_TAPE_MODE (*(volatile u8*)0x11905a04u)       // 0 stop, 1 record, 2 play
#define PRINT_SNAPSHOT (*(volatile i32*)0x848cff90u)
#define PRINT_RECORDS ((volatile u8*)0x84c68d88u)
#define PRINT_VOLUMES ((volatile i32*)0x11b01eb0u)         // tracks 1 to 4: volumes, pans (+4 words), mute gains (+8 words), Q31
struct PrintSlot { u8 valid, stale, write_pending, pad; pr_u16 dirty_tracks; short logical_chunk; pr_u16 index, pad2; i32 frame_pos; u8* data; PrintSlot* next; PrintSlot* prev; };
#define PRINT_LRU (*(PrintSlot* volatile*)0x848ced58u)
extern "C" i32 __attribute__((weak)) op1f_ext_params[12] asm("op1f_ext_params");     // 8 tracks' strip for 5 to 8 (volumes, pans, mutes), exported from 8 tracks 21: read only
extern "C" volatile u32 __attribute__((weak)) op1f_cache_tracks asm("op1f_cache_tracks");   // 8 tracks: how many tracks a cache slot holds

enum { PR_CLIPS = 64 };
#define PRINT_CLIP_STORE (*(volatile u32*)0x8401ebe4u)           // the pointer to 512 records of 28 bytes: +0 the track, +0x14 the start, +0x18 the stop (frames); a bit map of which are used at +0x3800
enum { PR_CHUNK_BYTES = 0x20000, PR_BLOCKS = 256, PR_CHUNKS = 969, PR_RING = 3, PR_TAIL_MAX = 24, PR_FREE_MARGIN = 12,
       PR_DSP_CAP = 1600000, PR_DSP_START = 1000000, PR_DSP_MIN = 200000, PR_LATE_MS = 33, PR_EARLY_MS = 20, PR_SILENT = 4096, PR_SILENT_BLOCKS = 128, PR_SILENT_LONG = 2800,
       PR_LOAD_MS = 4000, PR_DRAIN_MS = 60, PR_ARM_MS = 4000, PR_MSG_MS = 3500, PR_TAPE_GAIN = 1367130551 /* 2/pi in Q31 */ };
enum { PR_IDLE = 0, PR_ARMED, PR_BUILD, PR_LOAD, PR_WAITLOAD, PR_RUN, PR_STORE, PR_FINISH, PR_ABORTING, PR_DONE };
enum { PRM_NONE = 0, PRM_DONE, PRM_CANCELLED, PRM_MOVING, PRM_DISK, PRM_NOCHAIN, PRM_PAN, PRM_QUIET, PRM_PACK, PRM_UNAVAILABLE, PRM_EMPTY, PRM_NOROOM,
       PRM_NO5TO8, PRM_NOCACHE, PRM_NOTRACK, PRM_LOAD, PRM_TAPE, PRM_MUTED, PRM_CACHE, PRM_PACKRUN };
static const char* const PR_TEXT[] = { "", "PRINTED. TAPE + UNDO BRINGS IT BACK", "CANCELLED: THE TAPE IS AS IT WAS", "THE TAPE MUST STAND STILL", "CLOSE THE DISK MODE FIRST",
    "THIS TRACK'S CHAIN IS OFF OR EMPTY", "PAN THE TRACK TO THE MIDDLE FIRST", "THE TRACK IS TOO QUIET OR MUTED TO PRINT", "A PACK'S EFFECT CANNOT BE PRINTED YET",
    "AN EFFECT HERE IS NOT AVAILABLE", "THE TRACK HOLDS NOTHING", "NO ROOM ON THE TAPE: FREE SOME CHUNKS", "TRACKS 5 TO 8 NEED 8 TRACKS WITH ITS STRIP",
    "NO CACHE FOR THIS TRACK", "NO SUCH TRACK", "A CHUNK WOULD NOT LOAD: STOPPED", "THE TAPE CHANGED: STOPPED", "THE TRACK IS MUTED", "THE TAPE CACHE MOVED: STOPPED", "A PACK'S EFFECT STOPPED RUNNING: STOPPED" };

static struct {
    int state, track, cur, last_mapped, mapped_total, mapped_done, tail_chunks, in_tail, block, msg, snapshot_taken, abort_why, drain_ok;
    int amount[SLOTS], ran[SLOTS], chain_amount, silent_need;
    i32 gain, inverse;
    u8* buffer; PrintSlot* slot; PrintSlot* ring[PR_RING]; u32 ring_ms[PR_RING]; int ring_at, ring_n;
    u32 wait_ms, start_ms, last_ms, armed_ms, msg_ms, dsp_cap, drain_ms, disk;
    int silent_blocks; i32 chunk_peak;
    u32 chunks_done, blocks_done, frames_done, saturated, frames_run, cycles_sum, worst_frame, cap_down, cap_up, worst_gap_ms, written_chunks;
    int armed_track, pack_fail, fresh[SLOTS]; u32 pack_blocks;
    int knob, swallow;                                          // the knob whose shift + hold armed and starts it; its let-go's events still to come (1 press up, 2 click)
    u8 printed[TRACKS], undone[TRACKS]; i32 done_snapshot[TRACKS];
    int probe_chunk[TRACKS]; u32 probe_old[TRACKS], probe_new[TRACKS];   // a print's mark: one mapped chunk it wrote, its block before and after
} pr;
enum { PR_TAIL_RUNS = 8 };
static int pr_tail_first[PR_TAIL_RUNS], pr_tail_last[PR_TAIL_RUNS], pr_tail_n;   // the runs of tail chunks this print wrote (each ends where the chain was silent, or at the next clip)
static i32 pr_dry[2][SAMPLES], pr_out[2][SAMPLES];
static i32 pr_clip_start[PR_CLIPS], pr_clip_stop[PR_CLIPS];
static int pr_clip_n;
// The track's clips, from the unit's clip store: the unit plays a track only inside them, so the print feeds the chain the same.
static void pr_clips_load(int t) {
    pr_clip_n = 0;
    u32 base = PRINT_CLIP_STORE;
    if (base < 0x84000000u || base > 0x8ff00000u) return;
    for (int i = 0; i < 512 && pr_clip_n < PR_CLIPS; ++i) {
        if (!(((volatile u8*)(base + 0x3800u))[i >> 3] & (1u << (i & 7)))) continue;
        volatile i32* r = (volatile i32*)(base + (u32)i * 28u);
        if (r[0] != t) continue;
        pr_clip_start[pr_clip_n] = r[5]; pr_clip_stop[pr_clip_n] = r[6]; ++pr_clip_n;
    }
}
// 0 no frame of [first, first + 63] is in a clip, 1 every frame is, 2 some are
static int pr_coverage(i32 first) {
    i32 last = first + SAMPLES - 1;
    int any = 0;
    for (int c = 0; c < pr_clip_n; ++c) {
        if (pr_clip_start[c] <= first && last < pr_clip_stop[c]) return 1;
        if (pr_clip_start[c] <= last && first < pr_clip_stop[c]) any = 1;
    }
    return any ? 2 : 0;
}
static inline int pr_in_clip(i32 frame) { for (int c = 0; c < pr_clip_n; ++c) if (pr_clip_start[c] <= frame && frame < pr_clip_stop[c]) return 1; return 0; }
typedef i32 (*ClipAddFn)(void* store, void* record);
typedef void* (*PtrFn0)(void);
#define PRINT_CLIPS_STORE ((PtrFn0)0x8d4ed944u)                 // the live snapshot's clip store
#define PRINT_CLIP_ADD ((ClipAddFn)0x8d4ee574u)                 // (store, record of 7 words) < 0 failed: sets the used bit, the free count and the tape document's clip list
typedef void (*ClipRemoveFn)(void* store, i32 id);
#define PRINT_CLIP_REMOVE ((ClipRemoveFn)0x8d4eef00u)           // (store, id): drops the clip's record and its row in the tape document
// Each run of tail chunks is joined onto the clip before it, the way the firmware's own join (shift + split at a clip edge) does it: both records removed, one added that runs from the first's start to the
// run's end, with the first's start-side crossfade entries (words 1 and 3 after the track) kept and the end-side ones (2 and 4) cleared, so the tape screen shows one clip and the audio is not crossfaded at the old end.
// A run with no clip before it gets a clip of its own.
static void pr_add_tail_clips(int t) {
    for (int n = 0; n < pr_tail_n; ++n) {
        pr_clips_load(t);                                       // again for each run: the run before may have joined a clip
        i32 end = (pr_tail_last[n] + 1) * 16384, start = -1;
        for (int c = 0; c < pr_clip_n; ++c) if (pr_clip_stop[c] <= pr_tail_first[n] * 16384 && pr_clip_stop[c] > start) start = pr_clip_stop[c];
        if (start < 0 || start >= end) { op1f_log(3, LOG_FILE, 68, "print: tail run %d (chunks %d to %d) has no clip before it: no clip made", n, pr_tail_first[n], pr_tail_last[n]); continue; }
        void* store = PRINT_CLIPS_STORE();
        u32 base = (u32)store;
        int id = -1;
        for (int i = 0; i < 512; ++i) {                          // the clip that ends where the run starts
            if (!(((volatile u8*)(base + 0x3800u))[i >> 3] & (1u << (i & 7)))) continue;
            volatile i32* r = (volatile i32*)(base + (u32)i * 28u);
            if (r[0] == t && r[6] == start) { id = i; break; }
        }
        i32 rec[7] = { t, -1, -1, -1, -1, start, end };
        i32 keep[7] = { 0, 0, 0, 0, 0, 0, 0 };
        if (id >= 0) {
            volatile i32* r = (volatile i32*)(base + (u32)id * 28u);
            for (int k = 0; k < 7; ++k) keep[k] = r[k];
            rec[1] = r[1]; rec[3] = r[3]; rec[5] = r[5];
            PRINT_CLIP_REMOVE(store, id);
        }
        i32 got = PRINT_CLIP_ADD(store, rec);
        if (got < 0 && id >= 0) got = PRINT_CLIP_ADD(store, keep);   // the joined record was refused: the clip that was there comes back as it was
        op1f_log(3, LOG_FILE, 68, "print: tail run %d (chunks %d to %d): %s on track %d from %d to %d, answer %d", n, pr_tail_first[n], pr_tail_last[n], id >= 0 ? "clip joined" : "clip made", t + 1, rec[5], end, got);
    }
}
static u32 pr_undo_room[16];
static i32 pr_dbg;                                              // test builds: the OR of what slot B added, this chunk
#ifdef PRINT_TEST_AUTO_MS
static u32 pr_test_done;
#endif

static inline i32 pr_mul16(i32 a) { i32 r = shl3_s(a); return add_s(r, r); }
static u32 pr_phys(int track, int chunk) {                     // the live map's block of a chunk, 0xffff none (tracks 1 to 4)
    return *(volatile pr_u16*)(PRINT_RECORDS + PRINT_SNAPSHOT * 22160 + (track & 3) * 1938 + chunk * 2);
}
extern "C" const pr_u16* __attribute__((weak)) op1f_ext_map(i32 record, i32 track) asm("op1f_ext_map");   // 8 tracks: the map of an extension track
static int pr_mapped(int track, int chunk) {
    if (track < STOCK_TRACKS) return pr_phys(track, chunk) != 0xffffu;
    if (!&op1f_ext_map) return 0;
    const pr_u16* m = op1f_ext_map(PRINT_SNAPSHOT, track - STOCK_TRACKS);
    return m && m[chunk] != 0xffffu;
}
static u32 pr_block(int track, int chunk) {                   // the live map's block of a chunk, any track, 0xffff none
    if (track < STOCK_TRACKS) return pr_phys(track, chunk);
    if (!&op1f_ext_map) return 0xffffu;
    const pr_u16* m = op1f_ext_map(PRINT_SNAPSHOT, track - STOCK_TRACKS);
    return m ? m[chunk] : 0xffffu;
}
static u32 pr_recip24(u32 g) {                                 // 2^55 / g, g in Q31 and at least 2^27: bit by bit, no division
    u32 q = 0, r = 0;
    for (int bit = 55; bit >= 0; --bit) { r = (r << 1) | (bit == 55 ? 1u : 0u); q <<= 1; if (r >= g) { r -= g; q |= 1u; } }
    return q;
}
static inline int pr_active() { return pr.state >= PR_BUILD && pr.state <= PR_ABORTING; }
static void pr_say(int msg, u32 ms) { pr.msg = msg; pr.msg_ms = ms; }

// One block of the track through the chain, in pr_dry (left, right) -> pr_out; answers the OR of the output's magnitudes.
static i32 pr_block(int t) {
    i32* d[2] = { pr_dry[0], pr_dry[1] };
    i32* x[2] = { 0, 0 };
    for (int s = 0; s < SLOTS; ++s) {
        int p = t * SLOTS + s;
        if (!pr.ran[s]) continue;
        Slot* sl = &slot[p];
        int pack = is_pack(sl->type);
        const Effect* fx = &EFFECTS[pack ? 0 : sl->type];
        i32* y[2] = { room[t][s][0], room[t][s][1] };
        const i32* in[2] = { x[0] ? x[0] : d[0], x[1] ? x[1] : d[1] };
        for (int i = 0; i < SAMPLES; ++i) { y[0][i] = in[0][i]; y[1][i] = in[1][i]; }
        if (pack) {                                              // through the base's rack from this thread; no interrupt, so the audio thread cannot inflate the base's timing of the effect
            int which = pack_slot[p] - 1;
            if (!pack_ready[p] || which < 0) pr.pack_fail = 1;
            else {
                int v[PACK_VALUES];
                for (int i = 0; i < PACK_VALUES; ++i) v[i] = pack_values[p][i];
                Op1fRackRun run = { (unsigned)sizeof(Op1fRackRun), (unsigned)(sl->type - PACK0), (unsigned)OP1F_RACK_VALUES, (unsigned)SAMPLES, y[0], y[1], v, 1u, pr.fresh[s] ? 1u : 0u };
                u32 mask;
                asm volatile("cli %0;" : "=d"(mask) : : "memory");
                int answer = op1f_rack_run(&op1f_card_insert, (unsigned)which, &run);
                asm volatile("sti %0;" : : "d"(mask) : "memory");
                if (answer != 0) pr.pack_fail = 1; else { pr.fresh[s] = 0; ++pr.pack_blocks; }
            }
        } else if (fx->stock >= 0) {
            u32 mask;
            asm volatile("cli %0;" : "=d"(mask) : : "memory");
            stock_call(&stock[p], stock[p].obj, y[0], y[1]);
            asm volatile("sti %0;" : : "d"(mask) : "memory");
        } else {
            int a = held_to(want[p].a, fx->most_a), b = held_to(want[p].b, fx->most_b);
            for (int side = 0; side < 2; ++side) fx->run(sl->state[side], in[side], y[side], a, b);
        }
        for (int side = 0; side < 2; ++side) { blend(y[side], in[side], pr.amount[s], pr.amount[s]); x[side] = y[side]; }
#ifdef PRINT_TEST_AUTO_MS
        if (s == 1) for (int i = 0; i < SAMPLES; ++i) { i32 dd = sub_s(y[0][i], in[0][i]); pr_dbg |= dd ^ (dd >> 31); }
#endif
    }
    i32 all = 0;
    for (int side = 0; side < 2; ++side) {
        i32* w = x[side] ? x[side] : d[side];
        if (x[side]) blend(w, d[side], pr.chain_amount, pr.chain_amount);
        for (int i = 0; i < SAMPLES; ++i) {
            i32 v = pr_mul16(mult_t(w[i], (i32)(((u32)pr.inverse) << 3)));
            if (v == (i32)0x7fffffff || v == (i32)0x80000000) ++pr.saturated;
            pr_out[side][i] = v;
            all |= v ^ (v >> 31);
        }
    }
    return all;
}

static void pr_reset_instances(int t) {                        // every instance of the track from silence again (a gap)
    for (int s = 0; s < SLOTS; ++s) {
        int p = t * SLOTS + s;
        forget(&slot[p]);
        pr.fresh[s] = 1;
        if (pr.ran[s] && !is_pack(slot[p].type) && EFFECTS[slot[p].type].stock >= 0) { stock[p].pending = 0; if (stock[p].obj) { stock[p].obj = 0; stock[p].type = -2; } else stock[p].type = -1; }
    }
}
static int pr_instances_ready(int t) {
    for (int s = 0; s < SLOTS; ++s) {
        int p = t * SLOTS + s;
        if (!pr.ran[s] || is_pack(slot[p].type) || EFFECTS[slot[p].type].stock < 0) continue;
        if (!stock[p].obj || stock[p].type != EFFECTS[slot[p].type].stock) return 0;
    }
    return 1;
}

// What the track's strip does: the gain, or a reason. Tracks 1 to 4 read the firmware's words, 5 to 8 8 tracks' (when it gives them).
static int pr_strip(int t, i32* gain) {
    i32 volume, pan, mute;
    if (t < STOCK_TRACKS) { volume = PRINT_VOLUMES[t]; pan = PRINT_VOLUMES[4 + t]; mute = PRINT_VOLUMES[8 + t]; }
#ifdef PRINT_TEST_ASSUME_UNITY_EXT
    else { volume = 0x7fffffff; pan = 0; mute = 0x7fffffff; }
#else
    else if (&op1f_ext_params) { volume = op1f_ext_params[t - STOCK_TRACKS]; pan = op1f_ext_params[4 + t - STOCK_TRACKS]; mute = op1f_ext_params[8 + t - STOCK_TRACKS]; }
    else return PRM_NO5TO8;
#endif
    if (pan != 0) return PRM_PAN;
    if (mute == 0) return PRM_MUTED;
    i32 v = mult_t(volume, mute);
    if (v < 0x10000000) return PRM_QUIET;                      // quieter than 1/8: the inverse gain would be too large
    *gain = mult_t(PR_TAPE_GAIN, v);
    return 0;
}

// Whether the track's chain can be printed now; 0 or a reason. Fills the chain's description when `fill`.
static int pr_check(int t, int fill) {
    if (t < 0 || t >= tracks_here()) return PRM_NOTRACK;
    if (PRINT_TAPE_MODE != 0 || PRINT_TAPE_INDEX() < 0) return PRM_MOVING;
    if (pr.disk) return PRM_DISK;
    if (t >= STOCK_TRACKS && (!&op1f_cache_tracks || op1f_cache_tracks < (u32)TRACKS)) return PRM_NOCACHE;
    if (!chain[t].on || chain[t].amount == 0) return PRM_NOCHAIN;
    i32 gain = 0;
    int why = pr_strip(t, &gain);
    if (why) return why;
    int any = 0;
    int ran[SLOTS], amount[SLOTS];
    for (int s = 0; s < SLOTS; ++s) {
        int p = t * SLOTS + s;
        int type = slot_type(want[p].type);
        ran[s] = 0;
        amount[s] = held_to(want[p].amount, AMOUNT_MOST) << 4;
        if (type == 0 || !heard(p) || amount[s] == 0 || over[p]) continue;      // bypassed, or another slot alone: not printed
        if (is_pack(type)) { if (!pack_ready[p] || pack_slot[p] <= 0) return PRM_UNAVAILABLE; }       // a pack's effect runs through the base's rack, at the place the frame function made ready
        else        if (EFFECTS[type].stock >= 0 && stock_of(type) < 0) return PRM_UNAVAILABLE;
        ran[s] = 1;
        any = 1;
    }
    if (!any) return PRM_NOCHAIN;
    int mapped = 0, last = -1;
    for (int c = 0; c < PR_CHUNKS; ++c) if (pr_mapped(t, c)) { ++mapped; last = c; }
#ifdef PRINT_TEST_LOG
    if (!mapped && t >= STOCK_TRACKS && &op1f_ext_map) { const pr_u16* m = op1f_ext_map(PRINT_SNAPSHOT, t - STOCK_TRACKS); u32 nz = 0; if (m) for (int c = 0; c < PR_CHUNKS; ++c) if (m[c] != 0xffffu) ++nz; op1f_log(3, LOG_FILE, 71, "print: ext map of track %d at %p, snapshot %d: %u used, first %u %u %u", t + 1, m, (int)PRINT_SNAPSHOT, nz, m ? m[0] : 0u, m ? m[1] : 0u, m ? m[2] : 0u);
        for (int e = 0; e < 4; ++e) { const pr_u16* q = op1f_ext_map(PRINT_SNAPSHOT, e); u32 used = 0; int firstc = -1; if (q) for (int c = 0; c < PR_CHUNKS; ++c) if (q[c] != 0xffffu) { ++used; if (firstc < 0) firstc = c; } op1f_log(3, LOG_FILE, 72, "print: ext track %d: %u chunk(s), first at %d", e + 5, used, firstc); } }
#endif
    if (!mapped) return PRM_EMPTY;
    int free_now = (int)PRINT_COUNT_FREE();
    if (free_now < mapped + PR_FREE_MARGIN) return PRM_NOROOM;   // the old chunks stay for undo: the print needs as many new ones
    if (fill) {
        pr.gain = gain;
        pr.inverse = (i32)pr_recip24((u32)gain);
        pr.chain_amount = held_to(chain[t].amount, AMOUNT_MOST) << 4;
        for (int s = 0; s < SLOTS; ++s) { pr.ran[s] = ran[s]; pr.amount[s] = amount[s]; if (ran[s]) slot[t * SLOTS + s].type = slot_type(want[t * SLOTS + s].type); }
        pr.mapped_total = mapped;
        pr.last_mapped = last;
        pr.silent_need = PR_SILENT_BLOCKS;                       // a tail is over when the output has been silent this long: longer for effects that echo after a pause
        for (int s = 0; s < SLOTS; ++s) if (ran[s]) { int ty = slot_type(want[t * SLOTS + s].type); int st = is_pack(ty) ? 0 : EFFECTS[ty].stock; if (is_pack(ty) || st == 0 || st == 1 || st == 4 || st == 5 || st == 6 || st == 7) pr.silent_need = PR_SILENT_LONG; }     // a pack's effect may echo: its tail is waited for as long as a delay's
    }
    return 0;
}

static void pr_finish_state(u32 ms) {
    if (pr.track >= 0 && pr.track < TRACKS) pr_reset_instances(pr.track);       // the track's effects start from silence again: the print's state is not the tape's
    pr.state = PR_DONE;
    print_busy = 0;
    pr.slot = 0;
    for (int i = 0; i < PR_RING; ++i) pr.ring[i] = 0;
    pr_say(pr.abort_why ? pr.abort_why : PRM_DONE, ms);
}

static void pr_summary(const char* what, u32 ms) {
    u32 span = ms - pr.start_ms;
    u32 mean = pr.frames_run ? divided(pr.cycles_sum, pr.frames_run) : 0;
    op1f_log(3, LOG_FILE, 60, "print: track %d %s: %u chunk(s) run (%d mapped, %d of the tail), %u written, %u block(s), %u held at full scale, %u ms; frames %u: mean %u most %u cycles, widest gap %u ms, cap %u (down %u up %u)",
             pr.track + 1, what, pr.chunks_done, pr.mapped_done, pr.tail_chunks, pr.written_chunks, pr.blocks_done, pr.saturated, span, pr.frames_run, mean, pr.worst_frame, pr.worst_gap_ms, pr.dsp_cap, pr.cap_down, pr.cap_up);
}

static void pr_abort(int why, u32 ms) {                        // the print ends; what was written is undone once the writes are done
    if (!pr_active() || pr.state == PR_ABORTING) return;
    pr.abort_why = why;
    if (pr.slot && !pr.slot->write_pending && !pr.slot->dirty_tracks) pr.slot->stale = 1;   // a half-run chunk must not stay in the cache as the tape's
    pr.state = PR_ABORTING;
    pr.drain_ms = ms;
    pr.drain_ok = 0;
    op1f_log(3, LOG_FILE, 64, "print: track %d is stopped (%d) at chunk %d", pr.track + 1, why, pr.cur);
}


static void pr_start(int t, u32 ms) {
    if (pr_check(t, 1)) return;
    pr.track = t;
    pr_tail_n = 0; pr.pack_fail = 0; pr.pack_blocks = 0;
    pr.printed[t] = 0; pr.undone[t] = 0; pr.probe_chunk[t] = -1;   // a new print takes over from an older one's undo and redo
    pr.state = PR_BUILD;
    pr.cur = -1; pr.block = 0; pr.mapped_done = 0; pr.tail_chunks = 0; pr.in_tail = 0; pr.silent_blocks = 0; pr.snapshot_taken = 0; pr.abort_why = 0;
    pr.chunks_done = pr.blocks_done = pr.frames_done = pr.saturated = pr.frames_run = pr.cycles_sum = pr.worst_frame = pr.cap_down = pr.cap_up = pr.worst_gap_ms = pr.written_chunks = 0;
    pr.dsp_cap = PR_DSP_START;
    pr.start_ms = ms; pr.last_ms = ms; pr.slot = 0; pr.ring_at = 0; pr.ring_n = 0;
    for (int i = 0; i < PR_RING; ++i) { pr.ring[i] = 0; pr.ring_ms[i] = 0; }
    if (!pr.buffer) { u8* raw = (u8*)STOCK_MALLOC(0, PR_CHUNK_BYTES + 32); if (raw) pr.buffer = (u8*)(((u32)raw + 31u) & ~31u); }
    print_busy = 1;
    pr_clips_load(t);
#ifdef PRINT_TEST_AUTO_MS
    for (int c = 0; c < pr_clip_n; ++c) op1f_log(3, LOG_FILE, 68, "print: clip %d: frames %d to %d", c, pr_clip_start[c], pr_clip_stop[c]);
#endif
    pr_reset_instances(t);
    pr.msg = PRM_NONE;
    op1f_log(3, LOG_FILE, 61, "print: track %d starts: %d mapped chunk(s) up to %d, gain %d, inverse %d, chain amount %d, slots A %d/%d B %d/%d C %d/%d D %d/%d (type/amount), %d chunks free",
             t + 1, pr.mapped_total, pr.last_mapped, pr.gain, pr.inverse, pr.chain_amount,
             pr.ran[0] ? slot[t * SLOTS].type : 0, pr.amount[0], pr.ran[1] ? slot[t * SLOTS + 1].type : 0, pr.amount[1],
             pr.ran[2] ? slot[t * SLOTS + 2].type : 0, pr.amount[2], pr.ran[3] ? slot[t * SLOTS + 3].type : 0, pr.amount[3], (int)PRINT_COUNT_FREE());
static_assert(SLOTS == 4, "the print's start line names four slots");
}

// The gesture and every key while a print is up. Answers 1 when the event is taken. A click of a knob arrives as four events
// (its press down and up, then its click down and up); the grey knob's own are never a cancel, and no key's release is.
static int pr_input(const KnobEvent* e, int track, u32 ms) {
#ifdef PRINT_TEST_LOG
    op1f_log(3, LOG_FILE, 69, "print: input what %u key %u shift %u turn %d, track %d, view %d, list %d", e->what, e->key, e->shift, e->turn, track, view, list_knob);
#endif
    (void)track;
    int is_up = e->what == (u32)OP1F_UP;
    int mine = e->key == (u32)(CLICK0 + pr.knob) || e->key == (u32)(PRESS0 + pr.knob);
    if (pr.swallow) {                                            // the starting hold's let-go: its press up, then the base's click
        if (mine && e->key == (u32)(PRESS0 + pr.knob) && is_up) { pr.swallow = 2; return 1; }
        if (mine && pr.swallow == 2 && e->key == (u32)(CLICK0 + pr.knob)) { if (is_up) pr.swallow = 0; return 1; }
        if (mine && pr.swallow == 1) return 1;
        pr.swallow = 0;
    }
    if (pr_active()) {
        if (is_up || ms - pr.start_ms < 700u) return 1;          // releases, and a guard after the start
        pr_abort(PRM_CANCELLED, ms);
        return 1;
    }
    if (pr.state == PR_ARMED) {
        if (mine || is_up) return 0;                             // the arming knob's events go on: its second hold starts the print
        pr.state = PR_IDLE;                                      // any other key: cancelled, and the key is taken
        return 1;
    }
    return 0;
}

// The print's gesture (insert.cpp's CONTROLS: shift + hold grey): the first arms (PR_ARM_MS), the same again on the same
// track and knob starts the print.
static void pr_gesture(int track, int knob, u32 ms) {
    if (pr_active()) return;
    if (pr.state == PR_ARMED && track == pr.armed_track && knob == pr.knob && ms - pr.armed_ms < (u32)PR_ARM_MS) {
        pr.state = PR_IDLE;
        pr_start(track, ms);
        if (pr_active()) pr.swallow = 1;
        return;
    }
    int why = pr_check(track, 0);
#ifdef PRINT_TEST_LOG
    op1f_log(3, LOG_FILE, 70, "print: arm asked, track %d: check says %d (%s)", track + 1, why, PR_TEXT[why]);
#endif
    pr.state = PR_IDLE;
    if (why) { pr_say(why, ms); return; }
    pr.state = PR_ARMED; pr.armed_ms = ms; pr.armed_track = track; pr.knob = knob; pr.msg = PRM_NONE;
}
static void pr_disarm() { if (pr.state == PR_ARMED) pr.state = PR_IDLE; }
static int pr_panel_up() { return pr.state == PR_ARMED || pr_active(); }

static void print_frame(const Op1fFrame* now) {
    u32 ms = now->ms;
    pr.disk = now->disk;
    if (pr.msg && ms - pr.msg_ms > (u32)PR_MSG_MS) pr.msg = PRM_NONE;
    if (pr.state == PR_ARMED && (ms - pr.armed_ms > (u32)PR_ARM_MS || now->page != &op1f_card_insert)) pr.state = PR_IDLE;
    if (pr.state == PR_DONE) pr.state = PR_IDLE;
    // undo and redo of a print: the chain comes back on with the old audio, and goes off with the new
    for (int t = 0; t < TRACKS; ++t) {
        if (!pr.printed[t]) continue;
        // Which audio is live is read from the map, not from the snapshot's number: once the unit's 8 undo steps are full,
        // a new step drops the oldest and the number stays at the top, so several prints would share one number.
        i32 snap = PRINT_SNAPSHOT;
        if (pr.probe_chunk[t] < 0) continue;
        u32 now_block = pr_block(t, pr.probe_chunk[t]);
        if (now_block == pr.probe_old[t] && !pr.undone[t]) { pr.undone[t] = 1; chain[t].on = 1; changed(ms); op1f_log(3, LOG_FILE, 65, "print: track %d undone (snapshot %d): its chain is on again", t + 1, snap); }
        else if (now_block == pr.probe_new[t] && pr.undone[t]) { pr.undone[t] = 0; chain[t].on = 0; changed(ms); op1f_log(3, LOG_FILE, 66, "print: track %d redone: its chain is off", t + 1); }
    }
#ifdef PRINT_TEST_AUTO_MS
    if (!pr_test_done && ms >= (u32)PRINT_TEST_AUTO_MS && have_tape && pr.state == PR_IDLE) {
        pr_test_done = 1;
        int why = pr_check(PRINT_TEST_TRACK, 0);
        if (why) op1f_log(2, LOG_FILE, 62, "print: track %d not started: %s", PRINT_TEST_TRACK + 1, PR_TEXT[why]);
        else pr_start(PRINT_TEST_TRACK, ms);
    }
#endif
#ifdef PRINT_TEST_LOG
    {   // test builds: the clip list of every track every 2 s, to see what an edit, a print or an undo does to it
        static u32 clip_ms;
        if (ms - clip_ms >= 2000u && ms > 8000u) {
            clip_ms = ms;
            u32 base = PRINT_CLIP_STORE; int n[4] = { 0, 0, 0, 0 }; i32 sum[4] = { 0, 0, 0, 0 };
            if (base >= 0x84000000u && base < 0x8ff00000u)
                for (int i = 0; i < 512; ++i) {
                    if (!(((volatile u8*)(base + 0x3800u))[i >> 3] & (1u << (i & 7)))) continue;
                    volatile i32* r = (volatile i32*)(base + (u32)i * 28u);
                    if (r[0] >= 0 && r[0] < 4) { ++n[r[0]]; sum[r[0]] += r[5] / 1024 + r[6] / 1024; }
                }
            op1f_log(3, LOG_FILE, 73, "print: clips per track %d %d %d %d (sums %d %d %d %d), snapshot %d, print state %d", n[0], n[1], n[2], n[3], sum[0], sum[1], sum[2], sum[3], (int)PRINT_SNAPSHOT, pr.state);
            if (&op1f_ext_map) { const pr_u16* m = op1f_ext_map(PRINT_SNAPSHOT, 0); if (m) op1f_log(3, LOG_FILE, 75, "print: track 5 map: chunks 0 to 3 at %d %d %d %d, snapshot %d, live free %d", (int)m[0], (int)m[1], (int)m[2], (int)m[3], (int)PRINT_SNAPSHOT, (int)PRINT_COUNT_FREE()); }
        }
    }
#endif
    if (!pr_active()) return;
    u32 gap = ms - pr.last_ms;
    pr.last_ms = ms;
    if (gap > pr.worst_gap_ms && pr.frames_run) pr.worst_gap_ms = gap;
    if (pr.frames_run) {                                       // the governor: late frames halve the DSP's share, early ones give it back
        if (gap > (u32)PR_LATE_MS && pr.dsp_cap > (u32)PR_DSP_MIN) { pr.dsp_cap = pr.dsp_cap >> 1; if (pr.dsp_cap < (u32)PR_DSP_MIN) pr.dsp_cap = PR_DSP_MIN; ++pr.cap_down; }
        else if (gap < (u32)PR_EARLY_MS && pr.dsp_cap < (u32)PR_DSP_CAP) { pr.dsp_cap += pr.dsp_cap >> 2; if (pr.dsp_cap > (u32)PR_DSP_CAP) pr.dsp_cap = PR_DSP_CAP; ++pr.cap_up; }
    }
    if (pr.state != PR_ABORTING) {
        if (PRINT_TAPE_MODE != 0) { pr_abort(PRM_MOVING, ms); }
#ifndef PRINT_TEST_AUTO_MS
        else if (now->page != &op1f_card_insert) { pr_abort(PRM_CANCELLED, ms); }      // the page closed: the owner left
#endif
        else if (load_told) { pr.snapshot_taken = 0; pr.abort_why = PRM_TAPE; pr_summary("stopped: the tape changed", ms); pr_finish_state(ms); return; }
    }
    u32 begin = cycles();
    int t = pr.track;
    if (pr.state == PR_ABORTING) {                               // nothing waits to be written: every write of the print was the firmware's own function's, one at a time
        if (pr.snapshot_taken && pr.chunks_done) { for (int i = 0; i < 16; ++i) pr_undo_room[i] = 0; PRINT_UNDO(pr_undo_room, pr_undo_room + 5, 5); op1f_log(3, LOG_FILE, 67, "print: track %d: the unit's undo called (snapshot now %d)", t + 1, (int)PRINT_SNAPSHOT); }
        pr_summary("stopped", ms);
        pr_finish_state(ms);
        return;
    }
    if (pr.state == PR_BUILD) {
        if (!pr_instances_ready(t)) return;                      // stock_frame builds them (and warms grid, spring, mother)
        if (!pr.snapshot_taken) { PRINT_COMMIT(0, -1); pr.snapshot_taken = 1; }
        if (pr.cur < 0) for (int c = 0; c < PR_CHUNKS; ++c) if (pr_mapped(t, c)) { pr.cur = c; break; }     // the first run; after a gap cur is the next run's
        pr.state = PR_LOAD;
    }
    if (pr.state == PR_LOAD) {                                   // the chunk read by the firmware's own function (zeros for a chunk nothing is mapped to), into the print's own buffer
        if (!pr.buffer) { pr_abort(PRM_LOAD, ms); return; }
        i32 got = PRINT_TAPE_READ((u32)t, (u32)pr.cur << 17, PR_CHUNK_BYTES, pr.buffer);
        if (got < 0) { pr_abort(PRM_LOAD, ms); return; }
        pr.block = 0; pr.chunk_peak = 0; pr.state = PR_RUN;
        return;
    }
    if (pr.state == PR_RUN) {
        i32* w = (i32*)pr.buffer;
        while (pr.block < PR_BLOCKS && cycles() - begin < pr.dsp_cap) {
            i32* b = w + pr.block * 128;                         // 64 frames, left and right interleaved
            i32 first = pr.cur * 16384 + pr.block * SAMPLES;
            int cover = pr_clip_n ? pr_coverage(first) : 1;
            for (int i = 0; i < SAMPLES; ++i) {
                int in = cover == 1 || (cover == 2 && pr_in_clip(first + i));
                pr_dry[0][i] = in ? mult_t(b[2 * i], pr.gain) : 0;
                pr_dry[1][i] = in ? mult_t(b[2 * i + 1], pr.gain) : 0;
            }
            i32 all = pr_block(t);
            if (pr.pack_fail) { pr_abort(PRM_PACKRUN, ms); return; }
            if (pr.in_tail && pr.tail_chunks + 1 >= PR_TAIL_MAX) {       // the last chunk the tail may have: faded out, so the cut is not heard
                i32 g = (i32)((u32)(PR_BLOCKS - pr.block) << 23);
                for (int i = 0; i < SAMPLES; ++i) { b[2 * i] = mult_t(pr_out[0][i], g); b[2 * i + 1] = mult_t(pr_out[1][i], g); }
            } else
                for (int i = 0; i < SAMPLES; ++i) { b[2 * i] = pr_out[0][i]; b[2 * i + 1] = pr_out[1][i]; }
            pr.chunk_peak |= all;
            if (all < (i32)PR_SILENT) { if (pr.silent_blocks < 1000000) ++pr.silent_blocks; } else pr.silent_blocks = 0;
            ++pr.block; ++pr.blocks_done; pr.frames_done += SAMPLES;
        }
        if (pr.block >= PR_BLOCKS) pr.state = PR_STORE;
    } else if (pr.state == PR_STORE) {                           // the chunk written by the firmware's own function (copy on write onto a new block), in a frame of its own
        int mapped = pr_mapped(t, pr.cur);
        if (mapped || pr.chunk_peak >= (i32)PR_SILENT) {         // a mapped chunk, or a tail that still sounds: a silent tail's end is left unmapped
            u32 before = mapped && pr.probe_chunk[t] < 0 ? pr_block(t, pr.cur) : 0xffffu;
            i32 put = PRINT_TAPE_WRITE((u32)t, (u32)pr.cur << 17, PR_CHUNK_BYTES, pr.buffer);
            if (put < 0) { pr_abort(PRM_LOAD, ms); return; }
            if (before != 0xffffu) { pr.probe_chunk[t] = pr.cur; pr.probe_old[t] = before; }   // its new block is read when the print ends
            for (PrintSlot* k = PRINT_LRU; k; k = k->next) if (k->logical_chunk == pr.cur) k->stale = 1;     // the cache reads the chunk again, as after the firmware's own edits
            ++pr.written_chunks;
            if (pr.in_tail) {
                if (pr_tail_n > 0 && pr_tail_last[pr_tail_n - 1] == pr.cur - 1) pr_tail_last[pr_tail_n - 1] = pr.cur;
                else if (pr_tail_n < PR_TAIL_RUNS) { pr_tail_first[pr_tail_n] = pr.cur; pr_tail_last[pr_tail_n] = pr.cur; ++pr_tail_n; }
            }
        }
            ++pr.chunks_done;
            if (pr.in_tail) ++pr.tail_chunks; else ++pr.mapped_done;
#ifdef PRINT_TEST_AUTO_MS
            op1f_log(3, LOG_FILE, 63, "print: chunk %d %s, %u run, peak %d, slot B added %d, silent run %d blocks", pr.cur, mapped ? "run" : "tail run", pr.chunks_done, (int)(pr.chunk_peak >> 16), (int)(pr_dbg >> 16), pr.silent_blocks); pr_dbg = 0;
#else
            if (pr.chunks_done <= 2 || (pr.chunks_done & 15) == 0)
                op1f_log(3, LOG_FILE, 63, "print: chunk %d %s, %u run, %u held at full scale, silent run %d blocks", pr.cur, mapped ? "run" : "tail run", pr.chunks_done, pr.saturated, pr.silent_blocks);
#endif
            // the next chunk: the next mapped one, or the tail's, or the next run after a gap
            int next = pr.cur + 1, found = -1, tail = 0;
            if (next < PR_CHUNKS) {
                if (pr_mapped(t, next)) { found = next; }
                else if (pr.silent_blocks < pr.silent_need && pr.tail_chunks < PR_TAIL_MAX && (int)PRINT_COUNT_FREE() > PR_FREE_MARGIN / 2) { found = next; tail = 1; }
                else {
                    for (int c = next; c < PR_CHUNKS; ++c) if (pr_mapped(t, c)) { found = c; break; }
                    if (found >= 0) {
#ifndef PRINT_TEST_NO_RESET
                        pr_reset_instances(t);
#endif
                        pr.silent_blocks = 0; pr.state = PR_BUILD; pr.cur = found; pr.in_tail = 0; return; }
                }
            }
            if (found < 0) { pr.state = PR_FINISH; }
            else { pr.cur = found; pr.in_tail = tail; pr.state = PR_LOAD; }
    } else if (pr.state == PR_FINISH) {
        chain[t].on = 0;
        pr_add_tail_clips(t);
        pr.printed[t] = 1; pr.undone[t] = 0; pr.done_snapshot[t] = PRINT_SNAPSHOT;
        if (pr.probe_chunk[t] >= 0) {
            pr.probe_new[t] = pr_block(t, pr.probe_chunk[t]);
            if (pr.probe_new[t] == 0xffffu || pr.probe_new[t] == pr.probe_old[t]) pr.probe_chunk[t] = -1;
        }
        op1f_log(3, LOG_FILE, 76, "print: track %d marked by chunk %d: block %u before, %u after", t + 1, pr.probe_chunk[t], (unsigned)pr.probe_old[t], (unsigned)pr.probe_new[t]);
        changed(ms);
        pr_summary("done; its chain is off", ms);
        pr_finish_state(ms);
        return;
    }
    u32 spent = cycles() - begin;
    ++pr.frames_run; pr.cycles_sum += spent;
    if (spent > pr.worst_frame) pr.worst_frame = spent;
}

// The page while a print is armed, running or has something to say: over the chain page.
static int print_paint(void* canvas, int track) {
    char line[48], *q;
    if (pr.state == PR_ARMED || pr_active()) {
        panel_show(canvas, FAINT);
        op1f_paint_box(canvas, 0, 48, 480, 2, RED);
        q = line; for (const char* h = pr.state == PR_ARMED ? "PRINT TRACK " : "PRINTING TRACK "; *h; ) *q++ = *h++;
        q = put_number(q, (u32)((pr.state == PR_ARMED ? pr.armed_track : pr.track) + 1));
        if (pr.state == PR_ARMED) *q++ = '?';
        *q = 0;
        words(canvas, 240, 66, line, LIGHT, 2);
        if (pr.state == PR_ARMED) {
            words(canvas, 240, 100, "THE CHAIN BECOMES PART OF THE TAPE AUDIO", GREY, 1);
            { static const char* const AGAIN[KNOBS] = { "SHIFT + HOLD BLUE AGAIN TO PRINT", "SHIFT + HOLD OCHRE AGAIN TO PRINT", "SHIFT + HOLD GREY AGAIN TO PRINT", "SHIFT + HOLD RED AGAIN TO PRINT" };
              words(canvas, 240, 118, AGAIN[pr.knob & 3], RED, 1); }
            words(canvas, 240, 140, "ANY OTHER KEY: CANCEL", DARK, 1);
        } else {
            int total = pr.mapped_total + pr.tail_chunks, done = pr.mapped_done + pr.tail_chunks;
            op1f_paint_box(canvas, 60, 100, 360, 10, DARK);
            int wide = total ? (int)(divided((u32)(360 * done), (u32)total)) : 0;
            op1f_paint_box(canvas, 60, 100, wide, 10, RED);
            q = line; for (const char* h = "CHUNK "; *h; ) *q++ = *h++;
            q = put_number(q, (u32)done); *q++ = ' '; *q++ = 'O'; *q++ = 'F'; *q++ = ' '; q = put_number(q, (u32)pr.mapped_total);
            if (pr.in_tail || pr.tail_chunks) { for (const char* h = "  + TAIL "; *h; ) *q++ = *h++; q = put_number(q, (u32)pr.tail_chunks); }
            *q = 0;
            words(canvas, 240, 122, line, LIGHT, 1);
            words(canvas, 240, 144, pr.state == PR_ABORTING ? "STOPPING: PUTTING THE TAPE BACK" : "ANY KEY: CANCEL, THE TAPE GOES BACK", pr.state == PR_ABORTING ? RED : DARK, 1);
        }
        return 1;
    }
    if (pr.msg) {
        op1f_paint_box(canvas, 20, 150, 440, 22, FAINT);
        words(canvas, 240, 157, PR_TEXT[pr.msg], pr.msg == PRM_DONE ? LIGHT : RED, 1);
        (void)track;
        return 1;
    }
    return 0;
}
