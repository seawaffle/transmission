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

/* ---- Playing: each as the loop it replaced, the same arithmetic in the same order. ---- */

void trn_dct4_in(const float *restrict in, const float *restrict tw, float *restrict re, float *restrict im, int n) {
    const int m = n / 2;
    for (int i = 0; i < m; i++) {                       /* (a + ib)(c - is) */
        const float a = in[2 * i], b = in[n - 1 - 2 * i], c = tw[2 * i], s = tw[2 * i + 1];
        re[i] = a * c + b * s;
        im[i] = b * c - a * s;
    }
}

#define PUT(k, x, y) do { \
        const float px = (x), py = (y), pc = tw[2 * (k)], ps = tw[2 * (k) + 1]; \
        out[2 * (k)] = g * (px * pc + py * ps); \
        out[n - 1 - 2 * (k)] = -g * (py * pc - px * ps); \
    } while (0)

void trn_dct4_out(const float *restrict re, const float *restrict im, const float *restrict tw, float *restrict out,
                  int n, float g) {
    const int m = n / 2;
    PUT(0, re[0], im[0]);
    PUT(m / 2, re[1], im[1]);
    for (int k = 1; k < m / 2; k++) {
        const float ar = re[2 * k], ai = re[2 * k + 1], br = im[2 * k], bi = im[2 * k + 1];
        PUT(k, ar - bi, ai + br);
        PUT(m - k, ar + bi, br - ai);
    }
}

void trn_fold(const float *restrict in, const float *restrict w, float *restrict fold, int n) {
    const int h = n / 2;
    for (int i = 0; i < h; i++) {
        fold[i] = -in[n + h - 1 - i] * w[h + i] - in[n + h + i] * w[h - 1 - i];
        fold[h + i] = in[i] * w[i] - in[n - 1 - i] * w[n - 1 - i];
    }
}

void trn_unfold(const float *restrict half, const float *restrict w, float *restrict out, int n) {
    const int h = n / 2;
    const float *restrict p = half, *restrict q = half + h;
    for (int i = 0; i < h; i++) {
        out[i] = q[i] * w[i];
        out[h + i] = -q[h - 1 - i] * w[h + i];
        out[n + i] = -p[h - 1 - i] * w[n - 1 - i];
        out[n + h + i] = -p[i] * w[h - 1 - i];
    }
}

static inline float within(float v) { return v > 1.5f ? 1.5f : v < -1.5f ? -1.5f : v; }

void trn_space_turn(const float *restrict a, const float *restrict c, const float *restrict d,
                    const float *restrict numbers, float *restrict t0, float *restrict t1, float *restrict t2, int from,
                    int to, const float *restrict keep, float *restrict energy) {
    const float k0 = keep[0], k1 = keep[1], k2 = keep[2];
    float e0 = energy[0], e1 = energy[1], e2 = energy[2];
    for (int b = from; b < to; b++) {
        const float x = a[b], y = c[b], z = d[b], all = (x + y + z) * (2.0f / 3), v = numbers[b] * .42f;
        const float p = within(v + k0 * (x - all)), q = within(v + k1 * (y - all)), r = within(k2 * (z - all) - v);
        t0[b] = p; t1[b] = q; t2[b] = r;
        e0 += p * p; e1 += q * q; e2 += r * r;
    }
    energy[0] = e0; energy[1] = e1; energy[2] = e2;
}

void trn_space_out(const float *restrict a, const float *restrict c, const float *restrict d, float *restrict out0,
                   float *restrict out1, int bins) {
    for (int b = 0; b < bins; b++) {
        const float x = a[b], y = c[b], z = d[b];
        out0[b] = .8f * x + .6f * y - .15f * z;
        out1[b] = .8f * x + .15f * y - .6f * z;
    }
}

void trn_space_keys(const float *restrict from, const float *restrict ear, float mix, float *restrict size,
                    float *restrict key, int bins) {
    for (int b = 1; b < bins; b++) {
        const float v = enaga_abs(from[b]) * mix;
        size[b] = v;
        key[b] = v * ear[b >> 2];
    }
}

/* Four counts an octave over sixteen octaves, 8 and louder in the last and everything under them in the first. */
float trn_space_least(const float *restrict size, const float *restrict key, int bins, int most) {
    int count[64] = {0}, c = 63, all = 0;
    for (int b = 1; b < bins; b++) {
        int at = (int)(enaga_float_bits(key[b]) >> 21) - 457;
        at = at < 0 ? 0 : at > 63 ? 63 : at;
        count[at] += size[b] >= .004f;
    }
    for (; c > 0; c--) {
        all += count[c];
        if (all >= most) break;
    }
    return c > 0 ? enaga_bits_float((uint32_t)(c + 457) << 21) : 0;
}

void trn_feel(const trn_number *restrict in, int count, const float *restrict octaves, float up, float first,
              float hard, float gone, float dull, int point, float reach, int beat, float turned,
              float *restrict value) {
    float octave[96], power[96];
    for (int i = 0; i < count; i++) {
        const int bin = in[i].bin;
        const float o = ((float)bin + .5f) * up > 1 ? octaves[bin] + first : 0;
        /* A hard mallet turns about a point two octaves up, so it is brighter without being much louder. */
        const float tilt = hard > 0 ? hard * (o - 2.2f) : hard * o;
        octave[i] = o;
        power[i] = (tilt > 1.2f ? 1.2f : tilt) - gone * (1 + dull * o);
    }
    for (int i = 0; i < count; i++) value[i] = in[i].value * enaga_exp2(power[i]);
    if (point)
        for (int i = 0; i < count; i++)
            value[i] = value[i] * enaga_sin_turns((((float)in[i].bin + .5f) * up - 1) * reach + .25f);
    if (beat)
        for (int i = 0; i < count; i++) value[i] = value[i] * enaga_sin_turns((octave[i] * .3f + 1) * turned + .25f);
}

float trn_peak(const float *restrict left, const float *restrict right, int frames) {
    float peak = 0;
    for (int i = 0; i < frames; i++) {
        const float a = enaga_abs(left[i]), b = enaga_abs(right[i]);
        peak = a > peak ? a : peak;
        peak = b > peak ? b : peak;
    }
    return peak;
}

float trn_limit(const float *restrict left, const float *restrict right, float *restrict out, int frames, float gain,
                float step) {
    for (int i = 0; i < frames; i++) {
        gain += step;
        out[2 * i] = enaga_soft_clip(left[i] * gain);
        out[2 * i + 1] = enaga_soft_clip(right[i] * gain);
    }
    return gain;
}

float trn_tape(const float *restrict left, const float *restrict right, uint8_t *restrict to, int frames, float gain,
               float step) {
    for (int i = 0; i < frames; i++) {
        gain += step;
        const int32_t l = (int32_t)(enaga_soft_clip(left[i] * gain) * 8388000.0f);
        const int32_t r = (int32_t)(enaga_soft_clip(right[i] * gain) * 8388000.0f);
        to[6 * i] = (uint8_t)l; to[6 * i + 1] = (uint8_t)(l >> 8); to[6 * i + 2] = (uint8_t)(l >> 16);
        to[6 * i + 3] = (uint8_t)r; to[6 * i + 4] = (uint8_t)(r >> 8); to[6 * i + 5] = (uint8_t)(r >> 16);
    }
    return gain;
}
