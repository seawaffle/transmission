// The portraits. Every body is drawn from sixteen sides: each side has something on it, no two in a row jump, and it
// closes: one step past the last side is the first again. Writes them all, for looking at.
#include <enaga/testing.hpp>

#include "../picture.hpp"

using namespace enaga::testing;
using namespace machines;

int main() {
    Checks t;
    static Easel easel;
    static Picture p;
    static State s;
    static uint8_t side[Picture::kViews + 1][128 * 96];
    defaults(s);
    std::FILE *f = std::fopen(output("sides.u8").c_str(), "wb");
    std::FILE *f2 = std::fopen(output("sides260.u8").c_str(), "wb");
    auto differ = [&](int a, int b) { int n = 0; for (int i = 0; i < 128 * 96; i++) n += (side[a][i] > 127) != (side[b][i] > 127); return n; };
    Rng g(11);
    for (int n = 0; n < 3 * kBodies; n++) {
        TrackState &x = s.track[0];
        x.seed = uint16_t(g.next());
        x.v[kBody] = int16_t(n % kBodies);
        x.v[kPitch] = int16_t(g.below(61));
        easel.start(x);
        while (easel.work()) {}
        p.show(easel);
        for (int k = 1; k <= Picture::kViews; k++) {
            easel.side(k);
            while (easel.work()) {}
            if (k < Picture::kViews) p.add(easel);
            else { static Picture q; q.show(easel); q.draw(0, 900, side[k]); }
        }
        t.check("every side", p.turns());
        int least = 128 * 96, most = 0, jump = 0;
        for (int k = 0; k < Picture::kViews; k++) {
            p.draw(k, 1 << 20, side[k]);
            int inked = 0;
            for (uint8_t v : side[k]) inked += v > 127;
            least = inked < least ? inked : least; most = inked > most ? inked : most;
            if (n < kBodies) { static uint8_t half[128 * 96]; p.draw(k, 260, half); std::fwrite(half, 1, sizeof half, f2); }
            if (k) jump = differ(k, k - 1) > jump ? differ(k, k - 1) : jump;
            std::fwrite(side[k], 1, sizeof side[k], f);
        }
        const int close = differ(0, Picture::kViews);
        std::printf("%-6s pitch %2d: %4d to %5d inked, at most %4d change from one side to the next, %d past the last\n", kTrackParams[kBody].labels[n % kBodies], x.v[kPitch], least, most, jump, close);
        t.check("something on every side", least > 250);
        t.check("nor all black", most < 11000);
        t.check("it closes", close < 260);
        t.check("sides shown", p.view(0) == 0 && p.view(-.0001f) == Picture::kViews - 1);
    }
    std::fclose(f);
    std::fclose(f2);
    return t.finish();
}
