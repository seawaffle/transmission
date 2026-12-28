/* The inner loops, in loops.ti.c: plain C without branches so TI's cl6x can software-pipeline them (GCC builds them
 * when cl6x is not installed). */
#ifndef TRANSMISSION_LOOPS_H
#define TRANSMISSION_LOOPS_H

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

#ifdef __cplusplus
}
#endif

#endif
