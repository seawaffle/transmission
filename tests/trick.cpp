// TRICK: SPILL and BLOOM take as long as they should and bring all of a sound; HANG goes on until it is let go, in every way it
// can be; dealing gives one to a track or two; and off, or with CHANCE at 0, nothing is different at all.
#include <enaga/testing.hpp>

#include <cstring>
#include <memory>
#include <vector>

#include "../deal.hpp"
#include "../player.hpp"

using namespace enaga::testing;
using namespace machines;

namespace {
uint32_t ms = 0;
Player &fresh() { static auto &all = *new std::vector<std::unique_ptr<Player>>; all.push_back(std::make_unique<Player>()); all.back()->init(); defaults(all.back()->state); return *all.back(); }
void settle(Player &p) { for (int i = 0; i < 300; i++) { set_ms(ms += 33); p.settled(true); p.refresh(); } }
Buffer hear(Player &p, double s) { return enaga::testing::render(frames(s), [&](float *l, float *r, int c) { if (c == 64) p.audio(l, r); }); }
double loud(const Buffer &b, double from, double to) { double e = 0; size_t n = 0; for (size_t i = size_t(from * 48000) * 2; i < size_t(to * 48000) * 2 && i < b.size(); i++, n++) e += b[i] * b[i]; return n ? std::sqrt(e / double(n)) : 0; }
// One machine by itself, dry, all of it let through.
Player &alone(int body, int frame, int length, int kind, int time, int depth = 100) {
    Player &p = fresh();
    p.state.global[kSpaceMix] = 0; p.state.global[kRate] = 100; p.state.global[kTempo] = 120;
    for (int i = 1; i < 8; i++) p.state.track[i].v[kHits] = 0;
    int16_t *v = p.state.track[0].v;
    v[kBody] = int16_t(body); v[kFrame] = int16_t(frame); v[kLength] = int16_t(length); v[kKeep] = 16; v[kVary] = 0; v[kHits] = 1; v[kSteps] = 1; v[kDiv] = 9;
    v[kTrick] = int16_t(kind); v[kSpan] = int16_t(time); v[kDeep] = int16_t(depth);
    settle(p);
    return p;
}
}  // namespace

int main() {
    Checks t;
    for (int frame = 0; frame < 5; frame++) for (int body : {0, 5}) {
        const std::string which = " frame " + std::to_string(128 << frame) + (body ? " glass" : " gong");
        Player &plain = alone(body, frame, 40, kNoTrick, 5), &spill = alone(body, frame, 40, kSpill, 5), &bloom = alone(body, frame, 40, kBloom, 3), &hang = alone(body, frame, 40, kHang, 3);
        t.check(("it has eight pitches:" + which).c_str(), plain.sound(0)->parts == 8);
        const double length = double(plain.sound(0)->frames() * plain.sound(0)->size()) / 48000;
        for (Player *p : {&plain, &spill, &bloom, &hang}) p->strike(0, 1);
        const Buffer a = hear(plain, 3), b = hear(spill, 3), c = hear(bloom, 3), d = hear(hang, 3);
        const double usual = loud(a, 0, .3);
        // 1/2 at 120 is a second: the last of eight sets out seven eighths of it in. 1/4 is half a second.
        t.check(("SPILL still sets out near the end of its run:" + which).c_str(), loud(b, .9, 1) > .08 * usual && loud(b, 1 + length + .3, 3) < .02 * usual);
        t.check(("BLOOM begins at once, and lands:" + which).c_str(), loud(c, .03, .2) > .02 * usual && loud(c, .5, .8) > .5 * usual && loud(c, .6 + length + .2, 3) < .02 * usual);
        t.check(("HANG holds:" + which).c_str(), loud(d, 2, 3) > .15 * usual);
        for (const Buffer *x : {&b, &c, &d}) t.check(("finite, and not far too loud:" + which).c_str(), std::isfinite(rms(*x)) && peak(*x) < 5 * peak(a));
    }
    {   // Every way out of a HANG.
        auto hung = [&]() -> Player & { Player &p = alone(0, 2, 40, kHang, 3); p.play(true); hear(p, 1.5); return p; };
        Player &a = hung(); t.check("it hangs while it plays", loud(hear(a, .4), 0, .4) > 1e-3);
        a.play(false); hear(a, 2); t.check("stopped, it lets go", rms(hear(a, .5)) < 1e-4);
        Player &b = hung(); b.state.track[0].mute = true; hear(b, 2); t.check("muted, too", rms(hear(b, .5)) < 1e-4);
        Player &c = hung(); c.held = 1u << kDrain; hear(c, 2); t.check("in DRAIN, too", rms(hear(c, .5)) < 1e-4);
        Player &d = hung(); d.state.track[0].v[kTrick] = kNoTrick; d.play(false); hear(d, 2); t.check("and when it is turned off", rms(hear(d, .5)) < 1e-4);
        Player &e = alone(0, 2, 40, kHang, 3); e.strike(0, 1); hear(e, 3); t.check("by hand it hangs for four seconds", rms(hear(e, .4)) > 1e-3); hear(e, 3.2); t.check("and no more", rms(hear(e, .5)) < 1e-4);
        Player &f = alone(0, 2, 40, kSpill, 7); f.strike(0, 1); hear(f, .5); const uint32_t was = f.link.doing(0).strikes; f.strike(0, 1); hear(f, .1);
        t.check("a hand doesn't wait for a run to end", f.link.doing(0).strikes == was + 1);
    }
    {   // CHANCE at 0 is as good as OFF, apart from the dice it rolls.
        Player &a = alone(0, 2, 60, kNoTrick, 5), &b = alone(0, 2, 60, kSpill, 5);
        b.state.track[0].v[kOften] = 0;
        a.strike(0, 1); b.strike(0, 1);
        const Buffer x = hear(a, 1), y = hear(b, 1);
        t.check("CHANCE at 0: not a sample different", !std::memcmp(x.data(), y.data(), x.size() * 4));
        Player &c = alone(0, 2, 60, kSpill, 5, 0); c.strike(0, 1);
        const Buffer z = hear(c, 1);
        t.check("DEPTH at 0: all at once", loud(z, .7, 1) < .4 * loud(z, 0, .3));
    }
    {   // Dealing.
        State s; defaults(s);
        Rng g(12);
        int many[4] = {}, kinds[4] = {};
        for (int i = 0; i < 200; i++) { deal(s, g); int n = 0; for (const TrackState &x : s.track) if (x.v[kTrick]) { n++; kinds[x.v[kTrick]]++; } many[n < 3 ? n : 3]++; }
        std::printf("of 200 sets: %d with none, %d with one, %d with two; SPILL %d, BLOOM %d, HANG %d\n", many[0], many[1], many[2], kinds[1], kinds[2], kinds[3]);
        t.check("one or two, now and then none, never more", !many[3] && many[1] > 50 && many[2] > 50 && many[0] > 5 && many[0] < 45);
        t.check("all three of them", kinds[1] > 40 && kinds[2] > 20 && kinds[3] > 40);
        const TrackState was = s.track[3];
        deal_page(s, 3, kTrick, 4, g);
        bool rest = s.track[3].seed == was.seed;
        for (int p = 0; p < kTrick; p++) rest = rest && s.track[3].v[p] == was.v[p];
        t.check("its page deals one, and nothing else", rest && s.track[3].v[kTrick] != kNoTrick);
    }
    return t.finish();
}
