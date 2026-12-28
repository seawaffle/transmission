// The dice. Rolls sets of eight, plays each, and writes them all for tools/variety.py to compare. Every set must sound,
// fit its parameters' ranges, have its interlocking pair, and repeat exactly from the same seed.
#include <enaga/testing.hpp>

#include <cstring>
#include <cstdlib>
#include <vector>

#include "../player.hpp"

using namespace enaga::testing;
using namespace machines;

int main() {
    Checks t;
    static Player p;
    t.check("init", p.init());
    const int sets = std::getenv("SETS") ? std::atoi(std::getenv("SETS")) : 7;
    int rate = -1;
    const double seconds = 12;
    int forms[kForms] = {}, was = -1;
    Rng g(std::getenv("SEED") ? uint32_t(std::atoi(std::getenv("SEED"))) : 2026u);
    if (std::getenv("RATE")) rate = std::atoi(std::getenv("RATE"));
    FILE *f = std::fopen(output("sets.f32").c_str(), "wb");
    for (int n = 0; n < sets; n++) {
        defaults(p.state);
        p.state.global[kTempo] = 104;
        p.state.global[kSpaceMix] = 0;                  // the sets themselves are compared
        if (rate >= 0) p.state.global[kRate] = int16_t(rate);
        deal(p.state, g);
        bool inside = true, pair = false;
        for (int i = 0; i < 8; i++) {
            for (int k = 0; k < kParams; k++) inside = inside && p.state.track[i].v[k] >= kTrackParams[k].min && p.state.track[i].v[k] <= kTrackParams[k].max;
            for (int j = 0; j < i; j++) {
                const int16_t *a = p.state.track[i].v, *b = p.state.track[j].v;
                bool same = a[kSteps] == b[kSteps] && a[kDiv] == b[kDiv];
                for (int s = 0; same && s < a[kSteps]; s++) same = strikes(a[kSteps], a[kHits], a[kShift], s) != strikes(b[kSteps], b[kHits], b[kShift], s);
                pair = pair || same;
            }
        }
        t.check("within range", inside);
        if (p.state.form == kInterlock || p.state.form == kDuet) t.check("two of them interlock", pair);
        forms[p.state.form]++;
        t.check("a new form each time", p.state.form != was);
        was = p.state.form;
        p.refresh();                                    // on a computer the worker is done when this returns
        if (std::getenv("HITS")) {                      // each machine by itself instead, three seconds: for tools/variety.py's hits()
            for (int i = 0; i < 8; i++) {
                p.strike(i, 1);
                Buffer h = enaga::testing::render(frames(3), [&](float *l, float *r, int c) { if (c == 64) p.audio(l, r); });
                const double k = peak(h) + 1e-9;
                for (float &v : h) v *= float(.8 / k);
                std::fwrite(h.data(), 4, h.size(), f);
                for (int j = 0; j < 8; j++) p.link.stop(j);
                enaga::testing::render(frames(.3), [&](float *l, float *r, int c) { if (c == 64) p.audio(l, r); });
            }
            continue;
        }
        p.play(true);
        Buffer out = enaga::testing::render(frames(seconds), [&](float *l, float *r, int c) { if (c == 64) p.audio(l, r); });
        const double level = db(rms(out));
        double loud = peak(out);
        t.check("finite", std::isfinite(level));
        t.above("it sounds", level, -40);
        if (n < 100) {
            std::printf("set %2d %-10s %5.1f dB:", n, kFormNames[p.state.form], level);
            for (int i = 0; i < 8; i++) { char b[12]; const int16_t *v = p.state.track[i].v; enaga::ui::Line l(kTrackParams[kBody].labels[v[kBody]]); std::printf(" %s/%d%s", l.text(), int(pitch_hz(v[kPitch])), v[kLand] ? v[kLand] < 0 ? "in" : "out" : v[kFall] >= 100 ? "ring" : ""); (void)b; }
            std::printf("\n");
        }
        for (float &v : out) v *= float(.8 / loud);
        std::fwrite(out.data(), 4, out.size(), f);
        p.play(false);
        for (int i = 0; i < 8; i++) p.link.stop(i);
    }
    std::fclose(f);
    if (sets >= 7) for (int n : forms) t.check("every form came up", n > 0);
    // A sibling keeps the pattern and its tune, changes something that is heard, and never goes the same way twice running.
    const char *last = "";
    bool kept = true, changed = true, turned = true, fits = true;
    for (int n = 0; n < 400; n++) {
        const TrackState a = p.state.track[n % 8];
        p.state.global[kNear] = int16_t(n % 101);
        const char *way = deal_near(p.state, n % 8, g);
        const TrackState &b = p.state.track[n % 8];
        for (int k = kSteps; k <= kRest; k++) kept = kept && a.v[k] == b.v[k];
        kept = kept && a.tune == b.tune;
        bool any = a.seed != b.seed;
        for (int k = 0; k < kParams; k++) { any = any || a.v[k] != b.v[k]; fits = fits && b.v[k] >= kTrackParams[k].min && b.v[k] <= kTrackParams[k].max; }
        changed = changed && any;
        turned = turned && way != last;
        last = way;
    }
    t.check("a sibling keeps the pattern and tune", kept);
    t.check("and is always different", changed);
    t.check("a new way each time", turned);
    t.check("within range", fits);
    {
        TrackState a = p.state.track[0];
        deal_page(p.state, 0, kBody, 8, g);
        t.check("dealing MACHINE leaves the tune", p.state.track[0].tune == a.tune && p.state.track[0].seed != a.seed);
        a = p.state.track[0];
        deal_page(p.state, 0, kSteps, 8, g);
        t.check("dealing PATTERN leaves the machine", p.state.track[0].seed == a.seed && p.state.track[0].tune != a.tune);
        p.state.global[kLeave] = 2;
        const State before = p.state;
        deal(p.state, g);
        bool same = before.form == p.state.form && before.plot == p.state.plot;
        for (int i = 0; i < 8; i++) { same = same && before.track[i].tune == p.state.track[i].tune; for (int k = kSteps; k <= kRest; k++) same = same && before.track[i].v[k] == p.state.track[i].v[k]; }
        t.check("LEAVE PATTN leaves all of it", same);
        p.state.global[kLeave] = 0;
        p.refresh();
    }
    {   // Locked tracks: every deal of all eight leaves them, and their tuning; the rest is dealt.
        static State s;
        defaults(s);
        Rng g(31);
        deal(s, g);
        s.lock(2, true); s.lock(5, true);
        s.track[5].mute = true;
        s.track[2].v[kTrick] = kSpill; s.track[2].v[mod_of(0, kShape)] = 1;
        auto alike = [](const TrackState &a, const TrackState &b) { return !std::memcmp(a.v, b.v, sizeof a.v) && a.seed == b.seed && a.tune == b.tune && a.works == b.works && a.mute == b.mute && a.locked == b.locked && a.form == b.form && a.plot == b.plot; };
        const State was = s;
        bool kept = true, rest = true;
        int tricks = 0;
        for (int k = 0; k < 60; k++) {
            const State last = s;
            deal(s, g);
            kept = kept && alike(s.track[2], was.track[2]) && alike(s.track[5], was.track[5]) && s.scale == was.scale;
            int n = 0;
            for (int i = 0; i < 8; i++) { if (i != 2 && i != 5) rest = rest && !alike(s.track[i], last.track[i]) && !s.track[i].locked; n += s.track[i].v[kTrick] != kNoTrick; }
            tricks = n > tricks ? n : tricks;
        }
        t.check("locked tracks and their tuning stay through sixty deals", kept);
        t.check("the other six are dealt every time", rest);
        t.check("a locked trick counts as one of the two", tricks <= 2);
        deal_track(s, 2, g);
        t.check("dealing that track itself still does, and it stays locked", !alike(s.track[2], was.track[2]) && s.track[2].locked);
        for (TrackState &x : s.track) x.locked = true;
        const State all = s;
        deal(s, g);
        bool same = true;
        for (int i = 0; i < 8; i++) same = same && alike(all.track[i], s.track[i]);
        t.check("all eight locked: none is dealt", same);
    }
    {   // When a track plays depends on the form too. Locked, it goes by the one it was locked in.
        defaults(p.state);
        for (TrackState &x : p.state.track) { x.v[kSteps] = 8; x.v[kHits] = 8; x.v[kChance] = 100; x.v[kRest] = 0; }
        p.state.global[kSwing] = 0;
        p.refresh();
        auto rhythm = [&] {                             // in which blocks of sixteen bars track 2 strikes
            std::vector<uint32_t> at;
            p.play(true);
            float l[64], r[64];
            uint32_t last = p.struck[2].count;
            for (uint32_t b = 0; b < 48000 * 37 / 64; b++) { p.audio(l, r); if (p.struck[2].count != last) { last = p.struck[2].count; at.push_back(b); } }
            p.play(false);
            for (int b = 0; b < 750; b++) p.audio(l, r);
            return at;
        };
        for (int form : {int(kCascade), int(kFault), int(kIslands)}) {
            p.state.form = uint8_t(form); p.state.plot = 77;
            const auto was = rhythm();
            p.state.form = kSwarm; p.state.plot = 5;
            const auto free = rhythm();
            p.state.form = uint8_t(form); p.state.plot = 77;
            p.state.lock(2, true);
            p.state.form = form == kFault ? kIslands : kFault; p.state.plot = 5;
            const auto locked = rhythm();
            std::printf("form %d: %zu strikes, %zu in another, %zu locked\n", form, was.size(), free.size(), locked.size());
            t.check("locked, its rhythm is that of its own form", was.size() > 20 && locked == was && free != was);
            p.state.lock(2, false);
        }
    }
    // The performance pads: each held for a while, over a set that plays.
    p.play(true);
    for (int e = 0; e < kEffects; e++) {
        p.held = 1u << e; p.pressure[e] = 90;
        Buffer out = enaga::testing::render(frames(2), [&](float *l, float *r, int c) { if (c == 64) p.audio(l, r); });
        t.check("finite while held", std::isfinite(rms(out)));
        t.below("and no louder than it should be", peak(out), 12);
        std::printf("effect %d: %.1f dB\n", e, db(rms(out)));
        p.held = 0;
    }
    return t.finish();
}
