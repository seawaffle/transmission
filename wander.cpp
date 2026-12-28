#include "wander.hpp"

#include <enaga/dsp.hpp>

namespace machines {

using namespace enaga;

namespace { float wait(Rng &g) { const float u = g.unit(); return -.6931f * dsp::log2(u < .002f ? .002f : u); } }     // as chance spaces them, 1 on average

int Wander::beside(int place, Rng &g) const {
    for (;;) {
        const int way = g.below(4), x = place % 4 + (way == 0) - (way == 1), y = place / 4 + (way == 2) - (way == 3);
        if (x >= 0 && x < 4 && y >= 0 && y < 4) return y * 4 + x;
    }
}

void Wander::forget() { for (int i = 0; i < kPlaces; i++) if (dealt_ >> i & 1u && !bound(i)) dealt_ &= ~(1u << i); }

void Wander::settle(int place, Player &p, uint32_t stored, Rng &g) {
    if (place < 0) {
        int blank[kPlaces], n = 0;
        for (int i = 0; i < kPlaces; i++) if (!(stored >> i & 1u) && i != place_) blank[n++] = i;
        place = n ? blank[g.below(n)] : g.below(kPlaces);
    }
    for (int t = 0; t < kTracks; t++) { stay(t, p); at_[t] = place; held_[t] = false; crossed_[t] = p.crossed(t); }
    place_ = most_ = place;
    dealt_ = 0;
    if (!(stored >> place & 1u)) { sets_[place] = p.state; dealt_ = 1u << place; }
    left_ = wait(g);
}

void Wander::touch(int t, Player &p, uint32_t now) {
    stay(t, p);
    held_[t] = true;
    touched_[t] = now;
    forget();
}

uint32_t Wander::update(Player &p, const State *scenes, uint32_t stored, Rng &g, uint32_t now) {
    uint32_t arrived = 0, gone = now - last_;
    last_ = now;
    for (int t = 0; t < kTracks; t++) {
        if (p.crossed(t) != crossed_[t]) {
            crossed_[t] = p.crossed(t);
            if (going_[t] >= 0) { at_[t] = going_[t]; going_[t] = -1; arrived |= 1u << t; }
        }
    }
    auto set = [&](int place) -> const State & { return stored >> place & 1u ? scenes[place] : sets_[place]; };
    if (arrived) {
        int count[kPlaces] = {}, best = most_;
        for (int t = 0; t < kTracks; t++) count[at_[t]]++;
        for (int i = 0; i < kPlaces; i++) if (count[i] > count[best]) best = i;
        if (best != most_) { most_ = best; const State &s = set(best); p.state.form = s.form; p.state.plot = s.plot; if (!p.state.any_locked()) p.state.scale = s.scale; }
        forget();
    }

    const int drift = p.state.global[kDrift];
    if (!drift || !p.playing()) {
        if (!drift) { for (int t = 0; t < kTracks; t++) stay(t, p); forget(); }
        return arrived;
    }
    int free[kTracks], n = 0;                           // a muted or locked track stays as it was
    for (int t = 0; t < kTracks; t++) {
        if (p.state.track[t].mute || p.state.track[t].locked) { stay(t, p); continue; }
        if (going_[t] < 0 && !held(t, now) && p.ready(t)) free[n++] = t;
    }
    if (!n) return arrived;
    gone = gone > 250 ? 250 : gone;                     // it was away with a file, or has just begun
    left_ -= float(gone) * .001f * float(n) / drift_seconds(drift);
    if (left_ > 0) return arrived;
    left_ = wait(g);

    int track, to;
    if (g.unit() * 100 < float(p.state.global[kStray])) { track = free[g.below(n)]; to = beside(at_[track], g); }       // its own way
    else {                                              // or after the others; on from there once all have come
        int behind[kTracks], k = 0;
        for (int i = 0; i < n; i++) if (at_[free[i]] != place_) behind[k++] = free[i];
        if (!k) {
            for (int t = 0; t < kTracks; t++) if (going_[t] >= 0) return arrived;
            place_ = beside(place_, g);
            for (int i = 0; i < n; i++) if (at_[free[i]] != place_) behind[k++] = free[i];
            if (!k) return arrived;
        }
        track = behind[g.below(k)];
        to = place_;
    }
    if (!(stored >> to & 1u) && !(dealt_ >> to & 1u)) {
        sets_[to] = p.state;
        deal(sets_[to], g);
        dealt_ |= 1u << to;
        deals_++;
    }
    going_[track] = to;
    p.prepare(track, set(to).track[track]);
    return arrived;
}

}  // namespace machines
