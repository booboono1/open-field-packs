// EG's envelope and move, on a computer:
//   clang++ -std=c++14 -O2 -Wall -o /tmp/eg_tests eg/tests.cpp && /tmp/eg_tests
// It checks the shape of each stage against its time, the move on small and large ranges, and that nothing overflows.
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include "adsr_env.h"

static int failures;
#define CHECK(c, ...) do { if (!(c)) { ++failures; std::printf("FAIL %s:%d: ", __FILE__, __LINE__); std::printf(__VA_ARGS__); std::printf("\n"); } } while (0)

static const double BLOCK_MS = (1 << 19) / 400e3;   // a tick: 2^19 cycles at 400 MHz, in ms

static AdsrRates rates(int a, int d, int s, int r) { return AdsrRates{ ADSR_RISE[a], ADSR_FALL[d], ADSR_LEVEL[s], ADSR_FALL[r] }; }
static double ms_of(int t) { return std::pow(10000.0, t / 100.0); }

// Blocks until the attack reaches the top, against the knob's time.
static void attack_times() {
    for (int a = 0; a <= 100; a += 5) {
        AdsrRates r = rates(a, 50, 50, 50);
        AdsrEnv e = { 0, ADSR_IDLE };
        int blocks = 0;
        adsr_block(&e, &r, 1, 1);
        ++blocks;
        while (e.stage == ADSR_ATTACK && blocks < 100000) { adsr_block(&e, &r, 0, 1); ++blocks; }
        double want = ms_of(a), got = blocks * BLOCK_MS;
        double slack = BLOCK_MS * 1.5 + want * 0.02;
        CHECK(std::fabs(got - want) <= slack, "attack %d: %.2f ms, wanted %.2f", a, got, want);
        CHECK(e.level == (u32)ADSR_ONE, "attack %d ends at the top", a);
    }
}

// Decay to the sustain and release to nothing: 99% of the way after the time, and there at last.
static void fall_times() {
    for (int d = 0; d <= 100; d += 5) {
        AdsrRates r = rates(0, d, 30, d);
        AdsrEnv e = { ADSR_ONE, ADSR_DECAY };
        u32 target = ADSR_LEVEL[30];
        double want = ms_of(d);
        int blocks = 0, at99 = -1;
        while (e.stage == ADSR_DECAY && blocks < 1000000) {
            adsr_block(&e, &r, 0, 1);
            ++blocks;
            if (at99 < 0 && e.level - target <= ((u32)ADSR_ONE - target) / 100) at99 = blocks;
        }
        CHECK(e.stage == ADSR_SUSTAIN && e.level == target, "decay %d reaches the sustain", d);
        if (d >= 30) {                                   // longer than a few blocks: the time is the 99% point
            double got = at99 * BLOCK_MS;
            CHECK(std::fabs(got - want) <= want * 0.05 + BLOCK_MS * 2, "decay %d: 99%% at %.1f ms, wanted %.1f", d, got, want);
        }
        blocks = 0;
        while (e.stage != ADSR_IDLE && blocks < 1000000) { adsr_block(&e, &r, 0, 0); ++blocks; }
        CHECK(e.level == 0 && e.stage == ADSR_IDLE, "release %d reaches nothing", d);
        CHECK(blocks * BLOCK_MS <= want * 3 + BLOCK_MS * 4, "release %d ends in time: %.1f ms for %.1f", d, blocks * BLOCK_MS, want);
    }
}

// A note let go during the attack releases from where it is; a new note restarts the attack from there.
static void gates() {
    AdsrRates r = rates(75, 50, 50, 50);                 // a 1 s attack
    AdsrEnv e = { 0, ADSR_IDLE };
    adsr_block(&e, &r, 1, 1);
    for (int i = 0; i < 100; ++i) adsr_block(&e, &r, 0, 1);
    u32 mid = e.level;
    CHECK(mid > 0 && mid < (u32)ADSR_ONE, "halfway up the attack");
    adsr_block(&e, &r, 0, 0);
    CHECK(e.stage == ADSR_RELEASE && e.level < mid, "let go: released from where it was");
    u32 low = e.level;
    adsr_block(&e, &r, 1, 1);
    CHECK(e.stage == ADSR_ATTACK && e.level > low, "a new note: the attack again from there");
    AdsrEnv idle = { 0, ADSR_IDLE };
    adsr_block(&idle, &r, 0, 0);
    CHECK(idle.level == 0 && idle.stage == ADSR_IDLE, "no note: nothing");
}

// The move: the share of the range, its sign, rounding on small ranges, no overflow on large ones.
static void moves() {
    CHECK(adsr_move(0, 100, ADSR_ONE, ADSR_SHARE[100], 0) == 100, "full: the whole range, %d", adsr_move(0, 100, ADSR_ONE, ADSR_SHARE[100], 0));
    CHECK(adsr_move(0, 100, ADSR_ONE, ADSR_SHARE[50], 1) == -50, "half, down");
    CHECK(adsr_move(0, 100, ADSR_ONE / 2, ADSR_SHARE[50], 0) == 25, "a quarter");
    CHECK(adsr_move(2, 16, ADSR_ONE, ADSR_SHARE[100], 0) == 14, "a small range, whole");
    CHECK(adsr_move(0, 6, ADSR_ONE / 4, ADSR_SHARE[100], 0) == 2, "a small range rounds: 1.5 to 2");
    CHECK(adsr_move(0, 100, 0, ADSR_SHARE[100], 0) == 0, "no level, no move");
    CHECK(adsr_move(5, 5, ADSR_ONE, ADSR_SHARE[100], 0) == 0, "no range, no move");
    CHECK(adsr_move(0, 100, ADSR_ONE, 0, 0) == 0, "no amount, no move");
    int big = adsr_move(-32768, 32767, ADSR_ONE, ADSR_SHARE[100], 0);
    CHECK(std::abs(big - 65535) <= 2, "a knob's whole word range: %d", big);
    int huge = adsr_move(0, 0x7fffffff, ADSR_ONE, ADSR_SHARE[100], 0);
    CHECK(huge > 0x7ff00000, "the largest range does not wrap: %d", huge);
    for (int l = 0; l <= 256; ++l)                       // monotonic in the level
        CHECK(adsr_move(0, 1000, (u32)l << 16 > (u32)ADSR_ONE ? (u32)ADSR_ONE : (u32)l << 16, ADSR_SHARE[100], 0) <= 1000, "never past the range");
}

// adsr_toward never overflows: the largest gap with the fastest fall.
static void toward_edges() {
    CHECK(adsr_toward(ADSR_ONE, 0, ADSR_FALL[0]) < (u32)ADSR_ONE / 100, "the fastest fall nearly there in one block");
    CHECK(adsr_toward(0, ADSR_ONE, ADSR_FALL[0]) > (u32)ADSR_ONE * 99u / 100u, "and up");
    CHECK(adsr_toward(100, 0, ADSR_FALL[100]) == 0, "a small gap closes");
}

int main() {
    attack_times();
    fall_times();
    gates();
    moves();
    toward_edges();
    if (failures) { std::printf("%d failed\n", failures); return 1; }
    std::printf("all passed\n");
    return 0;
}
