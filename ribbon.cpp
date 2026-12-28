#include "ribbon.hpp"

#include "draw.hpp"
#include "grain.hpp"

namespace machines {

using namespace enaga;

void Ribbon::draw(Canvas &c, const State &s, const Mods &m, int track, int chosen) const {
    const TrackState &t = s.track[track];
    const uint8_t (*const grained)[256] = grain();
    float depth[kMods];
    int quickest = 3072;
    for (int k = 0; k < kMods; k++) {
        depth[k] = float(t.v[mod_of(k, kDepth)]) * .01f;
        if (depth[k] != 0 && cycle_of(t.v[mod_of(k, kSpeed)]) < quickest) quickest = cycle_of(t.v[mod_of(k, kSpeed)]);
    }
    const bool on = depth[0] != 0 || depth[1] != 0;
    // Eight turns of the quicker one across the past, but a bar at least and eight at most.
    int span = quickest * 8;
    span = span < 384 ? 384 : span > 3072 ? 3072 : span;
    const float each = float(span) / kNow;              // ticks a column. Columns stand still in time, so nothing shimmers as they go by
    const uint32_t now = m.ticks();
    const int32_t column = int32_t(float(now % 3072000) / each);
    auto high = [&](float a) { return float(kMiddle) - a * depth[0] * kHigh; };
    auto thick = [&](float b) { const float x = kThick + b * depth[1] * kMore; return on ? x < 1 ? 1.0f : x : .5f; };
    if (on) for (int x = 0; x < 128; x++) {
        const int32_t ago = int32_t(now % 3072000) - int32_t((float(column + x - kNow) + .5f) * each);
        if (int32_t(now) - ago < 0) continue;
        const float y = high(m.when(s, track, 0, ago)), h = thick(m.when(s, track, 1, ago));
        const int top = int(y - h + .5f), foot = int(y + h + .5f);
        const bool past = x <= kNow;
        for (int r = top < 18 ? 18 : top; r < foot && r < 104; r++) {
            const int w = grained[(r * 1) & 63][uint32_t(column + x) & 255];
            if (past ? w < 246 : w < 104) c.data()[r * 128 + x] = past ? 0 : 8;
        }
    } else for (int x = 0; x < 128; x += 4) c.data()[kMiddle * 128 + x] = 6;
    // The names, on the thing itself.
    const float y = high(m.at(track)[0]), h = thick(m.at(track)[1]);
    for (int k = 0; k < kMods; k++) {
        const char *const name = depth[k] != 0 ? kTrackParams[target(t, k)].name : "OFF";
        const int wide = tiny_width(name), x = kNow + 5;
        int at = k ? int(y + h + 4.5f) : int(y - 2 + .5f);
        if (!on) at = kMiddle - 9 + k * 14;
        else if (k && depth[1] == 0) continue;
        else if (!k && depth[0] == 0) continue;
        if (at > 97) at = k ? int(y - h - 8.5f) : 97;
        if (at < 19) at = 19;
        c.rect(x - 1, at - 1, wide + 2, 7, 13);
        tiny(c, x, at, name, k == chosen ? 0 : 6);
        if (on && !k) c.rect(kNow + 1, at + 2, 3, 1, k == chosen ? 0 : 6);
        if (on && k) { const int from = int(y + h + .5f); if (at > from) c.rect(kNow + 1, from + 1, 1, at + 2 - from, k == chosen ? 0 : 6), c.rect(kNow + 1, at + 2, 3, 1, k == chosen ? 0 : 6); }
    }
}

}  // namespace machines
