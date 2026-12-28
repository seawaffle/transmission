// The link: eight tracks' copies through one shared bitrate. Every slot (512 samples, 10.7 ms) the tracks whose frames
// start in it offer their numbers; the strongest get in, as many as the rate allows. Strength is loudness to the ear
// times the track's hunger, which grows while it gets nothing. Audio context, except init.
#pragma once

#include "copy.hpp"
#include "space.hpp"

namespace machines {

// How one strike differs from the next. Worked out on the numbers as they play, so nothing is rendered again.
struct Touch {
    float tune = 1;                                     // a ratio: one rendered sound plays any note
    float hard = 0;                                     // the mallet: octaves tilted down (below 0) or up, in powers of 2
    float ring = 0;                                     // seconds to die away by, on top of its own decay; 0 leaves it
    float dull = 0;                                     // how much sooner each octave up dies: bronze 0.3, wood 3
    float point = 0;                                    // where it is struck: 0 anywhere, then combs its pitches
    float beat = 0;                                     // Hz: a pair a little apart, from one voice
    float bend = 0;                                     // it starts this much sharp and settles
};

// What the performance pads hold. Each has a pressure, 0-1, and works on the tracks in its mask. FLOOD and STARVE are
// about the rate when the mask is everybody, and about who gets it when it is not.
// DRAIN and STALL are the player's to do: no new strikes, and the last moment of what came out going round.
enum Effect { kLoss, kFreeze, kFlood, kStarve, kDrain, kRewind, kRepeat, kEffects };

// What a machine does about a slot it asked for and didn't get.
enum Miss { kSkip, kWait, kRush, kBreak, kSteal, kMisses };      // goes on regardless; stands still; stands still, then catches up;
                                                                 // loses a pitch for good; comes back with another's

// TRICK: what a track does with a strike. SPILL: its pitches come one after another; BLOOM: they gather till it lands; HANG: it
// sticks on a piece of itself until the next.
enum TrickKind { kNoTrick, kSpill, kBloom, kHang, kTrickKinds };
struct Trick {
    int kind = kNoTrick;
    float time = .5f;                                   // seconds: all of SPILL's run, or until BLOOM lands; HANG goes round a sixteenth of it
    float depth = 1;                                    // how many of the pitches are moved; how loud it hangs
    bool now = false;                                   // a hand's: it doesn't wait for a run to end
};

class Link {
public:
    static constexpr int kTracks = 8, kSlot = 512, kBlock = 64, kSizes = 5;     // codec sizes 128 to 2048
    bool init();
    void rate(float numbers) { rate_ = numbers; }                               // a slot, all tracks together
    void hunger(float amount) { hunger_ = amount; }                             // 0-1
    void pan(int track, float p);
    void need(int track, float n) { tracks_[track].need = n; }                  // 1 as it comes
    void hold(int track, float seconds) { tracks_[track].hold = seconds; }      // when starved: 0 silent, or fades this slowly
    void miss(int track, int what) { tracks_[track].miss = what; }
    void strike(int track, const Copy *copy, float level, const Touch &touch = Touch(), const Trick &trick = Trick());
                                                                           // from the next slot; chokes the last strike
    void let_go(int track) { Track &t = tracks_[track]; if (t.copy && t.trick.kind == kHang && !t.loose) { t.frame = within(t, t.frame); t.loose = true; } }      // of a HANG: the rest of the sound follows. Audio
    // For the screen: which trick it is doing, how far it has got (SPILL's run, BLOOM's opening: 0-1, HANG: slots it has hung,
    // 0 before), and the turn each of its pitches has.
    struct Doing { int kind; float far; const uint8_t *turn; uint32_t strikes; };
    Doing doing(int track) const;
    // What a modulator moves while a sound rings: on top of its Touch.
    struct Sway { float tune = 1, hard = 0, point = 0, gain = 1; };
    void sway(int track, const Sway &s) { tracks_[track].sway = s; }
    void stop(int track) { tracks_[track].next = nullptr; tracks_[track].copy = nullptr; }
    void forget(const Copy *copy) { for (Track &t : tracks_) { if (t.next == copy) t.next = nullptr; if (t.copy == copy) t.copy = nullptr; } }
    void feed(int track, float n) { tracks_[track].feed = n; }                  // PERFORM's pads: times the need
    static constexpr uint32_t kAll = (1u << kTracks) - 1;
    void effect(int e, uint32_t tracks, float pressure) { masks_[e] = tracks; pressure_[e] = pressure; }     // no tracks: off
    Space space;                                        // set it from the audio context
    void render(float *left, float *right);                                     // kBlock frames, added
    // For the screen: numbers a track got in the last slot it asked in, and whether it was asking.
    int got(int track) const { return tracks_[track].got; }
    bool asking(int track) const { return tracks_[track].asked; }
    // How far its machine has turned while sounding: seconds at full speed, in 65,536ths. Back in REWIND, still in FREEZE.
    uint32_t spun(int track) const { return tracks_[track].spun; }
    const Copy *playing(int track) const { return tracks_[track].copy; }
    float place(int track) const {                                              // how far through its sound, 0-1; below 0: silent
        const Track &t = tracks_[track];
        const Copy *c = t.copy;
        return c ? float(within(t, t.frame)) / float(c->frames()) : -1;
    }
    // Every slot's winners, for the screen: where in pitch (0 low to 127, ten to the octave), how loud (1-15), whose.
    static constexpr int kTrail = 128, kMarks = 20;
    struct Mark { uint8_t y, grey, track; };
    struct Column { uint8_t count = 0, share[8] = {}, space = 0; Mark mark[kMarks]; };     // and each track's part of the slot, 0-15, and SPACE's
    const Column &column(int back) const { return trail_[(trail_at_ - 1 - back) & (kTrail - 1)]; }
    uint32_t slots() const { return trail_at_; }
    int passes() const { return masks_[kLoss] ? 1 + lost_ / loop_ : 0; }         // LOSS: how many copies deep
    Mdct &codec(int n) { int i = 0; while (128 << i < n) i++; return codecs_[i]; }
    static float kbps(float numbers) { return numbers * 93.75f * 14 / 1000; }   // 9 bits of place, 5 of level
private:
    struct Offer { const Number *numbers; int count, track, part; float weight; int size; };      // track kTracks and after: SPACE's sides
    static constexpr int kLostMost = 10, kBorrowMost = 8;
    struct Track {
        const Copy *copy = nullptr, *next = nullptr;
        Touch touch, next_touch;
        Trick trick, next_trick;
        bool loose = false;
        uint8_t turn[Copy::kParts] = {};                // SPILL: which comes when
        uint32_t strikes = 0;
        float hung = 1;                                 // HANG: times as loud, or a sound that dies soon would hang unheard
        Sway sway;
        float struck = 0;                               // its level as it was struck
        int frame = 0, got = 0;
        float feed = 1;
        float level = 0, next_level = 0, hunger = 1, need = 1, hold = 0, left = .7f, right = .7f, fade = 0;
        bool asked = false;
        volatile uint32_t spun = 0;
        int fed = 0;                                    // slots in a row it has been fed
        int miss = kSkip, missed = 0, owed = 0;         // slots missed in a row; frames RUSH has to catch up
        float lost[kLostMost] = {}, stolen = 0;         // Hz: BREAK's pitches, gone until the next strike; STEAL's
        int lost_count = 0;
        float borrowed[kBorrowMost] = {};               // Hz: what BORROW's numbers have become, by rank; 0 their own
        float voice = 0;                                // Hz: its strongest pitch that last got in
        uint32_t voiced = 0;                            // and when, in slots
        float *ring = nullptr;                          // the overlap-add, 2 * kRing long
        Number kept[Copy::kLoudest];                    // its last fed frame, for holding
        int kept_count = 0, kept_size = 0;
    };
    // A frame waiting for its transform: they are done a few a block, a slot ahead of when they sound.
    struct Job { int track, size, at, count, from; };
    float *space_ring_[2] = {};
    static constexpr int kPatience = 280;               // slots WAIT and RUSH stand still at most: 3 s
    static constexpr int kRing = 8192, kJobs = 64, kPool = 4096;
    int feel(const Track &t, const Number *in, int count, float age, Number *out, float tuned = 1) const;
    // TRICK, in frames. A strike's own count goes on; within() is where in its copy that is.
    static int each(const Track &t) { const int n = int(t.trick.time * (48000.0f / Copy::kParts) / float(t.copy->size()) + .5f); return n < 1 ? 1 : n; }      // SPILL: from one to the next
    static int lands(const Track &t) { const int n = int(t.trick.time * 48000 / float(t.copy->size()) + .5f); return t.trick.kind != kBloom || !t.copy->parts ? 0 : n < 1 ? 1 : n; }
    static int loop(const Track &t) { const int n = int(t.trick.time * 3000 / float(t.copy->size()) + .5f); return n < 1 ? 1 : n; }
    static int sticks(const Track &t) { const int n = 3360 / t.copy->size() + loop(t); return n < t.copy->frames() ? n : t.copy->frames(); }      // HANG: 70 ms in, and once round
    static bool spills(const Track &t) { return t.trick.kind == kSpill && t.copy->parts; }
    static int stay(const Track &t) { const int n = Copy::kParts - int(t.trick.depth * Copy::kParts + .5f); return n < 1 && t.trick.kind == kSpill ? 1 : n; }     // pitches that aren't moved: SPILL's first is on time
    static bool busy(const Track &t) { return spills(t) ? t.frame < Copy::kParts * each(t) : t.frame < lands(t); }
    static int within(const Track &t, int frame) {
        frame -= lands(t);
        if (t.trick.kind == kHang && !t.loose) { const int end = sticks(t), round = loop(t) < end ? loop(t) : end; if (frame >= end) frame = end - round + (frame - end) % round; }
        return frame < 0 ? 0 : frame < t.copy->frames() ? frame : t.copy->frames() - 1;
    }
    int pieces(const Track &t, int frame, int most, Number *out) const;         // SPILL's and BLOOM's numbers
    int suffer(const Track &t, Number *x, int count) const;      // what BREAK, STEAL and BORROW have done to a frame's numbers
    void move(Number &x, float hz, int size) const;     // to another pitch, as loud to the ear
    void borrow(int track);
    void slot();
    Column trail_[kTrail];
    volatile uint32_t trail_at_ = 0;
    void trail();
    void remember();
    void lose();
    static constexpr int kPast = 64;                    // slots remembered for LOSS: 0.68 s
    struct Past { int jobs = 0, pooled = 0; Job job[48]; Number pool[768]; };
    Past *past_ = nullptr;
    int past_at_ = 0, lost_ = 0, loop_ = 32;            // slots of LOSS so far; the loop's length
    uint32_t masks_[kEffects] = {};
    float pressure_[kEffects] = {};
    Rng chance_{31};
    void work();
    Track tracks_[kTracks];
    Mdct codecs_[kSizes];
    Job jobs_[kJobs];
    int job_count_ = 0, job_next_ = 0, pooled_ = 0;
    Number pool_[kPool];
    uint32_t now_ = 0;                                  // samples since the start
    float rate_ = 16, credit_ = 0, hunger_ = .6f;
    float ear_[kSizes][128];                            // the ear's weight, 128 steps up each size's bins
    static constexpr int kFelt = 640;                   // numbers worked out in one slot at most, all tracks together
    float octaves_[Mdct::kMax];                         // log2 of each bin's place
    Number felt_[kTracks * 4 * Copy::kLoudest];
    static float numbers_[Mdct::kMax], wave_[2 * Mdct::kMax];
};

}  // namespace machines
