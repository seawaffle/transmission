// The loops in loops.ti.c against the one loop they replaced: its four chains to far below hearing.
#include <enaga/testing.hpp>

#include <cmath>
#include <cstring>
#include <vector>

#include <enaga/dsp.hpp>

#include "../loops.h"
#include "../machine.hpp"

using namespace enaga;
using namespace enaga::testing;
using namespace machines;

namespace {

void old(float *left, float *right, int n, float s, float c, float ds, float dc, float fall, float step, float x, float turn, float inv,
         float gl, float gr, float edge) {
    const float drive = 1 + 8 * edge, trim = 1 - .4f * edge;
    for (int i = 0; i < n; i++) {
        float z = s;
        if (edge > 0) z = dsp::tanh(drive * z) * trim;
        z *= (1.0f < 2 * x * turn ? 1.0f : 2 * x * turn) * fall * (1 - x * inv);
        left[i] += z * gl;
        if (right != left) right[i] += z * gr;
        const float s1 = s * dc + c * ds;
        c = c * dc - s * ds;
        s = s1;
        fall *= step;
        x += 1;
    }
}

}  // namespace

int main() {
    Checks t;
    Rng dice(11);
    bool around = true;                                                 // nothing written outside the grain
    double worst[2] = {};
    int worst_n[2] = {};
    for (int run = 0; run < 6000; run++) {
        const float f = 25 * dsp::exp2(dice.unit() * 8.5f), cycles = 4 + dice.unit() * 12;
        int length = int(cycles / f * 48000);
        if (length > 16800) length = 16800;
        if (run < 40) length = run;                                         // the short ones, and every remainder of four
        if (length < 1) length = 1;
        const int n = run % 7 == 3 ? length - int(dice.unit() * float(length)) : length;     // cut off by the sound's end
        const float offset = run % 5 ? dice.unit() : 0, turn = f / 48000, inv = 1.0f / float(length), level = .05f + dice.unit();
        const float s = dsp::sin_turns(offset * turn), c = dsp::cos_turns(offset * turn), ds = dsp::sin_turns(turn), dc = dsp::cos_turns(turn);
        const float fall = level * dsp::exp(-3.2f * offset * inv), step = dsp::exp(-3.2f * inv);
        const float gl = dsp::cos_turns(dice.unit() * .25f), gr = dsp::sin_turns(dice.unit() * .25f), edge = run % 3 ? 0 : .05f + dice.unit();
        const bool mono = run % 2;
        std::vector<float> a(size_t(n) * 2 + 8), b(a.size());
        for (size_t i = 0; i < a.size(); i++) a[i] = b[i] = dice.unit() - .5f;          // what is there already stays
        float *al = a.data() + 2, *ar = mono ? al : al + n + 4, *bl = b.data() + 2, *br = mono ? bl : bl + n + 4;
        old(al, ar, n, s, c, ds, dc, fall, step, offset, turn, inv, mono ? 1 : gl, gr, edge);
        const float drive = 1 + 8 * edge, trim = 1 - .4f * edge;
        if (edge > 0 && mono) trn_grain_edge_mono(bl, n, s, c, ds, dc, fall, step, offset, turn, inv, 1, drive, trim);
        else if (edge > 0) trn_grain_edge(bl, br, n, s, c, ds, dc, fall, step, offset, turn, inv, gl, gr, drive, trim);
        else if (mono) trn_grain_mono(bl, n, s, c, ds, dc, fall, step, offset, turn, inv, 1);
        else trn_grain(bl, br, n, s, c, ds, dc, fall, step, offset, turn, inv, gl, gr);
        double off = 0;
        for (size_t i = 0; i < a.size(); i++) off = std::fmax(off, std::fabs(double(a[i]) - double(b[i])));
        off /= double(level);
        if (off > worst[edge > 0]) { worst[edge > 0] = off; worst_n[edge > 0] = n; }
        for (int i = 0; i < 2; i++) around = around && a[size_t(i)] == b[size_t(i)] && a[a.size() - 1 - size_t(i)] == b[b.size() - 1 - size_t(i)];
        if (!mono) for (int i = 0; i < 4; i++) around = around && a[size_t(n + 2 + i)] == b[size_t(n + 2 + i)];
    }
    for (int e = 0; e < 2; e++)
        std::printf("%s: furthest from the one chain %.1f dB below the grain's level, in a grain of %d samples\n", e ? "with an edge" : "without", 20 * std::log10(worst[e] + 1e-30), worst_n[e]);
    t.check("nothing outside the grain", around);
    t.below("without an edge: within -90 dB of the one chain", worst[0], 3.2e-5);
    t.below("with an edge, where the tanh makes more of it: within -80 dB", worst[1], 1e-4);
    return t.finish();
}
