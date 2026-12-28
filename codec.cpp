#include "codec.hpp"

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

void Mdct::dct4(const float *__restrict in, float *__restrict out) {
    const int m = n_ / 2;
    const float *__restrict tw = twiddle_;
    float *__restrict re = re_, *__restrict im = im_;
    for (int i = 0; i < m; i++) {                       // (a + ib)(c - is)
        const float a = in[2 * i], b = in[n_ - 1 - 2 * i], c = tw[2 * i], s = tw[2 * i + 1];
        re[i] = a * c + b * s;
        im[i] = b * c - a * s;
    }
    fft_.forward(re, re);
    fft_.forward(im, im);
    const float g = dsp::sqrt(2.0f / float(n_));
    // Bin k of the complex transform is F(re) + i F(im); each real one holds bins 0 to m / 2, the rest are conjugates.
    auto put = [&](int k, float x, float y) {
        const float c = tw[2 * k], s = tw[2 * k + 1];
        out[2 * k] = g * (x * c + y * s);
        out[n_ - 1 - 2 * k] = -g * (y * c - x * s);
    };
    put(0, re[0], im[0]);
    put(m / 2, re[1], im[1]);
    for (int k = 1; k < m / 2; k++) {
        const float ar = re[2 * k], ai = re[2 * k + 1], br = im[2 * k], bi = im[2 * k + 1];
        put(k, ar - bi, ai + br);
        put(m - k, ar + bi, br - ai);
    }
}

void Mdct::forward(const float *in, float *numbers) {
    const int n = n_, h = n / 2;
    const float *w = window_;
    for (int i = 0; i < h; i++) {
        // a, b, c, d: the four quarters of the 2n samples, windowed. fold = (-c reversed - d, a - b reversed)
        fold_[i] = -in[n + h - 1 - i] * w[h + i] - in[n + h + i] * w[h - 1 - i];
        fold_[h + i] = in[i] * w[i] - in[n - 1 - i] * w[n - 1 - i];
    }
    dct4(fold_, numbers);
}

void Mdct::inverse(const float *numbers, float *__restrict out) {
    const int n = n_, h = n / 2;
    const float *__restrict w = window_, *__restrict p = half_, *__restrict q = half_ + h;
    dct4(numbers, half_);
    for (int i = 0; i < h; i++) {
        out[i] = q[i] * w[i];
        out[h + i] = -q[h - 1 - i] * w[h + i];
        out[n + i] = -p[h - 1 - i] * w[n - 1 - i];
        out[n + h + i] = -p[i] * w[h - 1 - i];
    }
}

}  // namespace machines
