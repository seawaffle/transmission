#include "columns.hpp"

#include "draw.hpp"
#include "grain.hpp"

namespace machines {

using namespace enaga;

void Columns::follow(const Link &link, float rate) {
    const uint32_t now = link.slots();
    if (now - seen_ > 120) seen_ = now - 120;
    for (; seen_ != now; seen_++) {
        const Link::Column &from = link.column(int(now - 1 - seen_));
        for (int t = 0; t < 8; t++) if (from.share[t] || link.asking(t)) got_[t] += (float(from.share[t]) * (1 / 15.0f) * rate - got_[t]) * .025f;      // over 0.4 s; at rest it stays
    }
}

// Even steps for every doubling: 0.1 numbers a slot is next to nothing, 4 is all it can use.
float Columns::fed(int track) const {
    const float x = got_[track] < .05f ? .05f : got_[track], f = .62f + .2f * dsp::log2(x);
    return f < 0 ? 0 : f > 1 ? 1 : f;
}

void Columns::draw(Canvas &c, const One *tracks, int group, int chosen) {
    const uint8_t (*const grained)[256] = grain();
    for (int t = 0; t < 8; t++) {
        const One &k = tracks[t];
        const float goal = float(k.level * kHighest) * .01f;
        high_[t] = begun_ ? high_[t] + (goal - high_[t]) * .5f : goal;
        if (!begun_) strikes_[t] = k.strikes;
        if (k.strikes != strikes_[t]) { strikes_[t] = k.strikes; if (!k.mute) { lift_[t] = 2 + 4 * k.loud; light_[t] = 1; } }
        const int high = int(high_[t] + .5f), lift = int(lift_[t] + .5f), x0 = 1 + t * kApart, top = kFoot - high - lift, shade = 11 + int(4 * light_[t] + .5f);
        if (k.mute) {
            if (high > 1) c.frame(x0, top, kWide, high, 7);
            else c.rect(x0, kFoot - 1, kWide, 1, 7);
        } else if (high < 1) {
            c.rect(x0, kFoot - 1, kWide, 1, 4);
        } else {
            const int whole = 80 + int(168 * fed(t));   // of 256: how much of the ink holds
            const int sheet = int(strikes_[t] * 29 + uint32_t(t) * 13);                 // a new part of the grain each strike
            for (int y = 0; y < high; y++) {
                const uint8_t *g = grained[(sheet + y) & 63], *under = grained[(sheet + y + 31) & 63];
                uint8_t *to = c.data() + (top + y) * 128 + x0;
                for (int x = 0; x < kWide; x++) {
                    const int at = (sheet * 3 + x) & 255;
                    if (g[at] < whole) to[x] = uint8_t(shade);
                    else if (under[at] > 184) to[x] = 4;
                }
            }
        }
        const char *const rows = letter(char('1' + t));
        for (int y = 0; y < 5; y++) for (int x = 0; x < 3; x++) if ((rows[y] - '0') >> (2 - x) & 1) c.rect(x0 + 4 + x * 2, kFoot + 3 + y + (y > 2), 2, y == 2 ? 2 : 1, uint8_t(t == chosen ? 15 : t / 4 == group ? 9 : 5));
        lift_[t] *= .68f;
        light_[t] *= .86f;
    }
    begun_ = true;
}

}  // namespace machines
