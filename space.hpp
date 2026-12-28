// The space the machines are in: one effect that goes from an echo to a room. Three delays feed one another; when they are
// the same length it is an echo, and as RATIO sets them apart it closes up into a room. It works on the codec's own
// numbers, where a delay of whole slots is exact and costs nothing but memory, and what comes out has to get through the
// link like everything else. Audio context, except init.
#pragma once

#include "copy.hpp"

namespace machines {

class Space {
public:
    static constexpr int kLines = 3, kSlots = 256, kWet = 80;
    bool init();
    // The first delay in slots; how far apart the others are, in octaves; seconds to die away by, 0 never; how loud.
    void set(float size, float ratio, float seconds, float mix);
    bool on() const { return mix_ > 0; }
    // How hard it competes. Low MIX asks quietly and fills what nobody else wants; at the top it takes about half of a typical set.
    float push() const { return .3f + 1.5f * mix_ * mix_; }
    void hear(const float *mono);                       // what sounds, 64 samples at a time
    void work(int block, Mdct &codec, const float *ear, bool room);     // a part of it, by block of the slot, 1 to 7
    const Number *wet(int side, int *count) const { *count = count_[side]; return wet_[side]; }      // for the next slot
    // For the screen: how long each delay is, in slots, and what went into it in any of the last 256.
    static constexpr int kSize = 512, kBins = 440;
    int length(int line) const { return length_[line]; }
    uint32_t now() const { return now_; }
    uint32_t began() const { return began_; }           // when it was last turned on
    const float *put(int line, uint32_t slot) const { return lines_ + (line * kSlots + int(slot & (kSlots - 1))) * kSize; }
private:
    static constexpr int kHeard = 2048;
    void turn();
    void choose(int side, const float *ear, bool room);
    const float *at(int line, int back) const;          // a delay's numbers so many slots ago; nothing before it began
    float size_ = 12, ratio_ = .8f, seconds_ = 5, mix_ = 0, tame_ = 1;
    float *lines_ = nullptr;                            // kLines * kSlots * kSize
    float heard_[kHeard] = {};
    int heard_at_ = 0;
    float in_[2 * kSize], numbers_[Mdct::kMax], out_[2][kSize], none_[kSize] = {};
    Number wet_[2][kWet];
    int count_[2] = {}, length_[kLines] = {12, 12, 12}, slip_[kLines] = {};
    uint32_t now_ = 0, began_ = 0;                      // slots
    bool going_ = false;
    Rng chance_{77};
};

}  // namespace machines
