// The transform against its definition, and there and back.
#include <enaga/testing.hpp>

#include "../codec.hpp"

using namespace enaga::testing;
using namespace machines;

int main() {
    Checks t;
    for (int n = 128; n <= 2048; n *= 2) {
        Mdct m;
        t.check("init", m.init(n));
        Buffer x = noise(size_t(6 * n), .5f), got(static_cast<size_t>(n)), y(x.size()), w(size_t(2 * n));
        m.forward(x.data(), got.data());
        double worst = 0;
        for (int k = 0; k < n; k += n / 16 - 1) {
            double sum = 0;
            for (int i = 0; i < 2 * n; i++)
                sum += x[size_t(i)] * std::sin(M_PI * (i + .5) / (2 * n)) * std::cos(M_PI / n * (i + .5 + n / 2.) * (k + .5));
            worst = std::fmax(worst, std::fabs(sum * std::sqrt(2. / n) - got[size_t(k)]));
        }
        for (int i = 0; i + 2 * n <= int(x.size()); i += n) {
            m.forward(x.data() + i, got.data());
            m.inverse(got.data(), w.data());
            for (int j = 0; j < 2 * n; j++) y[size_t(i + j)] += w[size_t(j)];
        }
        double e = 0;
        for (int i = n; i < 5 * n; i++) e = std::fmax(e, std::fabs(y[size_t(i)] - x[size_t(i)]));
        std::printf("%4d: %.2g from the definition, %.2g there and back\n", n, worst, e);
        t.below("matches the definition", worst, 3e-5);
        t.below("there and back", e, 2e-5);
    }
    return t.finish();
}
