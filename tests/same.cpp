// For work on speed that must not change the sound: a fingerprint of every sample and of what the screen is told, over 270 runs
// of many sets, rates and held effects. Run it before and after a change (host_test.py . same) and compare the "H" lines. By itself
// it only checks that there is sound.
#include <enaga/testing.hpp>
#include <cstring>
#include <cstdlib>
#include "../bench.hpp"
using namespace enaga::testing;
using namespace machines;
static uint64_t h;
static void mix(const void *p, size_t n) { const uint8_t *b = (const uint8_t *)p; for (size_t i = 0; i < n; i++) h = (h ^ b[i]) * 1099511628211ull; }
int main() {
    Checks t;
    static Player p; if (!p.init()) return 1;
    static const int rates[] = {0, 20, 45, 52, 70, 80, 84, 86, 88, 90, 92, 94, 96, 98, 100};
    static const int frames[] = {-1, 0, 4, 2, -1, -1};
    Rng dice(77);
    int run = 0; uint32_t ms = 1000; uint64_t all = 0, loud = 0;
    for (int set = 0; set < 18; set++) {
        if (set % 3 == 2) bench_set(kUsual + (set / 3) % (kCases - 1), p.state); else deal(p.state, dice);
        const int f = frames[set % 6];
        if (f >= 0) for (TrackState &t : p.state.track) t.v[kFrame] = int16_t(f);
        if (set % 2) for (TrackState &t : p.state.track) { t.v[kKeep] = 32; t.v[kHits] = t.v[kSteps]; }
        for (int m = 0; m < 8; m++) if (set % 4 == 1) p.state.track[m].v[kMiss] = int16_t(m % 5);
        for (int i = 0; i < 400; i++) { ms += 33; set_ms(ms); p.settled(true); p.refresh(); }
        for (int r : rates) {
            p.rate(float(r));
            for (uint8_t &x : p.pressure) x = uint8_t(dice.next() & 127);
            p.held = run % 3 == 0 ? 0 : 1u << (dice.next() % kEffects) | (run % 3 == 2 ? 1u << (dice.next() % kEffects) : 0);
            p.play_same(); h = 1469598103934665603ull;
            for (int k = 0; k < 750 * 3; k++) { float l[64] = {}, q[64] = {}; p.audio(l, q); mix(l, sizeof l); mix(q, sizeof q); loud += std::abs(l[7]) > .01f; }
            for (int b = 0; b < Link::kTrail; b++) mix(&p.link.column(b), sizeof(Link::Column));
            std::printf("H %d %d %016llx\n", set, r, (unsigned long long)h); all ^= h * (2 * run + 1); run++;
        }
    }
    std::printf("H ALL %d runs %016llx loud %llu\n", run, (unsigned long long)all, (unsigned long long)loud);
    t.check("it sounds", loud > 100000);
    return t.finish();
}
