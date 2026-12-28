// MOD: the shapes keep time; DEPTH 0 changes nothing; PITCH goes an octave either way, and STEPS keep to the set's notes; what is
// in the sound is made four other ways, and every one is struck; what a hand does comes before them; dealing gives some to a few.
#include <enaga/testing.hpp>

#include <set>

#include "../player.hpp"

using namespace enaga::testing;
using namespace machines;

int main() {
    Checks t;
    static Player p;
    t.check("init", p.init());
    auto finish = [&] { for (int i = 0; i < 400; i++) p.refresh(); };
    auto run = [&](double s) { return render(int(s * 48000) / 64 * 64, [&](float *l, float *r, int c) { if (c == 64) p.audio(l, r); }); };
    auto set = [&](int track, int k, int shape, int speed, int param, int depth) {
        int16_t *v = p.state.track[track].v;
        v[mod_of(k, kShape)] = int16_t(shape); v[mod_of(k, kSpeed)] = int16_t(speed); v[mod_of(k, kDepth)] = int16_t(depth);
        for (int i = 0; i < kTargets; i++) if (kTargetParams[i] == param) v[mod_of(k, kTo)] = int16_t(i);
    };
    // Over so many ticks at 120, a look every block: least, most, how often it turned round, how many values.
    struct Look { float least = 9, most = -9; int jumps = 0; std::set<int> seen; };
    auto look = [&](double seconds, auto f) { Look x; float was = f(); render(int(seconds * 48000) / 64 * 64, [&](float *l, float *r, int c) { if (c != 64) return; p.audio(l, r); const float v = f(); x.least = std::min(x.least, v); x.most = std::max(x.most, v); x.jumps += std::fabs(v - was) > .2f; x.seen.insert(int(std::lround(v * 1000))); was = v; }); return x; };

    defaults(p.state);
    p.state.global[kTempo] = 120;
    p.state.global[kSpaceMix] = 0;
    finish();
    p.play(true); run(.01);
    set(0, 0, kWave, 3, kPitch, 100);
    Look x = look(8, [&] { return p.mods().at(0)[0]; });
    t.check("WAVE: smooth, all the way", x.least < -.99f && x.most > .99f && x.jumps == 0);
    x = look(8, [&] { return p.mods().sway(p.state, 0).tune; });
    t.check("PITCH: an octave either way", x.least < .51f && x.least > .49f && x.most > 1.98f && x.most < 2.02f);
    set(0, 0, kRamp, 3, kPitch, 100); run(.5);
    x = look(8, [&] { return p.mods().at(0)[0]; });
    t.check("RAMP at 1 BAR: four falls in eight seconds", x.jumps == 4 && x.least < -.98f && x.most > .98f);
    set(0, 0, kStepped, 5, kPitch, 100);
    x = look(16, [&] { return p.mods().sway(p.state, 0).tune; });
    bool noted = true;
    for (int v : x.seen) { bool is = false; for (int n = -9; n <= 9; n++) is = is || std::fabs(degree(p.state.scale, n) - float(v) / 1000) < .002f; noted = noted && is; }
    std::printf("STEPS on PITCH: %zu notes\n", x.seen.size());
    t.check("STEPS: only the set's notes, and many", noted && x.seen.size() > 6);
    set(0, 0, kWalk, 3, kPitch, 100); run(.01);
    x = look(30, [&] { return p.mods().at(0)[0]; });
    t.check("WALK: smooth, and far", x.jumps == 0 && x.most - x.least > 1);
    p.play(false);
    const float held = p.mods().at(0)[0]; run(.5);
    t.check("stopped, it goes on: for playing by hand", p.mods().at(0)[0] != held);
    p.play(true);

    // STARVE: with nothing let in it is hungry, with everything it isn't.
    set(0, 0, kStarved, 5, kMallet, -100);
    for (int i = 0; i < 8; i++) { int16_t *v = p.state.track[i].v; v[kHits] = 16; v[kChance] = 100; v[kRest] = 0; }
    p.state.global[kRate] = 0; run(4); x = look(4, [&] { return p.mods().at(0)[0]; });
    p.state.global[kRate] = 100; run(4); const Look fed = look(4, [&] { return p.mods().at(0)[0]; });
    std::printf("STARVE: up to %.2f at 2 kbps, %.2f wide open\n", double(x.most), double(fed.most));
    t.check("STARVE: more with less", x.most > fed.most + .3f && x.least >= 0 && x.most <= 1);
    p.state.global[kRate] = 52;

    // In the sound: four ways, all of them struck.
    set(0, 0, kStepped, 6, kBody, 100);
    p.state.track[0].v[kBody] = 4;
    t.check("BODY has ways", has_ways(p.state.track[0]) && !has_ways(p.state.track[1]));
    finish();
    std::set<int> bodies;
    for (int w = 0; w < kWays; w++) bodies.insert(way(p.state.track[0], w).v[kBody]);
    t.check("made, four different ones", p.ways(0) == kWays && bodies.size() == 4 && *bodies.begin() == 0 && *bodies.rbegin() == 8);
    std::set<const Copy *> struck;
    run(6);                                             // until what rang before is gone
    render(48000 * 12 / 64 * 64, [&](float *l, float *r, int c) { if (c != 64) return; p.audio(l, r); if (const Copy *k = p.link.playing(0)) struck.insert(k); });
    std::printf("%zu sounds struck\n", struck.size());
    t.check("each is struck", struck.size() == 4);
    set(0, 1, kWave, 2, kFall, 100);
    finish();
    t.check("two in the sound: still four", p.ways(0) == kWays);
    set(0, 0, kWave, 2, kDamage, 0);
    set(0, 1, kWave, 2, kDamage, 0);
    finish();
    t.check("DEPTH 0: none", !has_ways(p.state.track[0]) && p.ways(0) == 0);
    p.state.track[0].v[kPitch] = 40; p.state.track[0].v[kDamage] = 10;
    set(0, 0, kRamp, 2, kDamage, 5);
    finish();
    t.check("too little to matter: nothing is made twice", p.ways(0) == kWays && same_sound(way(p.state.track[0], 0), p.state.track[0]) && same_sound(way(p.state.track[0], 3), p.state.track[0]));

    // Everything TO can reach, at both ends, stays a sound that can be made.
    bool fine = true;
    float loudest = 0;
    Rng g(3);
    for (int i = 0; i < kTargets; i++) {
        for (int n = 0; n < 8; n++) { set(n, 0, n % kShapes, 4 + n % 4, kTargetParams[i], n & 1 ? 100 : -100); set(n, 1, (n + 2) % kShapes, 7, kTargetParams[(i + 7) % kTargets], 100); }
        finish();
        const Buffer b = run(2);
        for (float v : b) { fine = fine && std::isfinite(v); loudest = std::max(loudest, std::fabs(v)); }
    }
    std::printf("loudest %.2f\n", double(loudest));
    t.check("whatever it moves, it can be heard", fine && loudest < 40);

    // Dealing.
    int tracks = 0, two = 0, sets = 0, in = 0; std::set<int> what;
    bool few = true;
    for (int s = 0; s < 100; s++) {
        deal(p.state, g);
        int n = 0;
        for (const TrackState &k : p.state.track) { n += target(k, 0) >= 0; two += target(k, 1) >= 0; in += has_ways(k); if (target(k, 0) >= 0) what.insert(target(k, 0)); }
        few = few && n >= 2 && n <= 3;
        tracks += n; sets++;
    }
    std::printf("%d tracks of %d sets, %d with two, %d with ways to make; %zu different settings\n", tracks, sets, two, in, what.size());
    t.check("two or three tracks of every set", few && two > 40 && what.size() > 8);
    deal_page(p.state, 3, kShape, 8, g);
    t.check("dealing the page gives one", target(p.state.track[3], 0) >= 0);
    return t.finish();
}
