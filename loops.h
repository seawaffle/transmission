/* The inner loops, in loops.ti.c: plain C without branches so TI's cl6x can software-pipeline them (GCC builds them
 * when cl6x is not installed). */
#ifndef TRANSMISSION_LOOPS_H
#define TRANSMISSION_LOOPS_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* A grain's samples (machine.cpp, grain), added to left and right, or to left alone (mono). s and c are the sine and
 * cosine at the first sample, turned by ds and dc each sample; fall is the level there and step its decay; x is the
 * first sample's place in the grain, turn the grain's turns a sample and inv one over its length. The edge ones
 * shape the sine through a tanh first. */
void trn_grain(float *left, float *right, int n, float s, float c, float ds, float dc, float fall, float step, float x,
               float turn, float inv, float gl, float gr);
void trn_grain_mono(float *left, int n, float s, float c, float ds, float dc, float fall, float step, float x,
                    float turn, float inv, float gl);
void trn_grain_edge(float *left, float *right, int n, float s, float c, float ds, float dc, float fall, float step,
                    float x, float turn, float inv, float gl, float gr, float drive, float trim);
void trn_grain_edge_mono(float *left, int n, float s, float c, float ds, float dc, float fall, float step, float x,
                         float turn, float inv, float gl, float drive, float trim);

/* ---- Playing. Each is the loop it replaced, with the same arithmetic in the same order: tests/same.cpp tells. ---- */

/* A number of a copy (copy.hpp, Number). */
typedef struct { uint16_t bin; int16_t unused; float value; } trn_number;

/* codec.cpp. The DCT-IV's turn before its two transforms, and after them; the MDCT's fold, and its unfolding. n is
 * the codec's size, tw its n / 2 pairs of cosine and sine, w its window's rising half. */
void trn_dct4_in(const float *in, const float *tw, float *re, float *im, int n);
void trn_dct4_out(const float *re, const float *im, const float *tw, float *out, int n, float g);
void trn_fold(const float *in, const float *w, float *fold, int n);
void trn_unfold(const float *half, const float *w, float *out, int n);

/* space.cpp. Bins from to to of one slot of the network: what was in the three delays (a, c, d) and what comes in
 * (numbers), kept by keep[3], into the three (t0, t1, t2); energy[3] is added to. Then what is heard from the three
 * taps, and each bin's size and its size to the ear (key), for choosing. */
void trn_space_turn(const float *a, const float *c, const float *d, const float *numbers, float *t0, float *t1,
                    float *t2, int from, int to, const float *keep, float *energy);
void trn_space_out(const float *a, const float *c, const float *d, float *out0, float *out1, int bins);
void trn_space_keys(const float *from, const float *ear, float mix, float *size, float *key, int bins);
/* A loudness that at least `most` of the bins worth choosing (size .004 or more) reach, as near the most-th loudest
 * as a quarter of an octave tells; 0 when there are fewer. */
float trn_space_least(const float *size, const float *key, int bins, int most);

/* link.cpp, feel: `count` numbers of a frame as a strike has them, into value, before they are put in order.
 * point and beat: whether those parts are done at all. */
void trn_feel(const trn_number *in, int count, const float *octaves, float up, float first, float hard, float gone,
              float dull, int point, float reach, int beat, float turned, float *value);

/* tape.cpp and app.cpp. The loudest sample of a block; the block through the limiter's gain (which goes by step a
 * sample, and is left where it ends) and the soft clip, as stereo floats or as 24-bit samples. */
float trn_peak(const float *left, const float *right, int frames);
float trn_limit(const float *left, const float *right, float *out, int frames, float gain, float step);
float trn_tape(const float *left, const float *right, uint8_t *to, int frames, float gain, float step);

#ifdef __cplusplus
}
#endif

#endif
