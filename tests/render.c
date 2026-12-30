/* Listening examples: a plucked phrase through several settings. render OUTDIR -> 16-bit stereo WAV files */
#include "../src/engine/ikarem.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define FS 44100
#define N (FS * 14)
static float dry[N];
static void pluck(double t, double f, float a) {            /* Karplus-Strong, a neutral dry source */
    int p = (int)(FS / f), s = (int)(t * FS); float *d = malloc(p * 4); unsigned r = 99 + s; float lp = 0;
    for (int i = 0; i < p; i++) { r = r * 1664525u + 1013904223u; lp += .5f * ((int)r / 2147483648.f - lp); d[i] = lp; }
    for (int i = s, k = 0; i < N && i < s + FS * 2; i++) { float x = d[k], y = d[(k + 1) % p]; dry[i] += a * x; d[k] = .4985f * (x + y); k = (k + 1) % p; } free(d); }
static void wav(const char *dir, const char *name, const float *l, const float *r) {
    char p[512]; snprintf(p, sizeof p, "%s/%s.wav", dir, name); FILE *f = fopen(p, "wb"); if (!f) exit(1);
    unsigned h[11] = { 0x46464952, 36 + N * 4, 0x45564157, 0x20746d66, 16, 0x00020001, FS, FS * 4, 0x00100004, 0x61746164, N * 4 }; fwrite(h, 4, 11, f);
    float pk = 0; for (int i = 0; i < N; i++) { short o[2]; float v[2] = { l[i], r[i] }; for (int k = 0; k < 2; k++) { float x = v[k] > 1 ? 1 : v[k] < -1 ? -1 : v[k]; if (fabsf(v[k]) > pk) pk = fabsf(v[k]); o[k] = (short)lrintf(x * 32767); } fwrite(o, 2, 2, f); } fclose(f); printf("%-14s peak %.2f\n", name, pk); }
typedef struct { const char *name; int id[12]; float v[12]; int n; float osc_from, osc_to; } ex_t;
int main(int c, char **v) {
    static float l[N], r[N]; const char *dir = c > 1 ? v[1] : ".";
    static const double nt[] = { 110, 164.8, 220, 261.6, 329.6, 246.9, 196, 146.8 };
    for (int i = 0; i < 8; i++) pluck(.2 + i * .5, nt[i], .55f);
    ex_t e[] = {
        { "1_dry", { IK_MIX }, { 0 }, 1, 0, 0 },
        { "2_300ms_open", { IK_TIME, IK_FB_L, IK_FB_R, IK_MIX }, { 300, .6f, .6f, .65f }, 4, 0, 0 },
        { "3_1200ms_dark", { IK_TIME, IK_FB_L, IK_FB_R, IK_MIX }, { 1200, .65f, .65f, .7f }, 4, 0, 0 },
        { "4_pingpong", { IK_TIME, IK_FB_L, IK_FB_R, IK_MIX, IK_PATH, IK_INPUT }, { 375, .7f, .7f, .7f, 1, 1 }, 6, 0, 0 },
        { "5_wide_mod", { IK_TIME, IK_FB_L, IK_FB_R, IK_MIX, IK_MOD, IK_RATE, IK_PHASE, IK_DIV_R }, { 500, .6f, .6f, .75f, .75f, .45f, 2, 1 }, 8, 0, 0 },
        { "6_series_hold", { IK_TIME, IK_FB_L, IK_FB_R, IK_MIX, IK_PATH, IK_DIV_R }, { 320, .5f, .5f, .7f, 2, 1 }, 6, 4.5f, 9 },
    };
    for (unsigned k = 0; k < sizeof e / sizeof *e; k++) { ikarem_t *d = ik_create(FS); for (int i = 0; i < e[k].n; i++) ik_set(d, e[k].id[i], e[k].v[i]); ik_reset(d); memcpy(l, dry, sizeof l); memcpy(r, dry, sizeof r);
        for (int i = 0; i + 128 <= N; i += 128) { float t = (float)i / FS; ik_set(d, IK_OSC, t >= e[k].osc_from && t < e[k].osc_to); ik_render(d, l + i, r + i, l + i, r + i, 128); } wav(dir, e[k].name, l, r); ik_destroy(d); }
    return 0; }
