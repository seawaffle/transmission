// The instrument without its panel: the state, the sounds made from it in the background, the sequencer, the link.
#pragma once

#include "deal.hpp"
#include "mods.hpp"
#include "outline.hpp"
#include "picture.hpp"

namespace machines {

class Player {
public:
    static constexpr int kTracks = State::kTracks;
    State state;                                        // the main context's; the audio reads it
    bool init();

    // Main context. refresh() starts the background worker when a sound no longer matches the state.
    void refresh();
    bool busy() const { return making_ >= 0; }
    int making() const { return making_; }
    bool ready(int track) const { return current_[track] >= 0; }
    const Copy *sound(int track) const { return ready(track) ? &voices_[track][current_[track]].way[0] : nullptr; }
    const Outline *outline(int track) const { return ready(track) ? &outlines_[track][current_[track]] : nullptr; }
    const Picture &picture(int track) const { return pictures_[track]; }
    int view(int track) const { return pictures_[track].view(turn_[track]); }      // the side it shows just now
    void turn();                                        // every frame: turns the machines as far as they have played
    void settled(bool yes) { settled_ = yes; }          // no knob has moved for a moment: portraits may be drawn
    float phase(int track) const {                      // how far round its pattern, 0-1
        const int16_t *v = state.track[track].v;
        const int round = ticks_of(v[kDiv]) * v[kSteps];
        return (float(tick_ % round) + part_) / float(round);
    }
    void first(int track) { first_ = track; }           // the track to make first: the one in hand

    // A track that is to become another: its sound is made ahead, and it changes over when its loop comes round, or at the
    // next four bars if that is a long way off.
    void prepare(int track, const TrackState &next);
    void cancel(int track) { asked_[track] = false; }
    uint32_t crossed(int track) const { return crossed_[track]; }       // how often it has

    void play(bool on);
    void play_same() { alike_again_ = true; play(true); }                         // from the top, with the same chance each time
    bool playing() const { return playing_; }
    void restart() { restart_ = true; }
    void strike(int track, float accent);               // by hand
    int step(int track) const { return step_[track]; }
    const Mods &mods() const { return mods_; }
    void rate(float v) { rate_ = v; }                   // RATE as it is just now: it may have wandered off from its knob
    float rate() const { return rate_ < 0 ? float(state.global[kRate]) : rate_; }
    int ways(int track) const { return current_[track] < 0 || !has_ways(state.track[track]) ? 0 : voices_[track][current_[track]].made; }    // made so far, of kWays
    bool sounds_made() const { for (int t = 0; t < kTracks; t++) if (stale(t)) return false; return true; }
    bool ways_made() const { for (int t = 0; t < kTracks; t++) if (stale(t) || lacking(t)) return false; return true; }
    void remake() { for (TrackState &m : made_) m.seed ^= 1; }           // every sound again, to time it. Not while the worker runs
    int tick() const { return tick_; }                  // 96 a quarter note
    uint32_t bars() const { return bars_; }             // how many have begun

    // Audio context.
    void audio(float *left, float *right);              // Link::kBlock frames, added
    Link link;
    uint32_t held = 0;                                  // effects held, a bit each
    uint32_t aimed = 0;                                 // tracks they are aimed at; none: all
    uint8_t pressure[kEffects] = {}, lean[kTracks] = {};

    struct Struck { uint32_t count = 0; float level = 0, hz = 0; } struck[kTracks];     // for the screen and the lights
private:
    static void job(void *self);
    enum Built { kMade, kUnwanted, kStopped };
    template <class F> Built build(Copy &copy, Outline *outline, const TrackState &want, F wanted);
    bool make();                                        // false: interrupted
    bool make_ways();
    bool portray(bool all);
    bool lacking(int track) const;                      // some of its ways aren't made yet
    bool faded(int track) const;                        // its portrait no longer matches it
    void sequence();
    void stall(float *left, float *right);
    bool sounded_ = false;                              // it was playing in the last block
    int alone_[kTracks] = {};                           // blocks since a strike, while stopped
    static constexpr int kMoment = 65536;               // more than the longest eighth note
    float *moment_[2] = {};
    bool stalled_ = false;
    uint32_t stall_at_ = 0;
    int stall_in_ = 0, stall_long_ = 0;
    float stall_wet_ = 0;
    static int laid_out(int form, int plot, int tick);
    bool absent(int track, int tick) const;
    void hit(int track, float accent, int note, bool by_hand = false);
    bool stale(int track) const { return current_[track] < 0 || !same_sound(made_[track], state.track[track]); }
    bool prepared(int track) const { return asked_[track] && made_ahead_[track] == asks_[track]; }
    bool pending() const { for (int t = 0; t < kTracks; t++) if (asked_[t] && !prepared(t)) return true; return false; }
    void cross(int track);
    TrackState next_[kTracks];
    volatile bool asked_[kTracks] = {}, alike_[kTracks] = {};           // alike: it needs no other sound
    volatile uint32_t asks_[kTracks] = {}, made_ahead_[kTracks] = {}, crossed_[kTracks] = {};   // made_ahead: for which asking
    // A track's sound, and the other ways it is made when a modulator moves something in it. Two: one plays, one is made.
    struct Voice { Copy way[1 + kWays]; volatile uint8_t which[kWays] = {}; volatile int made = 0; TrackState from; };     // which: some come out alike
    Voice voices_[kTracks][2];
    Mods mods_;
    volatile float rate_ = -1;
    uint32_t copied_ = 0;
    Outline outlines_[kTracks][2];                      // what each was copied from
    TrackState made_[kTracks], drawn_[kTracks];
    Picture pictures_[kTracks];
    Easel easel_;
    float turn_[kTracks] = {};
    uint32_t spun_[kTracks] = {};
    volatile bool settled_ = true;
    volatile int current_[kTracks];
    volatile int making_ = -1, first_ = 0;
    Mdct studio_[Link::kSizes];                         // the background's own codecs
    Render render_;
    Cast cast_;
    float *sound_ = nullptr;
    static constexpr int kLongest = 48000 * 5 + 4800;
    volatile bool playing_ = false, restart_ = false, alike_again_ = false;
    volatile int by_hand_[kTracks] = {};                // an accent + 1, waiting for the audio
    int step_[kTracks] = {}, count_[kTracks] = {};
    int tick_ = 0;
    uint32_t bars_ = 0;
    float part_ = 0;
    Rng chance_{9};
};

}  // namespace machines
