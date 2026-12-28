// SPACE: an echo comes back when SIZE says, RATIO fills the time between, DECAY is true, HOLD neither dies nor blows up,
// and with MIX at 0 it isn't there at all.
#include <enaga/testing.hpp>

#include "../player.hpp"

using namespace enaga::testing;
using namespace machines;

namespace {
Player p;
struct Set { int size, ratio, decay, mix; };
std::vector<double> play(Set s, double seconds, Buffer *whole = nullptr, bool again = false) {        // one short knock, and its level every slot
    p.state.global[kSize] = int16_t(s.size); p.state.global[kRatio] = int16_t(s.ratio); p.state.global[kDecay] = int16_t(s.decay);
    p.state.global[kSpaceMix] = 0;
    auto run = [&](double t) { return render(frames(t), [&](float *l, float *r, int c) { if (c == 64) p.audio(l, r); }); };
    for (int i = 0; i < 8; i++) p.link.stop(i);
    run(1.024);                                         // whole slots, and quiet
    p.state.global[kSpaceMix] = int16_t(s.mix);
    run(.128);
    p.strike(0, 1);
    Buffer b;
    for (double t = 0; t < seconds; t += .128) { if (again) p.strike(0, 1); const Buffer x = run(.128); b.insert(b.end(), x.begin(), x.end()); }
    std::vector<double> level;
    for (size_t i = 0; i + 1024 <= b.size(); i += 1024) { double e = 0; for (size_t j = 0; j < 1024; j++) e += b[i + j] * b[i + j]; level.push_back(10 * std::log10(e / 1024 + 1e-12)); }
    if (whole) *whole = b;
    return level;
}
int loudest(const std::vector<double> &v, int from, int to) { int at = from; for (int i = from; i < to; i++) if (v[size_t(i)] > v[size_t(at)]) at = i; return at; }
int above(const std::vector<double> &v, int from, int to, double db) { int n = 0; for (int i = from; i < to; i++) n += v[size_t(i)] > db; return n; }
}  // namespace

int main() {
    Checks t;
    t.check("init", p.init());
    defaults(p.state);
    p.state.global[kRate] = 90;
    int16_t *v = p.state.track[0].v;
    v[kLength] = 2; v[kFall] = 0; v[kPitch] = 40; v[kVary] = 0; v[kBreath] = 0; v[kStick] = 0; v[kKeep] = 20; v[kRingOut] = 30;
    p.refresh();

    Buffer dry, off;
    const auto d = play({62, 50, 58, 0}, 3, &dry);
    play({90, 0, 100, 0}, 3, &off);
    t.check("MIX at 0: nothing it is set to can be heard", dry == off);
    const int struck = loudest(d, 0, 30);

    const auto echo = play({90, 0, 70, 80}, 3);
    const int slots = int(size_of(90) + .5f), first = loudest(echo, struck + 12, struck + slots + 20), second = loudest(echo, struck + slots + 12, struck + 2 * slots + 15);
    std::printf("SIZE %d slots: echoes %d and %d slots after the knock\n", slots, first - struck, second - struck);
    t.check("an echo when SIZE says, give or take one", std::abs(first - struck - slots) <= 1);
    t.check("and again", std::abs(second - struck - 2 * slots) <= 2);
    const double top = echo[size_t(first)];
    const auto room = play({62, 60, 70, 80}, 3);
    std::printf("slots within 25 dB of the first echo, in 1.5 s: echo %d, room %d\n", above(echo, struck + 14, struck + 140, top - 25), above(room, struck + 14, struck + 140, top - 25));
    t.above("RATIO fills the time between", above(room, struck + 14, struck + 140, top - 25), 2 * above(echo, struck + 14, struck + 140, top - 25));

    for (int decay : {30, 50, 65}) {                    // how long to fall 30 dB, against half of what it says
        const auto x = play({50, 40, decay, 90}, 6);
        auto mean = [&](double s) { double e = 0; const int a = struck + int(s * 93.75); for (int i = a; i < a + 19; i++) e += std::pow(10, x[size_t(i)] / 10); return 10 * std::log10(e / 19); };
        const double says = decay_of(decay), a = .12 * says + .12, b = a + .3 * says, takes = 60 * (b - a) / (mean(a) - mean(b));
        std::printf("DECAY %.1f s: falls 60 dB in %.1f s\n", says, takes);
        t.check("DECAY is about true", takes > .6 * says && takes < 1.5 * says);
    }
    const auto hold = play({62, 50, 100, 80}, 20);
    const double early = hold[size_t(loudest(hold, struck + 60, struck + 200))], late = hold[size_t(loudest(hold, 1500, 1800))];
    std::printf("HOLD: %.1f dB, and %.1f dB fifteen seconds on\n", early, late);
    t.above("HOLD holds", late, early - 14);
    Buffer full;
    v[kLength] = 60; p.refresh();
    const auto fed = play({62, 50, 100, 100}, 30, &full, true);
    std::printf("fed for 30 s on HOLD: loudest sample %.2f, last second %.1f dB\n", peak(full), fed[fed.size() - 40]);
    t.below("and never blows up", peak(full), 9);
    t.check("finite", std::isfinite(rms(full)));
    return t.finish();
}
