// adsr: the envelope and the move it makes on a value, with nothing of the base, so that tests.cpp runs it on a computer.
// Audio-thread rules hold for everything here: no float, no division, no 64-bit multiply, nothing kept but the state.
#ifndef ADSR_ENV_H
#define ADSR_ENV_H

#include "adsr_tables.h"

typedef unsigned int u32;

enum { ADSR_ONE = 1 << 24, ADSR_KNOB_MOST = 100 };
enum { ADSR_IDLE = 0, ADSR_ATTACK = 1, ADSR_DECAY = 2, ADSR_SUSTAIN = 3, ADSR_RELEASE = 4 };

// What one place is set to, as the audio thread uses it: worked out from the knobs on the display thread.
struct AdsrRates {
    u32 rise;      // ADSR_RISE[attack]
    u32 decay;     // ADSR_FALL[decay]
    u32 sustain;   // ADSR_LEVEL[sustain]
    u32 release;   // ADSR_FALL[release]
};

// One envelope: its level in 2^24ths and its stage.
struct AdsrEnv {
    u32 level;
    u32 stage;
};

// The level a share of the way to `target`: `fall` in 2^24ths of the gap each block. Within ADSR_NEAR of it (0.1% of
// the whole, -60 dB) it is there, so that every stage ends in its time. (gap >> 12) * (fall >> 4) is at most
// 2^12 * (2^20 - 16): it never overflows 32 bits.
enum { ADSR_NEAR = 1 << 14 };

static inline u32 adsr_toward(u32 level, u32 target, u32 fall) {
    u32 down = level > target;
    u32 gap = down ? level - target : target - level;
    if (gap <= (u32)ADSR_NEAR) return target;
    u32 step = ((gap >> 12) * (fall >> 4)) >> 8;
    if (step == 0) step = 1;
    if (step >= gap) return target;
    return down ? level - step : level + step;
}

// One block. `begun` is 1 when a note began since the last block (the attack starts again from where the level is),
// `gate` 1 while any note is held.
static inline void adsr_block(AdsrEnv* e, const AdsrRates* r, u32 begun, u32 gate) {
    if (begun) e->stage = ADSR_ATTACK;
    else if (!gate && e->stage != ADSR_IDLE && e->stage != ADSR_RELEASE) e->stage = ADSR_RELEASE;
    switch (e->stage) {
    case ADSR_ATTACK: {
        u32 room = (u32)ADSR_ONE - e->level;
        if (r->rise >= room) { e->level = ADSR_ONE; e->stage = ADSR_DECAY; }
        else e->level += r->rise;
        break;
    }
    case ADSR_DECAY:
        e->level = adsr_toward(e->level, r->sustain, r->decay);
        if (e->level == r->sustain) e->stage = ADSR_SUSTAIN;
        break;
    case ADSR_SUSTAIN:
        e->level = adsr_toward(e->level, r->sustain, r->decay);   // a sustain turned while held glides there
        break;
    case ADSR_RELEASE:
        e->level = adsr_toward(e->level, 0, r->release);
        if (e->level == 0) e->stage = ADSR_IDLE;
        break;
    default:
        e->level = 0;
        break;
    }
}

// The move on a value whose range is low to high: share (2^16ths, at most 65535) times the level times the range,
// rounded, with the amount's sign. Done in two 16-bit halves of the range, so nothing passes 32 bits.
static inline int adsr_move(int low, int high, u32 level, u32 share, int negative) {
    if (high <= low || share == 0 || level == 0) return 0;
    u32 range = (u32)high - (u32)low;
    u32 l16 = level >> 8;                                  // 0 to 65536
    if (l16 > 65535u) l16 = 65535u;
    u32 g = (share * l16 + 32768u) >> 16;                   // the share of the range, 2^16ths
    u32 m = (range >> 16) * g + (((range & 0xffffu) * g + 32768u) >> 16);
    return negative ? -(int)m : (int)m;
}

#endif
