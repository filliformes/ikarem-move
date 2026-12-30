/* engine driven by the dry stabs of file 04, one compander time and one level per run */
#include "trial.c"
#include <stdio.h>
int main(int c, char **v) { static float in[1<<20], l[1<<20], r[1<<20]; FILE *f = fopen(v[1], "rb"); int n = fread(in, 4, 1<<20, f); n = n > 270000 ? 270000 : n; fclose(f); float tau = atof(v[3]), lev = atof(v[4]), te = atof(v[5]); (void)c;
    ikarem_t *e = ik_create(44100); e->comp_a = 1 - expf(-1 / (tau * 1e-3f * 44100)); e->exp_a = 1 - expf(-1 / (te * 1e-3f * 44100)); ik_set(e, IK_TIME, 490.f); ik_set(e, IK_DIV_R, 2); ik_set(e, IK_FB_L, 0); ik_set(e, IK_FB_R, 0); ik_set(e, IK_MIX, 1); ik_set(e, IK_MOD, 0); ik_set(e, IK_TONE, .75f); ik_set(e, IK_LEVEL, lev); LIM = atof(v[6]);
    for (int i = 0; i + 16 <= n; i += 16) ik_render(e, in + i, in + i, l + i, r + i, 16); f = fopen(v[2], "wb"); fwrite(l, 4, n, f); fwrite(r, 4, n, f); fclose(f); return 0; }
