// COPY's page: the outline finds a sound where it is, more is black when more is kept and more is grey when less is, a
// careful copy has next to no hatching, and every new copy is printed.
#include <enaga/testing.hpp>

#include <cstring>

#include "../kept.hpp"
#include "../player.hpp"

using namespace enaga::testing;
using namespace machines;

int main() {
    Checks t;
    static Mdct studio;
    static Outline tone;
    static float sound[24000];
    for (int i = 0; i < 24000; i++) sound[i] = i < 12000 ? .5f * std::sin(6.2831853f * 440 * float(i) / 48000) : 0;
    t.check("codec", studio.init(1024));
    t.check("outline", tone.make(studio, sound, 24000));
    int best = 0;
    for (int b = 0; b < Outline::kBands; b++) if (tone.at(24, b) > tone.at(24, best)) best = b;
    std::printf("440 Hz found at %.0f Hz\n", 30 * std::pow(2.0, (best + .5) / 12));
    t.check("a tone is where it should be", best >= 45 && best <= 47);
    t.check("and only while it sounds", tone.at(24, 46) > 200 && tone.at(80, 46) == 0);

    static Player p;
    static Kept page;
    static uint8_t px[128 * 128];
    enaga::Canvas c(px);
    t.check("init", p.init());
    int black[2] = {}, grey[2] = {}, hatched = 0, printed = 0;
    auto show = [&](int frames) { for (int i = 0; i < frames; i++) { c.clear(13); page.draw(c, p.sound(0), p.outline(0), -1); } };
    auto make = [&] { p.refresh(); while (p.busy() || !p.ready(0)) p.refresh(); };
    const int kinds = 6;
    for (int n = 0; n < kinds; n++) {
        defaults(p.state);
        int16_t *v = p.state.track[0].v;
        v[kBody] = int16_t(n * 2); v[kFrame] = 1; v[kStick] = 0; v[kDamage] = 0;
        p.state.track[0].seed = uint32_t(77 + n);
        for (int less = 0; less < 2; less++) {
            v[kKeep] = int16_t(less ? 2 : 24);
            make();
            show(1);
            static uint8_t half[128 * 128];
            std::memcpy(half, px, sizeof half);
            show(14);
            printed += std::memcmp(half, px, sizeof half) != 0;
            for (int i = 19 * 128; i < 103 * 128; i++) { black[less] += px[i] == 0; grey[less] += px[i] == 6 || px[i] == 8; }
            // Hatching is every third pixel of a slope, black among paper.
            if (!less) for (int y = 21; y < 101; y++) for (int x = 2; x < 126; x++) { const uint8_t *q = px + y * 128 + x; hatched += !q[0] && !q[127] && !q[-127] && q[1] == 13 && q[-1] == 13 && q[128] == 13 && q[-128] == 13; }
        }
    }
    std::printf("KEEP 24: %d black, %d grey, %d hatched; KEEP 2: %d black, %d grey\n", black[0], grey[0], hatched, black[1], grey[1]);
    t.check("more kept, more black", black[0] > black[1] * 3 / 2);
    t.check("less kept, more grey", grey[1] > grey[0]);
    t.check("a careful copy is hardly hatched", hatched * 20 < black[0]);
    t.check("every new copy is printed", printed == kinds * 2);
    return t.finish();
}
