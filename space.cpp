#include "space.hpp"

#include <enaga/dsp.hpp>
#include <enaga/string.h>

namespace machines {

using namespace enaga;

namespace {
// From a sound to its own numbers played back is about five slots, so the outputs are taken that much early.
constexpr int kLate = 5;
constexpr float kFull = 40;                             // the energy above which it is held down
inline float within(float v) { return v > 1.5f ? 1.5f : v < -1.5f ? -1.5f : v; }
}

bool Space::init() {
    lines_ = new float[uint32_t(kLines * kSlots * kSize)];
    return lines_ != nullptr;
}

void Space::set(float size, float ratio, float seconds, float mix) { size_ = size; ratio_ = ratio; seconds_ = seconds; mix_ = mix; }

void Space::hear(const float *mono) {
    memcpy(heard_ + heard_at_, mono, 64 * sizeof(float));
    heard_at_ = (heard_at_ + 64) & (kHeard - 1);
}

const float *Space::at(int line, int back) const {
    return back < 0 || uint32_t(back) > now_ - began_ ? none_ : lines_ + (line * kSlots + int((now_ - uint32_t(back)) & (kSlots - 1))) * kSize;
}

void Space::work(int block, Mdct &codec, const float *ear, bool room) {
    if (!on()) { going_ = false; count_[0] = count_[1] = 0; return; }
    switch (block) {
    case 1: {                                           // the two slots before this one, as numbers
        const int from = heard_at_ - 128 - 2 * kSize;   // two blocks of this one have been heard by now
        for (int i = 0; i < 2 * kSize; i++) in_[i] = heard_[(from + i) & (kHeard - 1)];
        codec.forward(in_, numbers_);
        break;
    }
    case 3: if (!going_) { going_ = true; began_ = now_; tame_ = 1; } turn(); break;
    case 5: choose(0, ear, room); break;
    case 7: choose(1, ear, room); break;
    default: break;
    }
}

// One slot of the network. Each delay is fed what comes in and, from all three, itself less two thirds of the sum: that
// keeps the energy and mixes them as thoroughly as three can be.
void Space::turn() {
    static const float apart[kLines] = {0, 1, 1.62f};
    const float *y[kLines], *l[kLines];
    float *to[kLines], keep[kLines], dark[kLines], energy[kLines] = {};
    int tap[kLines];
    for (int i = 0; i < kLines; i++) {
        // Now and then a delay slips a slot, as a tired one would; but an echo stays one.
        if (now_ % 24 == uint32_t(i * 8)) slip_[i] = size_ > 5 && dsp::abs(ratio_) > .02f && chance_.unit() < .3f ? chance_.below(3) - 1 : 0;
        const float d = size_ * dsp::exp2(ratio_ * apart[i]);
        const int n = int(d + .5f) + slip_[i];
        length_[i] = n < 1 ? 1 : n > kSlots - 6 ? kSlots - 6 : n;
        tap[i] = length_[i] > kLate ? length_[i] - kLate : 0;
        y[i] = at(i, length_[i]);
        to[i] = lines_ + (i * kSlots + int(now_ & (kSlots - 1))) * kSize;
        keep[i] = tame_ * (seconds_ > 0 ? dsp::exp2(-9.966f * float(length_[i]) * .010667f / seconds_) : 1);
        dark[i] = dsp::exp2(-.02f * dsp::exp2(.6f * dsp::log2(float(length_[i]))));       // it loses a little of the top each trip
    }
    for (int b = 0; b < kBins; b++) {
        const float a = y[0][b], c = y[1][b], d = y[2][b], all = (a + c + d) * (2.0f / 3), v = numbers_[b] * .42f;
        if (b == 2) for (float &k : keep) k *= 1.25f;   // the bottom two went at .8
        if (b == 0) for (float &k : keep) k *= .8f;
        if (b && b % 32 == 0) { keep[0] *= dark[0]; keep[1] *= dark[1]; keep[2] *= dark[2]; }
        const float p = within(v + keep[0] * (a - all)), q = within(v + keep[1] * (c - all)), r = within(keep[2] * (d - all) - v);
        to[0][b] = p; to[1][b] = q; to[2][b] = r;
        energy[0] += p * p; energy[1] += q * q; energy[2] += r * r;
    }
    memset(to[0] + kBins, 0, (kSize - kBins) * 4); memset(to[1] + kBins, 0, (kSize - kBins) * 4); memset(to[2] + kBins, 0, (kSize - kBins) * 4);
    for (int i = 0; i < kLines; i++) l[i] = at(i, tap[i]);
    for (int b = 0; b < kBins; b++) {
        const float a = l[0][b], c = l[1][b], d = l[2][b];
        out_[0][b] = .8f * a + .6f * c - .15f * d;
        out_[1][b] = .8f * a + .15f * c - .6f * d;
    }
    // Never dying away and always fed, it would only grow.
    const float full = energy[0] + energy[1] + energy[2];
    tame_ = full > kFull ? tame_ * .97f : tame_ + (1 - tame_) * .1f;
    now_++;
}

// One side's strongest to the ear, for the link to choose from.
void Space::choose(int side, const float *ear, bool room) {
    static float key[kWet];
    const int most = room ? kWet : 20;
    const float *from = out_[side];
    int n = 0;
    for (int b = 1; b < kBins; b++) {
        const float v = dsp::abs(from[b]) * mix_;
        if (v < .004f) continue;
        const float k = v * ear[b >> 2];
        if (n == most && k <= key[n - 1]) continue;
        int p = n < most ? n++ : n - 1;
        for (; p > 0 && key[p - 1] < k; p--) { key[p] = key[p - 1]; wet_[side][p] = wet_[side][p - 1]; }
        key[p] = k;
        wet_[side][p] = {uint16_t(b), 0, from[b] * mix_};
    }
    count_[side] = n;
}

}  // namespace machines
