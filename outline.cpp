#include "outline.hpp"

#include <enaga/dsp.hpp>

namespace machines {

using namespace enaga;

bool Outline::make(Mdct &codec, const float *sound, int frames, bool (*carry_on)()) {
    static float in[2 * Mdct::kMax], numbers[Mdct::kMax], db[kTimes][kBands];
    const int n = codec.size();
    const float bins = kLowest * float(n) / 24000;      // the lowest pitch, as a place among the numbers
    float peak = -90;
    for (int t = 0; t < kTimes; t++) {
        const int from = int((float(t) + .5f) * float(frames) / kTimes) - n;
        for (int i = 0; i < 2 * n; i++) in[i] = from + i >= 0 && from + i < frames ? sound[from + i] : 0;
        codec.forward(in, numbers);
        for (int i = 0; i < n; i++) numbers[i] *= numbers[i];
        for (int b = 0; b < kBands; b++) {
            const float low = bins * dsp::exp2(float(b) / 12) - .5f, high = low * 1.06f + .03f;
            int a = int(low), z = int(high) + 1;        // the loudest of the numbers in it, and the one on either side
            a = a < 0 ? 0 : a; z = z > n - 1 ? n - 1 : z;
            float e = 1e-12f;
            for (int i = a; i <= z; i++) if (numbers[i] > e) e = numbers[i];
            db[t][b] = low > float(n - 1) ? -90 : 3.0103f * dsp::log2(e);
            if (db[t][b] > peak) peak = db[t][b];
        }
        if ((t & 7) == 7 && carry_on && !carry_on()) return false;
    }
    for (int t = 0; t < kTimes; t++) for (int b = 0; b < kBands; b++) {
        const float v = 255 * (1 + (db[t][b] - peak) / 48);
        much_[t][b] = uint8_t(v < 0 ? 0 : v);
    }
    return true;
}

}  // namespace machines
