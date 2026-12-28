/* The inner loops (loops.h). Selects, not branches, and no calls, so cl6x pipelines them. */
#include "loops.h"

#include <enaga/dsp/math.h>

/* A grain goes in four chains, four samples apart, so four samples are under way at once: one chain, its sine,
 * cosine and fall going from each sample to the next, holds the pipeline to that chain's length.
 *
 * Without an edge: each chain's sine and
 * cosine carry the fall as well (a turn that shrinks), and the rise and the taper are counted up and down instead of
 * multiplied out, which leaves six multiplications a sample. It rounds differently from the one chain in the last
 * bits: tests/loops.cpp holds it to that loop. */
#define CHAINS(OUT) \
    const double zr = (double)dc * step, zi = (double)ds * step; \
    const double z2r = zr * zr - zi * zi, z2i = 2 * zr * zi; \
    const float dc4 = (float)(z2r * z2r - z2i * z2i), ds4 = (float)(2 * z2r * z2i); \
    const float one_c = dc * step, one_s = ds * step, rise4 = 8 * turn, inv4 = 4 * inv; \
    float s0 = s * fall, c0 = c * fall; \
    float s1 = s0 * one_c + c0 * one_s, c1 = c0 * one_c - s0 * one_s; \
    float s2 = s1 * one_c + c1 * one_s, c2 = c1 * one_c - s1 * one_s; \
    float s3 = s2 * one_c + c2 * one_s, c3 = c2 * one_c - s2 * one_s; \
    float a0 = 2 * x * turn, a1 = 2 * (x + 1) * turn, a2 = 2 * (x + 2) * turn, a3 = 2 * (x + 3) * turn; \
    float b0 = 1 - x * inv, b1 = 1 - (x + 1) * inv, b2 = 1 - (x + 2) * inv, b3 = 1 - (x + 3) * inv; \
    const int blocks = n >> 2; \
    for (int k = 0; k < blocks; k++) { \
        const float z0 = s0 * (1.0f < a0 ? 1.0f : a0) * b0, z1 = s1 * (1.0f < a1 ? 1.0f : a1) * b1; \
        const float z2 = s2 * (1.0f < a2 ? 1.0f : a2) * b2, z3 = s3 * (1.0f < a3 ? 1.0f : a3) * b3; \
        OUT(4 * k, z0); OUT(4 * k + 1, z1); OUT(4 * k + 2, z2); OUT(4 * k + 3, z3); \
        const float t0 = s0 * dc4 + c0 * ds4, t1 = s1 * dc4 + c1 * ds4, t2 = s2 * dc4 + c2 * ds4, t3 = s3 * dc4 + c3 * ds4; \
        c0 = c0 * dc4 - s0 * ds4; c1 = c1 * dc4 - s1 * ds4; c2 = c2 * dc4 - s2 * ds4; c3 = c3 * dc4 - s3 * ds4; \
        s0 = t0; s1 = t1; s2 = t2; s3 = t3; \
        a0 += rise4; a1 += rise4; a2 += rise4; a3 += rise4; \
        b0 -= inv4; b1 -= inv4; b2 -= inv4; b3 -= inv4; \
    } \
    const int done = 4 * blocks, rest = n - done; \
    if (rest > 0) OUT(done, s0 * (1.0f < a0 ? 1.0f : a0) * b0); \
    if (rest > 1) OUT(done + 1, s1 * (1.0f < a1 ? 1.0f : a1) * b1); \
    if (rest > 2) OUT(done + 2, s2 * (1.0f < a2 ? 1.0f : a2) * b2);

#define BOTH(i, z) do { const float v = (z); left[i] += v * gl; right[i] += v * gr; } while (0)
#define ONE(i, z) left[i] += (z)

void trn_grain(float *restrict left, float *restrict right, int n, float s, float c, float ds, float dc, float fall,
               float step, float x, float turn, float inv, float gl, float gr) {
    CHAINS(BOTH)
}

