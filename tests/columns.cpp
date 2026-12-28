// MIXER's page: a column is as high as its level; the less the link carries, the more of the ink is gone; a strike lifts its
// own column and it lands again; muted is hollow, and as high as before.
#include <enaga/testing.hpp>

#include "../columns.hpp"
#include "../player.hpp"

using namespace enaga::testing;
using namespace machines;

int main() {
    Checks t;
    static Player p;
    static Columns page;
    static uint8_t px[128 * 128];
    enaga::Canvas c(px);
    t.check("init", p.init());
    defaults(p.state);
    Rng g(7);
    deal(p.state, g);
    p.state.global[kSpaceMix] = 0;
    for (int i = 0; i < 8; i++) { int16_t *v = p.state.track[i].v; v[kSteps] = 8; v[kHits] = 8; v[kShift] = 0; v[kChance] = 100; v[kRest] = 0; v[kNeed] = 50; v[kHold] = 0; v[kMiss] = 0; v[kLevel] = 70; }
    while (!p.ready(0) || p.busy()) p.refresh();
    Columns::One k[8];
    for (int i = 0; i < 8; i++) k[i] = {i * 14, false, 0, 0};        // 0 to 98
    auto draw = [&](int n) { while (n--) { c.clear(0); page.draw(c, k, 0, 0); } };
    auto top = [&](int i) { for (int y = 0; y < Columns::kFoot; y++) for (int x = 0; x < Columns::kWide; x++) if (px[y * 128 + 1 + i * Columns::kApart + x] > 6) return y; return Columns::kFoot; };
    auto ink = [&] { int n = 0; for (int i = 0; i < Columns::kFoot * 128; i++) n += px[i] > 6; return n; };
    draw(40);
    bool right = true;
    for (int i = 1; i < 8; i++) { const int want = Columns::kFoot - i * 14 * Columns::kHighest / 100; right = right && top(i) >= want - 1 && top(i) <= want + 3; }
    t.check("as high as its level", right && top(0) == Columns::kFoot);

    for (Columns::One &i : k) i.level = 70;
    p.play(true);
    auto at = [&](int rate) {
        p.state.global[kRate] = int16_t(rate);
        for (int n = 0; n < 240; n++) { render(1600, [&](float *l, float *r, int m) { if (m == 64) p.audio(l, r); }); page.follow(p.link, rate_of(rate)); }
        draw(40);
        return ink();
    };
    const int low = at(0), usual = at(52), open = at(100), whole = 8 * Columns::kWide * 52;
    std::printf("of %d: at 2 kbps %d, as it starts %d, wide open %d\n", whole, low, usual, open);
    t.check("less rate, less ink", low < usual * 9 / 10 && usual < open);
    t.check("wide open: nearly solid", open > whole * 85 / 100);

    const int stood = top(3), other = top(4);
    k[3].strikes++;
    k[3].loud = 1;
    draw(1);
    t.check("a strike lifts its own", top(3) <= stood - 4 && top(4) == other);
    draw(40);
    t.check("and it lands again", top(3) >= stood - 2 && top(3) <= stood + 2);
    k[3].mute = true;
    k[3].strikes++;
    draw(1);
    const int x = 1 + 3 * Columns::kApart;
    t.check("muted: hollow, as high, and still", px[80 * 128 + x] == 7 && !px[80 * 128 + x + 5] && top(3) >= stood - 2 && top(3) <= stood + 2);
    k[2].level = 100;
    k[2].strikes++;
    k[2].loud = 1;
    draw(12);
    bool above = false;
    for (int i = 0; i < Columns::kTop * 128; i++) above = above || px[i];
    t.check("it keeps to its part of the screen", !above);
    return t.finish();
}
