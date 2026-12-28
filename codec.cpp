#include "codec.hpp"

#include "loops.h"

namespace machines {

using namespace enaga;

bool Mdct::init(int n) {
    if (n < 128 || n > kMax || (n & (n - 1))) return false;
    n_ = n;
    window_ = new float[uint32_t(n)];                   // the rising half; the falling one is its mirror
    twiddle_ = new float[uint32_t(n)];
    re_ = new float[uint32_t(3 * n)];                   // all four in one
    im_ = re_ + n / 2; fold_ = re_ + n; half_ = re_ + 2 * n;
    if (!window_ || !twiddle_ || !re_ || !fft_.init(n / 2)) return false;
    const double step = 3.14159265358979323846 / (4.0 * n);
    for (int i = 0; i < n; i++) window_[i] = dsp::sin(float(step * (2 * i + 1)));
    for (int i = 0; i < n / 2; i++) {
        const float a = float(step * (4 * i + .5));    // pi (i + 1/8) / n: half of the transform's odd quarter turn
        twiddle_[2 * i] = dsp::cos(a);
        twiddle_[2 * i + 1] = dsp::sin(a);
    }
    return true;
}

void Mdct::dct4(const float *in, float *out) {
    trn_dct4_in(in, twiddle_, re_, im_, n_);
    fft_.forward(re_, re_);
    fft_.forward(im_, im_);
    // Bin k of the complex transform is F(re) + i F(im); each real one holds bins 0 to m / 2, the rest are conjugates.
    trn_dct4_out(re_, im_, twiddle_, out, n_, dsp::sqrt(2.0f / float(n_)));
}

// a, b, c, d: the four quarters of the 2n samples, windowed. fold = (-c reversed - d, a - b reversed)
void Mdct::forward(const float *in, float *numbers) {
    trn_fold(in, window_, fold_, n_);
    dct4(fold_, numbers);
}

void Mdct::inverse(const float *numbers, float *out) {
    dct4(numbers, half_);
    trn_unfold(half_, window_, out, n_);
}

}  // namespace machines
