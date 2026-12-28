#include "mods.hpp"

#include <enaga/dsp.hpp>

namespace machines {

using namespace enaga;

namespace {

float chance(uint32_t seed, uint32_t i) {               // the same for the same two, -1 to 1
    uint32_t h = seed * 374761393u + i * 668265263u;
    h = (h ^ h >> 13) * 1274126177u;
    return float(int32_t(h ^ h >> 16)) * (1 / 2147483648.0f);
}

}  // namespace

float Mods::shape(const TrackState &t, int k, uint32_t whole, float part) {
    const uint32_t cycle = uint32_t(cycle_of(t.v[mod_of(k, kSpeed)])), round = whole / cycle, seed = uint32_t(t.seed) * 8 + uint32_t(k);
    const float x = (float(whole % cycle) + part) / float(cycle);
    switch (t.v[mod_of(k, kShape)]) {
    case kWave: return dsp::sin_turns(x);
    case kRamp: return 2 * x - 1;
    case kStepped: return chance(seed, round);
    case kWalk: { const float a = chance(seed, round), b = chance(seed, round + 1); return a + (b - a) * x * x * (3 - 2 * x); }
    default: return 0;
    }
}

void Mods::step(const State &s, const Link &link, float ticks) {
    part_ += ticks;
    const uint32_t was = whole_;
    while (part_ >= 1) { part_ -= 1; whole_ = whole_ + 1; }
    for (int t = 0; t < State::kTracks; t++) for (int k = 0; k < kMods; k++) {
        const int16_t *v = s.track[t].v;
        if (!v[mod_of(k, kDepth)]) { m_[t][k] = 0; continue; }
        if (v[mod_of(k, kShape)] == kStarved) {         // how little of what it asks for it gets
            const int got = link.got(t);
            const float want = got ? 1 / (1 + .5f * float(got)) : link.asking(t) ? 1.0f : 0.0f, quick = 3 * ticks / float(cycle_of(v[mod_of(k, kSpeed)]));
            hungry_[t][k] += (want - hungry_[t][k]) * (quick > 1 ? 1 : quick);
            m_[t][k] = hungry_[t][k];
            if (was / kEvery != whole_ / kEvery) past_[t][k][whole_ / kEvery % kPast] = uint8_t(hungry_[t][k] * 255);
        } else m_[t][k] = shape(s.track[t], k, whole_, part_);
    }
}

float Mods::when(const State &s, int t, int k, int32_t ago) const {
    const TrackState &x = s.track[t];
    const uint32_t now = whole_, then = now - uint32_t(ago);
    if (!x.v[mod_of(k, kDepth)] || int32_t(then) < 0) return 0;
    if (x.v[mod_of(k, kShape)] != kStarved) return shape(x, k, then, 0);
    return ago <= 0 ? m_[t][k] : float(past_[t][k][then / kEvery % kPast]) * (1 / 255.0f);
}

float Mods::by(const State &s, int t, int p) const {
    const TrackState &x = s.track[t];
    float sum = 0;
    for (int k = 0; k < kMods; k++) if (target(x, k) == p) sum += m_[t][k] * float(x.v[mod_of(k, kDepth)]) * .01f * reach_of(p);
    return sum;
}

int Mods::now(const State &s, int t, int p) const {
    const float d = by(s, t, p);
    if (d == 0) return s.track[t].v[p];
    const enaga::ui::Param &r = kTrackParams[p];
    const int v = s.track[t].v[p] + int(d + (d < 0 ? -.5f : .5f));
    return v < r.min ? r.min : v > r.max ? r.max : v;
}

Link::Sway Mods::sway(const State &s, int t) const {
    Link::Sway w;
    const TrackState &x = s.track[t];
    for (int k = 0; k < kMods; k++) {
        const float d = m_[t][k] * float(x.v[mod_of(k, kDepth)]) * .01f;
        switch (target(x, k)) {
        case kPitch:                                    // STEPS keeps to the set's own notes, an octave or so either way
            w.tune *= x.v[mod_of(k, kShape)] == kStepped ? degree(s.scale, int(d * 7 + (d < 0 ? -.5f : .5f))) : dsp::exp2(d);
            break;
        case kMallet: w.hard += d * 2.2f; break;
        case kPlace: w.point += d * .5f; break;
        case kLevel: {
            const float was = float(x.v[kLevel]);
            float is = was + d * reach_of(kLevel);
            is = is < 0 ? 0 : is > 100 ? 100 : is;
            if (was > 0) w.gain *= is * is / (was * was);
        } break;
        default: break;
        }
    }
    return w;
}

}  // namespace machines
