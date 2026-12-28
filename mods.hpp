// What the modulators do: two a track, in time with the tempo, whether it plays or not. Audio context.
#pragma once

#include "params.hpp"

namespace machines {

class Mods {
public:
    void restart() { whole_ = 0; part_ = 0; }
    void step(const State &s, const Link &link, float ticks);                    // so many ticks on
    const float *at(int track) const { return m_[track]; }                       // each one's place, -1 to 1
    uint32_t ticks() const { return whole_; }           // since the start
    float when(const State &s, int track, int k, int32_t ago) const;             // for the screen: so many ticks ago, or below 0 to come
    float by(const State &s, int track, int param) const;                        // how far a setting is moved
    int now(const State &s, int track, int param) const;                         // and what that makes it
    Link::Sway sway(const State &s, int track) const;                            // what moves while it rings
private:
    static constexpr int kEvery = 12, kPast = 300;      // STARVE can't be worked out again: what it was, so many ticks apart
    static float shape(const TrackState &t, int k, uint32_t whole, float part);
    uint8_t past_[State::kTracks][kMods][kPast] = {};
    float m_[State::kTracks][kMods] = {}, hungry_[State::kTracks][kMods] = {};
    volatile uint32_t whole_ = 0;
    float part_ = 0;
};

}  // namespace machines
