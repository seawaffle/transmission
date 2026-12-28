// DEAL's page: the name of the form, too big for the page and doing what the form does. It is cut into eight bands, one a
// track. A band shows the set its track is from, so while the tracks drift the page is part one word and part another; and
// it jumps when its track strikes. That of a locked track stays as it is, with a tab that has its number. Main context.
#pragma once

#include <enaga/app.hpp>

#include "deal.hpp"

namespace machines {

class Poster {
public:
    static constexpr int kTop = 12, kHigh = 91, kWide = 128, kBands = 8;
    struct Band { uint8_t form; uint32_t seed; bool mute; uint32_t strikes; float loud; bool locked; uint32_t track; };       // track: changes when another is there
    void draw(enaga::Canvas &c, const Band *bands);
private:
    static int from(int band) { return band * kHigh / kBands; }
    void print(int band, const Band &b);
    uint32_t seed_[kBands] = {}, strikes_[kBands] = {}, track_[kBands] = {};
    uint8_t form_[kBands] = {}, out_[kBands] = {};      // out: how much of a new band has come in, in columns
    bool begun_ = false;
    float jump_[kBands] = {}, light_[kBands] = {};
    uint8_t new_[kHigh][kWide], page_[kHigh][kWide];    // 1 where there is ink
};

}  // namespace machines