void trn_grain_mono(float *restrict left, int n, float s, float c, float ds, float dc, float fall, float step, float x,
                    float turn, float inv, float gl) {
    fall *= gl;
    CHAINS(ONE)
}

/* With an edge the sine goes through a tanh, so it can't carry the fall, and the tanh is too much for one pipeline
 * beside the chains: the chains fill a stretch of sines and levels, and a second loop shapes and adds them. */
#define STRETCH 256

#define EDGE(OUT) \
    const double zr = dc, zi = ds, z2r = zr * zr - zi * zi, z2i = 2 * zr * zi; \
    const float dc4 = (float)(z2r * z2r - z2i * z2i), ds4 = (float)(2 * z2r * z2i); \
    const float step2 = step * step, step4 = step2 * step2, rise4 = 8 * turn, inv4 = 4 * inv; \
    float s0 = s, c0 = c, s1 = s0 * dc + c0 * ds, c1 = c0 * dc - s0 * ds; \
    float s2 = s1 * dc + c1 * ds, c2 = c1 * dc - s1 * ds, s3 = s2 * dc + c2 * ds, c3 = c2 * dc - s2 * ds; \
    float f0 = fall * trim, f1 = f0 * step, f2 = f1 * step, f3 = f2 * step; \
    float a0 = 2 * x * turn, a1 = 2 * (x + 1) * turn, a2 = 2 * (x + 2) * turn, a3 = 2 * (x + 3) * turn; \
    float b0 = 1 - x * inv, b1 = 1 - (x + 1) * inv, b2 = 1 - (x + 2) * inv, b3 = 1 - (x + 3) * inv; \
    for (int done = 0; done < n; done += STRETCH) { \
        float sine[STRETCH], level[STRETCH]; \
        const int m = n - done < STRETCH ? n - done : STRETCH, blocks = (m + 3) >> 2; \
        for (int k = 0; k < blocks; k++) { \
            sine[4 * k] = s0; sine[4 * k + 1] = s1; sine[4 * k + 2] = s2; sine[4 * k + 3] = s3; \
            level[4 * k] = (1.0f < a0 ? 1.0f : a0) * b0 * f0; level[4 * k + 1] = (1.0f < a1 ? 1.0f : a1) * b1 * f1; \
            level[4 * k + 2] = (1.0f < a2 ? 1.0f : a2) * b2 * f2; level[4 * k + 3] = (1.0f < a3 ? 1.0f : a3) * b3 * f3; \
            const float t0 = s0 * dc4 + c0 * ds4, t1 = s1 * dc4 + c1 * ds4, t2 = s2 * dc4 + c2 * ds4, t3 = s3 * dc4 + c3 * ds4; \
            c0 = c0 * dc4 - s0 * ds4; c1 = c1 * dc4 - s1 * ds4; c2 = c2 * dc4 - s2 * ds4; c3 = c3 * dc4 - s3 * ds4; \
            s0 = t0; s1 = t1; s2 = t2; s3 = t3; \
            f0 *= step4; f1 *= step4; f2 *= step4; f3 *= step4; \
            a0 += rise4; a1 += rise4; a2 += rise4; a3 += rise4; \
            b0 -= inv4; b1 -= inv4; b2 -= inv4; b3 -= inv4; \
        } \
        for (int i = 0; i < m; i++) OUT(done + i, enaga_tanh(drive * sine[i]) * level[i]); \
    }

void trn_grain_edge(float *restrict left, float *restrict right, int n, float s, float c, float ds, float dc,
                    float fall, float step, float x, float turn, float inv, float gl, float gr, float drive,
                    float trim) {
    EDGE(BOTH)
}

void trn_grain_edge_mono(float *restrict left, int n, float s, float c, float ds, float dc, float fall, float step,
                         float x, float turn, float inv, float gl, float drive, float trim) {
    fall *= gl;
    EDGE(ONE)
}
