#include "picture.hpp"

#include <enaga/dsp.hpp>
#include <enaga/string.h>

namespace machines {

using namespace enaga;
using namespace sheet;

namespace {
inline float maxf(float a, float b) { return a > b ? a : b; }
inline float minf(float a, float b) { return a < b ? a : b; }
inline float step_up(float a, float b, float x) { x = (x - a) / (b - a); x = x < 0 ? 0 : x > 1 ? 1 : x; return x * x * (3 - 2 * x); }
float cosines[kB][kB];
}

void Easel::start(const TrackState &t) {
    if (!depth_) depth_ = new float[3 * kW * (kH + 1)];
    if (cosines[0][0] == 0)
        for (int k = 0; k < kB; k++) for (int i = 0; i < kB; i++) cosines[k][i] = dsp::cos_turns(float((2 * i + 1) * k) / float(4 * kB)) * (k ? .35355339f : .25f);
    Rng g(uint32_t(t.seed) * 977u + 5u);
    const int16_t *v = t.v;
    turn_ = g.unit();
    const float tilt = .09f + .14f * g.unit() * (g.unit() < .5f ? -1 : 1);
    s_.kind = v[kBody];
    s_.cx = dsp::cos_turns(tilt); s_.sx = dsp::sin_turns(tilt);
    s_.n = 3 + g.below(5);
    if (s_.period() == .5f) s_.n = (s_.n + 1) & ~1;     // so that its spokes come round with the rest of it
    s_.twist = .6f + 2.4f * g.unit();
    s_.reach = .45f + .0045f * float(v[kSpread]) + .15f * g.unit();
    s_.thick = .16f + .16f * g.unit();
    s_.slots = float(5 + g.below(6)) * (1.35f - .007f * float(v[kSpread] > 70 ? 70 : v[kSpread] + 28));     // its rings as its pitches: close, or far apart
    s_.rod = .7f + .012f * float(v[kLength]);
    s_.ring = .45f + .35f * g.unit();
    s_.scale = 1.45f - .011f * float(v[kPitch]);        // low is huge and runs off the sheet; high is small and thin
    s_.ox = .30f + .35f * g.unit(); s_.oy = -.15f + .3f * g.unit();
    side(0);
}

void Easel::side(int view) {
    const float turn = turn_ + s_.period() * float(view) / Picture::kViews;
    s_.cy = dsp::cos_turns(turn); s_.sy = dsp::sin_turns(turn);
    stage_ = 0;
}

bool Easel::work() {
    switch (stage_) {
    case 0: mesh_.begin(s_, depth_); stage_ = 1; return true;
    case 1: if (!mesh_.work()) stage_ = 2; return true;
    case 2: ink(); stage_ = 3; return true;
    default: encode(); return false;
    }
}

// The marks of the tool that made it: lines of uneven depth scored round the axle, so they bend with the surface and
// move with it. About -1 to 1.
float Easel::marks(float X, float Y, float Z) const {
    const float inv = 1 / s_.scale, w = s_.sx * Y + s_.cx * Z;
    float x = (s_.cy * X + s_.sy * w) * inv, y = (s_.cx * Y - s_.sx * Z) * inv;
    const float z = (-s_.sy * X + s_.cy * w) * inv;
    if (s_.kind == kCluster) x = dsp::abs(x) - .5f;
    const bool blades = s_.kind == kStretched || s_.kind == kWires || s_.kind == kCluster;
    const float along = s_.kind == kBar ? dsp::abs(1.3f * x + z) : dsp::sqrt(x * x + z * z) * (blades ? .8f : 1) + y * (blades ? 1.9f : 1.3f);
    const float at = along * s_.scale * (blades ? 21 : 25) + 4096, f = at - float(int(at));
    auto depth = [](int k) { uint32_t h = uint32_t(k) * 2654435761u; h ^= h >> 15; h *= 2246822519u; return float(h >> 24) * (1 / 127.5f) - 1; };
    const float p = depth(int(at)), q = depth(int(at) + 1);
    return p + (q - p) * f * f * (3 - 2 * f);
}

// Hard studio light thrown back by metal, cut to two tones, and a contour wherever the surface breaks.
void Easel::ink() {
    for (int j = 0; j < kH; j++)
        for (int i = 0; i < kW; i++) {
            const float *o = depth_ + 3 * (kW * j + i), *a = i + 1 < kW ? o + 3 : o, *b = o + 3 * kW;
            float ink = 0;
            if (o[0] < 9) {
                const float nz2 = 1 - o[1] * o[1] - o[2] * o[2], nz = nz2 > 0 ? dsp::sqrt(nz2) : 0;
                const float rx = 2 * nz * o[1], ry = 2 * nz * o[2], up = ry + .3f * rx;
                float light = up > 0 ? .10f + .85f * (1 - minf(up, 1)) * (1 - minf(up, 1)) : .22f * minf(1, -up);
                light = maxf(light, 1 - step_up(.12f, .22f, dsp::abs(up - .62f)));
                light = maxf(light, .6f * (1 - step_up(.05f, .17f, dsp::abs(rx + .6f))));
                light += marks((float(i) - 64) / 48 - s_.ox, (48 - float(j)) / 48 - s_.oy, 2.4f - o[0]) * (.10f + .8f * minf(light, .42f));       // never in full light
                ink = 1 - step_up(.22f, .34f, light);
            }
            const float jump = dsp::abs(o[0] - a[0]) + dsp::abs(o[0] - b[0]), bend = dsp::abs(o[1] - a[1]) + dsp::abs(o[2] - a[2]) + dsp::abs(o[1] - b[1]) + dsp::abs(o[2] - b[2]);
            if (jump > .22f || (o[0] < 9 && bend > 1.1f)) ink = ink > .5f ? ink : 1 - .15f * ink;
            ink_[kW * j + i] = uint8_t(ink * 255);
        }
}

// Every block's transform, then the strongest kMost in order: counted by size first, so each goes straight to its place.
void Easel::encode() {
    static int16_t kept[kW * kH];
    static uint16_t first[4097];
    static float x[kB][kB];
    memset(first, 0, sizeof first);
    const int blocks = kW / kB * (kH / kB), half = kB / 2;
    for (int b = 0; b < blocks; b++) {
        const uint8_t *p = ink_ + b / (kW / kB) * kB * kW + b % (kW / kB) * kB;
        int16_t *to = kept + b * kB * kB;
        // Rows then columns; the even waves are the same both ways round and the odd ones opposite, which halves it.
        for (int j = 0; j < kB; j++, p += kW) {
            float e[half], o[half];
            for (int i = 0; i < half; i++) { const float l = float(p[i]), r = float(p[kB - 1 - i]); e[i] = l + r; o[i] = l - r; }
            for (int k = 0; k < kB; k++) { const float *w = k & 1 ? o : e, *c = cosines[k]; float s = 0; for (int i = 0; i < half; i++) s += w[i] * c[i]; x[k][j] = s; }
        }
        for (int k = 0; k < kB; k++) {
            float e[half], o[half];
            for (int i = 0; i < half; i++) { const float l = x[k][i], r = x[k][kB - 1 - i]; e[i] = l + r; o[i] = l - r; }
            for (int u = 0; u < kB; u++) {
                const float *w = u & 1 ? o : e, *c = cosines[u];
                float s = 0;
                for (int i = 0; i < half; i++) s += w[i] * c[i];
                const int q = int(s), l = q < 0 ? -q : q;
                to[u * kB + k] = int16_t(q);
                if (l >= 24) first[l > 4095 ? 0 : 4095 - l]++;
            }
        }
    }
    int at = 0;
    for (uint16_t &f : first) { const int here = f; f = uint16_t(at); at += here; }
    for (int i = 0; i < kW * kH; i++) {
        const int q = kept[i], l = q < 0 ? -q : q;
        if (l < 24) continue;
        const int n = first[l > 4095 ? 0 : 4095 - l]++;
        if (n < kMost) numbers_[n] = {int16_t(q), uint16_t(i / (kB * kB)), uint8_t(i / kB % kB), uint8_t(i % kB)};
    }
    count_ = at > kMost ? kMost : at ? at : 1;
}

Picture::~Picture() { for (Side *s : sides_) delete s; }

void Picture::show(const Easel &from) { have_ = 0; period_ = from.s_.period(); add(from); }

void Picture::add(const Easel &from) {
    if (have_ == kViews) return;
    if (!sides_[have_]) sides_[have_] = new Side;       // kept for the next machine too
    Side *s = sides_[have_];
    if (!s) return;
    memcpy(s->ink, from.ink_, sizeof s->ink);
    memcpy(s->numbers, from.numbers_, uint32_t(from.count_) * sizeof(Entry));
    s->count = from.count_;
    have_++;
}

int Picture::view(float turn) const {
    if (!turns()) return 0;
    const float x = dsp::wrap(turn / period_);
    const int k = int(x * kViews);
    return k < 0 ? 0 : k >= kViews ? kViews - 1 : k;
}

void Picture::draw(int view, int keep, uint8_t *out, int slip) const {
    const Side &s = *sides_[view < have_ ? view : 0];
    if (keep >= s.count && !slip) { memcpy(out, s.ink, kW * kH); return; }
    static float sum[kW * kH];
    memset(sum, 0, sizeof sum);
    if (keep > s.count) keep = s.count;
    const int across = kW / kB, blocks = across * (kH / kB);
    for (int k = 0; k < keep; k++) {
        const Entry &e = s.numbers[k];
        const int b = slip ? (e.block + (k * slip) / 7 % 3 * (e.u & 1 ? 1 : across)) % blocks : e.block;
        float *p = sum + b / across * kB * kW + b % across * kB;
        const float *cv = cosines[e.v];
        for (int j = 0; j < kB; j++, p += kW) {
            const float a = float(e.value) * cosines[e.u][j];
            for (int i = 0; i < kB; i++) p[i] += a * cv[i];
        }
    }
    for (int i = 0; i < kW * kH; i++) {                 // hard again: a copy has few greys
        const float v = (sum[i] - 128) * 1.6f + 128;
        out[i] = uint8_t(v < 0 ? 0 : v > 255 ? 255 : v);
    }
}

}  // namespace machines
