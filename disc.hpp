// TRICK's page: a strike as a disc, and what the trick does to it. SPILL sends its eight bands off one after another, BLOOM lets
// it grow out of a point until it lands, HANG sticks on a piece of it. It does so with the sound. Main context.
#pragma once

#include <enaga/app.hpp>

#include "link.hpp"
#include "params.hpp"

namespace machines {

class Disc {
public:
    static constexpr int kTop = 19, kHigh = 84, kWide = 128, kRound = 40, kMiddle = 41;      // rows, columns; its radius and middle row
    void draw(enaga::Canvas &c, const Link &link, int track, const TrackState &t, uint32_t ms);       // on paper
private:
    void cut();                                         // the table of the disc: where in its turn each dot is
    uint8_t far_[kHigh][2 * kRound + 1], turn_[kHigh][2 * kRound + 1];         // from the middle, in thirds of a dot; 0-255 round it
    bool ready_ = false;
    int track_ = -1, kind_ = -1;
    uint32_t strikes_ = 0, ms_ = 0;
    float shift_[8] = {}, open_ = 1, stuck_ = 0, scroll_ = 0, jump_ = 0, ink_ = .5f;       // as shown: each follows what it should be
};

}  // namespace machines
