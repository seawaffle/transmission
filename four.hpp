// Four numbers side by side. The processor can start eight things a cycle, but each step of a polynomial waits for the one
// before; four polynomials at once fill the waits. Each lane is worked out exactly as one alone would be.
#pragma once

#include <enaga/dsp.hpp>

namespace machines {

struct Four {
    float a, b, c, d;
    Four operator+(const Four &y) const { return {a + y.a, b + y.b, c + y.c, d + y.d}; }
    Four operator-(const Four &y) const { return {a - y.a, b - y.b, c - y.c, d - y.d}; }
    Four operator*(const Four &y) const { return {a * y.a, b * y.b, c * y.c, d * y.d}; }
    Four operator+(float y) const { return {a + y, b + y, c + y, d + y}; }
    Four operator-(float y) const { return {a - y, b - y, c - y, d - y}; }
    Four operator*(float y) const { return {a * y, b * y, c * y, d * y}; }
    static Four at(const float *x) { return {x[0], x[1], x[2], x[3]}; }
    void to(float *x) const { x[0] = a; x[1] = b; x[2] = c; x[3] = d; }
};
inline Four floors(const Four &x) { return {float(enaga_floor_int(x.a)), float(enaga_floor_int(x.b)), float(enaga_floor_int(x.c)), float(enaga_floor_int(x.d))}; }
// enaga_exp2 and enaga_sin_turns, step for step: tests/four.cpp holds them to that.
inline Four exp2(const Four &y) {
    const Four x = {enaga_clamp(y.a, -126.0f, 126.0f), enaga_clamp(y.b, -126.0f, 126.0f), enaga_clamp(y.c, -126.0f, 126.0f), enaga_clamp(y.d, -126.0f, 126.0f)};
    const int i = enaga_floor_int(x.a), j = enaga_floor_int(x.b), k = enaga_floor_int(x.c), l = enaga_floor_int(x.d);
    const Four f = x - Four{float(i), float(j), float(k), float(l)};
    const Four p = f * (f * (f * (f * (f * .00187757f + .00898934f) + .05582631f) + .24015361f) + .69315308f) + 1.0f;
    auto up = [](float v, int by) { return enaga_bits_float(enaga_float_bits(v) + (uint32_t(by) << 23)); };
    return {up(p.a, i), up(p.b, j), up(p.c, k), up(p.d, l)};
}
inline float folded(float t) { return t > .25f ? .5f - t : t < -.25f ? -.5f - t : t; }
inline Four sin_turns(const Four &x) {
    const Four u = x - floors(x + .5f), t = {folded(u.a), folded(u.b), folded(u.c), folded(u.d)}, s = t * t;
    return t * (s * (s * (s * (s * 42.0586939f + -76.7058597f) + 81.6052493f) + -41.3417022f) + 6.28318531f);
}

}  // namespace machines
