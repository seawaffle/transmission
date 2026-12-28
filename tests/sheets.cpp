// SPACE's page: at ECHO the three sheets are one, off it there are three, MIX fades it, and what is old doesn't come back
// when the reverb was off or the page was away.
#include <enaga/testing.hpp>

#include "../sheets.hpp"
#include "../player.hpp"

using namespace enaga::testing;
using namespace machines;

int main() {
    Checks t;
    static Player p;
    static Sheets sheets;
    static uint8_t px[128 * 128];
    enaga::Canvas c(px);
    t.check("init", p.init());
    Rng g(5);
    defaults(p.state);
    deal(p.state, g);
    p.refresh();
    auto set = [&](int ratio, int mix) { p.state.global[kSize] = 72; p.state.global[kRatio] = int16_t(ratio); p.state.global[kDecay] = 58; p.state.global[kSpaceMix] = int16_t(mix); };
    auto run = [&](double seconds, bool look) {
        for (int k = 0; k < int(seconds * 30); k++) {
            render(1600, [&](float *l, float *r, int n) { if (n == 64) p.audio(l, r); });
            if (look) sheets.draw(c, p.link, .58f, float(p.state.global[kSpaceMix]) * .01f);
        }
    };
    auto inks = [&] { int n = 0; bool have[16] = {}; for (int i = 12 * 128; i < 103 * 128; i++) have[px[i] & 15] = true; for (int i = 5; i < 16; i++) n += have[i]; return n; };      // under 5 is drag
    // How much the lines bend: rows that change along the left part of the page, which holds the oldest sound.
    auto bent = [&] { int n = 0; for (int y = 12; y < 103; y++) for (int x = 1; x < 40; x++) n += (px[y * 128 + x] == 15) != (px[y * 128 + x - 1] == 15); return n; };
    set(0, 100); p.play(true); run(6, true);
    t.check("one ink at ECHO", inks() == 1);
    const int busy = bent();
    set(60, 100); run(4, true);
    t.check("three off it", inks() == 3);
    set(0, 100); run(6, true);
    set(0, 0); run(.5, true);
    bool dark = true; for (int i = 12 * 128; i < 103 * 128; i++) dark = dark && !px[i];
    t.check("nothing with MIX at 0", dark);
    set(0, 100); run(.3, true);
    const int back = bent();
    run(5, true); run(9, false); run(.1, true);
    const int away = bent();
    std::printf("bends at the old end: playing %d, just turned back on %d, page just reopened %d\n", busy, back, away);
    t.check("turned back on, the old lines are gone", back * 2 < busy);
    t.check("the page reopened, too", away * 2 < busy);
    return t.finish();
}
