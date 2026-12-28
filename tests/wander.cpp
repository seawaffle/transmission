// DRIFT: tracks walk between the scenes. What each becomes on arriving, when a blank scene is dealt and when it is dealt
// again, that they change over only when their loops come round, and that what the hands hold stays.
#include <enaga/testing.hpp>

#include <cstring>
#include <map>

#include "../wander.hpp"

using namespace enaga::testing;
using namespace machines;

namespace {
bool same(const TrackState &a, const TrackState &b) { return !std::memcmp(a.v, b.v, sizeof a.v) && a.seed == b.seed && a.tune == b.tune && a.works == b.works; }
}

int main() {
    Checks t;
    static Player p;
    static Wander w;
    static State scenes[16];
    Rng g(11);
    t.check("init", p.init());
    defaults(p.state);
    deal(p.state, g);
    uint32_t stored = 0, now = 0;
    for (int i : {0, 5, 10}) { defaults(scenes[i]); deal(scenes[i], g); stored |= 1u << i; }
    auto finish = [&] { p.refresh(); while (p.busy()) p.refresh(); };
    // A frame: 1600 samples of sound, then what the app does between them.
    float loudest = 0;
    int late = 0, long_way = 0;
    TrackState was[8];
    auto frame = [&] {
        for (int i = 0; i < 25; i++) {
            float l[64] = {}, r[64] = {};
            const uint32_t before[8] = {p.crossed(0), p.crossed(1), p.crossed(2), p.crossed(3), p.crossed(4), p.crossed(5), p.crossed(6), p.crossed(7)};
            int round[8];
            const int from = p.tick();
            for (int k = 0; k < 8; k++) round[k] = ticks_of(p.state.track[k].v[kDiv]) * p.state.track[k].v[kSteps];
            p.audio(l, r);
            for (int k = 0; k < 8; k++) if (p.crossed(k) != before[k]) {
                bool loop = false, bars = false;        // of the ticks just played
                for (int i = from; i < p.tick(); i++) { loop = loop || i % round[k] == 0; bars = bars || i % 1536 == 0; }
                late += !loop && !bars && p.state.form != kFault;       // FAULT jumps about, and so do its loops
                long_way += !loop && bars;
            }
            for (float x : l) loudest = std::fabs(x) > loudest ? std::fabs(x) : loudest;
        }
        now += 33;
        const uint32_t arrived = w.update(p, scenes, stored, g, now);
        p.refresh();
        return arrived;
    };
    while (!p.ready(7)) finish();
    w.settle(5, p, stored, g);

    // Off, nobody goes anywhere.
    p.state.global[kDrift] = 0; p.state.global[kStray] = 0;
    p.play(true);
    for (int i = 0; i < 300; i++) frame();
    t.check("off: they stay", w.together() == 5 && !w.deals());

    // On. Every arrival is that place's own track; a blank place is dealt when the first sets out for it and not again
    // while anyone is there or on the way, and it is dealt anew the next time.
    p.state.global[kDrift] = 100;
    int arrivals = 0, wrong = 0, blank = 0, again = 0, early = 0, visits = 0;
    std::map<int, uint32_t> seed;                       // what each blank place was dealt last, by its first track
    uint32_t known = 0;
    auto watch = [&](int frames) {
        for (int i = 0; i < frames; i++) {
            const uint32_t before = w.deals();
            int bound[16] = {};
            for (int k = 0; k < 8; k++) { bound[w.at(k)]++; if (w.going(k) >= 0) bound[w.going(k)]++; }
            const uint32_t arrived = frame();
            if (w.deals() != before) {
                for (int k = 0; k < 16; k++) {
                    if (!w.dealt(k)) continue;
                    const uint32_t s = uint32_t(w.set(k).track[0].seed) << 16 | w.set(k).track[1].seed;
                    if (known >> k & 1u && seed[k] == s) continue;             // the last can leave and another set out in one frame
                    visits++;
                    if (bound[k]) { int still = 0; for (int j = 0; j < 8; j++) still += w.at(j) == k; early += still != 0; }     // someone was already there
                    if (seed.count(k)) again += seed[k] != s; else blank++;
                    seed[k] = s;
                }
            }
            known = 0;
            for (int k = 0; k < 16; k++) if (w.dealt(k)) known |= 1u << k;
            for (int k = 0; k < 8; k++) if (arrived >> k & 1u) {
                arrivals++;
                const int place = w.at(k);
                wrong += !same(p.state.track[k], (stored >> place & 1u ? scenes[place] : w.set(place)).track[k]);
            }
            for (int k = 0; k < 16; k++) {              // no set is kept for a place with nobody in it
                int n = 0;
                for (int j = 0; j < 8; j++) n += w.at(j) == k || w.going(j) == k;
                early += w.dealt(k) && !n;
            }
        }
    };
    watch(30 * 60 * 6);
    std::printf("six minutes together: %d arrivals, %d sets dealt, %d blank places seen, %d of them dealt anew on coming back; visits %d, early %d\n", arrivals, int(w.deals()), blank, again, visits, early);
    t.check("they move", arrivals > 100);
    t.check("each becomes the place's own track", wrong == 0);
    t.check("a blank place is dealt once a visit", visits == int(w.deals()) && early == 0);
    t.check("and anew when it is entered again", again > 0 && again == visits - blank);
    t.check("only when their loops come round", late == 0);
    p.state.global[kStray] = 100;
    const int together = visits;
    watch(30 * 60 * 3);
    std::printf("three minutes alone: %d more sets dealt; crossings in mid-loop %d, at a fourth bar line %d; loudest %.2f\n", visits - together, late, long_way, double(loudest));
    t.check("the same, each its own way", wrong == 0 && early == 0 && late == 0);

    // The form and the tuning are those of the place most are in.
    int count[16] = {}, best = 0;
    for (int k = 0; k < 8; k++) count[w.at(k)]++;
    for (int k = 0; k < 16; k++) best = count[k] > count[best] ? k : best;
    const State &most = stored >> w.most() & 1u ? scenes[w.most()] : w.set(w.most());
    t.check("the form goes with most of them", count[w.most()] == count[best] && (count[w.most()] == 0 || p.state.form == most.form));

    // The hands: one worked on stays three minutes, and a muted one stays altogether.
    w.touch(2, p, now);
    p.state.track[4].mute = true;
    p.state.track[6].locked = true;
    frame();
    const int two = w.at(2), four = w.at(4), six = w.at(6);
    was[2] = p.state.track[2]; was[4] = p.state.track[4]; was[6] = p.state.track[6];
    const uint16_t tuned = p.state.scale;
    watch(30 * 60 * 2);
    t.check("one worked on stays", w.at(2) == two && same(was[2], p.state.track[2]));
    t.check("a muted one stays", w.at(4) == four && same(was[4], p.state.track[4]));
    t.check("a locked one stays, and so does the tuning", w.at(6) == six && same(was[6], p.state.track[6]) && p.state.scale == tuned && p.state.track[6].locked);
    p.state.track[4].mute = p.state.track[6].locked = false;
    watch(30 * 60 * 3);
    t.check("and both go on later", w.at(2) != two || !same(was[2], p.state.track[2]));

    // Dealing all eight: together, in a blank place, which is what they are now.
    deal(p.state, g);
    w.settle(-1, p, stored, g);
    known = 0;
    for (int k = 0; k < 16; k++) if (w.dealt(k)) known |= 1u << k;
    const int home = w.together();
    t.check("a deal brings them together in a blank place", home >= 0 && !(stored >> home & 1u) && w.dealt(home) && same(w.set(home).track[3], p.state.track[3]));
    // With all sixteen stored there is nothing left to deal.
    for (int i = 0; i < 16; i++) if (!(stored >> i & 1u)) { defaults(scenes[i]); deal(scenes[i], g); }
    stored = 0xffff;
    w.settle(3, p, stored, g);
    const uint32_t dealt = w.deals();
    watch(30 * 60);
    t.check("none is dealt when all are stored", w.deals() == dealt && wrong == 0);
    return t.finish();
}
