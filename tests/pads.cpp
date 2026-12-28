// PERFORM's pads that are more than a number in the link: DRAIN and STALL let go on the beat, and FLOOD and STARVE go where
// they are aimed.
#include <enaga/testing.hpp>

#include <cstring>
#include <memory>
#include <vector>

#include "../player.hpp"

using namespace enaga::testing;
using namespace machines;

namespace {
struct Take { Buffer out; int struck[8] = {}, after[8] = {}; long got[8] = {}; };
// A second and a half, two held, and one and a half after.
Take take(uint32_t seed, int effect, uint32_t aim, int pressure, int climb = 0) {
    static std::vector<std::unique_ptr<Player>> &all = *new std::vector<std::unique_ptr<Player>>;       // a player is for life: it frees nothing
    all.push_back(std::make_unique<Player>());
    Player &p = *all.back();
    p.init();
    static State set;                                   // dealt once: the dealer goes through the forms by turns
    static uint32_t whose = 0;
    if (whose != seed) { Rng dice(whose = seed); defaults(set); deal(set, dice); }
    p.state = set;
    static uint32_t ms = 0;
    for (int i = 0; i < 300; i++) { set_ms(ms += 33); p.settled(true); p.refresh(); }
    p.play_same();
    Take t;
    const int from = 1125, to = from + 1500, blocks = to + 1125;
    int was[8] = {};
    for (int b = 0; b < blocks; b++) {
        if (b == from) { p.held = effect < 0 ? 0 : 1u << effect; p.aimed = aim; for (int i = 0; i < 8; i++) was[i] = p.struck[i].count; }
        if (b == to) { p.held = p.aimed = 0; for (int i = 0; i < 8; i++) { t.struck[i] = p.struck[i].count - was[i]; was[i] = p.struck[i].count; } }
        if (effect >= 0) p.pressure[effect] = uint8_t(b >= from && b < to ? climb ? (b - from) * 127 / 1500 : pressure : 0);
        float l[64] = {}, r[64] = {};
        p.audio(l, r);
        for (int i = 0; i < 64; i++) { t.out.push_back(l[i]); t.out.push_back(r[i]); }
        if (b >= from + 100 && b < to && b % 8 == 0) for (int i = 0; i < 8; i++) if (p.link.asking(i) || p.link.got(i)) t.got[i] += p.link.got(i);
    }
    for (int i = 0; i < 8; i++) t.after[i] = p.struck[i].count - was[i];
    return t;
}
constexpr size_t kFrom = 1125 * 128, kUntil = 2625 * 128;
}  // namespace

int main() {
    Checks t;
    for (uint32_t seed : {4u, 6u, 9u}) {
        const Take plain = take(seed, -1, 0, 0);
        std::printf("set %u\n", seed);
        const Take drain = take(seed, kDrain, 0, 100);
        int during = 0, usual = 0, after = 0, back = 0;
        for (int i = 0; i < 8; i++) { during += drain.struck[i]; usual += plain.struck[i]; after += plain.after[i]; back += drain.after[i]; }
        std::printf("strikes meanwhile: %d, held %d; afterwards %d, %d\n", usual, during, after, back);
        t.check("DRAIN: nobody strikes while it is held", during == 0 && usual > 1);
        t.check("and they are back where they would have been", back > 0 && std::abs(back - after) <= 2 + after / 5);       // CHANCE rolls other dice
        const Take one = take(seed, kDrain, 1u << 2, 100);
        t.check("aimed, only its own stops", one.struck[2] == 0);

        const Take stall = take(seed, kRepeat, 0, 0);
        t.check("STALL: nothing before it", !std::memcmp(stall.out.data(), plain.out.data(), kFrom * 4));
        const size_t faded = kUntil + 2 * 256 + 128;
        t.check("and nothing left of it 5 ms after: the set went on underneath", !std::memcmp(stall.out.data() + faded, plain.out.data() + faded, (plain.out.size() - faded) * 4));
        const int eighth = int(48000 * 30.0f / 104) * 2;
        double off = 0, on = 0;
        for (size_t i = kFrom + size_t(eighth); i + size_t(eighth) < kUntil; i++) { off += std::pow(stall.out[i] - stall.out[i + size_t(eighth)], 2); on += std::pow(stall.out[i], 2); }
        t.check("it goes round in eighth notes", on > 0 && off < on * 1e-6);
        const Take hard = take(seed, kRepeat, 0, 127, 1);
        t.check("shorter and shorter without a leap", std::isfinite(rms(hard.out)) && peak(hard.out) <= peak(plain.out) * 1.5);

        // Whoever takes most of the link.
        int most = 0;
        for (int i = 1; i < 8; i++) if (plain.got[i] > plain.got[most]) most = i;
        const Take fed = take(seed, kFlood, 1u << most, 127), starved = take(seed, kStarve, 1u << most, 127);
        long others = 0, others_fed = 0, others_starved = 0;
        for (int i = 0; i < 8; i++) if (i != most) { others += plain.got[i]; others_fed += fed.got[i]; others_starved += starved.got[i]; }
        std::printf("track %d: %ld numbers, FLOOD %ld, STARVE %ld; the others %ld, %ld, %ld\n", most + 1, plain.got[most], fed.got[most], starved.got[most], others, others_fed, others_starved);
        t.check("FLOOD aimed: more for it, next to nothing for the others", fed.got[most] * 3 > 4 * plain.got[most] && others_fed * 5 < others);
        const Take lightly = take(seed, kFlood, 1u << most, 0), softly = take(seed, kStarve, 1u << most, 0);
        long others_lightly = 0;
        for (int i = 0; i < 8; i++) if (i != most) others_lightly += lightly.got[i];
        std::printf("only just held: FLOOD %ld, the others %ld; STARVE %ld\n", lightly.got[most], others_lightly, softly.got[most]);
        t.check("both do most of it without any pressure", lightly.got[most] * 3 > 4 * plain.got[most] && others_lightly * 2 < others && softly.got[most] * 2 < plain.got[most]);
        t.check("STARVE aimed: nothing for it, the others don't lose", starved.got[most] == 0 && others_starved >= others);
    }
    return t.finish();
}
