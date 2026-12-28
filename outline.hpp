// What a sound was before it was copied: how loud it was at each pitch, from its beginning to its end. For the screen.
#pragma once

#include "codec.hpp"

#include <stdint.h>

namespace machines {

class Outline {
public:
    static constexpr int kTimes = 96, kBands = 108;     // twelve bands an octave, nine octaves
    static constexpr float kLowest = 30;                // Hz
    // carry_on is asked every few columns; false gives up.
    bool make(Mdct &codec, const float *sound, int frames, bool (*carry_on)() = nullptr);
    uint8_t at(int time, int band) const { return much_[time][band]; }       // 0-255 over 48 dB, 255 its loudest
private:
    uint8_t much_[kTimes][kBands] = {};
};

}  // namespace machines
