// The cheap strike controls, to hear: the reference sound rendered once, then each control on it alone.
#include <enaga/testing.hpp>

#include "../link.hpp"

using namespace enaga::testing;
using namespace machines;

struct Strike { double t; int which; float level; Touch touch; };

int main() {
    Checks t;
    static Link link;
    t.check("init", link.init());
    link.rate(40);
    static Copy hit, falls, drifts, plain;
    static float sound[48000 * 5];
    auto make = [&](Copy &to, auto change) {
        Recipe r; Damage d; static Cast c;
        r.pitch = 1214.4f; r.spread = .505f; r.tilt = .701f; r.seconds = 3.6f; r.fall_at = .141f; r.fall = .073f; r.pulse = 9.6f; r.decay = .332f;
        r.damp = .418f; r.tick = 7.3f; r.rough = .43f; r.breath = .36f; r.teeth = 16; r.wide = 0; d.keep = 4; d.stick = 3;
        change(r, d);
        cast(r, 107, c);
        const int n = int(r.seconds * 48000);
        render(r, c, sound, sound, n);
        t.check("copy", to.make(link.codec(512), sound, n, c, d));
        to.base = r.pitch;
    };
    make(hit, [](Recipe &, Damage &) {});
    make(plain, [](Recipe &r, Damage &d) { r.pitch = 607; r.gesture = kRing; r.decay = 1.2f; r.damp = .1f; r.breath = .2f; d.keep = 10; d.stick = 2; });
    make(falls, [](Recipe &r, Damage &d) { r.gesture = kRing; r.fall_at = .05f; r.bounce = .42f; r.settle = .84f; d.stick = 1; d.keep = 6; });
    make(drifts, [](Recipe &r, Damage &d) { r.gesture = kRing; r.fall_at = .05f; r.bounce = .045f; r.settle = 1.16f; d.stick = 1; d.keep = 6; });
    const Copy *copies[] = {&hit, &plain, &falls, &drifts};
    std::vector<Strike> s;
    auto add = [&](double at, int which, float level, auto set) { Touch h; set(h); s.push_back({at, which, level, h}); };
    add(0, 0, 1, [](Touch &) {});                                                                       // 0:00 the original
    for (int i = 0; i < 4; i++) add(4 + i * .9, 0, .4f + .2f * float(i), [&](Touch &h) { h.hard = -2.4f + 1.1f * float(i); });      // 0:04 mallet
    for (int i = 0; i < 3; i++) add(8 + i * 1.25, 1, 1, [&](Touch &h) { h.ring = i == 0 ? .05f : i == 1 ? .35f : 0; h.dull = i == 0 ? 2.5f : i == 1 ? .8f : 0; });   // 0:08 wood, bronze, glass
    for (int i = 0; i < 6; i++) add(12 + i * .6, 1, 1, [&](Touch &h) { h.point = .12f * float(i); h.ring = .3f; });                 // 0:12 place
    for (int i = 0; i < 2; i++) add(16 + i * 1.8, 1, 1, [&](Touch &h) { h.beat = i ? 11 : 3.5f; });                                 // 0:16 pair
    const float bends[] = {.25f, 1.2f, -.45f};
    for (int i = 0; i < 3; i++) add(20 + i * 1.2, 1, 1, [&](Touch &h) { h.bend = bends[i]; h.ring = .4f; });                        // 0:20 bend
    const float notes[] = {.5f, .573f, .66f, .76f, .874f, 1, 1.32f, .33f};
    for (int i = 0; i < 8; i++) add(24 + i * .45, 0, 1, [&](Touch &h) { h.tune = notes[i]; h.point = .04f * float(i % 4); });       // 0:24 tune
    add(28, 2, 1, [](Touch &) {});                                                                      // 0:28 settles
    add(32, 3, 1, [](Touch &) {});                                                                      // 0:32 drifts apart
    size_t next = 0, frame = 0;
    Buffer out = enaga::testing::render(frames(36), [&](float *l, float *r, int n) {
        while (next < s.size() && double(frame) / 48000 >= s[next].t) { link.strike(0, copies[s[next].which], s[next].level, s[next].touch); next++; }
        if (n == 64) link.render(l, r);
        frame += size_t(n);
    });
    t.check("finite", std::isfinite(rms(out)));
    for (int i = 0; i < 9; i++) {                       // even level a slot, for listening
        const size_t a = size_t(i) * 384000, b = a + 384000;
        double pk = 0;
        for (size_t j = a; j < b; j++) pk = std::fmax(pk, std::fabs(out[j]));
        t.above("a sound in every slot", pk, .01);
        for (size_t j = a; j < b; j++) out[j] *= float(.7 / pk);
    }
    write_wav(output("touch.wav"), out);
    return t.finish();
}
