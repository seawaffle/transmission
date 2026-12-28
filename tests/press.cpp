// NEED's page: the band is as wide as what the track gets. Nothing when it rests, less when NEED is down or there is less
// for everybody, and the most when there is room for all.
#include <enaga/testing.hpp>

#include "../player.hpp"
#include "../press.hpp"

using namespace enaga::testing;
using namespace machines;

int main() {
    Checks t;
    static Player p;
    static Press press;
    static uint8_t px[128 * 128];
    enaga::Canvas c(px);
    t.check("init", p.init());
    defaults(p.state);
    Rng g(7);
    deal(p.state, g);
    p.state.global[kSpaceMix] = 0;
    for (int i = 0; i < 8; i++) { int16_t *v = p.state.track[i].v; v[kSteps] = 8; v[kHits] = 8; v[kShift] = 0; v[kChance] = 100; v[kRest] = 0; v[kNeed] = 50; v[kHold] = 0; v[kMiss] = 0; v[kLevel] = 70; }
    while (!p.ready(0) || p.busy()) p.refresh();
    auto ink = [&](int need, int rate, double seconds = 5) {        // how much of the page is the track's own
        p.state.track[0].v[kNeed] = int16_t(need);
        p.state.global[kRate] = int16_t(rate);
        for (int k = 0; k < int(seconds * 30); k++) { render(1600, [&](float *l, float *r, int n) { if (n == 64) p.audio(l, r); }); press.follow(p.link, rate_of(rate)); }
        c.clear(13);
        press.draw(c, 0);
        int n = 0;
        for (int i = 19 * 128; i < 103 * 128; i++) n += px[i] < 5;
        return n;
    };
    const int resting = ink(50, 52, 1);
    p.play(true);
    const int down = ink(0, 52), up = ink(100, 52), starved = ink(100, 0), open = ink(100, 100);
    std::printf("resting %d, NEED down %d, up %d, at 2 kbps %d, wide open %d\n", resting, down, up, starved, open);
    t.check("a hairline at rest", resting >= 128 && resting <= 256);
    t.check("NEED widens it", up > down * 5 / 4);
    t.check("less rate, less of it", starved < up);
    t.check("room for all: the widest", open > up);
    bool outside = false;
    for (int i = 0; i < 128 * 128; i++) if (i < 19 * 128 || i >= 103 * 128) outside = outside || px[i] != 13;
    t.check("it keeps to its part of the screen", !outside);
    return t.finish();
}
