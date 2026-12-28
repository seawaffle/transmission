#include "player.hpp"

#include <enaga/string.h>

#include <enaga/app.hpp>
#include <enaga/dsp.hpp>

namespace machines {

using namespace enaga;

bool Player::init() {
    for (int i = 0; i < Link::kSizes; i++) if (!studio_[i].init(128 << i)) return false;
    for (int t = 0; t < kTracks; t++) current_[t] = -1;
    sound_ = new float[kLongest];
    for (float *&m : moment_) { m = new float[kMoment]; if (!m) return false; memset(m, 0, kMoment * 4); }
    return sound_ && link.init();
}

void Player::refresh() {
    if (worker::running()) return;
    if (pending()) { worker::start(this, job); return; }
    for (int t = 0; t < kTracks; t++) if (stale(t) || lacking(t) || (settled_ && (faded(t) || !pictures_[t].turns()))) { worker::start(this, job); return; }
}

// Every track's sound first; a picture of each; the other ways of those that have them; then the pictures' other sides.
void Player::job(void *self) {
    Player &p = *static_cast<Player *>(self);
    if (p.make() && p.portray(false) && p.make_ways()) p.portray(true);
}

bool Player::faded(int t) const {
    static const uint8_t seen[] = {kBody, kPitch, kLength, kSpread, kEdge};
    if (!pictures_[t].ready() || drawn_[t].seed != state.track[t].seed) return true;
    for (int p : seen) if (drawn_[t].v[p] != state.track[t].v[p]) return true;
    return false;
}

// The portraits, once every sound is made. Anything to hear comes first; then every machine from one side, so there is
// something to see; then, if all, the other sides, the track in hand first. False: there is something more urgent.
bool Player::portray(bool all) {
    for (;;) {
        int t = -1;
        for (int i = 0; i < kTracks; i++) if (stale(i)) return false;
        if (pending()) return false;
        if (!settled_) return true;
        for (int i = 0; i < kTracks && t < 0; i++) { const int k = (first_ + i) % kTracks; if (faded(k)) t = k; }
        const bool fresh = t >= 0;
        if (!fresh && !all) return true;
        for (int i = 0; i < kTracks && t < 0; i++) { const int k = (first_ + i) % kTracks; if (lacking(k)) return false; if (!pictures_[k].turns()) t = k; }
        if (t < 0) return true;
        const TrackState now = fresh ? state.track[t] : drawn_[t];
        const int had = pictures_[t].have();
        easel_.start(now);
        if (!fresh) easel_.side(had);
        while (easel_.work()) {
            if (!worker::yield() || !settled_) return false;
            for (int i = 0; i < kTracks; i++) if (stale(i)) return false;
            if (pending()) return false;
        }
        if (fresh) { pictures_[t].show(easel_); drawn_[t] = now; }
        else pictures_[t].add(easel_);
        if (!fresh && pictures_[t].have() == had) return false;       // no memory: it stays as it is
        if (!worker::yield()) return false;
    }
}

// Low machines turn slowly and high ones fast, each its own way round.
void Player::turn() {
    for (int t = 0; t < kTracks; t++) {
        const uint32_t now = link.spun(t);
        const float rate = (.25f + .012f * float(state.track[t].v[kPitch])) * (state.track[t].seed & 1 ? 1 : -1);
        turn_[t] = dsp::wrap(turn_[t] + float(int32_t(now - spun_[t])) * (1 / 65536.0f) * rate);
        spun_[t] = now;
    }
}

// One sound, from its settings to its copy. wanted: asked as it goes along; when it says no, all of it is dropped.
template <class F> Player::Built Player::build(Copy &copy, Outline *outline, const TrackState &want, F wanted) {
    const Plan p = plan(want);
    link.forget(&copy);
    cast(p.recipe, want.seed, cast_);
    int frames = int(p.recipe.seconds * 48000);
    if (frames > kLongest) frames = kLongest;
    render_.start(p.recipe, cast_, sound_, sound_, frames);
    while (render_.work(3000)) {
        if (!worker::yield()) return kStopped;
        if (!wanted()) return kUnwanted;
    }
    const int fade = frames / 5 < 3840 ? frames / 5 : 3840;
    for (int i = 0; i < fade; i++) sound_[frames - 1 - i] *= float(i) / float(fade);
    // Its loudest third to a level of 1.
    float energy[48] = {}, loud = 1e-9f;
    for (int i = 0; i < 48; i++) {
        const int a = frames / 48 * i, b = a + frames / 48;
        for (int j = a; j < b; j++) energy[i] += sound_[j] * sound_[j];
        if ((i & 7) == 7) worker::yield();
    }
    for (int i = 0; i < 16; i++) {
        for (int j = i + 1; j < 48; j++) if (energy[j] > energy[i]) { const float x = energy[i]; energy[i] = energy[j]; energy[j] = x; }
        loud += energy[i] / float(16 * (frames / 48));
    }
    if (outline && !outline->make(studio_[frames < 30000 ? 2 : 3], sound_, frames, worker::yield)) return kStopped;
    if (!copy.make(studio_[want.v[kFrame]], sound_, frames, cast_, p.damage, nullptr, worker::yield)) return kStopped;
    copy.base = p.recipe.pitch;
    copy.id = ++copied_;
    copy.scale(dsp::rsqrt(loud));
    return kMade;
}

// The worker: one stale track after another, the one in hand first. A sound that changes under it is started again.
bool Player::make() {
    static TrackState want;
    for (;;) {
        int t = -1;
        for (int i = 0; i < kTracks && t < 0; i++) { const int k = (first_ + i) % kTracks; if (stale(k)) t = k; }
        const bool ahead = t < 0;                       // nothing is wanted now: then what is wanted next
        for (int k = 0; k < kTracks && t < 0; k++) if (asked_[k] && !prepared(k)) t = k;
        if (t < 0) break;
        const uint32_t ask = asks_[t];
        if (ahead) {
            want = next_[t];
            if (same_sound(made_[t], want)) { alike_[t] = true; made_ahead_[t] = ask; continue; }
        } else {
            making_ = t;
            made_ahead_[t] = 0;                         // it was in the place this one will take
            want = state.track[t];
        }
        // Whether it is still wanted. What the hands have changed comes before what is on its way.
        auto wanted = [&] {
            if (!ahead) return same_sound(want, state.track[t]);
            for (int i = 0; i < kTracks; i++) if (stale(i)) return false;
            return asked_[t] && asks_[t] == ask;
        };
        const int spare = current_[t] == 0 ? 1 : 0;
        Voice &voice = voices_[t][spare];
        voice.made = 0;
        const Built built = build(voice.way[0], &outlines_[t][spare], want, wanted);
        if (built == kStopped) { making_ = -1; return false; }
        if (built == kUnwanted) continue;
        voice.from = want;
        if (ahead) { alike_[t] = false; made_ahead_[t] = ask; }
        else { made_[t] = want; current_[t] = spare; }
    }
    making_ = -1;
    return true;
}

bool Player::lacking(int t) const {
    if (current_[t] < 0 || !has_ways(state.track[t])) return false;
    const Voice &voice = voices_[t][current_[t]];
    return voice.made < kWays || !same_ways(voice.from, state.track[t]);
}

// The other ways, a round for each track in turn, so that all begin to change soon. False: there is something more urgent.
bool Player::make_ways() {
    static TrackState want, now;
    for (;;) {
        int t = -1, least = kWays + 1;
        for (int i = 0; i < kTracks; i++) {
            const int k = (first_ + i) % kTracks;
            if (stale(k)) return false;
            if (!lacking(k)) continue;
            const Voice &v = voices_[k][current_[k]];
            const int has = same_ways(v.from, state.track[k]) ? v.made : 0;
            if (has < least) { least = has; t = k; }
        }
        if (pending()) return false;
        if (t < 0) return true;
        Voice &voice = voices_[t][current_[t]];
        now = state.track[t];
        if (!same_ways(voice.from, now)) { voice.made = 0; voice.from = now; }
        const int k = voice.made;
        want = way(now, k);
        int like = same_sound(want, now) ? 0 : -1;      // at the ends of a setting's range two can be the same
        for (int j = 0; j < k && like < 0; j++) if (same_sound(want, way(now, j))) like = voice.which[j];
        if (like < 0) {
            auto wanted = [&] {
                for (int i = 0; i < kTracks; i++) if (stale(i)) return false;
                return !pending() && same_ways(now, state.track[t]);
            };
            if (build(voice.way[1 + k], nullptr, want, wanted) != kMade) return false;
            like = 1 + k;
        }
        voice.which[k] = uint8_t(like);
        voice.made = k + 1;
        if (!worker::yield()) return false;
    }
}

void Player::prepare(int t, const TrackState &next) {
    asked_[t] = false;
    next_[t] = next;
    asks_[t] = asks_[t] + 1;
    asked_[t] = true;
}

// The audio's: between two strikes, all at once.
void Player::cross(int t) {
    const bool mute = state.track[t].mute, locked = state.track[t].locked;             // the pad's, not the sound's
    state.track[t] = next_[t];
    state.track[t].mute = mute;
    state.track[t].locked = locked;
    if (!alike_[t]) { made_[t] = next_[t]; current_[t] = current_[t] ^ 1; }
    asked_[t] = false;
    crossed_[t] = crossed_[t] + 1;
}

void Player::play(bool on) { if (on) restart_ = true; playing_ = on; }

void Player::strike(int track, float accent) { by_hand_[track] = 1 + int(accent * 100); }

void Player::hit(int t, float accent, int note, bool by_hand) {
    const int now = current_[t];
    if (now < 0) return;
    // What the modulators have made of what a strike is struck with. What moves while it rings is the link's to do.
    TrackState s = state.track[t];
    static const uint8_t struck_with[] = {kMaterial, kRingOut, kPair, kBend};
    for (const uint8_t p : struck_with) s.v[p] = int16_t(mods_.now(state, t, p));
    Touch h = touch(s);
    h.tune *= degree(state.scale, note) * dsp::exp2(float(state.global[kTuning]) / 12);
    // Hit harder, it is brighter as well as louder. VARY moves every strike a little, as a hand would, and then further.
    const float vary = float(s.v[kVary]) * .01f, depth = float(s.v[kAccent]) * .01f;
    h.hard += (accent - .7f) * 2.2f * depth + vary * chance_.range(-.8f, .8f);
    h.point += vary * .5f * chance_.unit();
    h.tune *= 1 + vary * vary * chance_.range(-.03f, .03f);
    if (h.bend != 0) h.bend *= 1 + vary * chance_.range(-.7f, .7f);
    const float gain = float(s.v[kLevel]) * .01f;
    const Voice &voice = voices_[t][now];
    const Copy *copy = &voice.way[0];
    if (has_ways(state.track[t])) { const int w = nearest_way(state.track[t], mods_.at(t)); if (voice.made > w) copy = &voice.way[voice.which[w]]; }
    Trick does = trick(s, state.global[kTempo]);
    if (does.kind && s.v[kOften] < 100 && chance_.unit() * 100 >= float(s.v[kOften])) does.kind = kNoTrick;
    does.now = by_hand;
    link.strike(t, copy, gain * gain * (1 - depth + depth * accent), h, does);
    alone_[t] = 0;
    struck[t].count++;
    struck[t].level = accent;
    struck[t].hz = copy->base * h.tune * mods_.sway(state, t).tune;
}

// FAULT: the set plays a figure and trips over it. Some bars catch on half a beat, some jump, some lose their end.
int Player::laid_out(int form, int plot, int tick) {
    if (form != kFault) return tick;
    const int bar = tick / 384, in = tick % 384;
    Rng g(uint32_t(plot) * 131u + uint32_t(bar % 16));
    const float what = g.unit();
    const int from = 96 * (1 + g.below(3));
    if (bar % 4 == 0 || in < from) return tick;         // every fourth bar is whole, and every bar starts so
    if (what < .3f) return bar * 384 + from - 48 + (in - from) % 48;
    if (what < .5f) return bar * 384 + from - 24 + (in - from) % 24;
    if (what < .7f) return tick + 144;
    return tick;
}

// What a form leaves out, whatever the patterns say.
bool Player::absent(int track, int tick) const {
    const int bar = tick / 384, plot = state.plot_of(track);
    Rng g(uint32_t(plot) * 131u + uint32_t(bar % 16) + 7000u);
    switch (state.form_of(track)) {
    case kCascade: {                                    // eight bars: one after another they come in, and all leave at once
        const int place = (track * 5 + plot) % 8;
        return bar % 8 >= 6 || tick % 3072 < place * 192;
    }
    case kFault: return bar % 4 && g.unit() > .7f && tick % 384 >= 192 + 48 * g.below(3);
    case kIslands: return bar % 4 && g.unit() < .68f;   // the first of every four always sounds
    default: return false;
    }
}

void Player::sequence() {
    const int tempo = state.global[kTempo];
    part_ += float(tempo) * (96.0f * Link::kBlock / 48000.0f / 60.0f);
    while (part_ >= 1) {
        part_ -= 1;
        if (tick_ % 384 == 0) bars_++;
        const int all = laid_out(state.form, state.plot, tick_);
        for (int t = 0; t < kTracks; t++) {
            const int at = state.track[t].locked ? laid_out(state.track[t].form, state.track[t].plot, tick_) : all;
            const int16_t *v = state.track[t].v;
            if (prepared(t) && (tick_ % 1536 == 0 || at % (ticks_of(v[kDiv]) * v[kSteps]) == 0)) cross(t);
            const int length = ticks_of(mods_.now(state, t, kDiv));
            // SWING: every other step of a sixteenth or so comes late.
            const int turn = at / length, late = (turn & 1) && length <= 48 ? length * state.global[kSwing] / 300 : 0;
            if (at - turn * length != late) continue;
            const int steps = v[kSteps], i = turn % steps;
            step_[t] = i;
            if (!strikes(steps, mods_.now(state, t, kHits), mods_.now(state, t, kShift), i) || state.track[t].mute) continue;
            if (absent(t, tick_)) continue;
            // REST: whole phrases of two bars left out, the same ones each time round of eight.
            Rng phrase(uint32_t(state.track[t].tune) * 31u + uint32_t(tick_ / 768 % 8));
            if (phrase.unit() * 100 < float(v[kRest])) continue;
            if (chance_.unit() * 100 >= float(mods_.now(state, t, kChance))) continue;
            // NOTES: a melody as long as the pattern, its own; the note under the first step is the root.
            Rng melody(uint32_t(state.track[t].tune) * 7919u + uint32_t(i));
            const int note = i ? int(melody.unit() * melody.unit() * float(mods_.now(state, t, kNotes)) * .13f) : 0;
            const bool strong = at % 96 == 0 || i == 0;
            if ((held >> kDrain & 1u) && ((aimed ? aimed : Link::kAll) >> t & 1u)) continue;     // everything goes on, only nobody strikes
            hit(t, strong ? 1 : .3f + .5f * melody.unit(), note);
        }
        tick_++;
        if (tick_ >= 1536 * 5040) tick_ = 0;
    }
}

void Player::audio(float *left, float *right) {
    if (restart_) { restart_ = false; tick_ = 0; part_ = 1; mods_.restart(); if (alike_again_) { alike_again_ = false; chance_ = Rng(9); } }
    mods_.step(state, link, float(state.global[kTempo]) * (96.0f * Link::kBlock / 48000.0f / 60.0f));
    if (playing_) sequence();
    for (int t = 0; t < kTracks; t++) {
        if (by_hand_[t]) { hit(t, float(by_hand_[t] - 1) * .01f, 0, true); by_hand_[t] = 0; }
        const int16_t *v = state.track[t].v;
        // A HANG would go on for ever. It lets go when nobody will strike again: stopped, muted, in DRAIN, or four seconds after a hand.
        if (!playing_ && (sounded_ || alone_[t] < 3000)) alone_[t] = sounded_ ? 3000 : alone_[t] + 1;
        if (v[kTrick] != kHang || state.track[t].mute || (!playing_ && alone_[t] >= 3000) || ((held >> kDrain & 1u) && ((aimed ? aimed : Link::kAll) >> t & 1u))) link.let_go(t);
        link.need(t, dsp::exp2(float(mods_.now(state, t, kNeed) - 50) * .07f));
        const int hold = mods_.now(state, t, kHold);
        link.hold(t, hold ? .04f * dsp::exp2(float(hold) * .055f) : 0);
        link.miss(t, v[kMiss]);
        link.pan(t, .5f + float(mods_.now(state, t, kPan)) * .01f);
        link.feed(t, held && (aimed >> t & 1u) ? 1 : 1 + float(lean[t]) * .12f);       // a pad that aims doesn't feed
        link.sway(t, mods_.sway(state, t));
    }
    sounded_ = playing_;
    link.rate(rate_of(rate()));
    const float wet = float(state.global[kSpaceMix]) * .01f;
    link.space.set(size_of(state.global[kSize]), float(state.global[kRatio]) * .016f, decay_of(state.global[kDecay]), wet * dsp::sqrt(wet) * 2.2f);
    link.hunger(float(state.global[kHunger]) * .01f);
    for (int e = 0; e < kEffects; e++) link.effect(e, held >> e & 1u ? (aimed ? aimed : Link::kAll) : 0, float(pressure[e]) / 127);
    link.render(left, right);
    stall(left, right);
}

// STALL: the last moment of what came out, round and round, an eighth note long and half that for every sixteenth of the
// pressure, until it is a pitch. The set goes on unheard underneath, so letting go is on the beat.
void Player::stall(float *left, float *right) {
    constexpr int kIn = 64, kOut = 256, kSeam = 96;     // samples to fade over
    float *const out[2] = {left, right};
    const bool on = held >> kRepeat & 1u;
    if (!on && !stalled_) {
        const uint32_t at = stall_at_ & (kMoment - 1);
        for (int s = 0; s < 2; s++) memcpy(moment_[s] + at, out[s], Link::kBlock * 4);
        stall_at_ += Link::kBlock;
        return;
    }
    if (!stalled_) { stalled_ = true; stall_in_ = stall_long_ = 0; stall_wet_ = 0; }
    for (int i = 0; i < Link::kBlock; i++) {
        stall_wet_ = on ? stall_wet_ + 1.0f / kIn : stall_wet_ - 1.0f / kOut;
        stall_wet_ = stall_wet_ > 1 ? 1 : stall_wet_ < 0 ? 0 : stall_wet_;
        if (stall_in_ >= stall_long_) {                 // a new length waits for the end of the old one
            stall_in_ = 0;
            stall_long_ = int(48000 * 30.0f / float(state.global[kTempo])) >> (pressure[kRepeat] >> 4);
        }
        const int seam = stall_long_ / 4 < kSeam ? stall_long_ / 4 : kSeam, left_over = stall_long_ - stall_in_;
        const uint32_t start = stall_at_ - uint32_t(stall_long_);
        const float next = left_over <= seam ? float(seam - left_over + 1) / float(seam + 1) : 0;     // into what came before the start
        for (int s = 0; s < 2; s++) {
            const float *m = moment_[s];
            const float v = m[(start + uint32_t(stall_in_)) & (kMoment - 1)] * (1 - next) + (next > 0 ? m[(start - uint32_t(left_over)) & (kMoment - 1)] * next : 0);
            out[s][i] += (v - out[s][i]) * stall_wet_;
        }
        stall_in_++;
    }
    if (!on && stall_wet_ <= 0) stalled_ = false;
}

}  // namespace machines
