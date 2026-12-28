#include "roam.hpp"

#include "machine.hpp"

namespace machines {

// Smooth chance, -1 to 1: a new place every whole x.
float Roam::smooth(float x, uint32_t seed) const {
    const int i = int(x);
    const float f = x - float(i), a = Rng(seed + uint32_t(i)).unit(), b = Rng(seed + uint32_t(i) + 1).unit();
    return 2 * (a + (b - a) * f * f * (3 - 2 * f)) - 1;
}

float Roam::at(int left, bool playing, uint32_t ms) {
    if (left != left_) { left_ = left; gone_ = 0; }     // touched, or another set
    if (playing && ms_ && ms - ms_ < 1000) gone_ += float(ms - ms_) * .001f;
    ms_ = ms;
    const float on = gone_ - kWait;
    if (on <= 0 || left > kTop) return float(left);
    const float v = float(left) + kFar * (smooth(on / 75, seed_) * .75f + smooth(on / 31, seed_ + 5000) * .35f) * (on < kIn ? on / kIn : 1);
    return v < 0 ? 0 : v > float(kTop) ? float(kTop) : v;
}

}  // namespace machines
