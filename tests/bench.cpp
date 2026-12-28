// BENCH: the figures add up, every case is a set that can be played, a run goes through all of them and writes its file, and
// the set in hand comes back as it was, also when it is stopped halfway or there is no card.
#include <enaga/testing.hpp>

#include <cstring>

#include "../bench.hpp"

using namespace enaga::testing;
using namespace machines;

int main() {
    Checks t;
    static Meter m;
    m.reset();
    for (int i = 0; i < 989; i++) m.add(100);
    for (int i = 0; i < 6; i++) m.add(300);
    for (int i = 0; i < 5; i++) m.add(2000);
    Figures f;
    f.from(m);
    t.check("peak, mean, 99th percentile", f.peak == 2000 && f.mean == 111 && f.p99 == 300 && f.blocks == 1000);
    m.reset();
    m.add(250);
    f.from(m);
    t.check("of a single block", f.peak == 250 && f.mean == 250 && f.p99 == 250);

    bool within = true;
    for (int c = kUsual; c < kCases; c++) {
        State s;
        defaults(s);
        s.global[kMaster] = 33;
        bench_set(c, s);
        for (const TrackState &k : s.track) for (int p = 0; p < kParams; p++) within = within && k.v[p] >= kTrackParams[p].min && k.v[p] <= kTrackParams[p].max;
        for (int g = 0; g < kGlobals; g++) within = within && s.global[g] >= kGlobalParams[g].min && s.global[g] <= kGlobalParams[g].max;
        within = within && s.global[kMaster] == 33;
    }
    t.check("every case is within its settings, at the volume in hand", within);

    static Player p;
    static Bench b;
    t.check("init", p.init());
    Rng dice(4);
    deal(p.state, dice);
    p.state.track[2].mute = true;
    p.rate(47.25f);
    const State mine = p.state;
    auto same = [&] { return !std::memcmp(mine.global, p.state.global, sizeof mine.global) && mine.form == p.state.form && mine.plot == p.state.plot && mine.scale == p.state.scale &&
        [&] { for (int i = 0; i < 8; i++) { const TrackState &x = mine.track[i], &y = p.state.track[i]; if (std::memcmp(x.v, y.v, sizeof x.v) || x.seed != y.seed || x.tune != y.tune || x.works != y.works || x.mute != y.mute) return false; } return true; }(); };
    static const int pages[] = {3, 5, 8};
    static const char *const names[] = {"ONE", "TWO", "THREE"};
    uint32_t ms = 1000;
    int seen = 0, looks = 0;
    bool still = true;
    // A frame: the main context's part, then the audio's. until: a case to stop in, or -1.
    auto go = [&](int until) {
        for (int i = 0; i < 40000 && b.running(); i++, ms += 33) {
            set_ms(ms);
            b.update(p, ms);
            p.settled(!b.running());
            p.refresh();
            seen |= 1 << b.which();
            if (b.page() >= 0) { looks++; b.drew(uint32_t(372000 * (b.page() == 5 ? 9 : 2))); }
            if (b.which() == kMine && b.running()) still = still && b.rate() == 47.25f;
            if (b.which() == until && p.playing()) return;
            float l[64], r[64];
            for (int k = 0; k < 25; k++) { std::memset(l, 0, sizeof l); std::memset(r, 0, sizeof r); b.hear(); if (k < 2) p.audio(l, r); }     // the sound itself isn't what is tested
        }
    };
    static uint8_t pixels[128 * 128];
    enaga::Canvas canvas(pixels);
    auto drawn = [&] { canvas.clear(0); b.draw(canvas); int n = 0; for (int i = 0; i < 128 * 128; i++) n += canvas.data()[i] > 0; return n; };

    insert_card();
    for (int i = 0; i < 400; i++) p.refresh();
    b.start(p, pages, names, 3);
    t.check("it takes over", b.running() && b.shown() && drawn() > 200);
    go(-1);
    auto file = card_contents("/ENAGA/DATA/TEST/BENCH.TXT");
    std::string text = file ? std::string(file->begin(), file->end()) : "";
    std::printf("%s\n", text.c_str());
    t.check("it went through every case", seen == (1 << kCases) - 1 && !b.running());
    bool counted = true;
    for (int c = 0; c < kCases; c++) counted = counted && b.figures(c).done && b.figures(c).blocks >= (c == kMine ? Bench::kMineBlocks : Bench::kBlocks);
    t.check("every block of them", counted);
    t.check("three pages, twelve frames each", looks == 3 * Bench::kLook);
    t.check("MINE at the RATE it had wandered to", still && b.rate() == 47.25f);
    t.check("the file has them all", text.rfind("TRANSMISSION BENCH", 0) == 0 && text.find("\nMINE ") != std::string::npos && text.find("\nMAX ") != std::string::npos && text.find("SKIPPED") == std::string::npos && text.find("TWO         9.0    9.0") != std::string::npos);
    t.check("the set is back, stopped, nothing held", same() && !p.playing() && !p.held && !p.pressure[0]);
    t.check("it says it has ended, once", b.ended() && !b.ended() && b.shown() && drawn() > 800);
    b.close();

    b.start(p, pages, names, 3);
    go(kBusyCase);
    t.check("stopped in BUSY", b.running() && !same());
    b.stop(p);
    file = card_contents("/ENAGA/DATA/TEST/BENCH.TXT");
    text = file ? std::string(file->begin(), file->end()) : "";
    size_t skipped = 0;
    for (size_t at = 0; (at = text.find("SKIPPED", at)) != std::string::npos; at++) skipped++;
    t.check("the set is back", same() && !b.running() && !p.playing());
    t.check("what was done is in the file, the rest skipped", skipped == 4);
    for (int i = 0; i < 400; i++) p.refresh();
    t.check("and its sounds are made again", p.sounds_made() && p.ways_made());

    remove_card();
    b.start(p, pages, names, 3);
    go(kUsual);
    b.stop(p);
    t.check("without a card it is only on the screen", same() && b.figures(kMine).done && drawn() > 800);
    b.refuse("RECORDING NOW");
    t.check("a refusal can be read", b.shown() && !b.running() && drawn() > 100);
    return t.finish();
}
