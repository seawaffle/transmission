// MOD's page: both modulators as one ribbon going by. The first is how high it is, the second how thick, each as far as its
// DEPTH moves things. What each moves is written where it can be seen doing it: the first's name rides at the ribbon's end, the
// second's is pushed off as it swells. What is still to come is grey. Main context.
#pragma once

#include <enaga/app.hpp>

#include "mods.hpp"

namespace machines {

class Ribbon {
public:
    static constexpr int kMiddle = 61, kHigh = 25, kNow = 92, kThick = 9, kMore = 8;      // rows and columns; half of its thickness, and how far that goes
    void draw(enaga::Canvas &c, const State &s, const Mods &m, int track, int chosen) const;        // on paper. chosen: the modulator under the knobs
};

}  // namespace machines
