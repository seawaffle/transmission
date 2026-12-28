// A machine: a struck part made of a list of pitches, each a stream of short grains. At full speed the grains fuse into
// a ring; as the part slows they come apart into ticks. Rendered once, in the main context, a piece at a time.
#pragma once

#include <enaga/dsp.hpp>
#include <stdint.h>

namespace machines {

struct Rng {
    uint32_t state = 1;
    explicit Rng(uint32_t seed = 1) : state(seed * 2654435761u | 1u) { for (int i = 0; i < 4; i++) next(); }
    uint32_t next();
    float unit();                                       // [0, 1)
    float range(float lo, float hi) { return lo + (hi - lo) * unit(); }
    int below(int n) { return int(unit() * float(n)); }
};

enum Body { kGong, kBar, kStretched, kCluster, kHollow, kGlass, kSkin, kWires, kThroat, kBodies };
enum Gesture { kCrumble, kWindUp, kBounce, kStall, kWobble, kStairs, kRing, kGestures };

// What the knobs set. Times in seconds, pitches in Hz, amounts 0-1.
struct Recipe {
    Body body = kStretched;
    Gesture gesture = kCrumble;
    float pitch = 220, spread = 0.5f, tilt = 0.7f;      // stretched: pitch k is pitch * k^spread, level k^-tilt
    float seconds = 1, decay = 0.4f, damp = 0.2f;       // the ring's decay, and how much faster the upper pitches die
    float fall_at = 0.15f, fall = 0.08f;                // crumble: where it starts and how fast, as parts of `seconds`
    float pulse = 8, tick = 8;                          // the ticks it crumbles into: a second, and their length
    int teeth = 9;
    float bounce = 0, settle = 0.8f;                    // after the ring, ticks that land together: the first gap in seconds,
                                                        // and each gap after it (below 1 it settles, above 1 it drifts apart)
    float rough = 0.4f, wear = 0, edge = 0, breath = 0, wide = 0;
};

// Everything chance decides, so a test can decide it instead.
struct Cast {
    static constexpr int kPitches = 25, kTeeth = 40, kCurve = 400;
    int pitches = 0;
    float ratio[kPitches], level[kPitches], pace[kPitches];
    float tooth[kPitches][kTeeth];
    float lowest = 100;                                 // its lowest pitch, Hz
    float speed[kCurve];                                // the gesture: 1 ringing, towards 0 slowing
    const float *breath[2] = {nullptr, nullptr};        // a test's own noise; null: made here
    uint32_t seed = 1;
};
void cast(const Recipe &r, uint32_t seed, Cast &c);

// Renders into left and right (cleared first; right may be left, for mono), `frames` long. Main context: a machine takes
// up to a second or two of processor, and Enaga allows a call one second, so it goes a slice at a time.
class Render {
public:
    void start(const Recipe &r, const Cast &c, float *left, float *right, int frames);      // c must outlive it
    bool work(int samples);                             // about this many more grain samples; true while there is more
private:
    bool breathe(int samples);
    Recipe r_;
    const Cast *c_ = nullptr;
    float *left_ = nullptr, *right_ = nullptr;
    int frames_ = 0, pitch_ = 0, tooth_ = 0;
    double time_ = 0;
    // How far this pitch's landings are, and how far the breath is.
    int landing_ = 0;
    double landing_at_ = 0;
    float gap_ = 0, landing_level_ = 0;
    struct Breath { bool begun; int channel, at; float left, step; Rng dice{1}; enaga_biquad_coefficients high_pass, low_pass; enaga_biquad a, b; } breath_ = {};
};
void render(const Recipe &r, const Cast &c, float *left, float *right, int frames);         // all at once: for tests
float speed_at(const Cast &c, float part);              // the gesture at 0-1 of the way through

}  // namespace machines
