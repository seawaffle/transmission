// BENCH, from PROJECT's menu: how hard the unit works, measured by the unit. The emulator charges nothing for waiting on
// memory, so only a unit's own figures count. It plays the set in hand and then five fixed ones, and takes every audio
// block's load as Enaga has it; how long the sounds take to make; and how long each page takes to draw. The figures stay on
// the screen and go to BENCH.TXT on the card. tools/bench.py runs the same on the emulator and compares the two files.
// The set in hand is kept meanwhile and put back as it was, stopped. app.cpp shows it the pages to time.
#pragma once

#include "player.hpp"

namespace machines {

enum Case { kMine, kUsual, kBusyCase, kOpenCase, kModsCase, kMost, kCases };
extern const char *const kCaseNames[kCases];
void bench_set(int which, State &s);                    // MASTER is left as it is. Changing one makes old figures useless
uint32_t bench_held(int which);                         // the effects held in it, all the way down

// Every block's load, per mille of a block: how many had each, so that the 99th percentile needs no sorting.
struct Meter {
    static constexpr int kBins = 1501;                  // above lands in the last
    uint32_t bins[kBins], blocks, peak;
    uint64_t sum;
    void reset();
    void add(uint32_t permille);
};
struct Figures {
    uint32_t peak = 0, mean = 0, p99 = 0, blocks = 0;   // per mille
    uint32_t drops = 0;                                 // blocks that came too late, from the case's first moment
    uint32_t sounds = 0, ways = 0;                      // ms to make all eight, and the modulators' other ways. 0: nothing to make
    bool done = false;
    void from(const Meter &m);
};

class Bench {
public:
    static constexpr int kPages = 20, kLook = 12;       // frames of each page
    static constexpr uint32_t kLead = 750, kMineBlocks = 12000, kBlocks = 6000;       // 1 s not counted, then 16 s and 8 s

    // Main context.
    void start(Player &p, const int *pages, const char *const *names, int count);      // pages: which to time, in the app's own numbers
    void refuse(const char *why) { shown_ = true; note_ = why; }
    void update(Player &p, uint32_t ms);                // every frame, before Player::refresh
    void stop(Player &p);                               // here and now: what is done is written, the set is put back
    void close() { shown_ = false; }
    bool shown() const { return shown_; }
    bool running() const { return step_ != kOff; }
    bool ended() { const bool e = ended_; ended_ = false; return e; }           // once, after each run
    int page() const { return step_ == kLooking ? pages_[page_] : -1; }         // the page to draw instead of this one, timed
    void drew(uint32_t cycles);
    void draw(enaga::Canvas &c) const;
    float rate() const { return rate_; }                // RATE while it runs: where it had wandered to, for MINE
    const Figures &figures(int which) const { return figures_[which]; }
    int which() const { return which_; }

    void hear();                                        // audio context, every block
private:
    enum Step { kOff, kApply, kMaking, kWays_, kLeading, kMeasuring, kLetting, kLooking };
    void next(Player &p);
    void write();
    void restore(Player &p);
    Step step_ = kOff;
    bool shown_ = false, ended_ = false, any_ = false;
    int which_ = 0, page_ = 0, frame_ = 0, count_ = 0;
    int pages_[kPages] = {};
    const char *names_[kPages] = {};
    uint32_t looked_[kPages] = {}, longest_[kPages] = {};                       // cycles: all its frames, the longest
    uint32_t from_ms_ = 0, drops_ = 0;
    float rate_ = 52, mine_rate_ = 52;
    const char *note_ = nullptr;
    State mine_;
    Figures figures_[kCases];
    Meter meter_;
    volatile int arm_ = 0;                              // 1: the audio counts; 2: it is asked to let go; 3: it has
    volatile uint32_t heard_ = 0;                       // blocks since it was last set to 0
    char text_[1600];
};

}  // namespace machines
