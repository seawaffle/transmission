// COPY's page: a sound and what its copy made of it. Fine grey lines are what it was, black is what was kept, and hatched
// ink is what the copy put where there was nothing. Main context.
#pragma once

#include <enaga/app.hpp>

#include "copy.hpp"
#include "outline.hpp"

namespace machines {

class Kept {
public:
    static constexpr int kTop = 19, kHigh = 84, kWide = 128;
    // place: how far through the sound it is playing, 0-1; below 0, it isn't.
    void draw(enaga::Canvas &c, const Copy *copy, const Outline *was, float place);
private:
    void print(const Copy &copy, const Outline &was);
    void lay_out(const Outline &was);
    uint32_t id_ = 0;                                   // whose page it is
    int printed_ = 0;                                   // columns of the new page that are out
    float row_[Outline::kBands + 1];                    // where each band is on the page: more room where there is more sound
    uint8_t new_[kHigh * kWide], page_[kHigh * kWide];
    bool blank_ = true;
};

}  // namespace machines
