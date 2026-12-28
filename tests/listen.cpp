// Something to listen to: writes listen.f32 (48 kHz stereo floats) and says what is where. Seven sets as they are dealt,
// one of each form, in SPACE as it comes; then one strike with each growing damage and each kind of works. MORE=1 adds a set with RATE
// falling and rising, and a hit with eight siblings. SEED=n for others. tools/listen.py makes it an mp3.
#include <enaga/testing.hpp>
#include <cstdlib>

#include "../player.hpp"

using namespace enaga::testing;
using namespace machines;

int main() {
    Checks t;
    static Player p;
    p.init();
    Rng g(std::getenv("SEED") ? uint32_t(std::atoi(std::getenv("SEED"))) : 1u);
    std::FILE *f = std::fopen(output("listen.f32").c_str(), "wb");
    double at = 0;
    auto put = [&](Buffer b, const std::string &what, double target, double fade = .15) {
        // As loud as the others where it sounds, and never over.
        double sum = 0, top = 0; int n = 0;
        const size_t block = 1920;
        for (int pass = 0; pass < 2; pass++)
            for (size_t i = 0; i + block <= b.size(); i += block) { double e = 0; for (size_t j = 0; j < block; j++) e += b[i + j] * b[i + j]; if (!pass) top = e > top ? e : top; else if (e > top * .01) { sum += e; n++; } }
        double gain = std::pow(10, target / 20) / std::sqrt(sum / (n * double(block)) + 1e-12), high = peak(b) * gain;
        if (high > .89) gain *= .89 / high;
        const size_t out = size_t(fade * 48000) * 2;
        for (size_t i = 0; i < b.size(); i++) b[i] = float(b[i] * gain * (b.size() - i < out ? double(b.size() - i) / double(out) : 1));
        b.resize(b.size() + 48000, 0);
        std::printf("%d:%04.1f %s\n", int(at) / 60, at - int(at) / 60 * 60, what.c_str());
        std::fwrite(b.data(), 4, b.size(), f);
        at += double(b.size()) / 96000;
        t.check("finite", std::isfinite(rms(b)));
    };
    auto run = [&](double s) { return enaga::testing::render(frames(s), [&](float *l, float *r, int c) { if (c == 64) p.audio(l, r); }); };
    auto quiet = [&] { p.play(false); for (int i = 0; i < 8; i++) p.link.stop(i); run(.35); };
    static State thin;
    defaults(p.state);
    for (int n = 0; n < kForms; n++) {
        deal(p.state, g);
        p.refresh();
        p.play(true);
        put(run(9.3), std::string("dealt: ") + kFormNames[p.state.form], -20);
        quiet();
        if (p.state.form == kDuet) thin = p.state;
    }
    // One set in four spaces.
    p.state = thin;
    p.refresh();
    struct { const char *name; int size, ratio, decay, mix; } spaces[] = {{"dry", 0, 0, 0, 0}, {"an echo", 90, 0, 58, 70}, {"a pipe", 0, 40, 48, 75}, {"a hall", 64, 55, 65, 75}, {"HOLD", 72, 45, 100, 70}};
    for (auto &x : spaces) {
        p.state.global[kSize] = int16_t(x.size); p.state.global[kRatio] = int16_t(x.ratio); p.state.global[kDecay] = int16_t(x.decay); p.state.global[kSpaceMix] = int16_t(x.mix);
        p.play(true);
        Buffer b = run(4.5);
        p.play(false);
        for (int i = 0; i < 8; i++) p.link.stop(i);
        const Buffer tail = run(x.mix ? 3 : .5);
        b.insert(b.end(), tail.begin(), tail.end());
        put(b, std::string("SPACE: ") + x.name, -20, .6);
        p.state.global[kSpaceMix] = 0;
        quiet();
    }
    // The same strike with each damage that grows, then with each kind of works.
    defaults(p.state); p.state.global[kSpaceMix] = 0;
    TrackState &one = p.state.track[0], &two = p.state.track[1];
    auto put_all = [](TrackState &t, std::initializer_list<int> set) { for (auto i = set.begin(); i != set.end(); i += 2) t.v[i[0]] = int16_t(i[1]); };
    p.state.global[kRate] = 66;
    put_all(one, {kPitch, 22, kLength, 66, kFall, 30, kKeep, 9, kStick, 10, kVary, 0, kBreath, 8});
    one.seed = 7;
    for (int d : {0, 7, 8, 9}) {
        one.v[kDamage] = int16_t(d);
        p.refresh(); p.strike(0, 1);
        put(run(3), d ? std::string("damage: ") + kTrackParams[kDamage].labels[d] : "one strike, no damage", -21, .3);
        quiet();
    }
    put_all(two, {kBody, kGlass, kPitch, 52, kLength, 74, kFall, 100, kVary, 0, kLevel, 50});
    one.v[kBody] = kGong;
    one.v[kPitch] = 16;
    for (int d : {0, 10}) {
        one.v[kDamage] = int16_t(d);
        p.refresh(); p.strike(0, 1); p.strike(1, 1);
        put(run(3.4), d ? "the same two, the gong BORROWs" : "a gong and a glass", -21, .3);
        quiet();
    }
    put_all(one, {kBody, kStretched, kPitch, 34, kDamage, 0, kLength, 62, kFall, 12});
    for (int w = 0; w < kWorks; w++) {
        static const int stick[] = {24, 3, 4, 6, 26, 10}, keep[] = {6, 9, 14, 8, 6, 9};
        one.works = uint8_t(w); one.v[kStick] = int16_t(stick[w]); one.v[kKeep] = int16_t(keep[w]);
        p.refresh(); p.strike(0, 1);
        put(run(2.6), w ? std::string("works: ") + kWorksNames[w] : "one strike, plain works", -21, .3);
        quiet();
    }
    if (std::getenv("MORE")) {
        p.state = thin;
        p.refresh();
        p.play(true);
        Buffer all;
        for (int i = 0; i < 18; i++) { p.state.global[kRate] = int16_t(i < 9 ? 84 - i * 9 : 12 + (i - 9) * 8); const Buffer b = run(.9); all.insert(all.end(), b.begin(), b.end()); }
        put(all, "one set, RATE falling from 27 kbps to 3 and back", -20);
        quiet();
        defaults(p.state);
        for (int k = 0; k < 6; k++) { deal_track(p.state, 0, g); if (p.state.track[0].v[kLength] > 40 && p.state.track[0].v[kLength] < 70) break; }
        p.state.track[0].v[kVary] = 0;
        p.state.global[kNear] = 45;
        const TrackState first = p.state.track[0];
        for (int k = 0; k < 9; k++) {
            p.state.track[0] = first;
            const std::string way = k ? deal_near(p.state, 0, g) : "";
            p.refresh();
            p.strike(0, 1);
            put(run(1.5), k ? "sibling: " + way : "a machine by itself", -21, .3);
            quiet();
        }
    }
    std::fclose(f);
    return t.finish();
}
