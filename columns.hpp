// MIXER's page: a solid column a track, as high as its level. Its ink wears away when the track gets little of what it asks of
// the link. A strike lifts it and prints it afresh. Muted, it is hollow. Main context.
#pragma once

#include <enaga/app.hpp>

#include "link.hpp"

namespace machines {

class Columns {
public:
    static constexpr int kTop = 12, kFoot = 92, kWide = 14, kApart = 16, kHighest = 74;    // kFoot: the row they stand on
    struct One { int level; bool mute; uint32_t strikes; float loud; };         // level 0 to 100
    void follow(const Link &link, float rate);          // every frame: what each gets. rate: numbers a slot, all together
    float fed(int track) const;                         // 0 to 1, from what it got a slot while it was asking
    void draw(enaga::Canvas &c, const One *tracks, int group, int chosen);                 // group: the four under the knobs
private:
    float high_[8] = {}, lift_[8] = {}, light_[8] = {};
    uint32_t strikes_[8] = {};
    float got_[8] = {4, 4, 4, 4, 4, 4, 4, 4};           // numbers a slot
    uint32_t seen_ = 0;
    bool begun_ = false;
};

}  // namespace machines
