/* Physical checks of the engine against the data sheets and the manual. gcc -O2 tests/probe.c src/engine/ikarem.c -lm */
#include "../src/engine/ikarem.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define FS 44100
#define FSV 1.0   /* volts at full scale, as FS_V in the engine */
#define SECTIONS 15
#define PI 3.14159265358979
static int fails, only = -1;
static int sec(int i) { return only < 0 || only == i; }   /* sections do not depend on each other: probe N runs one */
static void chk(const char *n, double v, double lo, double hi, const char *u) {
    int ok = v >= lo && v <= hi; fails += !ok;
    printf("%s %-58s %10.4g %-5s [%g .. %g]\n", ok ? "ok  " : "FAIL", n, v, u, lo, hi);
}
static ikarem_t *mk(void) { ikarem_t *e = ik_create(FS); ik_set(e, IK_MOD, 0); ik_set(e, IK_NOISE, 0); ik_set(e, IK_FB_L, 0); ik_set(e, IK_FB_R, 0); ik_set(e, IK_MIX, 1); ik_set(e, IK_DIV_R, 0); return e; }
static float *run(ikarem_t *e, const float *x, int n, int side, int mono) {   /* returns the chosen output; input L (and R if mono) */
    float *o = calloc(n, 4), l[128], r[128];
    for (int i = 0; i < n; i += 128) { int m = n - i < 128 ? n - i : 128;
        for (int k = 0; k < m; k++) { l[k] = x ? x[i + k] : 0; r[k] = mono ? l[k] : 0; }
        ik_render(e, l, r, l, r, m); memcpy(o + i, side ? r : l, m * 4); }
    return o; }
static double tone(const float *x, int a, int n, double f) { double s = 0, c = 0, W = 0; for (int i = 0; i < n; i++) { double w = .5 - .5 * cos(2 * PI * i / n), t = 2 * PI * f * i / FS; s += w * x[a + i] * sin(t); c += w * x[a + i] * cos(t); W += w; } return 2 * sqrt(s * s + c * c) / W; }
static double rms(const float *x, int a, int n) { double s = 0; for (int i = 0; i < n; i++) s += (double)x[a + i] * x[a + i]; return sqrt(s / n); }
static float *sine(double f, double amp, int n) { float *x = malloc(n * 4); for (int i = 0; i < n; i++) x[i] = amp * sin(2 * PI * f * i / FS); return x; }
static double db(double x) { return 20 * log10(x + 1e-30); }
/* steady gain of one pass at f; level in volts peak */
static double gain(double ms, int div, double f, double vpk, int id, double val) {
    ikarem_t *e = mk(); ik_set(e, IK_TIME, ms); ik_set(e, IK_DIV_L, div); if (id >= 0) ik_set(e, id, val);  ik_reset(e);
    int n = FS * 3; float *x = sine(f, vpk / FSV, n), *o = run(e, x, n, 0, 0); double g = tone(o, n - 22050, 22050, f) / (vpk / FSV);
    free(x); free(o); ik_destroy(e); return db(g); }
static double thd(double ms, double f, double vpk, double bias) {
    ikarem_t *e = mk(); ik_set(e, IK_TIME, ms); ik_set(e, IK_BIAS, bias); int n = FS * 4; float *x = sine(f, vpk / FSV, n), *o = run(e, x, n, 0, 0);
    double h1 = tone(o, n - 44100, 44100, f), s = 0; for (int k = 2; k < 8; k++) { double h = tone(o, n - 44100, 44100, k * f); s += h * h; }
    free(x); free(o); ik_destroy(e); return 100 * sqrt(s) / h1; }
/* centroid-free delay: peak of the envelope of a short 700 Hz burst */
static double delay_ms(double ms, int div) {
    ikarem_t *e = mk(); ik_set(e, IK_TIME, ms); ik_set(e, IK_DIV_L, div); ik_reset(e);
    int n = FS * 2; float *x = calloc(n, 4); for (int i = 0; i < 882; i++) x[4410 + i] = .2 * (.5 - .5 * cos(2 * PI * i / 882)) * sin(2 * PI * 700 * i / FS);
    float *o = run(e, x, n, 0, 0); double best = 0; int bi = 0;
    for (int d = 0; d < n - 6000; d++) { double c = 0; for (int i = 0; i < 882; i += 2) c += x[4410 + i] * o[4410 + i + d]; if (c > best) best = c, bi = d; }
    free(x); free(o); ik_destroy(e); return bi * 1000. / FS; }

