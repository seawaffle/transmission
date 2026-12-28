// DRIFT: the sixteen scenes are places on a 4 x 4 map, and the tracks walk between them one at a time. A track that comes
// to a stored scene becomes that scene's track. In a blank one a whole set is dealt when the first arrives, and those that
// follow take their own parts of it; once nobody is there or on the way it is forgotten, so the next to come finds another.
// The form and the tuning belong to a set, not a track: they are those of the place where most of the tracks are.
#pragma once

#include "player.hpp"

namespace machines {

class Wander {
public:
    static constexpr int kPlaces = 16, kTracks = State::kTracks;
    static constexpr uint32_t kHoldMs = 180000;         // how long a track that was worked on stays where it is
    // All of them in one place, as they are now, and everything dealt is forgotten. -1: some blank place they weren't in.
    void settle(int place, Player &p, uint32_t stored, Rng &g);
    void touch(int track, Player &p, uint32_t now);     // worked on by hand
    void halt(int track, Player &p) { stay(track, p); }
    void halt(Player &p) { for (int t = 0; t < kTracks; t++) stay(t, p); }      // nobody is on the way any more
    void keep(const Player &p) { const int i = together(); if (i >= 0 && dealt(i)) sets_[i] = p.state; }     // the set changed as a whole
    // Every frame. A bit for each track that has just arrived.
    uint32_t update(Player &p, const State *scenes, uint32_t stored, Rng &g, uint32_t now);

    int at(int track) const { return at_[track]; }
    int going(int track) const { return going_[track]; }        // -1: nowhere
    bool held(int track, uint32_t now) const { return held_[track] && now - touched_[track] < kHoldMs; }
    int together() const { for (int t = 1; t < kTracks; t++) if (at_[t] != at_[0]) return -1; return at_[0]; }
    int most() const { return most_; }                  // the place whose form it has
    bool dealt(int place) const { return dealt_ >> place & 1u; }
    const State &set(int place) const { return sets_[place]; }
    uint32_t deals() const { return deals_; }
private:
    int beside(int place, Rng &g) const;
    int bound(int place) const { int n = 0; for (int t = 0; t < kTracks; t++) n += at_[t] == place || going_[t] == place; return n; }
    void forget();                                      // the dealt sets that nobody is in
    void stay(int track, Player &p) { if (going_[track] < 0) return; p.cancel(track); if (p.crossed(track) != crossed_[track]) at_[track] = going_[track]; crossed_[track] = p.crossed(track); going_[track] = -1; }
    State sets_[kPlaces];
    uint32_t dealt_ = 0, deals_ = 0, touched_[kTracks] = {}, crossed_[kTracks] = {}, last_ = 0;
    int at_[kTracks] = {}, going_[kTracks] = {-1, -1, -1, -1, -1, -1, -1, -1}, place_ = 0, most_ = 0;
    bool held_[kTracks] = {};
    float left_ = 1;                                    // until the next move, in average waits
};

}  // namespace machines
