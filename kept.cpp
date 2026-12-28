#include "kept.hpp"

#include <enaga/dsp.hpp>
#include <enaga/string.h>

#include "grain.hpp"

namespace machines {

using namespace enaga;

void Kept::lay_out(const Outline &was) {
    constexpr int kBands = Outline::kBands;
    static float much[kBands], upto[kBands + 1];
    float all = 0;
    for (int b = 0; b < kBands; b++) {
        float s = 0;
        for (int t = 0; t < Outline::kTimes; t++) { const int v = was.at(t, b) - 110; if (v > 0) s += float(v); }
        much[b] = s; all += s;
    }
    upto[0] = 0;
    for (int b = 0; b < kBands; b++) upto[b + 1] = upto[b] + much[b] / (all + 1);
    int low = 0, high = kBands;
    while (low < kBands - 12 && upto[low + 1] < .004f) low++;
    while (high > low + 12 && upto[high - 1] > .996f) high--;
    low = low > 2 ? low - 2 : 0; high = high < kBands - 2 ? high + 2 : kBands;
    for (int b = 0; b <= kBands; b++) {
        float x = float(b - low) / float(high - low);
        x = .5f * x + .5f * (upto[b] - upto[low]) / (upto[high] - upto[low] + .001f);
        row_[b] = float(kHigh - 3) - x * float(kHigh - 6);
    }
}

void Kept::print(const Copy &copy, const Outline &was) {
    constexpr int kBands = Outline::kBands, kTimes = Outline::kTimes;
    const uint8_t (*const grained)[256] = grain();
    lay_out(was);
    memset(new_, 13, sizeof new_);
    // What it was: every third row, wherever there was sound.
    for (int y = 0, b = kBands - 1; y < kHigh; y++) {
        while (b > 0 && row_[b] < float(y)) b--;
        if (y % 3) continue;
        const uint8_t *g = grained[(y + 7) & 63];
        for (int x = 0; x < kWide; x++) {
            const int t = x * kTimes / kWide, next = t + 1 < kTimes ? t + 1 : t, v = (was.at(t, b) + was.at(next, b)) >> 1;
            const int need = 96 + (g[x] >> 2);
            if (v > need) new_[y * kWide + x] = v > need + 75 ? 6 : 8;
        }
    }
    // What was kept.
    const int frames = copy.frames();
    float peak = 1e-6f;
    for (int f = 0; f < frames; f++) { int n; const Number *q = copy.numbers(f, &n); for (int i = 0; i < n; i++) { const float v = dsp::abs(q[i].value); if (v > peak) peak = v; } }
    const float places = 24000 / (float(copy.size()) * Outline::kLowest);       // a number's place, in the lowest pitches
    const bool apart = frames * 5 < kWide * 2;          // wide enough to see each frame
    for (int f = 0; f < frames;) {
        int next = f + 1, n;
        while (next < frames && copy.at(next) == copy.at(f)) next++;
        const int x0 = f * kWide / frames;
        int x1 = next * kWide / frames;
        if (x1 <= x0) x1 = x0 + 1;
        const Number *q = copy.numbers(f, &n);
        for (int i = 0; i < n; i++) {
            const float loud = 1 + 6.0206f * dsp::log2(dsp::abs(q[i].value) / peak + 1e-9f) / 44;
            if (loud < .37f) continue;
            const float bin = float(q[i].bin) + .5f, band = 12 * dsp::log2(bin * places);
            if (band < 0 || band >= float(kBands)) continue;
            const int b = int(band);
            const float y = row_[b] + (row_[b + 1] - row_[b]) * (band - float(b)), r = 3.4f * dsp::sqrt(.6931f * dsp::log2(loud * 2.78f)) + .3f;
            // The bands its number could have come from, and one more each way.
            int from = int(12 * dsp::log2((bin > 1.3f ? bin - 1.2f : .1f) * places + .001f)) - 1, to = int(12 * dsp::log2((bin + 1.2f) * places)) + 2;
            from = from < 0 ? 0 : from; to = to > kBands - 1 ? kBands - 1 : to;
            for (int x = x0; x < x1 && x < kWide; x++) {
                const int t = x * kTimes / kWide;
                int there = 0;
                for (int k = t > 1 ? t - 2 : 0; k <= t + 2 && k < kTimes; k++) for (int j = from; j <= to; j++) if (was.at(k, j) > there) there = was.at(k, j);
                const bool right = there > 92;
                for (int j = int(y - r - 1); j <= int(y + r + 1); j++) {
                    if (j < 0 || j >= kHigh) continue;
                    const float d = float(j) - y + float(int(grained[(j * 3) & 63][(x + 31) & 255]) - 128) * (1 / 190.0f);
                    if (d > r || d < -r) continue;
                    uint8_t &p = new_[j * kWide + x];
                    if (right) p = 0; else if (p) p = 1;
                }
            }
        }
        if (apart && next < frames && x1 < kWide) for (int j = 0; j < kHigh; j++) { uint8_t &p = new_[j * kWide + x1 - 1]; if (p < 2) p = 13; }
        f = next;
    }
    // Where there was nothing: an outline and a hatch. And the ink is worn.
    static uint8_t was_wrong[kHigh * kWide];
    for (int i = 0; i < kHigh * kWide; i++) was_wrong[i] = new_[i] == 1;
    for (int y = 0; y < kHigh; y++) for (int x = 0; x < kWide; x++) {
        const int i = y * kWide + x;
        if (was_wrong[i]) {
            const bool edge = !y || y == kHigh - 1 || !x || x == kWide - 1 || !was_wrong[i - 1] || !was_wrong[i + 1] || !was_wrong[i - kWide] || !was_wrong[i + kWide];
            new_[i] = edge || (x + y) % 3 == 0 ? 0 : 13;
        } else if (!new_[i] && grained[(y + 40) & 63][(x + 77) & 255] > 232) new_[i] = 13;
    }
}

void Kept::draw(Canvas &c, const Copy *copy, const Outline *was, float place) {
    if (blank_) { memset(page_, 13, sizeof page_); blank_ = false; printed_ = kWide; }
    if (copy && was && copy->id != id_) {
        id_ = copy->id;
        print(*copy, *was);
        printed_ = 0;
    }
    if (printed_ < kWide) {                             // a new copy comes out across the old one
        const int to = printed_ + 11 < kWide ? printed_ + 11 : kWide;
        for (int y = 0; y < kHigh; y++) memcpy(page_ + y * kWide + printed_, new_ + y * kWide + printed_, uint32_t(to - printed_));
        printed_ = to;
    }
    memcpy(c.data() + kTop * 128, page_, sizeof page_);
    if (printed_ < kWide) c.rect(printed_, kTop, 3, kHigh, 0);
    if (place >= 0) {
        const int x = int(place * float(kWide - 1));
        for (int y = 0; y < kHigh; y++) { uint8_t &p = c.data()[(kTop + y) * 128 + x]; p = uint8_t(p > 7 ? 2 : 13); }
    }
}

}  // namespace machines
