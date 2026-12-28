#include "params.hpp"

#include <enaga/dsp.hpp>

namespace machines {

using namespace enaga;
using enaga::ui::Line;

namespace {

const char *const kBodies_[] = {"GONG", "BAR", "WIRE", "CLSTR", "HOLLW", "GLASS", "SKIN", "SCRAP", "THROAT"};
const char *const kGestures_[] = {"FALL", "WIND", "WAVE", "HALT", "WOBBL", "STAIR", "RING"};
const char *const kDivs[] = {"1/32", "1/16T", "1/16", "1/8T", "1/8", "1/8D", "1/4", "1/4D", "1/2", "1/1"};
const char *const kDamages[] = {"NONE", "SMEAR", "HOLES", "SHUFL", "REWND", "FLIP", "SHIFT", "SAG", "SHED", "SPLIT", "BORROW"};
const char *const kFrames[] = {"128", "256", "512", "1024", "2048"};
const char *const kMissNames[] = {"SKIP", "WAIT", "RUSH", "BREAK", "STEAL"};
const char *const kShapeNames[] = {"WAVE", "RAMP", "STEPS", "WALK", "STARVE"};
const char *const kSpeeds[] = {"8 BAR", "4 BAR", "2 BAR", "1 BAR", "1/2", "1/4", "1/8", "1/16"};
const char *const kTricks_[] = {"OFF", "SPILL", "BLOOM", "HANG"};
const char *const kSpans[] = {"1/16", "1/8", "1/8D", "1/4", "1/4D", "1/2", "1/2D", "1 BAR", "2 BAR"};
const char *const kLeaves[] = {"NONE", "PITCH", "PATTN", "BOTH"};

void put(char *out, int size, Line &line) { line.copy_to(out, size); }
void hz(int v, char *out, int size, void *) { Line l; const int f = int(pitch_hz(v) + .5f); if (f < 1000) l.number(f); else l.fixed(f / 100, 1).add('K'); put(out, size, l); }
void seconds(float s, char *out, int size) { Line l; if (s < 1) l.number(int(s * 1000 + .5f)).add("MS"); else l.fixed(int(s * 10 + .5f), 1).add('S'); put(out, size, l); }
float length_of(int v) { return .12f * dsp::exp2(float(v) * .0538f); }          // 0.12 to 5 s
float ring_of(int v) { return v >= 100 ? 0 : .03f * dsp::exp2(float(v) * .075f); }
float hold_of(int v) { return v ? .04f * dsp::exp2(float(v) * .055f) : 0; }
void length(int v, char *out, int size, void *) { seconds(length_of(v), out, size); }
void ring(int v, char *out, int size, void *) { if (v >= 100) { Line l("FREE"); put(out, size, l); } else seconds(ring_of(v), out, size); }
void hold(int v, char *out, int size, void *) { if (!v) { Line l("OFF"); put(out, size, l); } else seconds(hold_of(v), out, size); }
void crumble(int v, char *out, int size, void *) { Line l; if (v >= 100) l.add("NEVER"); else l.number(v); put(out, size, l); }
void bounce(int v, char *out, int size, void *) { Line l; if (!v) l.add("DUST"); else { l.add(v < 0 ? "IN " : "OUT").number(v < 0 ? -v : v); } put(out, size, l); }
void stick(int v, char *out, int size, void *) { Line l; if (!v) l.add("OFF"); else l.fixed(v, 1); put(out, size, l); }
void kbps(int v, char *out, int size, void *) { const float k = Link::kbps(rate_of(v)); Line l; if (k < 10) l.fixed(int(k * 10 + .5f), 1); else l.number(int(k + .5f)); put(out, size, l); }
void need(int v, char *out, int size, void *) { Line l; if (v > 50) l.add('+'); l.number(v - 50); put(out, size, l); }
void size(int v, char *out, int size, void *) { Line l; l.number(int(size_of(v) * 10.667f + .5f)).add("MS"); put(out, size, l); }
void ratio(int v, char *out, int size, void *) { Line l; if (!v) l.add("ECHO"); else { if (v > 0) l.add('+'); l.number(v); } put(out, size, l); }
void decay(int v, char *out, int size, void *) { if (v >= 100) { Line l("HOLD"); put(out, size, l); } else seconds(decay_of(v), out, size); }
void often(int v, char *out, int size, void *) {
    Line l;
    const float s = drift_seconds(v);
    if (!v) l.add("OFF"); else if (s >= 60) l.number(int(s / 60 + .5f)).add("M"); else l.number(int(s + .5f)).add("S");
    put(out, size, l);
}
void target_name(int v, char *out, int size, void *) { Line l(kTrackParams[kTargetParams[v]].name); put(out, size, l); }
void pan(int v, char *out, int size, void *) { Line l; if (!v) l.add("C"); else l.add(v < 0 ? 'L' : 'R').number(v < 0 ? -v : v); put(out, size, l); }

}  // namespace

const uint8_t kTargetParams[kTargets] = {kPitch, kLevel, kPan, kMallet, kMaterial, kRingOut, kPlace, kPair, kBend, kHits, kShift, kChance, kNotes, kDiv, kNeed, kHold,
    kBody, kFall, kLand, kLength, kSpread, kEdge, kBreath, kGesture, kFrame, kStick, kKeep, kDamage};

const char *const kWorksNames[kWorks] = {"", "DRIPS", "SPRAY", "CATCHES", "GROANS", "PURRS"};
const char *const kFormNames[kForms] = {"INTERLOCK", "DUET", "SWARM", "PROCESSION", "CASCADE", "FAULT", "ISLANDS"};

// name, min, max, initial, labels, format, unit
const enaga::ui::Param kTrackParams[kParams] = {
    {"BODY", 0, kBodies - 1, kStretched, kBodies_, nullptr}, {"PITCH", 0, 60, 36, nullptr, hz},
    {"FALL", 0, 100, 14, nullptr, crumble}, {"BOUNCE", -100, 100, 0, nullptr, bounce},
    {"LENGTH", 0, 100, 80, nullptr, length}, {"SPREAD", 0, 100, 22, nullptr, nullptr},
    {"EDGE", 0, 100, 0, nullptr, nullptr}, {"BREATH", 0, 100, 25, nullptr, nullptr},
    {"MALLET", -100, 100, 0, nullptr, nullptr}, {"MATTER", 0, 100, 20, nullptr, nullptr},
    {"RING", 0, 100, 100, nullptr, ring}, {"PLACE", 0, 100, 0, nullptr, nullptr},
    {"PAIR", 0, 100, 0, nullptr, nullptr}, {"BEND", -100, 100, 0, nullptr, nullptr},
    {"VARY", 0, 100, 30, nullptr, nullptr}, {"MOVE", 0, kGestures - 1, 0, kGestures_, nullptr},
    {"STEPS", 1, 16, 16, nullptr, nullptr}, {"HITS", 0, 16, 4, nullptr, nullptr},
    {"SHIFT", 0, 15, 0, nullptr, nullptr}, {"CHANCE", 0, 100, 100, nullptr, nullptr, "%"},
    {"DIV", 0, 9, 2, kDivs, nullptr}, {"NOTES", 0, 100, 40, nullptr, nullptr},
    {"ACCENT", 0, 100, 50, nullptr, nullptr}, {"REST", 0, 100, 0, nullptr, nullptr, "%"},
    {"FRAME", 0, 4, 2, kFrames, nullptr}, {"STICK", 0, 80, 30, nullptr, stick},
    {"KEEP", 1, 32, 5, nullptr, nullptr}, {"DAMAGE", 0, kDamageMost, 0, kDamages, nullptr},
    {"NEED", 0, 100, 50, nullptr, need}, {"HOLD", 0, 100, 0, nullptr, hold},
    {"MISS", 0, kMisses - 1, 0, kMissNames, nullptr},
    {"PAN", -50, 50, 0, nullptr, pan}, {"LEVEL", 0, 100, 70, nullptr, nullptr},
    {"SHAPE", 0, kShapes - 1, 0, kShapeNames, nullptr}, {"SPEED", 0, 7, 3, kSpeeds, nullptr}, {"TO", 0, kTargets - 1, 0, nullptr, target_name}, {"DEPTH", -100, 100, 0, nullptr, nullptr},
    {"SHAPE", 0, kShapes - 1, 0, kShapeNames, nullptr}, {"SPEED", 0, 7, 3, kSpeeds, nullptr}, {"TO", 0, kTargets - 1, 0, nullptr, target_name}, {"DEPTH", -100, 100, 0, nullptr, nullptr},
    {"TYPE", 0, kTrickKinds - 1, 0, kTricks_, nullptr}, {"TIME", 0, 8, 5, kSpans, nullptr}, {"DEPTH", 0, 100, 100, nullptr, nullptr}, {"CHANCE", 0, 100, 100, nullptr, nullptr, "%"},
};
const enaga::ui::Param kGlobalParams[kGlobals] = {
    {"RATE", 0, 100, 52, nullptr, kbps}, {"HUNGER", 0, 100, 60, nullptr, nullptr},
    {"KIN", 0, 100, 10, nullptr, nullptr}, 
    {"TEMPO", 40, 220, 104, nullptr, nullptr}, {"SWING", 0, 100, 0, nullptr, nullptr},
    {"TUNE", -12, 12, 0, nullptr, nullptr}, {"MASTER", 0, 100, 70, nullptr, nullptr},
    {"WIDE", 0, 100, 50, nullptr, nullptr}, {"BUSY", 0, 100, 50, nullptr, nullptr},
    {"NEAR", 0, 100, 25, nullptr, nullptr}, {"LEAVE", 0, 3, 0, kLeaves, nullptr},
    {"SIZE", 0, 100, 62, nullptr, size}, {"RATIO", -100, 100, 50, nullptr, ratio},
    {"DECAY", 0, 100, 58, nullptr, decay}, {"MIX", 0, 100, 35, nullptr, nullptr},
    {"DRIFT", 0, 100, 0, nullptr, often}, {"STRAY", 0, 100, 25, nullptr, nullptr},
};

void defaults(State &s) {
    for (int t = 0; t < State::kTracks; t++) {
        for (int i = 0; i < kParams; i++) s.track[t].v[i] = int16_t(kTrackParams[i].initial);
        s.track[t].seed = s.track[t].tune = uint16_t(t + 1);
        s.track[t].works = kPlain;
        s.track[t].mute = s.track[t].locked = false;
        s.track[t].form = 0;
        s.track[t].plot = 0;
    }
    for (int i = 0; i < kGlobals; i++) s.global[i] = int16_t(kGlobalParams[i].initial);
    s.scale = s.plot = 1;
    s.form = kInterlock;
}

bool rendered(int p) { return p <= kBreath || p == kGesture || (p >= kFrame && p <= kDamage); }

int span_of(int time) { static const uint16_t ticks[] = {24, 48, 72, 96, 144, 192, 288, 384, 768}; return ticks[time]; }
Trick trick(const TrackState &t, int tempo) { return {t.v[kTrick], float(span_of(t.v[kSpan])) * 60 / (96 * float(tempo)), float(t.v[kDeep]) * .01f, false}; }

int root_of(int pitch) { return pitch / 12 * 12; }

bool same_sound(const TrackState &a, const TrackState &b) {
    if (a.seed != b.seed || a.works != b.works) return false;
    int apart = 0;                                      // nearly always nothing is: it is asked of every track every frame
    for (int i = 0; i < kParams; i++) apart |= a.v[i] ^ b.v[i];
    if (!apart) return true;
    if (root_of(a.v[kPitch]) != root_of(b.v[kPitch])) return false;
    for (int i = 0; i < kParams; i++) if (i != kPitch && rendered(i) && a.v[i] != b.v[i]) return false;
    return true;
}

int cycle_of(int speed) { return 3072 >> speed; }
float reach_of(int p) { return p == kPitch ? 12 : p == kDiv ? 4 : float(kTrackParams[p].max - kTrackParams[p].min) * .5f; }

namespace {
bool in_sound(const TrackState &t, int k) { const int p = target(t, k); return p >= 0 && p != kPitch && rendered(p); }
// Where modulator k is in way w: with one of them in the sound, along the whole of it; with two, near each one's ends.
float stand(const TrackState &t, int k, int w) {
    const bool both = in_sound(t, 0) && in_sound(t, 1), starved = t.v[mod_of(k, kShape)] == kStarved;
    const float x = both ? float(w >> k & 1) * .8f + .1f : float(w) / (kWays - 1);
    return starved ? x : 2 * x - 1;
}
}  // namespace

bool has_ways(const TrackState &t) { return in_sound(t, 0) || in_sound(t, 1); }

TrackState way(const TrackState &t, int w) {
    TrackState x = t;
    float by[kMods] = {};
    for (int k = 0; k < kMods; k++) if (in_sound(t, k)) by[k] = stand(t, k, w) * float(t.v[mod_of(k, kDepth)]) * .01f * reach_of(target(t, k));
    for (int k = 0; k < kMods; k++) if (in_sound(t, k)) {
        const int p = target(t, k);
        const float v = float(t.v[p]) + by[k] + (in_sound(t, !k) && target(t, !k) == p ? by[!k] : 0);
        x.v[p] = int16_t(v < float(kTrackParams[p].min) ? kTrackParams[p].min : v > float(kTrackParams[p].max) ? kTrackParams[p].max : int(v + (v < 0 ? -.5f : .5f)));
    }
    return x;
}

int nearest_way(const TrackState &t, const float *m) {
    int best = 0;
    float least = 1e9f;
    for (int w = 0; w < kWays; w++) {
        float d = 0;
        for (int k = 0; k < kMods; k++) if (in_sound(t, k)) { const float e = m[k] - stand(t, k, w); d += e * e; }
        if (d < least) { least = d; best = w; }
    }
    return best;
}

bool same_ways(const TrackState &a, const TrackState &b) {
    if (!same_sound(a, b)) return false;
    for (int k = 0; k < kMods; k++) {
        if (in_sound(a, k) != in_sound(b, k)) return false;
        if (in_sound(a, k) && (target(a, k) != target(b, k) || a.v[mod_of(k, kDepth)] != b.v[mod_of(k, kDepth)] || (a.v[mod_of(k, kShape)] == kStarved) != (b.v[mod_of(k, kShape)] == kStarved))) return false;
    }
    return true;
}

float pitch_hz(int pitch) { return 46.875f * dsp::exp2(float(pitch) / 12); }

Plan plan(const TrackState &t) {
    const int16_t *v = t.v;
    Plan p;
    Recipe &r = p.recipe;
    r.body = Body(v[kBody]);
    r.pitch = pitch_hz(root_of(v[kPitch]));
    // WIRE is made by its spread. The others have pitches of their own, drawn together or apart from there; 22 leaves them.
    const float apart = float(v[kSpread] - 22);
    r.spread = v[kBody] == kStretched ? .22f + .0135f * float(v[kSpread]) : apart == 0 ? 1 : dsp::exp2(apart * (apart < 0 ? .036f : .0105f));
    r.tilt = .7f;
    r.seconds = length_of(v[kLength]);
    const float x = float(v[kFall]) * .01f;
    r.gesture = x >= 1 || v[kLand] ? kRing : Gesture(v[kGesture]);
    r.fall_at = .02f + .6f * x;
    r.fall = .035f + .12f * x;
    r.decay = r.seconds * (.1f + .5f * x) + .03f;
    r.damp = .3f;
    r.pulse = 9.6f; r.tick = 7.3f; r.teeth = 16; r.rough = .43f;
    if (t.works) {                                      // each kind's middle, and every machine a little off it
        struct Kind { float pulse, tick, teeth, rough, wear, damp; };
        static const Kind kinds[kWorks] = {{}, {2.6f, 4, 9, .3f, .1f, .5f}, {26, 3.5f, 23, .7f, .05f, .08f}, {11, 6, 5, .9f, .4f, .2f}, {5, 28, 7, .5f, 0, .1f}, {18, 9, 31, .15f, 0, .65f}};
        const Kind &k = kinds[t.works < kWorks ? t.works : 0];
        Rng g(uint32_t(t.seed) * 40503u + 9u);
        auto near = [&](float x) { return x * dsp::exp2(g.range(-.35f, .35f)); };
        r.pulse = near(k.pulse); r.tick = near(k.tick); r.damp = near(k.damp); r.rough = k.rough; r.wear = k.wear;
        const int teeth = int(near(k.teeth) + .5f);
        r.teeth = teeth < 2 ? 2 : teeth > Cast::kTeeth ? Cast::kTeeth : teeth;
    }
    r.edge = float(v[kEdge]) * .01f;
    r.breath = float(v[kBreath]) * .012f;
    if (v[kLand]) {                                   // IN settles, from a wide first gap; OUT drifts apart from a close one
        const float b = float(v[kLand] < 0 ? -v[kLand] : v[kLand]) * .01f;
        r.bounce = v[kLand] < 0 ? .05f + .45f * b : .03f + .03f * b;
        r.settle = v[kLand] < 0 ? .9f - .2f * b : 1.05f + .25f * b;
    }
    Damage &d = p.damage;
    d.keep = v[kKeep];
    d.stick = float(v[kStick]) * .1f;
    if (v[kLand]) d.stick = d.stick > 2 ? 2 : d.stick;            // more would swallow the landings
    p.frame = 128 << v[kFrame];
    d.smear = v[kDamage] == 1; d.holes = v[kDamage] == 2; d.shuffle = v[kDamage] == 3;
    d.rewind = v[kDamage] == 4; d.flip = v[kDamage] == 5; d.shift = v[kDamage] == 6 ? 2 + p.frame / 24 : 0;
    Rng own(uint32_t(t.seed) * 2203u + 77u);            // how far each goes is the machine's own
    d.sag = v[kDamage] == 7 ? own.range(1.3f, 3.2f) : 0;
    d.shed = v[kDamage] == 8 ? own.range(2.2f, 4.2f) : 0;
    d.split = v[kDamage] == 9 ? own.range(.5f, 1.8f) : 0;
    d.borrow = v[kDamage] == 10;
    return p;
}

Touch touch(const TrackState &t) {
    const int16_t *v = t.v;
    Touch h;
    h.tune = pitch_hz(v[kPitch]) / pitch_hz(root_of(v[kPitch]));
    h.hard = float(v[kMallet]) * (v[kMallet] < 0 ? .024f : .014f);
    h.ring = ring_of(v[kRingOut]);
    h.dull = .04f * dsp::exp2(float(v[kMaterial]) * .068f);
    if (h.ring <= 0 && v[kMaterial] > 30) h.ring = 4;               // so MATTER is heard with RING at FREE
    h.point = float(v[kPlace]) * .01f;
    h.beat = v[kPair] ? .3f * dsp::exp2(float(v[kPair]) * .068f) : 0;
    const float b = float(v[kBend]) * .01f;
    h.bend = b < 0 ? -b * b * .6f : b * b * 1.8f;       // starts below and rises, or above and falls
    return h;
}

float rate_of(float v) {                                  // 0-80: 2 to 20 kbps, where it sounds best. Then up to all of it
    return v <= 80 ? 1.52f * dsp::exp2(v * .0415f) : 15.2f * dsp::exp2((v - 80) * .295f);
}

float size_of(int v) { return dsp::exp2(float(v) * .059f); }                    // 11 to 640 ms
float drift_seconds(int v) { return 480 * dsp::exp2(float(v - 1) * (-6.9f / 99)); }
float decay_of(int v) { return v >= 100 ? 0 : .3f * dsp::exp2(float(v) * .07f); }      // 0.3 to 37 s

int ticks_of(int div) {
    static const int16_t ticks[] = {12, 16, 24, 32, 48, 72, 96, 144, 192, 384};
    return ticks[div];
}

bool strikes(int steps, int hits, int shift, int i) {
    return hits > 0 && (((i + steps - shift % steps) % steps) * hits) % steps < hits;
}

float degree(uint16_t scale, int note) {
    // Five to seven uneven steps to the octave, never closer than a semitone or so: each set its own.
    Rng g(scale + 1000u);
    const int count = 5 + g.below(3);
    float w[7], sum = 0;
    for (int i = 0; i < count; i++) sum += w[i] = 1 + 1.1f * g.unit();
    const int octave = note >= 0 ? note / count : -((count - 1 - note) / count), place = note - octave * count;
    float at = 0;
    for (int i = 0; i < place; i++) at += w[i] / sum;
    return dsp::exp2(at + float(octave));
}

}  // namespace machines
