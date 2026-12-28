#include "bench.hpp"

#include <enaga/app.hpp>
#include <enaga/files.hpp>
#include <enaga/string.h>

#include "clock.hpp"
#include "draw.hpp"

namespace machines {

using namespace enaga;
using ui::Line;

const char *const kCaseNames[kCases] = {"MINE", "DEFLT", "BUSY", "WIDE", "MODS", "MAX"};

void bench_set(int which, State &s) {
    const int16_t master = s.global[kMaster];
    defaults(s);
    s.global[kMaster] = master;
    s.global[kTempo] = 120;
    static const int16_t pitch[] = {12, 26, 36, 41, 48, 31, 53, 19}, hits[] = {4, 3, 5, 2, 7, 4, 6, 3};
    for (int t = 0; t < State::kTracks; t++) {          // DEFLT: eight different machines, struck now and then
        int16_t *v = s.track[t].v;
        v[kBody] = int16_t(t);
        v[kPitch] = pitch[t];
        v[kHits] = hits[t];
        v[kShift] = int16_t(t);
        v[kPan] = int16_t(-42 + 12 * t);
        s.track[t].works = uint8_t(t % kWorks);
    }
    if (which <= kUsual) return;
    s.global[kSpaceMix] = 100;                          // BUSY: a strike every step, everything a strike can have
    s.global[kSize] = 40;
    s.global[kDecay] = 90;
    for (TrackState &t : s.track) {
        t.v[kHits] = t.v[kSteps];
        t.v[kNotes] = 100;
        t.v[kMallet] = 40;
        t.v[kRingOut] = 60;
        t.v[kPlace] = 60;
        t.v[kPair] = 50;
        t.v[kBend] = 40;
        t.v[kVary] = 100;
        t.v[kKeep] = 32;
        t.v[kHold] = 60;
        t.v[kLevel] = 100;
    }
    if (which == kBusyCase) return;
    s.global[kRate] = 100;                              // WIDE: and room for all of it
    if (which == kOpenCase) return;
    for (int t = 0; t < State::kTracks; t++) {          // MODS: both on every track; two of them move what is in the sound
        int16_t *v = s.track[t].v;
        static const uint8_t first[] = {0, 6, 0, 3, 6, 0, 3, 6}, second[] = {14, 15, 20, 2, 9, 24, 12, 13};     // places in kTargetParams
        for (int k = 0; k < kMods; k++) {
            v[mod_of(k, kShape)] = int16_t((t + k) % kShapes);
            v[mod_of(k, kSpeed)] = int16_t(k ? 7 : 5);
            v[mod_of(k, kTo)] = k ? second[t] : first[t];
            v[mod_of(k, kDepth)] = 60;
        }
    }
    if (which == kModsCase) return;
    for (TrackState &t : s.track) t.v[kFrame] = 0;      // MAX: four short frames a slot from every track. All at 2048 is as hard
}

// FREEZE keeps every sound going. All seven at once are lighter than none: STARVE and DRAIN keep most of it out.
uint32_t bench_held(int which) { return which == kMost ? 1u << kRepeat | 1u << kFreeze : 0; }

void Meter::reset() { memset(this, 0, sizeof *this); }
void Meter::add(uint32_t x) {
    bins[x < uint32_t(kBins) ? x : uint32_t(kBins) - 1]++;
    blocks++;
    sum += x;
    if (x > peak) peak = x;
}

void Figures::from(const Meter &m) {
    peak = m.peak;
    blocks = m.blocks;
    mean = m.blocks ? uint32_t((m.sum + m.blocks / 2) / m.blocks) : 0;
    uint32_t above = m.blocks / 100;                    // so many may be higher
    p99 = 0;
    for (int i = Meter::kBins - 1; i >= 0; i--) { if (m.bins[i] > above) { p99 = uint32_t(i); break; } above -= m.bins[i]; }
    done = true;
}

void Bench::hear() {
    if (step_ == kOff) return;
    heard_ = heard_ + 1;
    if (arm_ == 1) meter_.add(audio_load());            // the block before this one's
    else if (arm_ == 2) arm_ = 3;
}

void Bench::start(Player &p, const int *pages, const char *const *names, int count) {
    count_ = count < kPages ? count : kPages;
    for (int i = 0; i < count_; i++) { pages_[i] = pages[i]; names_[i] = names[i]; looked_[i] = longest_[i] = 0; }
    for (Figures &f : figures_) f = Figures();
    shown_ = true;
    ended_ = any_ = false;
    note_ = nullptr;
    arm_ = 0;
    p.play(false);
    p.held = p.aimed = 0;
    for (uint8_t &x : p.lean) x = 0;
    mine_ = p.state;
    mine_rate_ = rate_ = p.rate();
    which_ = kMine;
    step_ = kApply;
}

// A step a frame and never a wait. Nothing is made in the background while it measures.
void Bench::update(Player &p, uint32_t ms) {
    switch (step_) {
    case kOff: return;
    case kApply:
        if (worker::running() || !p.sounds_made()) return;
        if (which_ == kMine) p.remake();                // or there would be nothing to time
        else {
            bench_set(which_, p.state);
            rate_ = float(p.state.global[kRate]);
        }
        drops_ = audio_overruns();
        from_ms_ = ms;
        any_ = !p.sounds_made();
        step_ = kMaking;
        return;
    case kMaking:
        if (!p.sounds_made()) return;
        figures_[which_].sounds = any_ ? ms - from_ms_ : 0;
        from_ms_ = ms;
        any_ = !p.ways_made();
        step_ = kWays_;
        return;
    case kWays_:
        if (!p.ways_made()) return;
        figures_[which_].ways = any_ ? ms - from_ms_ : 0;
        for (uint8_t &x : p.pressure) x = 127;
        p.held = bench_held(which_);
        p.play_same();
        heard_ = 0;
        step_ = kLeading;
        return;
    case kLeading:
        if (heard_ < kLead) return;
        meter_.reset();
        arm_ = 1;
        step_ = kMeasuring;
        return;
    case kMeasuring:
        if (heard_ < kLead + (which_ == kMine ? kMineBlocks : kBlocks)) return;
        arm_ = 2;
        step_ = kLetting;
        return;
    case kLetting:
        if (arm_ != 3) return;
        arm_ = 0;
        figures_[which_].from(meter_);
        figures_[which_].drops = audio_overruns() - drops_;
        if (which_ == kMine && count_) { page_ = frame_ = 0; step_ = kLooking; return; }       // its pages, while it plays on
        next(p);
        return;
    case kLooking:
        if (page_ == count_) next(p);
        return;
    }
}

void Bench::next(Player &p) {
    p.play(false);
    p.held = 0;
    if (++which_ < kCases) { step_ = kApply; return; }
    which_ = kCases - 1;
    write();
    restore(p);
}

void Bench::stop(Player &p) {
    if (step_ == kOff) return;
    write();
    restore(p);
}

void Bench::restore(Player &p) {
    arm_ = 0;
    p.play(false);
    p.held = 0;
    for (uint8_t &x : p.pressure) x = 0;
    p.state = mine_;
    rate_ = mine_rate_;
    step_ = kOff;
    ended_ = true;
}

void Bench::drew(uint32_t took) {
    if (step_ != kLooking || page_ >= count_) return;
    looked_[page_] += took / kLook;
    if (took > longest_[page_]) longest_[page_] = took;
    if (++frame_ == kLook) { frame_ = 0; page_++; }
}

namespace {
struct Out {
    char *at, *end;
    void add(const char *s) { while (*s && at < end) *at++ = *s++; }
    void right(const char *s, int width) { int n = 0; while (s[n]) n++; for (; n < width; n++) add(" "); add(s); }
    void left(const char *s, int width) { int n = 0; while (s[n]) n++; add(s); for (; n < width; n++) add(" "); }
};
Line tenths(uint32_t v) { Line l; l.fixed(int(v), 1); return l; }
}  // namespace

void Bench::write() {
    Out o{text_, text_ + sizeof text_ - 1};
    o.add("TRANSMISSION BENCH 2\n\nLoad in % of an audio block, every block for 8 s (MINE: 16 s). Seconds to make the sounds.\n");
    o.add("CASE     PEAK   MEAN    P99  DROPS  SOUNDS   WAYS\n");
    for (int i = 0; i < kCases; i++) {
        const Figures &f = figures_[i];
        o.left(kCaseNames[i], 6);
        if (!f.done) { o.add(" SKIPPED\n"); continue; }
        o.right(tenths(f.peak), 7); o.right(tenths(f.mean), 7); o.right(tenths(f.p99), 7); o.right(Line().number(int(f.drops)), 7);
        o.right(f.sounds ? tenths((f.sounds + 50) / 100) : Line("-"), 8); o.right(f.ways ? tenths((f.ways + 50) / 100) : Line("-"), 7);
        o.add("\n");
    }
    char rate[8];
    kGlobalParams[kRate].format(int(mine_rate_ + .5f), rate, sizeof rate, nullptr);
    o.add("MINE's RATE "); o.add(rate); o.add(" kbps, TEMPO "); o.add(Line().number(mine_.global[kTempo])); o.add("\n");
    if (page_ && figures_[kMine].done) {
        o.add("\nMilliseconds a page takes to draw, while MINE plays.\nPAGE       MEAN  WORST\n");
        for (int i = 0; i < count_; i++) {
            if (!longest_[i]) continue;
            o.left(names_[i], 8);
            o.right(tenths(looked_[i] / (kCyclesPerMs / 10)), 7); o.right(tenths(longest_[i] / (kCyclesPerMs / 10)), 7);
            o.add("\n");
        }
    }
    *o.at = 0;
    char path[80];
    int n = 0;
    for (const char *s = files::data_folder(); *s && n < 60; s++) path[n++] = *s;
    for (const char *s = "/BENCH.TXT"; *s; s++) path[n++] = *s;
    path[n] = 0;
    const int32_t r = files::save(path, text_, uint32_t(o.at - text_));
    note_ = r == ENAGA_FILE_OK ? "WRITTEN TO BENCH.TXT" : files::error_name(r);
}

void Bench::draw(Canvas &c) const {
    c.clear(0);
    over_text(c, 2, 3, "BENCH", 1);
    static const char *const heads[] = {"PEAK", "MEAN", "P99", "DROP"};
    static const int8_t at[] = {54, 80, 104, 126};      // where each column ends
    c.rect(0, 14, 128, 1, 5);
    if (!running() && !figures_[kMine].done) {          // refused, or stopped before there was anything
        if (note_) over_text(c, 2, 24, note_, 1);
        tiny(c, 2, 122, "ANY KEY: BACK", 8);
        return;
    }
    for (int i = 0; i < 4; i++) tiny(c, at[i] - tiny_width(heads[i]), 18, heads[i], 7);
    for (int i = 0; i < kCases; i++) {
        const Figures &f = figures_[i];
        const int y = 26 + i * 12;
        const bool now = running() && i == which_;
        over_text(c, 2, y, kCaseNames[i], 1);
        if (!f.done && !now) for (int k = 0; k < 32 * 8; k++) c.pixel(k % 32, y + k / 32, c.data()[(y + k / 32) * 128 + k % 32] ? 5 : 0);
        if (f.done) {
            const Line v[] = {tenths(f.peak), tenths(f.mean), tenths(f.p99), Line().number(int(f.drops))};
            for (int k = 0; k < 4; k++) tiny(c, at[k] - tiny_width(v[k]), y + 2, v[k], k == 0 || (k == 3 && f.drops) ? 15 : 10);
            auto wide = [](uint32_t x) { return int((x > 1000 ? 1000 : x) * 127 / 1000); };       // the whole screen is all there is
            c.rect(0, y + 9, 128, 1, 2);
            c.rect(0, y + 9, wide(f.mean), 1, 10);
            c.rect(wide(f.peak), y + 8, 1, 3, 15);
        } else if (now) {
            const uint32_t all = kLead + (i == kMine ? kMineBlocks : kBlocks);
            tiny(c, 38, y + 2, step_ == kMaking || step_ == kApply ? "MAKING SOUNDS" : step_ == kWays_ ? "MAKING THEIR WAYS" : "PLAYING", 10);
            c.rect(0, y + 9, 128, 1, 2);
            if (step_ >= kLeading) c.rect(0, y + 9, int((heard_ < all ? heard_ : all) * 128 / all), 1, 15);
        }
    }
    if (!running()) {
        const Figures &f = figures_[kMine];
        int x = tiny(c, 2, 99, "MINE: SOUNDS", 7);
        x = tiny(c, x + 3, 99, tenths((f.sounds + 50) / 100).add(" S"), 12);
        if (f.ways) { x = tiny(c, x + 3, 99, "WAYS", 7); tiny(c, x + 3, 99, tenths((f.ways + 50) / 100).add(" S"), 12); }
        int slow = 0;
        for (int i = 1; i < count_; i++) if (longest_[i] > longest_[slow]) slow = i;
        if (longest_[slow]) {
            x = tiny(c, 2, 107, "SLOWEST PAGE:", 7);
            x = tiny(c, x + 3, 107, names_[slow], 12);
            tiny(c, x + 3, 107, tenths(longest_[slow] / (kCyclesPerMs / 10)).add(" MS"), 12);
        }
        if (note_) tiny(c, 2, 115, note_, 7);
        tiny(c, 2, 122, "ANY KEY: BACK", 8);
    } else tiny(c, 2, 122, "CLR: STOP", 8);
}

}  // namespace machines
