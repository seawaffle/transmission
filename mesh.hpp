// A machine as surfaces: every part a grid of points swept round the axle and drawn straight into a buffer of depths and
// slopes, which picture.cpp inks. Nothing is searched for, so a figure costs about 25 ms where tracing rays cost 500.
#pragma once

#include "machine.hpp"

namespace machines {

struct Shape {
    int kind, n;                                        // a Body; blades, lugs or spokes round the axle
    float cy, sy, cx, sx;                               // turned about its axle, and tilted
    float twist, reach, thick, slots, rod, ring;
    float scale, ox, oy;                                // on the sheet
    // How far it turns before it looks the same again.
    float period() const { return kind == kBar || kind == kHollow || kind == kCluster ? .5f : 1 / float(n); }
};

class Mesh {
public:
    static constexpr int kW = 128, kH = 96;
    void begin(const Shape &s, float *to);              // three floats a pixel: how far away, and its slope
    bool work();                                        // a part; true while there is more
private:
    struct V3 { float x, y, z, nx, ny; };
    bool cut(float X, float Y, float Z) const;
    void triangle(const V3 *a, const V3 *b, const V3 *c, bool slots);
    void skin(int rows, int round, bool slots);
    void turned(const float *profile, int rows, int round, bool slots, float shift);
    void hoop(float radius, float height, float thick, int round, bool slots, float shift);
    void blades(int side, int strip);
    float blade(float cn) const;
    Shape s_;
    float *to_ = nullptr;
    int part_ = 0;
    bool flat_ = false;
};

}  // namespace machines
