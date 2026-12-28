// SCENES' page: the number of the scene they are in is the biggest; the map stretches when one leaves; a strip is lit where
// its track is and nowhere else; stored is brighter than blank; one on its way flickers where it is going.
#include <enaga/testing.hpp>

#include "../crowd.hpp"

using namespace enaga::testing;
using namespace machines;

int main() {
    Checks t;
    static uint8_t px[128 * 128], was[128 * 128];
    enaga::Canvas c(px);
    static Crowd page;
    Crowd::One k[8];
    uint32_t stored = 0, now = 0;
    auto all = [&](int place) { for (Crowd::One &i : k) i = {place, -1, false, 0, 0}; };
    auto draw = [&](int n) { while (n--) { c.clear(0); page.draw(c, k, stored, now); } };
    auto lit = [&](int from, int to) { int n = 0; for (int y = 12; y < 103; y++) for (int x = from; x < to; x++) n += px[y * 128 + x] >= 9; return n; };
    auto shade = [&](int g) { int n = 0; for (uint8_t p : px) n += p == g; return n; };
    auto keep = [&] { for (int i = 0; i < 128 * 128; i++) was[i] = px[i]; };
    auto rows = [&](int &first, int &last) { first = 999; last = -1; for (int y = 0; y < 128; y++) for (int x = 0; x < 128; x++) if (px[y * 128 + x] != was[y * 128 + x]) { if (y < first) first = y; last = y; } };

    all(-1);
    draw(40);
    const int blank = shade(3);
    t.check("nobody anywhere: all faint, none lit", lit(0, 128) == 0 && blank > 3000);
    stored = 1u << 2 | 1u << 9;
    draw(1);
    t.check("a stored one stands out", shade(6) > 100 && shade(3) < blank);

    bool big = true, inside = true;
    for (int place = 0; place < 16; place++) {
        all(place);
        draw(60);
        const int mine = lit(0, 128);
        big = big && mine > 1500;
        for (int i = 0; i < 128 * 128; i++) inside = inside && (!px[i] || (i >= 12 * 128 && i < 103 * 128));
    }
    t.check("the scene they are all in fills the page", big);
    t.check("it keeps to its part of the screen", inside);

    all(5);
    draw(60);
    const int left = lit(0, 128);
    for (int i = 0; i < 4; i++) k[i].at = 6;
    draw(1);
    const int first = lit(0, 128);
    draw(60);
    const int half = lit(66, 128);
    std::printf("all in 6: %d lit; four just gone: %d; come to rest: %d of them on the right\n", left, first, half);
    t.check("when half have gone to the next, half the light has too", half > 500 && lit(0, 62) > 500);

    all(5);
    draw(60);
    keep();
    k[4].strikes = 1;
    k[4].loud = 1;
    draw(1);
    int a = 0, b = 0;
    rows(a, b);
    std::printf("a strike changes rows %d to %d\n", a, b);
    t.check("a strike moves its own strip alone", b >= a && b - a < 12);
    draw(60);
    rows(a, b);
    t.check("and it comes to rest where it was", b < 0);

    k[4].going = 6;
    now = 0;
    draw(1);
    const int off = lit(96, 128) + lit(66, 128);
    now = 130;
    draw(1);
    t.check("one on its way flickers where it is going", lit(96, 128) + lit(66, 128) > off);
    k[4] = {5, -1, true, 1, 1};
    draw(1);
    t.check("one that won't move is dimmer", shade(9) > 100);
    return t.finish();
}
