/* Random knobs, loud and broken input: output stays finite and bounded, and the engine recovers. */
#include "../src/engine/ikarem.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static unsigned s = 7; static unsigned r(void) { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
static float u(void) { return (r() & 0xffffff) / 16777216.0f; }
static int bad(float x) { union { float f; unsigned u; } v; v.f = x; return (v.u & 0x7f800000u) == 0x7f800000u; }
int main(int c, char **v) {
    if (c > 1) s = atoi(v[1]) * 2654435761u + 1;
    ikarem_t *e = ik_create(44100); float l[128], q[128], pk = 0; long blocks = c > 2 ? atol(v[2]) : 150000;
    for (long b = 0; b < blocks; b++) {
        if (r() % 20 == 0) { int id = r() % IK_COUNT; const ik_param_t *p = &IK_INFO[id]; ik_set(e, id, r() % 4 == 0 ? (r() & 1 ? p->min : p->max) : p->min + u() * (p->max - p->min)); }
        if (r() % 500 == 0) ik_set_bpm(e, u() * 500);
        float g = r() % 3 ? 1 : 0; for (int i = 0; i < 128; i++) { l[i] = g * (2 * u() - 1); q[i] = g * (r() & 1 ? 1 : -1); }
        int poison = r() % 20000 == 0; if (poison) { union { unsigned u; float f; } n = { 0x7fc00000u }; l[5] = n.f; }
        ik_render(e, l, q, l, q, 128);
        for (int i = 0; i < 128; i++) { if (bad(l[i]) || bad(q[i])) { if (!poison) { printf("not finite, block %ld\n", b); return 1; } } else { float a = l[i] < 0 ? -l[i] : l[i]; if (a > pk) pk = a; } }
        if (!poison && pk > 1.01) { printf("too loud %f block %ld\n", pk, b); return 1; }
    }
    ik_reset(e); ik_set(e, IK_NOISE, 0); ik_set(e, IK_FB_L, 0); ik_set(e, IK_FB_R, 0); ik_set(e, IK_OSC, 0); memset(l, 0, sizeof l); memset(q, 0, sizeof q);
    for (int b = 0; b < 4000; b++) { memset(l, 0, sizeof l); memset(q, 0, sizeof q); ik_render(e, l, q, l, q, 128); }
    float m = 0; for (int i = 0; i < 128; i++) m = l[i] > m ? l[i] : m; printf("fuzz ok, peak %.2f, silence %g\n", pk, m); ik_destroy(e); return m > 1e-4f; }
