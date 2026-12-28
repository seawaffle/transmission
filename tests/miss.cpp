// MISS: what each machine does about being passed over. A quiet one is starved by a loud one on a thin link.
#include <enaga/testing.hpp>

#include "../player.hpp"

using namespace enaga::testing;
using namespace machines;

namespace {
Player p;
struct Run { Buffer out; double lasted = 0; int numbers = 0, missed = 0; std::string pitches; };
Run play(int miss, int rate) {
    static bool first = true;
    if (first) { p.init(); defaults(p.state); p.state.global[kSpaceMix] = 0; }
    first = false;
    p.state.global[kRate] = int16_t(rate);
    p.state.global[kHunger] = 45;
    int16_t *a = p.state.track[0].v, *b = p.state.track[1].v;
    a[kLevel] = 90; a[kPitch] = 14; a[kLength] = 78; a[kFall] = 100; a[kRingOut] = 100; a[kVary] = 0; a[kKeep] = 12;
    b[kLevel] = 42; b[kPitch] = 40; b[kLength] = 66; b[kFall] = 80; b[kRingOut] = 100; b[kVary] = 0; b[kKeep] = 8; b[kMiss] = int16_t(miss);
    p.refresh();
    for (int i = 0; i < 8; i++) p.link.stop(i);
    render(frames(8), [&](float *l, float *r, int c) { if (c == 64) p.audio(l, r); });        // until everyone's hunger has settled
    p.strike(0, 1);
    p.strike(1, 1);
    Run x;
    int block = 0;
    uint32_t slot = p.link.slots();
    x.out = render(frames(8), [&](float *l, float *r, int c) {
        if (c != 64) return;
        p.audio(l, r);
        block++;
        if (p.link.place(1) >= 0) x.lasted = block * 64 / 48000.0;
        if (p.link.slots() != slot) {
            slot = p.link.slots();
            if (p.link.asking(1)) { x.numbers += p.link.got(1); x.missed += !p.link.got(1); }
            const Link::Column &k = p.link.column(0);
            for (int i = 0; i < k.count; i++) if (k.mark[i].track == 1) x.pitches += char(k.mark[i].y + 1);
        }
    });
    return x;
}
}  // namespace

int main() {
    Checks t;
    Run thin[kMisses], wide[kMisses];
    for (int i = 0; i < kMisses; i++) {
        thin[i] = play(i, 16);
        wide[i] = play(i, 100);
        std::printf("%-5s thin link: lasts %.2f s, %d numbers, %d slots missed; all of it: %.2f s, %d missed\n", kTrackParams[kMiss].labels[i], thin[i].lasted, thin[i].numbers, thin[i].missed, wide[i].lasted, wide[i].missed);
    }
    for (int i = 1; i < kMisses; i++) if (!wide[i].missed) t.check("with room for all, they are alike", wide[i].out == wide[0].out);
    t.check("nothing was missed then", !wide[0].missed);
    t.check("on a thin link the quiet one misses", thin[kSkip].missed > 5);
    t.above("WAIT lasts longer", thin[kWait].lasted, thin[kSkip].lasted * 1.15);
    t.below("RUSH makes up for it", thin[kRush].lasted, thin[kWait].lasted * .95);
    t.check("BREAK sounds different", thin[kBreak].pitches != thin[kSkip].pitches);
    auto low = [](const Run &x) { int n = 0; for (char c : x.pitches) n += c < 45; return n; };
    std::printf("marks below 500 Hz or so: SKIP %d, STEAL %d\n", low(thin[kSkip]), low(thin[kSteal]));
    t.above("STEAL brings back the other's pitch", low(thin[kSteal]), low(thin[kSkip]) + 3);
    for (const Run &x : thin) { t.check("finite", std::isfinite(rms(x.out))); t.below("and it ends", x.lasted, 7.9); }
    return t.finish();
}
