#include "sheets.hpp"

#include "grain.hpp"
#include <enaga/dsp.hpp>
#include <enaga/string.h>

namespace machines {

using namespace enaga;

// One column of a sheet: 47 bands, smoothed down the page and along the line, bent about what they have been lately.
void Sheets::column(int i, uint32_t at, const float *energy) {
    float db[kRows + 10];
    for (int r = 0; r < kRows; r++) { const float v = 1 + 3.0103f * dsp::log2(energy[r] + 1e-9f) / 42; db[r + 5] = v < 0 ? 0 : v > 1 ? 1 : v; }
    for (int k = 0; k < 5; k++) { db[k] = db[5]; db[kRows + 5 + k] = db[kRows + 4]; }
    static const float w[6] = {.1802f, .1629f, .1204f, .0727f, .0359f, .0180f};
    for (int r = 0; r < kRows; r++) {
        float v = w[0] * db[r + 5];
        for (int k = 1; k < 6; k++) v += w[k] * (db[r + 5 - k] + db[r + 5 + k]);
        float &a = soft_[i][0][r], &b = soft_[i][1][r], &m = mean_[i][r];
        a += (v - a) * .40f;
        b += (a - b) * .40f;
        m += (b - m) * .04f;
        bend_[i][r][at % kPast] = int16_t(256.0f / 11 * ((b - m) * 44 + 4 * m));
        much_[i][r][at % kPast] = uint8_t(255 * b);
    }
}

void Sheets::follow(const Link &link) {
    static float low[kRows], high[kRows];
    if (high[0] == 0) for (int r = 0; r < kRows; r++) { const float b = 1.3f * dsp::exp2(8 * float(kRows - 1 - r) / float(kRows - 1)); low[r] = b / 1.09f; high[r] = b * 1.09f > low[r] + 1 ? b * 1.09f : low[r] + 1; }
    const Space &space = link.space;
    const uint32_t now = space.now();
    if (space.began() != began_ || now - seen_ > 200) {     // it was off, or this page was: what was there then is gone
        seen_ = space.began() != began_ || now < 200 ? now : now - 200;
        began_ = space.began();
        memset(bend_, 0, sizeof bend_); memset(much_, 0, sizeof much_); memset(soft_, 0, sizeof soft_); memset(mean_, 0, sizeof mean_); memset(half_, 0, sizeof half_);
    }
    for (; seen_ != now; seen_++) {
        const bool whole = seen_ % kStep == kStep - 1;
        for (int i = 0; i < Space::kLines; i++) {
            const float *a = space.put(i, seen_);
            static float sum[Space::kSize + 1];
            for (int b = 0; b < Space::kBins; b++) sum[b + 1] = sum[b] + a[b] * a[b];
            for (int b = Space::kBins; b < Space::kSize; b++) sum[b + 1] = sum[Space::kBins];
            float energy[kRows];
            for (int r = 0; r < kRows; r++) {
                const int p = int(low[r]), q = int(high[r]);
                const float to = sum[q] + (sum[q + 1] - sum[q]) * (high[r] - float(q)), from = sum[p] + (sum[p + 1] - sum[p]) * (low[r] - float(p));
                const float e = (to - from) / (high[r] - low[r]);
                energy[r] = .5f * (half_[i][r] + e);
                half_[i][r] = whole ? 0 : e;
            }
            if (whole) column(i, seen_ / kStep, energy);
        }
        const uint32_t back = now - 1 - seen_;
        share_ += (float(link.column(back > 127 ? 127 : int(back)).space) * (1 / 15.0f) - share_) * .12f;
        through_[seen_ / kStep % kPast] = uint8_t(255 * (share_ > 1 ? 1 : share_));
    }
}

void Sheets::draw(Canvas &c, const Link &link, float tall, float mix) {
    const uint8_t (*const grained)[256] = grain();
    follow(link);
    const Space &space = link.space;
    memset(page_, 0, sizeof page_);
    if (!space.on()) { memcpy(c.data() + kTop * 128, page_, sizeof page_); return; }
    static const float ink[3] = {15, 8.5f, 4.8f};
    const float bright = 1 - dsp::exp2(-8 * mix), most = tall >= 1 ? .80f : .35f + .34f * tall;
    const int first = space.length(0);
    const uint32_t newest = seen_ / kStep - 1;
    for (int i = Space::kLines - 1; i >= 0; i--) {                              // the faintest first, the first on top
        const int length = space.length(i);
        if (i && length == first) continue;                                     // an echo: they are all in one place
        const uint8_t grey = uint8_t(ink[i] * bright + .5f);
        if (!grey) continue;
        const float off = dsp::log2(float(length) / float(first)), apart = off < 0 ? -off : off, thin = i ? 1 - .35f * (apart > 1 ? 1 : apart) : 1;
        uint8_t thick[256], worn[kWide];
        int16_t slope[kWide];
        for (int v = 0; v < 256; v++) { const float x = float(v) / 255; thick[v] = uint8_t(255 * thin * (.155f + (most - .155f) * x * dsp::sqrt(x))); }
        for (int x = 0; x < kWide; x++) slope[x] = int16_t(256.0f / 11 * off * (14.0f / 64 * float(x - 64) + 3.63f));
        // Ink holds where its sound got through, and wears where it did not.
        const uint32_t from = newest - kWide + 1;
        for (int x = 0; x < kWide; x++) worn[x] = uint8_t(196 + through_[(from + uint32_t(x)) % kPast] * 46 / 255);
        const uint32_t start = from - uint32_t(length / kStep);
        static int16_t bend[2][kWide];
        static uint8_t wide[2][kWide];
        auto row = [&](int r, int to) {
            const int16_t *b = bend_[i][r];
            const uint8_t *m = much_[i][r];
            for (int x = 0; x < kWide; x++) { const uint32_t k = (start + uint32_t(x)) % kPast; bend[to][x] = int16_t(b[k] + slope[x]); wide[to][x] = thick[m[k]]; }
        };
        row(0, 0);
        for (int y = 0; y < kHigh; y++) {
            const int half = y & 1;
            if (half) row(y / 2 + 1 < kRows ? y / 2 + 1 : y / 2, (y / 2 + 1) & 1);
            const int16_t *b0 = bend[y / 2 & 1], *b1 = half ? bend[(y / 2 + 1) & 1] : b0;
            const uint8_t *t0 = wide[y / 2 & 1], *t1 = half ? wide[(y / 2 + 1) & 1] : t0, *grain = grained[(y + 23 * i) & 63];
            const int at = y * 256 / 11 - 14;
            const uint32_t move = start + uint32_t(71 * i);
            uint8_t *to = page_ + y * kWide;
            for (int x = 0; x < kWide; x++) {
                const int g = grain[(move + uint32_t(x)) & 255], h = (at + ((b0[x] + b1[x]) >> 1) + (g >> 3)) & 255;      // the grain frays its edges
                if (h < (t0[x] + t1[x]) >> 1 && g < worn[x]) to[x] = grey;                                              // and goes through where it is worn
            }
        }
    }
    // Some rows drag: a little of the ink comes off after it.
    for (int y = 0; y < kHigh; y++) {
        const int g = grained[(y * 5) & 63][(y * 37) & 255];
        if (g < 90) continue;
        const int keep = 215 + (g - 90) * 36 / 165;
        uint8_t *to = page_ + y * kWide;
        for (int x = 0, wet = 0; x < kWide; x++) { if (to[x]) wet = to[x] * 80; else { wet = wet * keep >> 8; to[x] = uint8_t(wet >> 8); } }
    }
    memcpy(c.data() + kTop * 128, page_, sizeof page_);
}

}  // namespace machines
