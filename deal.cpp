#include "deal.hpp"

#include <enaga/dsp.hpp>

namespace machines {

using namespace enaga;

namespace {

constexpr int kT = State::kTracks;

void shuffle(int *x, int n, Rng &g) { for (int i = n - 1; i > 0; i--) { const int j = g.below(i + 1), t = x[i]; x[i] = x[j]; x[j] = t; } }
int clamp(int p, float v) { const enaga::ui::Param &r = kTrackParams[p]; return v < float(r.min) ? r.min : v > float(r.max) ? r.max : int(v + (v < 0 ? -.5f : .5f)); }
void put(TrackState &t, int p, float v) { t.v[p] = int16_t(clamp(p, v)); }

// What the set is like as a whole, before any card is dealt. The leans bend a card's 0-1: 1 leaves it, above 1 towards 0.
struct Character { int low, high; float busy, slow, brief, soft, coarse; int leaders; float rest; };

float bend(float x, float lean) { return x <= 0 ? 0 : dsp::exp2(lean * dsp::log2(x)); }

// One track, given its cards: place in the register, length and material (0-1), body, manner, frame.
void track(TrackState &t, const Character &c, int leave, float wide, float high, float length, float matter, int body, int manner, int frame, int damage, int works, bool leads, Rng &g) {
    t.seed = uint16_t(g.next());
    length = bend(length, c.brief);
    matter = bend(matter, c.soft);
    if (frame > 0 && c.coarse < -.3f) frame--;
    if (frame < 4 && c.coarse > .4f) frame++;
    const float w = .4f + 1.2f * wide;                  // how far from plain
    put(t, kBody, float(body));
    if (!(leave & 1)) put(t, kPitch, float(c.low) + high * float(c.high - c.low));
    put(t, kLength, 8 + 88 * length);
    put(t, kSpread, body == kStretched ? g.range(5, 40 + 60 * wide) : g.unit() < .7f ? g.range(0, 45 + 50 * wide) : 22);
    put(t, kEdge, g.unit() < .22f * w ? g.range(25, 95) : 0);
    put(t, kBreath, g.unit() < .5f ? g.range(5, 45 * w) : 0);
    put(t, kLand, 0);
    put(t, kGesture, kCrumble);
    switch (manner) {                                   // how it comes apart
    case 0: case 1: put(t, kFall, g.range(4, 30)); break;                    // the reference: soon, into dust
    case 2: put(t, kFall, g.range(35, 80)); break;                           // late
    case 3: put(t, kFall, g.range(3, 20)); put(t, kLand, -g.range(25, 100)); break;       // lands and settles
    case 4: put(t, kFall, g.range(3, 20)); put(t, kLand, g.range(25, 100)); break;        // lands and drifts apart
    case 5: put(t, kFall, 100); break;                                       // only rings
    case 6: put(t, kFall, g.range(10, 50)); put(t, kGesture, float(kWindUp + g.below(3))); break;
    default: put(t, kFall, g.range(10, 60)); put(t, kGesture, float(kWobble + g.below(2))); break;
    }
    if (t.v[kLand] && t.v[kLength] < 55) put(t, kLength, g.range(55, 85));
    put(t, kFrame, float(length < .3f && frame > 2 ? 2 : frame));               // a short sound would only smear
    put(t, kStick, g.unit() < .75f ? g.range(8, 28 + 50 * wide) : 0);
    put(t, kKeep, 2 + 22 * g.unit() * g.unit() + (high < .25f ? 4 : 0));
    // The works are only heard if the codec lets them be: how long it holds, and how much it keeps, go with them.
    t.works = uint8_t(manner == 5 ? int(kPlain) : works);
    static const float holds[kWorks] = {1, .15f, .2f, .3f, 1.2f, .5f}, keeps[kWorks] = {1, 1.4f, 2.2f, 1.3f, 1, 1.5f};
    put(t, kStick, float(t.v[kStick]) * holds[t.works]);
    put(t, kKeep, float(t.v[kKeep]) * keeps[t.works]);
    put(t, kDamage, float(damage));
    put(t, kMallet, g.range(-45, 45) * w);
    put(t, kMaterial, 8 + 88 * matter);
    put(t, kRingOut, g.unit() < .4f ? 100 : 30 + 60 * length + g.range(-10, 10));
    put(t, kPlace, g.unit() < .5f ? g.range(0, 70 * w) : 0);
    put(t, kPair, g.unit() < .35f ? g.range(15, 85) : 0);
    put(t, kBend, g.unit() < .3f * w ? g.range(-90, 90) : 0);
    put(t, kVary, g.range(10, 60 * w));
    put(t, kNeed, 50 + g.range(-14, 14) + (length < .3f ? 8 : 0));
    put(t, kHold, g.unit() < .3f ? g.range(20, 80) : 0);
    static const uint8_t misses[] = {kSkip, kSkip, kWait, kWait, kRush, kBreak, kSteal, kSteal};
    put(t, kMiss, float(misses[g.below(8)]));
    put(t, kLevel, 78 - 14 * length - (high < .2f ? 8 : 0));
    put(t, kPan, (high < .2f ? 8.f : 38.f) * g.range(-1, 1));
    if (leave & 2) return;
    t.tune = uint16_t(g.next());
    static const uint8_t steps[] = {16, 16, 16, 12, 8, 7, 5, 11, 13, 9, 14, 15};
    const int n = steps[g.below(12)];
    // Long sounds strike seldom, short ones often; the set's own pace moves both.
    float div = 2 + 5.5f * length * length + c.slow + g.range(-.8f, .8f);
    put(t, kDiv, div < 0 ? 0 : div > 9 ? 9 : div);
    put(t, kSteps, float(n));
    put(t, kHits, 1 + float(n) * (.12f + .5f * g.unit()) * (1.25f - .8f * length) * c.busy);
    if (t.v[kHits] > n) t.v[kHits] = int16_t(n);
    put(t, kShift, float(g.below(n)));
    put(t, kChance, g.unit() < .55f ? 100 : g.range(45, 95));
    put(t, kNotes, g.unit() < .25f ? 0 : g.range(10, 100));
    put(t, kAccent, g.range(20, 95));
    put(t, kRest, leads ? (g.unit() < .5f ? 0 : g.range(10, 35)) : c.rest + g.range(-20, 15));
}

// Bends a track to the set's form. BUSY has already had its say in the hits.
void fit(TrackState &t, int form, bool leads, float busy, Rng &g) {
    int16_t *v = t.v;
    const float much = .5f + busy;                      // 0.5 to 1.5
    auto hits = [&](float n) { put(t, kHits, n < 1 ? 1 : n > float(v[kSteps]) ? float(v[kSteps]) : n); };
    switch (form) {
    case kDuet:                                         // two talk; the rest put in a word now and then
        if (leads) { put(t, kRest, 0); put(t, kLevel, float(v[kLevel]) + 5); }
        else { hits(1 + 1.2f * g.unit() * busy); put(t, kChance, g.range(12, 34) * much); put(t, kRest, g.range(45, 78)); }
        break;
    case kSwarm:                                        // many small ones, all at once
        put(t, kLength, g.range(2, 34)); put(t, kLand, 0);
        if (v[kFrame] > 2) put(t, kFrame, 2);
        put(t, kDiv, float(g.below(4)) + 1 - busy);
        hits(float(v[kSteps]) * g.range(.3f, .7f) * much);
        put(t, kRest, g.range(0, 45));
        break;
    case kProcession:                                   // long, slow, over one another
        put(t, kLength, g.range(60, 92));
        if (v[kRingOut] < 60) put(t, kRingOut, 100);
        put(t, kDiv, g.range(6, 9) - busy);
        hits(1 + float(v[kSteps]) * .2f * g.unit() * much);
        put(t, kRest, leads ? 0 : g.range(20, 60));
        break;
    case kCascade: put(t, kRest, 0); if (v[kChance] < 80) put(t, kChance, 100); break;
    case kFault: put(t, kRest, leads ? 0 : g.range(0, 50)); if (leads) put(t, kChance, 100); break;
    case kIslands:                                      // crowded, then nobody; tails must not fill the gaps
        put(t, kRest, g.range(0, 35));
        if (v[kLength] > 66) put(t, kLength, g.range(30, 66));
        if (v[kHold] > 40) put(t, kHold, 0);
        hits(float(v[kHits]) * 1.5f);
        break;
    default: break;
    }
}

// One modulator, that is sure to be heard: what it moves, how far and how fast go together.
void modulator(TrackState &t, int k, int leave, Rng &g) {
    struct Card { uint8_t param; bool wave, ramp, steps, walk; uint8_t slow, quick; float least, most; };
    static const Card cards[] = {
        {kPitch, false, false, true, false, 4, 7, 60, 100}, {kPitch, true, true, false, false, 2, 5, 30, 100}, {kBody, false, false, true, false, 4, 6, 60, 100}, {kFall, true, true, false, true, 1, 4, 65, 100},
        {kLand, false, true, true, false, 2, 5, 65, 100}, {kLength, true, true, true, false, 2, 5, 55, 100}, {kDamage, false, false, true, false, 2, 5, 65, 100}, {kSpread, false, true, true, true, 1, 5, 55, 100},
        {kMallet, true, true, true, false, 2, 6, 70, 100}, {kHits, true, true, false, true, 0, 2, 50, 100}, {kDiv, false, true, true, false, 2, 5, 40, 75}, {kLevel, true, true, false, false, 5, 7, 70, 100}, {kPan, true, false, true, false, 3, 6, 70, 100}};
    constexpr int count = int(sizeof cards / sizeof cards[0]);
    const int other = target(t, !k);
    Card c;
    do c = cards[g.below(count)]; while (c.param == other || ((leave & 1) && c.param == kPitch) || ((leave & 2) && (c.param == kHits || c.param == kDiv)));
    int shape;
    do shape = g.below(4); while (!(shape == kWave ? c.wave : shape == kRamp ? c.ramp : shape == kStepped ? c.steps : c.walk));
    float depth = g.range(c.least, c.most) * (g.unit() < .5f ? -1 : 1);
    if (g.unit() < .15f && (c.param == kPitch || c.param == kMallet || c.param == kFall)) { shape = kStarved; depth = -g.range(60, 100); }
    put(t, mod_of(k, kShape), float(shape));
    put(t, mod_of(k, kSpeed), float(shape == kStarved ? 5 : c.slow + g.below(c.quick - c.slow + 1)));
    for (int i = 0; i < kTargets; i++) if (kTargetParams[i] == c.param) put(t, mod_of(k, kTo), float(i));
    put(t, mod_of(k, kDepth), depth);
}
void unmodulate(TrackState &t) { for (int k = 0; k < kMods; k++) for (int i = 0; i < 4; i++) t.v[mod_of(k, kShape + i)] = int16_t(kTrackParams[kShape + i].initial); }

Character character(const State &s, Rng &g) {
    const float wide = float(s.global[kWide]) * .01f, busy = float(s.global[kBusy]) * .01f;
    Character c;
    c.low = int(g.range(0, 10 + 26 * wide));
    c.high = c.low + int(g.range(16, 34));
    if (c.high > 60) c.high = 60;
    c.busy = (.45f + 1.1f * busy) * g.range(.55f, 1.45f);
    c.slow = (1 - 2 * busy) * 1.2f + g.range(-1.1f, 1.5f) * (.5f + wide);
    c.leaders = 2 + int(5 * g.unit() * (.6f + .8f * busy));
    const float far = .5f + 1.3f * wide;                // how strong a mood may be
    c.brief = dsp::exp2(g.range(-1.3f, 1.7f) * far);
    c.soft = dsp::exp2(g.range(-1.2f, 1.2f) * far);
    c.coarse = g.range(-1, 1);
    c.rest = g.range(35, 92);
    if (g.unit() < .3f) c.low = int(float(c.low) * .3f);                        // now and then right down
    if (g.unit() < .25f) { c.low += 14; c.high = c.high + 14 > 60 ? 60 : c.high + 14; }      // or up
    if (c.low > c.high - 12) c.low = c.high - 12;
    return c;
}

int body_card(Rng &g) { return g.unit() < .25f ? kStretched : g.below(kBodies); }
int damage_card(Rng &g) { return g.unit() < .42f ? 0 : 1 + g.below(kDamageMost); }
int works_card(Rng &g, float wide) { return g.unit() < .55f - .4f * wide ? int(kPlain) : 1 + g.below(kWorks - 1); }

}  // namespace

namespace {

// What a set is like, near enough, from its settings: to tell two apart without playing them.
constexpr int kSign = 12;
struct Signature { float v[kSign]; };
Signature sign(const State &s) {
    Signature x = {};
    float total = 0, square = 0, tops = 0;
    for (const TrackState &t : s.track) {
        const int16_t *v = t.v;
        const float rate = float(v[kHits]) / float(v[kSteps]) * 384 / float(ticks_of(v[kDiv])) * float(v[kChance]) * (100 - float(v[kRest])) * 1e-4f;
        const float length = .12f * dsp::exp2(float(v[kLength]) * .0538f), sounding = rate * length < 4 ? rate * length : 4, w = .1f + sounding;
        total += w;
        x.v[0] += w * float(v[kPitch]) / 9;
        square += w * float(v[kPitch]) * float(v[kPitch]) / 81;
        x.v[1] += rate;
        x.v[2] += sounding;
        x.v[3] += w * float(v[kMaterial]) / 30;
        x.v[4] += w * float(v[kFrame]) * .7f;
        x.v[5] += w * (v[kLand] ? 2.f : 0);
        x.v[6] += w * float(v[kFall]) / 35;
        // How high its energy sits: the pitch, and how far its partials reach above it, less what a soft material takes.
        static const float reach[kBodies] = {2.2f, 2.6f, 1.6f, 2.6f, 2.4f, 2.6f, 1.2f, 3.2f, 3.2f};
        const float apart = v[kBody] == kStretched ? .4f + .025f * float(v[kSpread]) : 1 + .011f * float(v[kSpread] - 22);
        const float top = float(v[kPitch]) / 12 + reach[v[kBody]] * apart * (1 - .006f * float(v[kMaterial])) + .006f * float(v[kMallet])
            + (v[kDamage] == 7 ? -1.1f : v[kDamage] == 8 ? .9f : 0);
        // How finely it comes apart, and how long the codec hangs on to it: grain and drone.
        static const float grain[kWorks] = {1.6f, 0, 3.2f, 1.8f, .8f, 2.6f};
        x.v[10] += w * grain[t.works] * .2f;
        x.v[11] += w * float(v[kStick]) / 70 + w * float(v[kKeep]) / 90;
        x.v[8] += w * top * 1.1f;
        tops += w * top * top * 1.21f;
    }
    for (int i = 0; i < kSign; i++) if (i != 1 && i != 2 && i != 7 && i != 9) x.v[i] /= total;
    const float var = square / total - x.v[0] * x.v[0];
    x.v[7] = var > 0 ? dsp::sqrt(var) * 1.2f : 0;
    const float wide = tops / total - x.v[8] * x.v[8];
    x.v[9] = wide > 0 ? dsp::sqrt(wide) : 0;
    x.v[1] = 1.3f * dsp::log2(.5f + x.v[1]);
    x.v[2] = 1.6f * dsp::log2(.3f + x.v[2]);
    return x;
}
// The forms are a deck too: all seven go round before one returns, and never the same twice running.
int forms[kForms], forms_left = 0, last_form = -1;
int form_card(Rng &g) {
    if (!forms_left) {
        for (int i = 0; i < kForms; i++) forms[i] = i;
        shuffle(forms, kForms, g);
        if (forms[kForms - 1] == last_form) { forms[kForms - 1] = forms[0]; forms[0] = last_form; }
        forms_left = kForms;
    }
    return last_form = forms[--forms_left];
}

// TRICK is for a track that is heard and has room for it: how much so, 0-1. gap: ticks from strike to strike, about.
float gap_of(const TrackState &t) {
    const float often = float(t.v[kHits]) / float(t.v[kSteps]) * float(t.v[kChance]) * float(100 - t.v[kRest]) * 1e-4f;
    return float(ticks_of(t.v[kDiv])) / (often > .01f ? often : .01f);
}
float suits(const TrackState &t) {
    const float gap = gap_of(t), loud = float(t.v[kLevel]) * .01f;
    return loud * (gap < 40 ? .3f : gap < 90 ? .7f : gap < 800 ? 1.0f : .4f);
}
void untrick(TrackState &t) { for (int p = kTrick; p <= kOften; p++) t.v[p] = int16_t(kTrackParams[p].initial); }
void a_trick(TrackState &t, Rng &g) {
    const float gap = gap_of(t), what = g.unit();
    untrick(t);
    const int kind = gap < 80 ? what < .75f ? kHang : kSpill : what < .4f ? kSpill : what < .7f ? kBloom : kHang;
    // As long as fits before the next strike; HANG's is only how long the piece is.
    static const uint8_t runs[] = {7, 6, 5, 4, 3}, builds[] = {5, 4, 3, 2, 1};
    int time = 1 + 2 * g.below(4);
    if (kind != kHang) {
        int i = g.unit() < .3f ? 1 : 0;
        while (i < 4 && float(span_of(kind == kSpill ? runs[i] : builds[i])) > gap * (kind == kSpill ? 1.1f : .7f)) i++;
        time = kind == kSpill ? runs[i] : builds[i];
    }
    t.v[kTrick] = int16_t(kind);
    t.v[kSpan] = int16_t(time);
    if (g.unit() < .35f) put(t, kDeep, g.range(55, 95));
    if (g.unit() < .3f) put(t, kOften, g.range(40, 85));
}

constexpr int kPast = 14;
Signature past[kPast];
int dealt = 0;

void deal_once(State &s, Rng &g);

}  // namespace

// Of forty sets, the one least like the last few.
void deal(State &s, Rng &g) {
    static State tried, best;
    float most = -1;
    if (!dealt) past[dealt++] = sign(s);
    if (!(s.global[kLeave] & 2)) s.form = uint8_t(form_card(g));
    for (int k = 0; k < 40; k++) {
        tried = s;
        deal_once(tried, g);
        // Those that are locked are as they were, in the tuning they had, and the rest is judged with them in it.
        for (int i = 0; i < kT; i++) if (s.track[i].locked) { tried.track[i] = s.track[i]; tried.scale = s.scale; }
        const Signature x = sign(tried);
        float near = 1e9f;
        for (int i = dealt > kPast ? dealt - kPast : 0; i < dealt; i++) {
            float d = 0;
            for (int j = 0; j < kSign; j++) { const float e = x.v[j] - past[i % kPast].v[j]; d += e * e; }
            near = d < near ? d : near;
        }
        if (near > most) { most = near; best = tried; }
    }
    s = best;
    past[dealt++ % kPast] = sign(s);
    // Two or three of them are moved by something, and one in three of those by two things.
    int order[kT];
    for (int i = 0; i < kT; i++) { order[i] = i; if (!s.track[i].locked) unmodulate(s.track[i]); }
    shuffle(order, kT, g);
    for (int i = 2 + g.below(2); i-- > 0;) {
        if (s.track[order[i]].locked) continue;
        modulator(s.track[order[i]], 0, s.global[kLeave], g);
        if (g.unit() < .33f) modulator(s.track[order[i]], 1, s.global[kLeave], g);
    }
    // One or two of them do a trick, or now and then nobody. With dice of its own, so that the rest is dealt as it always was.
    Rng h(uint32_t(s.scale) << 16 ^ s.plot ^ 0x7a3du);
    float suited[kT];
    int have = 0;                                       // tricks that are locked in count
    for (int i = 0; i < kT; i++) {
        const bool locked = s.track[i].locked;
        if (locked) have += s.track[i].v[kTrick] != kNoTrick; else untrick(s.track[i]);
        suited[i] = suits(s.track[i]) + .35f * h.unit();
        if (locked) suited[i] = -1;
    }
    const float many = h.unit();
    for (int i = (many < .1f ? 0 : many < .55f ? 1 : 2) - have; i > 0; i--) {
        int most = 0;
        for (int k = 1; k < kT; k++) if (suited[k] > suited[most]) most = k;
        if (suited[most] < 0) break;
        a_trick(s.track[most], h);
        suited[most] = -1;
    }
}

namespace {

void deal_once(State &s, Rng &g) {
    const float wide = float(s.global[kWide]) * .01f, kin = float(s.global[kKin]) * .01f;
    const Character c = character(s, g);
    s.scale = uint16_t(g.next());
    int bodies[kBodies], manners[8] = {0, 1, 2, 3, 4, 5, 6, 7}, frames[8] = {0, 1, 1, 2, 2, 2, 3, 4}, high[8], length[8], matter[8], order[8];
    for (int i = 0; i < kBodies; i++) bodies[i] = i;
    for (int i = 0; i < 8; i++) high[i] = length[i] = matter[i] = order[i] = i;
    shuffle(bodies, kBodies, g); shuffle(manners, 8, g); shuffle(frames, 8, g); shuffle(length, 8, g); shuffle(matter, 8, g); shuffle(order, 8, g);
    // A set is a family, not one of everything: three to seven kinds of body, and the first of them most.
    const int family = 3 + int(4 * g.unit() * (.5f + .5f * g.unit()) + .9f * wide);
    if (g.unit() < .5f) {                               // the reference sound's own body is in half of them
        int at = 0;
        while (at < kBodies - 1 && bodies[at] != kStretched) at++;
        bodies[at] = bodies[family - 1];
        bodies[family - 1] = kStretched;
    }
    for (int i = family; i < 8; i++) bodies[i] = bodies[g.unit() < .4f ? 0 : g.below(family)];
    shuffle(bodies, 8, g);
    const int damage = damage_card(g);
    // So are its works and its damage: a few kinds, again and again.
    int kinds[3] = {works_card(g, wide), works_card(g, wide), works_card(g, wide)}, harms[3] = {damage, damage_card(g), damage_card(g)}, works[8];
    for (int &w : works) w = kinds[g.below(3)];
    for (int i = 0; i < kT; i++) {
        const bool relative = i && g.unit() < kin;
        track(s.track[i], c, s.global[kLeave], wide, (float(high[i]) + g.unit()) / 8, (float(length[i]) + g.unit()) / 8, (float(matter[i]) + g.unit()) / 8,
              relative ? bodies[0] : bodies[i], relative ? manners[0] : manners[i], relative ? frames[0] : frames[i], relative ? damage : harms[g.below(3)], relative ? works[0] : works[i], order[i] < c.leaders, g);
        s.track[i].mute = false;
    }
    // Too many deep ones are one rumble, whatever they are: one to three may be, and the rest go up an octave or two.
    if (!(s.global[kLeave] & 1)) {
        int deep = 1 + int(3 * g.unit() * (.4f + .6f * g.unit()));
        for (int i = 0; i < kT; i++) {
            TrackState &t = s.track[order[i]];
            if (t.v[kPitch] >= 19) continue;            // 140 Hz
            if (deep-- > 0) { put(t, kLevel, float(t.v[kLevel]) - .5f * float(19 - t.v[kPitch])); continue; }
            put(t, kPitch, float(t.v[kPitch] + (g.unit() < .5f ? 12 : 24)));
            if (t.v[kPitch] < 19) put(t, kPitch, float(t.v[kPitch] + 12));
        }
    }
    if (s.global[kLeave] & 2) return;
    s.plot = uint16_t(g.next());
    const float busy = float(s.global[kBusy]) * .01f;
    for (int i = 0; i < kT; i++) fit(s.track[i], s.form, order[i] < (s.form == kDuet ? 2 : c.leaders), busy, g);
    if (s.form == kFault) {                             // a figure to trip over: they share a step and a length, or half of it
        const TrackState &first = s.track[g.below(kT)];
        const int steps = first.v[kSteps], div = first.v[kDiv] > 5 ? 4 : first.v[kDiv];
        for (TrackState &t : s.track) {
            put(t, kSteps, float(g.unit() < .7f ? steps : (steps + 1) / 2));
            put(t, kDiv, float(g.unit() < .7f ? div : div + 2));
            if (t.v[kHits] > t.v[kSteps]) t.v[kHits] = t.v[kSteps];
            put(t, kShift, float(t.v[kShift] % t.v[kSteps]));
        }
    }
    if (s.form != kInterlock && s.form != kDuet) return;
    // Two of the leaders interlock: one plays exactly where the other doesn't.
    int a = -1, b = -1;
    for (int i = 0; i < kT; i++) if (order[i] == 0) a = i; else if (order[i] == 1) b = i;
    int16_t *x = s.track[a].v, *y = s.track[b].v;
    y[kSteps] = x[kSteps]; y[kDiv] = x[kDiv];
    if (x[kHits] >= x[kSteps]) x[kHits] = int16_t((x[kSteps] + 1) / 2);
    y[kHits] = int16_t(x[kSteps] - x[kHits]);
    for (int shift = 0; shift < x[kSteps]; shift++) {
        bool clash = false;
        for (int i = 0; i < x[kSteps]; i++) clash = clash || (strikes(x[kSteps], x[kHits], x[kShift], i) && strikes(x[kSteps], y[kHits], shift, i));
        if (!clash) { y[kShift] = int16_t(shift); break; }
    }
    x[kRest] = y[kRest] = 0;
    if (s.form == kDuet && x[kChance] < 70) x[kChance] = 100;
    if (s.form == kDuet && y[kChance] < 70) y[kChance] = 100;
}

}  // namespace

void deal_track(State &s, int n, Rng &g) {
    // Of a dozen tries, the one least like its neighbours.
    const float wide = float(s.global[kWide]) * .01f;
    TrackState best = s.track[n];
    float most = -1;
    const float busy = float(s.global[kBusy]) * .01f;
    const bool lead = s.form == kDuet ? s.track[n].v[kRest] == 0 : g.unit() < .7f;
    for (int k = 0; k < 12; k++) {
        TrackState t = s.track[n];
        const Character c = character(s, g);
        track(t, c, s.global[kLeave], wide, g.unit(), g.unit(), g.unit(), body_card(g), g.below(8), g.below(5), damage_card(g), works_card(g, wide), lead, g);
        if (!(s.global[kLeave] & 2)) fit(t, s.form, lead, busy, g);
        float near = 1e9f;
        for (int i = 0; i < kT; i++) {                  // itself as it was, too
            const int16_t *a = t.v, *b = s.track[i].v;
            auto d = [&](int p, float span) { const float x = float(a[p] - b[p]) / span; return x < 0 ? -x : x; };
            const float far = d(kPitch, 24) + d(kLength, 40) + d(kMaterial, 60) + d(kDiv, 4) + d(kFall, 60) + (a[kBody] != b[kBody]) + .7f * float((a[kLand] > 0) - (a[kLand] < 0) != (b[kLand] > 0) - (b[kLand] < 0)) + .5f * d(kFrame, 2) + .6f * float(t.works != s.track[i].works);
            near = far < near ? far : near;
        }
        if (near > most) { most = near; best = t; }
    }
    best.mute = s.track[n].mute;
    best.locked = s.track[n].locked;
    best.form = s.form;                                 // its new pattern was made for this one
    best.plot = s.plot;
    unmodulate(best);
    if (g.unit() < .35f) modulator(best, 0, s.global[kLeave], g);
    untrick(best);
    Rng h(uint32_t(best.seed) << 16 ^ best.tune);
    if (h.unit() < .3f) a_trick(best, h);
    s.track[n] = best;
}

void deal_page(State &s, int n, int first, int count, Rng &g) {
    State copy = s;
    copy.global[kLeave] = 0;
    deal_track(copy, n, g);
    for (int i = first; i < first + count; i++) s.track[n].v[i] = copy.track[n].v[i];
    if (first == kBody) { s.track[n].seed = copy.track[n].seed; s.track[n].works = copy.track[n].works; }           // the machine's page deals its chance, the pattern's its tune
    if (first == kSteps) { s.track[n].tune = copy.track[n].tune; s.track[n].form = s.form; s.track[n].plot = s.plot; }
    if (first == kShape) { unmodulate(s.track[n]); modulator(s.track[n], 0, 0, g); if (g.unit() < .5f) modulator(s.track[n], 1, 0, g); }
    if (first == kTrick) a_trick(s.track[n], g);
    int16_t *v = s.track[n].v;
    if (v[kHits] > v[kSteps]) v[kHits] = v[kSteps];
}

const char *deal_near(State &s, int n, Rng &g) {
    static const char *const names[] = {"MATTER", "FALL", "BODY", "COPY", "PITCH"};
    static int last = -1;                               // never the same way twice running
    const float near = .05f + float(s.global[kNear]) * .0095f;
    TrackState &t = s.track[n];
    const bool ring = t.v[kFall] >= 100 && !t.v[kLand];
    int way;
    do way = g.below(5); while (way == last || (way == 4 && (s.global[kLeave] & 1)));
    last = way;
    // Moves a setting by a part of its range that is always enough to hear, and turns back at the ends.
    auto move = [&](int p, float most = 1) {
        const float low = float(kTrackParams[p].min), high = float(kTrackParams[p].max), v = float(t.v[p]);
        float by = (high - low) * (.05f + .5f * near * (.4f + .6f * g.unit())) * most * (g.unit() < .5f ? -1 : 1);
        if (v + by < low || v + by > high) by = -by;
        put(t, p, v + by);
    };
    // Turns something on that was off, the nearer NEAR is to far.
    auto maybe = [&](int p, float most = 1) { if (t.v[p] || g.unit() < near) move(p, most); };
    switch (way) {
    case 0:                                             // the same object in another material
        move(kMaterial, 1.4f); move(kMallet, .8f); maybe(kPlace); maybe(kPair);
        if (t.v[kRingOut] < 100 || g.unit() < near) move(kRingOut);
        break;
    case 1:                                             // the same strike comes apart another way
        if (t.v[kLand] && g.unit() < near) put(t, kLand, float(-t.v[kLand]));
        else if (t.v[kLand]) move(kLand, .6f);
        else if (g.unit() < near * .8f) { put(t, kGesture, float(g.below(kGestures))); if (ring) put(t, kFall, g.range(5, 50)); }
        else if (ring) put(t, kFall, g.range(40, 90));
        else { move(kFall, 1.2f); if (t.v[kFall] > 95) put(t, kFall, 95); }
        if (g.unit() < .3f + near && (t.v[kFall] < 100 || t.v[kLand])) {         // other works, and let them be heard
            t.works = uint8_t((t.works + 1 + g.below(kWorks - 1)) % kWorks);
            if (t.works && t.works != kGroans && t.v[kStick] > 12) put(t, kStick, float(t.v[kStick]) * .35f);
        }
        move(kLength, .5f);
        maybe(kBreath);
        break;
    case 2:                                             // another of its kind: other proportions, or far off, another kind
        t.seed = uint16_t(g.next());
        move(kSpread);
        maybe(kEdge, .6f);
        if (g.unit() < (near - .55f) * 1.5f) put(t, kBody, float(g.below(kBodies)));
        break;
    case 3:                                             // the same machine down another line
        if (g.unit() < .5f + near) put(t, kFrame, float(t.v[kFrame] + (t.v[kFrame] == 0 ? 1 : t.v[kFrame] == 4 ? -1 : g.unit() < .5f ? -1 : 1)));
        else move(kKeep);
        move(kStick);
        if (g.unit() < .2f + near) put(t, kDamage, float((t.v[kDamage] + 1 + g.below(kDamageMost)) % (kDamageMost + 1)));
        if (g.unit() < .3f + near) put(t, kMiss, float((t.v[kMiss] + 1 + g.below(kMisses - 1)) % kMisses));
        break;
    default: {                                          // the same rhythm in another register
        const int by = 3 + int(near * (6 + 24 * g.unit()));
        const int v = t.v[kPitch], up = g.unit() < .5f ? 1 : -1;
        put(t, kPitch, float(v + up * by > 60 || v + up * by < 0 ? v - up * by : v + up * by));
        maybe(kBend, .6f);
    }
    }
    return names[way];
}

}  // namespace machines