int main(int argc, char **argv) {
    if (argc > 1 && !strcmp(argv[1], "count")) { printf("%d\n", SECTIONS); return 0; }
    if (argc > 1) only = atoi(argv[1]);
    if (sec(0)) {
    puts("-- time and clock");
    chk("delay at 1200 ms (filters and compander add 1 to 2; real unit: 1)", delay_ms(1200, 0), 1200.3, 1202.5, "ms");
    chk("delay at 500 ms", delay_ms(500, 0), 500.3, 502.5, "ms");
    chk("delay at 160 ms, 1/8 = shortest", delay_ms(160, 2), 80.3, 82.5, "ms");
    { ikarem_t *e = mk(); ik_set(e, IK_TIME, 1200); ik_reset(e); chk("clock at 1200 ms", ik_clock_hz(e, 0), 6815, 6840, "Hz"); ik_set(e, IK_TIME, 160); ik_set(e, IK_DIV_L, 2); ik_reset(e); chk("clock at 80 ms", ik_clock_hz(e, 0), 102000, 102700, "Hz"); ik_destroy(e); }
    }
    if (sec(1)) {
    puts("-- one repeat, small signal 0.2 V, re 400 Hz");
    double fr[] = { 30, 60, 100, 200, 400, 1000, 2000, 2500, 3000, 4000, 5000, 6000 }; double T[] = { 80, 300, 600, 1200 };
    for (int t = 0; t < 4; t++) { double ms = T[t] < 160 ? 160 : T[t]; int dv = T[t] < 160 ? 2 : 0; double r = gain(ms, dv, 400, .2, -1, 0); printf("     %5.0f ms, 400 Hz %+.2f dB |", T[t], r); for (int i = 0; i < 12; i++) printf(" %g:%+.1f", fr[i], gain(ms, dv, fr[i], .2, -1, 0) - r); puts(""); }
    chk("unity through one repeat at 400 Hz, 0.2 Vrms", gain(500, 0, 400, .283, -1, 0), -1.5, 1, "dB");
    }
    if (sec(2)) {
    { double u = gain(500, 0, 500, .05, -1, 0); chk("a quiet repeat is as loud as the dry, 500 Hz", u, -.3, .3, "dB"); double v = gain(500, 0, 500, .05, IK_VOLUME, 6); chk("Volume +6 dB", v - u, 5.9, 6.1, "dB"); }
    puts("-- compander tracking, 400 Hz (out/in, dB)");
    double lo = gain(500, 0, 400, .001, -1, 0), hi = gain(500, 0, 400, .283, -1, 0); chk("gain error at -49 dB against -12 dBm", lo - hi, -1.5, 1.5, "dB");
    }
    if (sec(3)) {
    puts("-- distortion at 400 Hz, so that harmonics pass the filter");
    double V[] = { .05, .2, .5, .775, 1.4 }; for (int i = 0; i < 5; i++) printf("     in %.2f Vrms: THD %.2f %%  gain %+.2f dB\n", V[i], thd(500, 400, V[i] * 1.4142, 0), gain(500, 0, 400, V[i] * 1.4142, -1, 0));
    chk("THD at 0.2 Vrms", thd(500, 400, .283, 0), .2, 2, "%"); chk("bias trim off by 2 V adds distortion", thd(500, 400, .283, 1) / thd(500, 400, .283, 0), 1.5, 50, "x");
    chk("limiter: gain at 1.4 Vrms", gain(500, 0, 400, 1.98, -1, 0), -9, -3.5, "dB");
    }
    if (sec(4)) {
    puts("-- noise (manual: wet -86 dBu, dry -94 dBu)");
    { ikarem_t *e = mk(); ik_set(e, IK_NOISE, 1); int n = FS * 3; float *o = run(e, 0, n, 0, 0); chk("wet noise, idle", db(rms(o, FS, 2 * FS) * FSV / .7746), -90, -84, "dBu"); free(o);
      ik_set(e, IK_MIX, 0); o = run(e, 0, n, 0, 0); chk("dry noise", db(rms(o, FS, 2 * FS) * FSV / .7746), -96, -92, "dBu"); free(o); ik_destroy(e); }
    }
    if (sec(5)) {
    puts("-- feedback");
    { double k[] = { .5, .7, .8, .85, .9, 1 }; for (int i = 0; i < 6; i++) { ikarem_t *e = mk(); ik_set(e, IK_TIME, 300); ik_set(e, IK_FB_L, k[i]); int n = FS * 20; float *x = calloc(n, 4); for (int j = 0; j < 4410; j++) x[j] = .1 * sin(2 * PI * 400 * j / FS); float *o = run(e, x, n, 0, 0); printf("     knob %.2f: level after 2 s %.1f, 8 s %.1f, 18 s %.1f dBFS\n", k[i], db(rms(o, 2 * FS, FS)), db(rms(o, 8 * FS, FS)), db(rms(o, 18 * FS, FS)));
        if (k[i] == .8) chk("knob 0.8 still dies away", db(rms(o, 18 * FS, FS) / rms(o, 2 * FS, FS)), -300, -6, "dB"); if (k[i] == 1) chk("knob 1.0: a 0.1 s burst runs away and stays bounded", db(rms(o, 18 * FS, FS)), -16, -1, "dBFS"); free(x); free(o); ik_destroy(e); } }
    { double sd[] = { 0, 1e-5, 1e-4, 1e-3 }; for (int j = 0; j < 4; j++) { ikarem_t *e = mk(); ik_set(e, IK_NOISE, 1); ik_set(e, IK_OSC, 1); ik_set(e, IK_TIME, 300); int n = FS * 20; float *x = calloc(n, 4); for (int i = 0; i < 8820; i++) x[i] = sd[j] * sin(2 * PI * 400 * i / FS); float *o = run(e, x, n, 0, 0); printf("     hold after a note at %4.0f dBFS:", db(sd[j] + 1e-9)); for (int t = 1; t < 20; t += 3) printf(" %ds %.0f", t, db(rms(o, t * FS, FS / 2))); puts(""); if (j == 2) chk("hold runs away and the limiter holds it", db(rms(o, 19 * FS, FS / 2)), -9, -1, "dBFS"); free(o); free(x); ik_destroy(e); } }
    }
    if (sec(6)) {
    puts("-- routing: click in left only, 200 ms, right output energy per slot");
    for (int p = 0; p < 3; p++) { double en[2][5]; for (int s = 0; s < 2; s++) { ikarem_t *e = mk(); ik_set(e, IK_TIME, 200); ik_set(e, IK_PATH, p); ik_set(e, IK_FB_L, .6); ik_set(e, IK_FB_R, .6); int n = FS * 3 / 2; float *x = calloc(n, 4); for (int j = 0; j < 2000; j++) x[4410 + j] = .1 * sin(2 * PI * 500 * j / FS); float *o = run(e, x, n, s, 0); for (int k = 0; k < 5; k++) en[s][k] = db(rms(o, 4410 + (k + 1) * 8820, 2400)); free(x); free(o); ik_destroy(e); }
        printf("     %-9s L:", p ? p == 1 ? "ping-pong" : "series" : "parallel"); for (int k = 0; k < 5; k++) printf(" %6.1f", en[0][k]); printf("   R:"); for (int k = 0; k < 5; k++) printf(" %6.1f", en[1][k]); puts("");
        if (p == 0) chk("parallel: right stays silent", en[1][1], -400, -110, "dB"); if (p == 1) { chk("ping-pong: 2nd repeat on the right", en[1][1] - en[0][1], 40, 400, "dB"); chk("ping-pong: 3rd back on the left", en[0][2] - en[1][2], 40, 400, "dB"); } if (p == 2) chk("series: right starts at 2 T, level with the left one", en[1][1] - en[0][1], -.5, .5, "dB"); if (p) chk("no dry into the right line (recordings)", en[1][0], -400, -110, "dB"); }
    }
    if (sec(7)) {
    puts("-- dry path and bypass");
    { ikarem_t *e = mk(); ik_set(e, IK_MIX, 0); int n = FS; float *x = sine(1000, .5, n), *o = run(e, x, n, 0, 1); double d = 0; for (int i = FS / 2; i < n; i++) d = fmax(d, fabs(o[i] - x[i])); chk("mix 0 = dry, worst difference", db(d), -400, -90, "dB"); free(o); ik_set(e, IK_BYPASS, 1); ik_set(e, IK_MIX, 1); ik_set(e, IK_TRAILS, 0); o = run(e, x, n, 0, 1); d = 0; for (int i = FS / 2; i < n; i++) d = fmax(d, fabs(o[i] - x[i])); chk("bypass without trails = dry", db(d), -700, -90, "dB"); free(o); free(x); ik_destroy(e); }
    }
    if (sec(8)) {
    puts("-- tone");
    chk("tone 1 low cut at 100 Hz", gain(500, 0, 100, .2, IK_TONE, 1) - gain(500, 0, 100, .2, IK_TONE, .5), -6.5, -3.5, "dB"); chk("tone 1 high boost 2.5 kHz", gain(500, 0, 2500, .2, IK_TONE, 1) - gain(500, 0, 2500, .2, IK_TONE, .5), 4.5, 6.5, "dB");
    chk("60 Hz corner (manual), tone flat, re 400 Hz", gain(500, 0, 60, .2, -1, 0) - gain(500, 0, 400, .2, -1, 0), -3.6, -2.2, "dB");
    }
    if (sec(9)) {
    puts("-- aliases of the simulation: 1100 Hz, a scan in 7 Hz steps (the chips own mirror tone is section 14)");
    for (int t = 0; t < 2; t++) { ikarem_t *e = mk(); ik_set(e, IK_TIME, t ? 300 : 1200); ik_reset(e); int n = FS * 4; float *x = sine(1100, .1, n), *o = run(e, x, n, 0, 0); double h = tone(o, n - 44100, 44100, 1100), w = 0, wf = 0; for (double f = 60; f < 20000; f += 7) { double k = f / 1100; if (fabs(k - round(k)) * 1100 < 12) continue; double v = tone(o, n - 44100, 44100, f); if (v > w) w = v, wf = f; } printf("     strongest at %.0f Hz\n", wf); chk(t ? "worst inharmonic line, 300 ms" : "worst inharmonic line, 1200 ms", db(w / h), -400, -60, "dB"); free(x); free(o); ik_destroy(e); }
    }
    if (sec(10)) {
    puts("-- modulation, in timer counts (32 MHz)");
    for (int sh = 0; sh < 3; sh++) { ikarem_t *e = mk(); ik_set(e, IK_MOD, .5); ik_set(e, IK_SHAPE, sh); ik_set(e, IK_RATE, 1); ik_set(e, IK_PHASE, 2); ik_set(e, IK_TIME, 400); ik_reset(e); double mn[2] = { 1e9, 1e9 }, mx[2] = { 0, 0 }, worst = 0; float z[128] = { 0 }, a[128], b[128];
        for (int i = 0; i < 4000; i++) { ik_render(e, z, z, a, b, 128); double p[2]; for (int k = 0; k < 2; k++) { p[k] = 32e6 / ik_clock_hz(e, k); mn[k] = fmin(mn[k], p[k]); mx[k] = fmax(mx[k], p[k]); } worst = fmax(worst, fabs(p[0] + p[1] - 2 * 1562.5)); }
        chk(sh ? sh == 1 ? "square, +-15 counts" : "random, up to 15" : "sine, +-15 counts", (mx[0] - mn[0]) / 2, sh == 2 ? 11 : 14, 16, "cnt"); chk("180 deg: sides mirror each other", worst, 0, 1.6, "cnt"); ik_destroy(e); }
    { ikarem_t *e = mk(); ik_set(e, IK_MOD, .5); ik_set(e, IK_TIME, 490); ik_set(e, IK_DIV_R, 2); ik_reset(e); double mn[2] = { 1e9, 1e9 }, mx[2] = { 0, 0 }; float z[128] = { 0 }, a[128], b[128]; for (int i = 0; i < 2000; i++) { ik_render(e, z, z, a, b, 128); for (int k = 0; k < 2; k++) { double p = 32e6 / ik_clock_hz(e, k); mn[k] = fmin(mn[k], p); mx[k] = fmax(mx[k], p); } }
        chk("1/4 and 1/8 swing by the same counts (recording 04)", (mx[0] - mn[0]) - (mx[1] - mn[1]), -2, 2, "cnt"); ik_destroy(e); }
    }
    if (sec(11)) { ikarem_t *e = mk(); int n = FS * 4; float *x = sine(400, .5, n), *o = run(e, x, n, 0, 0); double d = 0; for (int i = n - 44100; i < n; i++) d += o[i] / 44100.; puts("-- output DC"); chk("DC left on the repeats", 1000 * fabs(d), 0, .5, "mFS"); free(x); free(o); ik_destroy(e); }
    if (sec(12)) {
    puts("-- filter against a real unit (docs/recordings.md): noise in, tone at full as fitted there, dB re 800 Hz");
    double fq[] = { 600, 1000, 1300, 1600, 2000, 2300, 2600, 3000, 3400 }, rec[2][9] = { { -.2, -.2, -1.4, -3.2, -6.4, -9.4, -12.6, -17.9, -23.8 }, { 0, -.2, -1.2, -2.5, -5.6, -8.4, -11.2, -16.3, -22.1 } }, w = 0, ms = 0;
    for (int d = 0; d < 2; d++) { ikarem_t *e = mk(); ik_set(e, IK_TIME, 490); ik_set(e, IK_DIV_L, d ? 2 : 0); ik_set(e, IK_TONE, 1); ik_reset(e); int n = FS * 8, dl = (int)((d ? 245.9 : 490.9) * FS / 1000); float *x = calloc(n, 4); unsigned r = 1; double p1 = 0; for (int i = 0; i < n; i++) { r = r * 1664525u + 1013904223u; p1 += .1 * ((int)r / 2147483648. * .1 - p1); x[i] = p1; }
        float *o = run(e, x, n, 0, 0); double g[10]; for (int j = 0; j < 10; j++) { double fc = j ? fq[j - 1] : 800, a = 0, c = 0; for (int q = FS; q + 2048 + dl < n; q += 2048) for (int h = -1; h < 2; h++) { double t = tone(o, q + dl, 2048, fc + h * 25); a += t * t; t = tone(x, q, 2048, fc + h * 25); c += t * t; } g[j] = 10 * log10(a / c); }
        printf("     %s:", d ? "245 ms" : "490 ms"); for (int j = 0; j < 9; j++) { double er = g[j + 1] - g[0] - rec[d][j]; printf(" %g:%+.1f(%+.1f)", fq[j], g[j + 1] - g[0], rec[d][j]); if (fabs(er) > w) w = fabs(er); ms += er * er / 18; } puts(""); free(x); free(o); ik_destroy(e); }
    chk("rms difference from the real pedal, 0.6 to 3.4 kHz", sqrt(ms), 0, .5, "dB"); chk("largest difference", w, 0, 1, "dB");
    puts("-- low notes"); for (int j = 0; j < 2; j++) { double q[] = { 82, 220 }; double t = thd(500, q[j], .283, 0); printf("     %g Hz at 0.2 Vrms: THD %.1f %%\n", q[j], t); if (!j) chk("a low E stays clean", t, 0, 3, "%"); }
    }
    if (sec(14)) {
    puts("-- the chips' mirror tone, at clock - f (real: file 01 holds more there than this, docs/recordings.md)");
    double fq[] = { 1100, 2000 }; for (int j = 0; j < 2; j++) { ikarem_t *e = mk(); ik_set(e, IK_TIME, 1200); ik_reset(e); int n = FS * 4; float *x = sine(fq[j], .1, n), *o = run(e, x, n, 0, 0); double m = ik_clock_hz(e, 0) - fq[j], v = db(tone(o, n - 44100, 44100, m) / tone(o, n - 44100, 44100, fq[j])); char s[64]; snprintf(s, sizeof s, "%.0f Hz at 1200 ms: mirror at %.0f Hz", fq[j], m); chk(s, v, -60, j ? -25 : -40, "dB"); free(x); free(o); ik_destroy(e); }
    }
    if (sec(13)) {
    puts("-- what a change of filter, limiter or routing must not move");
    double a = gain(500, 0, 250, .05, IK_FILTER, 2500), b = gain(500, 0, 250, .05, IK_FILTER, 8000); chk("Filter leaves the level alone at 250 Hz, 2500 against 8000 Hz", a - b, -.2, .2, "dB");
    chk("a -6 dBFS peak is hardly squashed", gain(500, 0, 500, .5 * FSV, -1, 0), -1, .3, "dB");
    { ikarem_t *e = mk(); ik_set(e, IK_MIX, .7); int n = FS * 2; float *x = sine(500, .035, n); for (int i = FS; i < n; i++) x[i] = 0; float *o = run(e, x, n, 0, 1); chk("Mix 0.7: repeats level with the dry (manual)", db(tone(o, FS + 4410, 13230, 500) / tone(o, 4410, 13230, 500)), -.6, .6, "dB"); free(x); free(o); ik_destroy(e); }
    { double g[2]; for (int q = 0; q < 2; q++) { ikarem_t *e = mk(); ik_set(e, IK_TIME, 300); if (q) { ik_set(e, IK_OSC, 1); ik_set(e, IK_OSC_TRIM, 0); } else ik_set(e, IK_FB_L, 1); int n = FS * 7; float *x = calloc(n, 4); for (int i = 0; i < FS / 3; i++) x[i] = .001 * sin(2 * PI * 500 * i / FS); float *o = run(e, x, n, 0, 0); g[q] = db(rms(o, 5 * FS, FS)); free(x); free(o); ik_destroy(e); } chk("Hold at the lowest trim is not under Feedback at full", g[1] - g[0], -.5, 30, "dB"); }
    chk("BBD Bias is alive at 0.2: distortion", thd(500, 400, .283, .2) / thd(500, 400, .283, 0), 1.3, 20, "x"); { double g[2]; for (int q = 0; q < 2; q++) { ikarem_t *e = mk(); ik_set(e, IK_TIME, 300); ik_set(e, IK_FB_L, .72); ik_set(e, IK_FILTER, q ? 8000 : 2500); ik_reset(e); int n = FS * 9; float *x = calloc(n, 4); unsigned r = 5; double lp = 0; for (int i = 0; i < FS / 3; i++) { r = r * 1664525u + 1013904223u; lp += .1 * ((int)r / 2147483648. - lp); x[i] = .01 * lp; } float *o = run(e, x, n, 0, 0); g[q] = db(rms(o, 7 * FS, FS) / rms(o, 3 * FS, FS)); free(x); free(o); ik_destroy(e); } chk("Feedback 0.72 dies away at Filter 2500", g[0], -60, -4, "dB"); chk("Feedback 0.72 dies away at Filter 8000", g[1], -60, -4, "dB"); }
    { double pk = 0; for (int q = 0; q < 6; q++) { double vo[] = { 3, 5, 6, 12, 0, 0 }, dr[] = { 0, 0, -6, 0, -12, 0 }; ikarem_t *e = mk(); ik_set(e, IK_MIX, .7); ik_set(e, IK_FB_L, .9); ik_set(e, IK_VOLUME, vo[q]); ik_set(e, IK_LEVEL, dr[q]); int n = FS * 4; float *x = sine(300, .9, n), *o = run(e, x, n, 0, 1); for (int i = 0; i < n; i++) pk = fmax(pk, fabs(o[i])); free(x); free(o); ik_destroy(e); } chk("nothing goes over full scale, Volume and Drive at their worst", pk, 0, 1, "FS"); }
    { ikarem_t *e = mk(); ik_set(e, IK_TEMPO, 1); double w[][3] = { { 45, 2, 666.67 }, { 45, 1, 1000 }, { 30, 2, 1000 }, { 40, 0, 750 }, { 120, 1, 375 }, { 200, 2, 150 } }, d = 0; for (int q = 0; q < 6; q++) { ik_set_bpm(e, w[q][0]); ik_set(e, IK_DIV_L, w[q][1]); d = fmax(d, fabs(ik_delay_ms(e, 0) - w[q][2])); } chk("Tempo = Clock gives the true note, slow tempos included", d, 0, .1, "ms"); ik_destroy(e); }
    { ikarem_t *e = mk(); ik_set(e, IK_NOISE, 1); ik_set(e, IK_BYPASS, 1); ik_set(e, IK_TRAILS, 0); ik_set(e, IK_LEVEL, -12); float *o = run(e, 0, FS, 0, 0); chk("bypass without trails is silent", db(rms(o, FS / 2, FS / 2)), -700, -150, "dBFS"); free(o); ik_destroy(e); }
    chk("BBD Bias at 0.3 keeps the level", gain(500, 0, 400, .283, IK_BIAS, .3) - gain(500, 0, 400, .283, -1, 0), -.5, .3, "dB");
    }
    printf("%s, %d failed\n", fails ? "FAILED" : "PASS", fails); return fails != 0;
}
