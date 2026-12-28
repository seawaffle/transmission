#include "machine.hpp"

#include <enaga/dsp.hpp>
#include <enaga/string.h>

#include "loops.h"

namespace machines {

using namespace enaga;

namespace {

constexpr double kRate = 48000.0;
inline float maxf(float a, float b) { return a > b ? a : b; }
inline float minf(float a, float b) { return a < b ? a : b; }
inline float clamp01(float x) { return x < 0 ? 0 : x > 1 ? 1 : x; }
inline float ease(float x) { x = clamp01(x); return x * x * (3 - 2 * x); }

void set(Cast &c, const float *ratio, const float *level, int n) {
    c.pitches = n;
    for (int i = 0; i < n; i++) { c.ratio[i] = ratio[i]; c.level[i] = level[i]; }
}

void body(const Recipe &r, Rng &g, Cast &c) {
    static const float gong[] = {1, 1.52f, 2, 2.74f, 3.36f, 4.1f, 5.43f, 6.8f, 9.3f, 12.7f};
    static const float bar[] = {1, 2.76f, 5.4f, 8.93f, 13.3f}, bar_l[] = {1, .6f, .45f, .3f, .2f};
    static const float glass[] = {1, 2.32f, 4.25f, 6.63f, 9.38f}, glass_l[] = {.6f, 1, .7f, .5f, .4f};
    static const float skin[] = {1, 1.59f, 2.14f, 2.3f, 2.65f, 2.92f, 3.5f}, skin_l[] = {1, .55f, .4f, .3f, .3f, .2f, .2f};
    static const float hollow_l[] = {1, .7f, .6f, .5f, .4f, .35f, .3f, .2f};
    switch (r.body) {
    case kGong:
        c.pitches = 10;
        for (int i = 0; i < 10; i++) { c.ratio[i] = gong[i]; c.level[i] = 1.0f / (1.0f + 0.35f * float(i)); }
        break;
    case kBar: set(c, bar, bar_l, 5); break;
    case kGlass:
        set(c, glass, glass_l, 5);
        for (int i = 0; i < 5; i++) c.ratio[i] *= 1 + g.range(-.05f, .05f);
        break;
    case kSkin: set(c, skin, skin_l, 7); break;
    case kHollow:
        c.pitches = 8;
        for (int i = 0; i < 8; i++) { c.ratio[i] = float(2 * i + 1) * (1 + g.range(-.02f, .02f)); c.level[i] = hollow_l[i]; }
        break;
    case kCluster: {
        const int groups = 2 + g.below(3);
        c.pitches = 4 * groups;
        float low = 1e9f;
        for (int j = 0; j < groups; j++) {
            const float at = g.range(1, 9), beat = g.range(.004f, .07f);
            for (int i = 0; i < 4; i++) {
                c.ratio[4 * j + i] = at * (1 + beat * float(i));
                c.level[4 * j + i] = g.range(.3f, 1);
            }
            low = minf(low, at);
        }
        for (int i = 0; i < c.pitches; i++) c.ratio[i] /= low;
        break;
    }
    case kWires: {
        c.pitches = 18;
        float low = 1e9f;
        for (int i = 0; i < 18; i++) { c.ratio[i] = g.range(1, 24); c.level[i] = g.range(.2f, 1); low = minf(low, c.ratio[i]); }
        for (int i = 0; i < 18; i++) c.ratio[i] /= low;
        break;
    }
    case kThroat: {
        c.pitches = 25;
        const float f[3] = {g.range(2, 24), g.range(2, 24), g.range(2, 24)};
        for (int i = 0; i < 25; i++) {
            c.ratio[i] = float(i + 1);
            c.level[i] = 0.05f;
            for (float x : f) { const float d = (float(i + 1) - x) / 1.4f; c.level[i] += dsp::exp(-d * d); }
        }
        break;
    }
    default:
        c.pitches = 14;
        for (int i = 0; i < 14; i++) {
            const float k = dsp::log2(float(i + 1));
            c.ratio[i] = dsp::exp2(k * r.spread);
            c.level[i] = dsp::exp2(-k * r.tilt);
        }
    }
    if (r.body != kStretched && r.spread != 1) for (int i = 0; i < c.pitches; i++) c.ratio[i] = dsp::exp2(r.spread * dsp::log2(c.ratio[i]));      // the lowest stays
    float sum = 0;
    for (int i = 0; i < c.pitches; i++) sum += c.level[i] * c.level[i];
    const float norm = dsp::rsqrt(sum);
    for (int i = 0; i < c.pitches; i++) c.level[i] *= norm;
}

void gesture(const Recipe &r, Rng &g, Cast &c) {
    const float a = r.fall_at, b = r.fall, p1 = g.unit(), p2 = g.unit();
    const int count = 2 + int(p2 * 4), stairs = 4 + int(p2 * 5);
    for (int i = 0; i < Cast::kCurve; i++) {
        const float u = float(i) / float(Cast::kCurve - 1);
        float s = 1;
        switch (r.gesture) {
        case kCrumble: s = u < a ? 1 : dsp::exp(-(u - a) / b); break;
        case kWindUp: s = dsp::exp(-(1 - ease(u / (a + .4f))) * (4 + 2 * p1)); break;
        case kBounce: {
            const float w = dsp::pow(maxf(u, 1e-6f), .45f + .35f * p1) * float(count);
            s = dsp::exp(-4.5f * dsp::abs(dsp::sin(dsp::pi * w)));
            break;
        }
        case kStall: s = dsp::exp(-5 * (ease((u - a) / .06f) - ease((u - a - .22f) / .08f) + ease((u - .8f) / .2f))); break;
        case kWobble: s = dsp::exp(-(1.2f + 1.8f * p1) * (.5f - .5f * dsp::cos(2 * dsp::pi * u * (2 + 5 * p2))) * ease(u * 4)); break;
        case kStairs: s = dsp::exp(-(3 + 2 * p1) * float(int(u * float(stairs))) / float(stairs)); break;
        default: s = 1 - .03f * u;
        }
        c.speed[i] = s;
    }
}

// One grain: `length` samples of f, a quick attack and a falling body, added to both channels.
void grain(double t, float f, int length, float level, float gl, float gr, float edge, float *left, float *right, int frames) {
    const double at = t * kRate;
    int first = int(at);
    if (double(first) < at) first++;
    const float offset = float(double(first) - at);     // samples from the grain's start to the first one drawn
    const float turn = float(double(f) / kRate), inv = 1.0f / float(length);
    const float angle = offset * turn;
    const float s = dsp::sin_turns(angle), c = dsp::cos_turns(angle);
    const float ds = dsp::sin_turns(turn), dc = dsp::cos_turns(turn);
    const float fall = level * dsp::exp(-3.2f * offset * inv);
    const float step = dsp::exp(-3.2f * inv), drive = 1 + 8 * edge, trim = 1 - .4f * edge;
    const int n = first + length > frames ? frames - first : length;
    if (edge > 0) {
        if (right != left) trn_grain_edge(left + first, right + first, n, s, c, ds, dc, fall, step, offset, turn, inv, gl, gr, drive, trim);
        else trn_grain_edge_mono(left + first, n, s, c, ds, dc, fall, step, offset, turn, inv, gl, drive, trim);
    } else if (right != left) trn_grain(left + first, right + first, n, s, c, ds, dc, fall, step, offset, turn, inv, gl, gr);
    else trn_grain_mono(left + first, n, s, c, ds, dc, fall, step, offset, turn, inv, gl);
}

}  // namespace

uint32_t Rng::next() { return enaga_xorshift(&state); }
float Rng::unit() { return enaga_unipolar(next()); }

void cast(const Recipe &r, uint32_t seed, Cast &c) {
    Rng g(seed);
    c.seed = g.next();
    body(r, g, c);
    float low = 100;
    for (int k = 0; k < c.pitches; k++) low = minf(low, c.ratio[k]);
    c.lowest = r.pitch * low;
    gesture(r, g, c);
    for (int k = 0; k < c.pitches; k++) {
        for (int i = 0; i < r.teeth; i++) {
            c.tooth[k][i] = 1 - r.rough * g.unit();
            if (g.unit() < r.wear) c.tooth[k][i] = 0;
        }
        c.pace[k] = g.range(.8f, 1.2f);
    }
}

float speed_at(const Cast &c, float part) {
    const float x = clamp01(part) * float(Cast::kCurve - 1);
    const int i = int(x) > Cast::kCurve - 2 ? Cast::kCurve - 2 : int(x);
    return c.speed[i] + (c.speed[i + 1] - c.speed[i]) * (x - float(i));
}

void Render::start(const Recipe &r, const Cast &c, float *left, float *right, int frames) {
    r_ = r; c_ = &c; left_ = left; right_ = right; frames_ = frames;
    pitch_ = tooth_ = landing_ = 0;
    time_ = 0;
    breath_.begun = false;
    memset(left, 0, uint32_t(frames) * 4);
    if (right != left) memset(right, 0, uint32_t(frames) * 4);
}

bool Render::work(int samples) {
    static const float slow[8] = {1, 1.5f, 2, 3, 4, 6, 5, 8};
    const Recipe &r = r_;
    const Cast &c = *c_;
    const bool mono = right_ == left_;
    const double length = double(frames_) / kRate;
    const float inv_length = float(1.0 / length);
    for (; pitch_ < c.pitches; pitch_++, tooth_ = 0, time_ = 0, landing_ = 0) {
        const int k = pitch_;
        const float f = r.pitch * c.ratio[k];
        if (f > 9500 || f < 35) continue;
        const float last = r.pulse * slow[k & 7] * .5f, inv_decay = (1 + r.damp * float(k)) / r.decay, inv_f = 1 / f;
        const float place = .5f + r.wide * (dsp::wrap(float(k) * .618f) - .5f);
        const float gl = mono ? 1 : dsp::cos_turns(place * .25f), gr = dsp::sin_turns(place * .25f);
        if (r.bounce > 0 && time_ == 0) {                          // like something loose: every pitch at once, at each landing
            if (landing_ == 0) { landing_at_ = r.fall_at * r.seconds; gap_ = r.bounce; landing_level_ = .8f; }
            for (; landing_ < 48 && landing_at_ < length && gap_ > .004f; landing_++) {
                if (samples <= 0 && landing_ > 0) return true;
                const float cycles = 6 + r.tick;
                int n = int(cycles * inv_f * float(kRate));
                if (n > 7200) n = 7200;
                grain(landing_at_, f, n, c.level[k] * c.tooth[k][landing_ % r.teeth] * landing_level_, gl, gr, r.edge, left_, right_, frames_);
                samples -= n;
                landing_at_ += double(gap_);
                gap_ *= r.settle;
                landing_level_ *= r.settle < 1 ? .5f + .5f * r.settle : .97f;
            }
            landing_ = 48;
        }
        while (time_ < length) {
            if (samples <= 0 && time_ > 0) return true;
            const float now = float(time_), part = now * inv_length;
            const float s = speed_at(c, part * c.pace[k]);
            const float rate = f > last ? last + (f - last) * s : f, w = minf(1.0f, rate * inv_f);
            const float cycles = 4 + r.tick * (1 - w);
            int n = int(cycles * inv_f * float(kRate));
            if (n > int(kRate * .35)) n = int(kRate * .35);
            const float ring = dsp::exp(-now * inv_decay), rest = clamp01(1 - part);
            const float level = w * ring + (1 - w) * maxf(rest > 0 ? .75f * dsp::exp2(.8f * dsp::log2(rest)) : 0, ring);
            if (r.bounce > 0 && part > r.fall_at) break;  // the ring gives way to the bounces
            const float h = c.tooth[k][tooth_];
            if (h > 0 && n > 2)
                grain(time_, f, n, c.level[k] * h * level / maxf(1.0f, cycles * w * .42f), gl, gr, r.edge, left_, right_, frames_);
            samples -= n + 32;
            time_ += 1.0 / double(rate);
            if (++tooth_ == r.teeth) tooth_ = 0;
        }
    }
    return breathe(samples);
}

bool Render::breathe(int samples) {
    const bool mono = right_ == left_;
    if (c_->breath[0]) {                                // a test's own
        for (int i = 0; i < frames_; i++) { left_[i] += c_->breath[0][i]; if (!mono) right_[i] += c_->breath[1][i]; }
        return false;
    }
    if (r_.breath <= 0) return false;
    Breath &m = breath_;
    if (!m.begun) {
        m.begun = true;
        m.dice = Rng(c_->seed);
        enaga_biquad_design(&m.high_pass, ENAGA_BIQUAD_HIGH_PASS, minf(r_.pitch * 2, 5000), .7f, 0, float(kRate));
        enaga_biquad_design(&m.low_pass, ENAGA_BIQUAD_LOW_PASS, minf(r_.pitch * 9, 14000), .7f, 0, float(kRate));
        const float tau = m.dice.range(.01f, .3f);
        m.step = dsp::exp(-1.0f / (tau * float(kRate)));
        m.channel = m.at = 0;
        m.left = r_.breath;
        m.a = m.b = {};
    }
    for (; m.channel < (mono ? 1 : 2); m.channel++, m.at = 0, m.left = r_.breath, m.a = m.b = {}) {
        if (samples < 1) return true;
        float *out = m.channel ? right_ : left_, e = m.left;
        const int end = frames_ - m.at > samples ? m.at + samples : frames_;
        Rng g = m.dice;                                 // in hand while it runs: quicker
        enaga_biquad a = m.a, b = m.b;
        int i = m.at;
        for (; i < end && e > 1e-4f; i++, e *= m.step) {
            float x = 0;
            for (int j = 0; j < 4; j++) x += g.unit() - .5f;                // near enough to normal; variance 1/3
            out[i] += enaga_biquad_step(&b, &m.low_pass, enaga_biquad_step(&a, &m.high_pass, x * 1.732f * e));
        }
        samples -= i - m.at;
        m.dice = g; m.a = a; m.b = b; m.left = e; m.at = i;
        if (i < frames_ && e > 1e-4f) return true;
    }
    return false;
}

void render(const Recipe &r, const Cast &c, float *left, float *right, int frames) {
    Render job;
    job.start(r, c, left, right, frames);
    while (job.work(1 << 28)) {}
}

}  // namespace machines
