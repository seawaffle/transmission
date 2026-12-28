// SPACE's page: what is in the three delays, as three sheets of lines printed one over another, and worn where little
// of them got through the link. Main context.
#pragma once

#include <enaga/app.hpp>

#include "link.hpp"

namespace machines {

class Sheets {
public:
    static constexpr int kTop = 12, kHigh = 91, kRows = 47, kPast = 256, kWide = 128, kStep = 2;      // slots a column
    // tall: 0-1, how long it takes to die away, 1 never. mix 0-1.
    void draw(enaga::Canvas &c, const Link &link, float tall, float mix);
private:
    void follow(const Link &link);
    void column(int line, uint32_t at, const float *energy);
    // A column is made once, when its sound goes into a delay, and then only moves.
    int16_t bend_[Space::kLines][kRows][kPast] = {};    // how far the lines bend there, 256 a line's distance
    uint8_t much_[Space::kLines][kRows][kPast] = {};    // how much sound there was
    uint8_t through_[kPast] = {};                       // how much got through the link when it came out
    float soft_[Space::kLines][2][kRows] = {}, mean_[Space::kLines][kRows] = {}, half_[Space::kLines][kRows] = {}, share_ = 0;
    uint32_t seen_ = 0, began_ = 0;
    uint8_t page_[kHigh * kWide];
};

}  // namespace machines
