// A copy: a machine's sound as codec frames, damaged, with only each frame's loudest numbers kept, loudest first.
#pragma once

#include "codec.hpp"
#include "machine.hpp"

namespace machines {

// How well the ear hears a pitch.
inline float ear(float f) {
    const float l = enaga::dsp::log2(f / 3000) / 1.2f, h = f / 11000;
    return 1 / (1 + (130 / f) * (130 / f)) * (1 + .9f * enaga::dsp::exp(-l * l)) / (1 + h * h * h * h);
}

struct Number { uint16_t bin; int16_t unused; float value; };

// How a copy goes wrong. Starve and stick are the reference sound's.
struct Damage {
    int keep = 0;                                       // numbers a frame keeps; 0 leaves them all (up to kLoudest)
    float stick = 0;                                    // frames held at full speed; 0 leaves them alone
    float slip = 0.55f;                                 // how much longer they are held as the machine slows
    bool smear = false, holes = false, shuffle = false, rewind = false, flip = false;
    int shift = 0;                                      // bins some stretches of frames are read from too high
    // These leave the strike alone and take hold as the machine falls apart.
    float sag = 0;                                      // octaves its pitches have sunk by the end
    float shed = 0;                                     // octaves lost from the bottom up by then
    float split = 0;                                    // each pitch becomes two, this many octaves apart
    bool borrow = false;                                // it takes on the others' pitches: Link's to do
};

class Copy {
public:
    static constexpr int kLoudest = 96;
    ~Copy() { clear(); }
    // Encodes `frames` samples. `coarse`, if given, is a test's own rounding for each frame. False: no memory.
    bool make(Mdct &codec, const float *sound, int frames, const Cast &c, const Damage &d, const uint8_t *coarse = nullptr,
              bool (*carry_on)() = nullptr);            // asked every few frames; false gives up
    void clear();
    int frames() const { return frames_; }
    int size() const { return size_; }                  // numbers a frame came from: the codec's n
    int stored() const { return stored_; }              // numbers kept in all
    const Number *numbers(int frame, int *count) const {
        const int at = map_[frame];
        *count = start_[at + 1] - start_[at];
        return numbers_ + start_[at];
    }
    float pace(int frame) const { return pace_[frame * kPace / (frames_ + 1)]; }        // how fast its machine is moving then, 0-1
    float gone(int frame) const { return gone_[frame * kPace / (frames_ + 1)]; }        // how far it has fallen apart, 0-1
    uint32_t id = 0;                                    // a new one each time it is made: two copies can be alike in all else
    float base = 440;                                   // its lowest pitch, Hz: what a Touch measures octaves from
    bool held(int frame) const { return frame > 0 && map_[frame] == map_[frame - 1]; }
    void scale(float gain) { for (int i = 0; i < stored_; i++) numbers_[i].value *= gain; }
    // For TRICK: the strike in eight pitches, the lowest first. Each has the bins from here to there, played this many times
    // higher; with fewer than eight strong ones it goes round again an octave up. lift: what makes it about as loud as the loudest.
    static constexpr int kParts = 8, kStrong = 40;
    struct Part { int from, to; float tuned, lift; } part[kParts];
    int parts = 0;                                      // 0 or eight
    float strong[kStrong] = {};                         // how loud it is, for each of its first 10.7 ms
    bool borrows = false;                               // its Damage said so
    static float apart(const Cast &c, float part);      // how far a machine has fallen apart at a part of its sound, 0-1
    int at(int frame) const { return map_[frame]; }     // which stored frame a played one is
private:
    void take_apart();
    static constexpr int kPace = 64;
    float pace_[kPace] = {}, gone_[kPace] = {};
    int frames_ = 0, size_ = 0, stored_ = 0;
    uint16_t *map_ = nullptr;                           // a played frame's stored one
    int *start_ = nullptr;
    Number *numbers_ = nullptr;
};

}  // namespace machines
