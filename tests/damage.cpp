// The damages that grow: each leaves the strike as it was, and does what it says to the tail.
#include <enaga/testing.hpp>

#include "../player.hpp"

using namespace enaga::testing;
using namespace machines;

namespace {
Player p;
struct Part { double low = 0, high = 0, mean = 0; int marks = 0; double wide = 0; };        // of the pitches played, by loudness
struct Hit { Buffer out; Part strike, tail; };

Part part(const std::vector<Link::Mark> &m, int slots) {
    Part x; double w = 0;
    for (const auto &k : m) { w += k.grey; x.mean += k.grey * k.y; }
    x.mean /= w + 1e-9;
    for (const auto &k : m) { x.wide += k.grey * std::fabs(k.y - x.mean); x.low += k.y < 45; }
    x.wide /= w + 1e-9; x.low /= double(m.size()) + 1e-9;
    x.marks = int(m.size()) / (slots ? slots : 1);
    return x;
}

Hit play(int damage, bool company) {
    int16_t *v = p.state.track[0].v, *o = p.state.track[1].v;
    v[kPitch] = 24; v[kLength] = 62; v[kFall] = 25; v[kKeep] = 8; v[kStick] = 5; v[kVary] = 0; v[kBreath] = 0; v[kDamage] = int16_t(damage);
    o[kPitch] = 60; o[kLength] = 80; o[kFall] = 100; o[kBody] = kGlass; o[kVary] = 0; o[kLevel] = 60;
    p.state.global[kRate] = 90;
    p.refresh();
    for (int i = 0; i < 8; i++) p.link.stop(i);
    render(frames(4), [&](float *l, float *r, int c) { if (c == 64) p.audio(l, r); });
    if (company) p.strike(1, 1);
    p.strike(0, 1);
    Hit h;
    std::vector<Link::Mark> a, b;
    uint32_t slot = p.link.slots();
    int sa = 0, sb = 0;
    h.out = render(frames(4), [&](float *l, float *r, int c) {
        if (c != 64) return;
        p.audio(l, r);
        if (p.link.slots() == slot) return;
        slot = p.link.slots();
        const float at = p.link.place(0);
        const Link::Column &k = p.link.column(0);
        const bool early = at >= 0 && at < .04f, late = at > .55f;
        sa += early; sb += late;
        for (int i = 0; i < k.count; i++) if (k.mark[i].track == 0) { if (early) a.push_back(k.mark[i]); else if (late) b.push_back(k.mark[i]); }
    });
    h.strike = part(a, sa); h.tail = part(b, sb);
    return h;
}
}  // namespace

int main() {
    Checks t;
    t.check("init", p.init());
    defaults(p.state); p.state.global[kSpaceMix] = 0;
    Hit h[kDamageMost + 1], solo[2];
    for (int d = 0; d <= kDamageMost; d++) {
        h[d] = play(d, true);
        std::printf("%-6s strike at %5.1f, tail at %5.1f, %.1f wide, %2d%% low\n", kTrackParams[kDamage].labels[d], h[d].strike.mean, h[d].tail.mean, h[d].tail.wide, int(100 * h[d].tail.low));
        t.check("finite", std::isfinite(rms(h[d].out)));
        if (d >= 7) t.check("the strike is left alone", std::fabs(h[d].strike.mean - h[0].strike.mean) < .5);
    }
    t.below("SAG sinks: a good octave (12.8 marks) at least", h[7].tail.mean, h[0].tail.mean - 12);
    t.above("SHED loses the bottom", h[8].tail.mean, h[0].tail.mean + 6);
    t.above("and still sounds", h[8].tail.marks, 0);
    t.above("SPLIT opens out", h[9].tail.wide, h[0].tail.wide + 1);
    t.above("BORROW goes towards the glass", h[10].tail.mean, h[0].tail.mean + 4);
    solo[0] = play(0, false);
    solo[1] = play(10, false);
    t.check("alone, there is nobody to borrow from", solo[0].out == solo[1].out);
    // The works: each is another sound, from the same settings and seed.
    p.state.track[0].v[kDamage] = 0;
    Buffer first;
    for (int w = 0; w < kWorks; w++) {
        p.state.track[0].works = uint8_t(w);
        const Hit x = play(0, false);
        if (!w) first = x.out;
        else {
            double d = 0, e = 0;
            for (size_t i = 0; i < first.size(); i++) { d += (x.out[i] - first[i]) * (x.out[i] - first[i]); e += first[i] * first[i]; }
            std::printf("%-8s differs from plain by %.0f dB\n", kWorksNames[w], db(std::sqrt(d / e)));
            t.above("works are heard", db(std::sqrt(d / e)), -14);
        }
    }
    return t.finish();
}
