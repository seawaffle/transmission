// RATE by itself: a minute where it was left, then slowly about, within half and double and 2 to 20 kbps; a hand stops it there;
// a stopped set doesn't move it, nor a wide open link.
#include <enaga/testing.hpp>

#include "../params.hpp"
#include "../roam.hpp"

using namespace enaga::testing;
using namespace machines;

int main() {
    Checks t;
    uint32_t ms = 1000;
    float least = 999, most = 0, fastest = 0, still = 0;
    double far = 0;
    for (uint32_t seed = 1; seed < 40; seed++) {
        Roam r;
        r.start(seed);
        float was = 52;
        for (int i = 0; i < 30 * 900; i++, ms += 33) {
            const float v = r.at(52, true, ms), k = Link::kbps(rate_of(v));
            if (i < 30 * 59) still = std::max(still, std::fabs(v - 52));
            least = std::min(least, k); most = std::max(most, k);
            fastest = std::max(fastest, std::fabs(v - was)); was = v;
            if (i > 30 * 180) far += std::fabs(v - 52);
            if (seed == 1 && i % 900 == 0) std::printf("%.1f ", double(k));
        }
    }
    std::printf("\nkbps every half minute, above. From %.1f, over 39 quarter hours: %.1f to %.1f; %.0f steps off on average, at most %.2f a second\n", double(Link::kbps(rate_of(52))), double(least), double(most), far / (39.0 * 30 * 720), double(fastest * 30));
    t.check("a minute where it was left", still == 0);
    t.check("about half to about double", least > 3.9f && least < 6 && most > 13 && most < 20);
    t.check("slowly", fastest * 30 < 2 && far > 5);

    Roam r;
    r.start(5);
    for (int i = 0; i < 30 * 300; i++, ms += 33) r.at(52, true, ms);
    const float there = r.at(52, true, ms);
    r.touched();
    const int now = int(there + .5f);
    bool stays = there != 52;
    for (int i = 0; i < 30 * 59; i++, ms += 33) stays = stays && r.at(now, true, ms) == float(now);
    t.check("a hand stops it where it is", stays);
    Roam off, open, low;
    bool same = true, in = true;
    for (int i = 0; i < 30 * 600; i++, ms += 33) { same = same && off.at(52, false, ms) == 52 && open.at(90, true, ms) == 90; const float v = low.at(3, true, ms); in = in && v >= 0 && v <= 80; }
    t.check("not while stopped, nor wide open", same);
    t.check("never off its end", in);
    return t.finish();
}
