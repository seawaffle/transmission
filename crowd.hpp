// SCENES' page: the sixteen numbers, on their map of 4 x 4, which stretches to where the tracks are. A number is cut into
// eight strips, one a track, the first at the top, and those of the tracks that are there are lit. Main context.
#pragma once

#include <enaga/app.hpp>

namespace machines {

class Crowd {
public:
    static constexpr int kTop = 12, kHigh = 91, kWide = 128, kGap = 2;
    struct One { int at, going; bool still; uint32_t strikes; float loud; };         // at, going: a place, or -1. still: it won't move
    void draw(enaga::Canvas &c, const One *tracks, uint32_t stored, uint32_t now);
private:
    void stretch(const int *count, float *cuts, float whole, float least) const;     // eases the cuts towards where they should be
    float across_[5] = {}, down_[5] = {};
    float jump_[8] = {}, light_[8] = {}, in_[8] = {};   // in: how much of a strip has come to where it is, 0 to 1
    uint32_t strikes_[8] = {};
    int at_[8] = {};
    bool begun_ = false;
};

}  // namespace machines
