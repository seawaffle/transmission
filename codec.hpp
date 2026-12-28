// The codec: a sine-windowed MDCT of n numbers a frame (n 128 to 2048), each frame overlapping the next by half. Every
// transform is one complex FFT of n / 2 points, made from two of the library's real ones. Tables from init().
#pragma once

#include <enaga/dsp.hpp>
#include <stdint.h>

namespace machines {

class Mdct {
public:
    ~Mdct() { delete[] window_; delete[] twiddle_; delete[] re_; }
    static constexpr int kMax = 2048;
    bool init(int n);                                   // a power of two, 128 to kMax
    int size() const { return n_; }
    void forward(const float *in, float *numbers);      // 2n samples in, n numbers out
    void inverse(const float *numbers, float *out);     // n numbers in, 2n windowed samples out: overlap-add them
private:
    void dct4(const float *in, float *out);             // orthonormal; its own inverse
    int n_ = 0;
    enaga::dsp::Fft fft_;
    float *window_ = nullptr, *twiddle_ = nullptr;      // n; n (cos, sin pairs)
    float *re_ = nullptr, *im_ = nullptr, *fold_ = nullptr, *half_ = nullptr;  // scratch: one context a codec
};

}  // namespace machines
