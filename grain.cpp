#include "grain.hpp"

#include "machine.hpp"

namespace machines {

const uint8_t (*grain())[256] {
    static uint8_t grain_[64][256];
    static bool woven = false;
    if (woven) return grain_;
    static float v[64][256];
    Rng g(4711);
    for (int j = 0; j < 64; j++) {
        float s = 0;
        for (int i = 0; i < 512; i++) { s += (g.range(-1, 1) - s) * .09f; v[j][i & 255] = s * 3.6f + .06f * g.range(-1, 1); }
    }
    static float patch[8][16];
    for (auto &row : patch) for (float &p : row) p = g.range(-1, 1);
    int count[256] = {};
    for (int j = 0; j < 64; j++) for (int i = 0; i < 256; i++) {
        const float x = float(i) / 16, y = float(j) / 8;
        const int a = int(x), b = int(y);
        const float p = x - float(a), q = y - float(b);
        const float up = patch[b][a] * (1 - p) + patch[b][(a + 1) & 15] * p, down = patch[(b + 1) & 7][a] * (1 - p) + patch[(b + 1) & 7][(a + 1) & 15] * p;
        const float w = (v[j][i] + .9f * (up * (1 - q) + down * q)) * 52 + 128;
        grain_[j][i] = uint8_t(w < 0 ? 0 : w > 255 ? 255 : w);
        count[grain_[j][i]]++;
    }
    for (int i = 0, sum = 0; i < 256; i++) { sum += count[i]; count[i] = (sum * 255) >> 14; }
    for (auto &row : grain_) for (uint8_t &p : row) p = uint8_t(count[p]);
    woven = true;
    return grain_;
}

}  // namespace machines
