// PROJECT's page: hollow without a file, solid with one, worn once the set has changed; the ink runs in at the first save; the
// light keeps time, and SWING delays every other strip and widens the one before; every length of name fills the page.
#include <enaga/testing.hpp>

#include "../plate.hpp"

using namespace enaga::testing;
using namespace machines;

int main() {
    Checks t;
    static uint8_t px[128 * 128];
    enaga::Canvas c(px);
    static Plate page;
    auto draw = [&](int n, const char *name, bool changed, int swing, int tick) { while (n--) { c.clear(0); page.draw(c, name, changed, swing, tick); } };
    auto count = [&](int least) { int n = 0; for (uint8_t p : px) n += p >= least; return n; };
    auto lit = [&](int &first, int &last) { first = 999; last = -1; for (int i = 0; i < 128 * 128; i++) if (px[i] == 15) { const int x = i % 128; if (x < first) first = x; if (x > last) last = x; } };

    draw(40, "", true, 0, -1);
    const int hollow = count(1);
    draw(1, "BABAB", false, 0, -1);
    const int first = count(11);
    draw(40, "BABAB", false, 0, -1);
    const int solid = count(11);
    draw(40, "BABAB", true, 0, -1);
    const int worn = count(11);
    draw(40, "BABAB", false, 0, -1);
    std::printf("hollow %d, first frame of a file %d, solid %d, changed %d, saved again %d\n", hollow, first, solid, worn, count(11));
    t.check("hollow without a file", hollow > 500 && hollow < 3000);
    t.check("the ink runs in at the first save", first > 0 && first < solid / 8);
    t.check("solid with one", solid > 5000);
    t.check("worn when changed", worn < solid * 9 / 10 && worn > solid * 6 / 10);
    t.check("solid again when saved", count(11) == solid);

    int a, b;
    lit(a, b);
    t.check("stopped: no light", b < 0);
    bool time = true;
    for (int i = 0; i < 16; i++) { draw(1, "BBBBBBBB", false, 0, 1536 + i * 24 + 3); lit(a, b); time = time && a >= i * 8 && b < i * 8 + 8 && b >= 0; }
    t.check("a strip a sixteenth", time);
    draw(1, "BBBBBBBB", false, 100, 24 + 7);
    lit(a, b);
    const bool waits = a >= 0 && b < 12;
    draw(1, "BBBBBBBB", false, 100, 24 + 8);
    lit(a, b);
    t.check("SWING: the second is late, and narrower", waits && a >= 12 && b < 16);

    bool full = true, inside = true;
    for (const char *name : {"B", "OK", "DUB", "NABU", "NABUR", "KOMEDU", "WARBLER", "MIDNIGHT", "A-1 #2!", "        "}) {
        for (int swing = 0; swing <= 100; swing += 7) {
            draw(1, name, false, swing, -1);
            for (int i = 0; i < 128 * 128; i++) inside = inside && (!px[i] || (i >= Plate::kTop * 128 && i < (Plate::kTop + Plate::kHigh) * 128));
            full = full && (name[0] == ' ' || name[1] == '-' || count(11) > 4000);
        }
    }
    t.check("every length fills the page", full);
    t.check("it keeps to its part of the screen", inside);
    return t.finish();
}
