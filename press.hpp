// NEED's page: one track's part of the link as a band of ink, and everybody else's as lines closing in on it. Main context.
#pragma once

#include <enaga/app.hpp>

#include "link.hpp"

namespace machines {

class Press {
public:
    static constexpr int kTop = 19, kHigh = 84, kWide = 128, kStep = 2, kPast = 256;      // slots a column
    void follow(const Link &link, float rate);          // rate: numbers a slot, for everybody. Every frame, seen or not, so that the page opens full
    void draw(enaga::Canvas &c, int track);
private:
    static constexpr int kWho = 9;                      // the tracks, and SPACE
    uint8_t part_[kPast][kWho] = {}, got_[kPast][8] = {}, want_[kPast][8] = {};     // each one's part of a column, 0-255; how much that was; how far it asked and got nothing
    float soft_[kWho][2] = {}, full_[8][2] = {}, half_[kWho] = {}, hungry_[8] = {};
    uint32_t seen_ = 0;
};

}  // namespace machines
