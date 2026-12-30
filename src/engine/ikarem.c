/* Ikarem engine. Author: Filliformes. License: MIT.
 *
 * One side:  mixer (dry + feedback) -> SA571 compressor -> diode limiter -> 8-pole low-pass -> 4 x MN3005 on one clock
 *            -> 10-pole low-pass -> SA571 expander -> tilt -> feedback pot, mix pot
 *            The limiter clips the overshoot of attacks and bounds self-oscillation.
 * Signals are volts. 1.0 at the interface = FS_V volts peak.
 * Tags: [read] on the board or in a data sheet, [derived] computed from those, [unsure]/[choice] nobody published it.
 */
#include "ikarem.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

const ik_param_t IK_INFO[IK_COUNT] = {
#define X(id,k,l,a,b,d,s,e) {k,l,a,b,d,s,e},
    IK_PARAMS(X)
#undef X
};

#define PI_F      3.14159265358979f
#define FS_V      1.0f        /* V peak at full scale. Set so that loud playing (-4 dBFS peaks) hardly squashes the repeats, as in the recordings, while the
                               * attacks still meet the limiter [measured, weak]. Drive moves it */
#define BEND      0.90f       /* not in the circuit: the effect's output bends from here to full scale instead of clipping */
#define CTL       16          /* control period in samples: 0.36 ms */
/* MN3005 */
#define CELLS     2048        /* [read] 4096 stages = 2048 samples; delay = 2048 / f_clock per chip */
#define CHIPS     4           /* [read] per side */
#define BBD_A2    0.005f      /* 1/V, fitted to the THD curve (tools/mn3005_fit.py), 8 % rms */
#define BBD_CLIP  2.6f        /* V at the input [read]: the DC curve saturates at 3.03 V out, gain 1.15 to 1.22 */
#define BBD_NOISE 0.385e-3f   /* V rms per sample and chip [derived]: 0.2 mV A-weighted at 100 kHz (75 dB typ) */
#define MCU_HZ    32.0e6f     /* [read] STM32L151 timer: the clock period is a whole number of these */
#define FCLK_MIN  5.0e3f
#define FCLK_MAX  130.0e3f
/* SA571 */
#define COMP_K    1.428571f   /* 1/V [read]: 2 R3/(R1 R2 IB), unity at 0.7 V average = 0 dBm */
#define COMP_BIAS 0.5e-3f     /* V [read]: 50 nA rectifier bias current in R1 = 10k */
#define COMP_TAU  47.0e-3f    /* s: 10k x C_RECT [read law]; 4.7 uF [measured, loosely: 33 to 100 ms fit the attacks of real echoes alike] */
#define CELL_A2   0.0091f     /* 1/V [read]: 0.5 % second harmonic at 0 dBm, untrimmed */
#define EXP_NOISE 20.0e-6f    /* V rms in 20 kHz [read] */
#define OP_NOISE  33.0e-6f    /* V rms [derived]: what is left of the -86 dBu wet noise in the manual, after the loop */
#define MIX_NOISE 3.0e-6f     /* V rms at the loop's mixer [derived]: 7 nV/rtHz of the RC4558 over 20 kHz, gain of 3 */
#define DRY_NOISE 15.5e-6f    /* V rms [read]: -94 dBu */
#define RAIL      5.5f        /* V peak, op-amps on a 15 V supply [unsure] */
#define LIMIT     1.0f        /* V peak [derived]: diodes biased by 27k / 1.5k dividers on 15 V: 0.39 V + 0.6 V. After the compressor: that place
                               * and value halve the error on the attacks of real echoes (docs/recordings.md) [measured] */
/* the rest */
#define FB_MAX    1.18f       /* [choice] knob at full must run away (manual), short notes included; sounds build up from about 0.8 (Tone at noon) */
#define MAKEUP    1.105f      /* the 8 gain trims [read]: with makeup_for(), a quiet repeat comes back at the level of the dry */
#define HP_HZ     30.6f       /* [choice] the manual's 60 Hz applied to the repeats, two coupling poles; the one before the expander counts twice in dB, so
                               * three equal losses give the manual's 60 Hz: 60*sqrt(2^(1/3)-1) */
#define STAGE_Q   0.587f      /* [measured] */
#define DCB_HZ    5.0f        /* output coupling: takes away the DC the gain cell's x^2 leaves */
#define TILT_HZ   440.0f      /* [measured] with the 60 Hz corner below; 440 to 520 fit about as well */
#define TILT_G    2.0f        /* [unsure] +-6 dB at the ends */
#define MOD_MAX   30.0f       /* timer counts, +- at full depth [choice]; 3.8 to 17 seen on a real unit, equal on both sides whatever the division [measured] */
#define RATE_LO   0.10f       /* Hz [choice] */
#define RATE_HI   8.0f

typedef struct { float b0, b1, b2, a1, a2; } bqc_t;
typedef struct { float z1, z2; } bq_t;
typedef struct { float buf[CELLS]; float o1, o2; } chip_t;

typedef struct {
    bq_t pre[4], post[5];
    chip_t chip[CHIPS];
    int pos;                              /* shared by the four chips: same clock */
    float x1, x2, x3, ph, hold, y0, y1, y2;   /* sampler and 4-point BLEP */
    float hp1, hp2, comp, expa, tilt, dcb;
    float dt, w0, w1, w2;                 /* clock ticks per sample, charge-transfer weights */
    float lclk;                           /* log clock, smoothed */
    float lfo;                            /* phase 0..1 */
    uint32_t cyc;
    float wet;                            /* loop output of the previous sample */
    float clk_hz, ms;
} side_t;

struct ikarem {
    float p[IK_COUNT], fs, bpm;
    side_t s[2];
    bqc_t lp;                             /* the nine filter stages are alike */
    float filt_now, makeup, comp_a, hp_a, dcb_a, k_ctl, k_sm;
    /* smoothed gains */
    float g_dry, g_wet, g_in, on, bend, tail, fbl, fbr, cross_lr, cross_rl, tone, drive, offset, sm_in_r, mono;
    int ctl;
    uint32_t rng;
};

/* ---------- small parts ---------- */
static inline float clampf(float x, float a, float b) { return x < a ? a : x > b ? b : x; }
static inline int bad(float x) { union { float f; uint32_t u; } v; v.f = x; return (v.u & 0x7f800000u) == 0x7f800000u; }
static inline uint32_t rnd(ikarem_t *e) { uint32_t r = e->rng; r ^= r << 13; r ^= r >> 17; r ^= r << 5; return e->rng = r; }
/* triangular noise, variance 1 */
static inline float noise1(ikarem_t *e) {
    uint32_t r = rnd(e);
    return ((float)(int)(r & 0xffff) - (float)(int)(r >> 16)) * (2.449490f / 65536.0f);
}
/* exact below BEND, then tanh up to 1 */
static inline float bend(float x) {
    float a = x < 0 ? -x : x;
    if (a <= BEND) return x;
    a = BEND + (1.0f - BEND) * tanhf((a - BEND) / (1.0f - BEND));
    return x < 0 ? -a : a;
}
/* order-8 knee: x/(1+(x/c)^8)^(1/8) */
static inline float knee(float x, float c) {
    float a = x < 0 ? -x : x;
    if (a < 0.35f * c) return x;          /* under 3e-5 of gain */
    if (a > 8.0f * c) return x < 0 ? -c : c;
    float r = x / c; r *= r; r *= r; r *= r;
    return x / sqrtf(sqrtf(sqrtf(1.0f + r)));
}
/* rounder, order-4: a diode limiter */
static inline float diodes(float x) {
    float a = x < 0 ? -x : x;
    if (a < 0.1f) return x;
    if (a > 100.0f * LIMIT) return x < 0 ? -LIMIT : LIMIT;
    float r = x / LIMIT; r *= r; r *= r;
    return x / sqrtf(sqrtf(1.0f + r));
}
/* order-16 knee: the MN3005's window is harder than an op-amp's rail */
static inline float window(float x) {
    float a = x < 0 ? -x : x;
    if (a < 0.6f * BBD_CLIP) return x;
    if (a > 6.0f * BBD_CLIP) return x < 0 ? -BBD_CLIP : BBD_CLIP;
    float r = x / BBD_CLIP; r *= r; r *= r; r *= r; r *= r;
    return x / sqrtf(sqrtf(sqrtf(sqrtf(1.0f + r))));
}
static inline float bq(bq_t *s, const bqc_t *c, float x) {
    float y = c->b0 * x + s->z1;
    s->z1 = c->b1 * x - c->a1 * y + s->z2;
    s->z2 = c->b2 * x - c->a2 * y;
    return y;
}
/* Two-pole Sallen-Key follower: nine alike, 4 before the chips and 5 after. Corner and Q fitted to a real unit's
 * echoes at 246, 274 and 490 ms within 0.2 to 0.4 dB (docs/recordings.md) [measured] */
static void stage(bqc_t *c, float hz, float fs) {
    float k = tanf(PI_F * hz / fs), n0 = 1.0f / (1.0f + k / STAGE_Q + k * k);
    c->b0 = c->b2 = k * k * n0; c->b1 = 2.0f * c->b0;
    c->a1 = 2.0f * (k * k - 1.0f) * n0;
    c->a2 = (1.0f - k / STAGE_Q + k * k) * n0;
}
/* what the trims undo: the nine stages' loss at 250 Hz, twice, since it all sits between compressor and expander.
 * 250 Hz is where the loop builds up first, so Feedback keeps its range whatever the Filter */
static float makeup_for(float hz) {
    float r = 250.0f / hz, a = 1.0f - r * r, m = a * a + r * r / (STAGE_Q * STAGE_Q);
    m *= m * m; m *= m * m;                                   /* ^9 */
    return MAKEUP * m;
}
/* charge-transfer loss a = N*eps per chip, read off the Gi-fi curves at 10, 40 and 100 kHz */
static float cti(float hz) {
    if (hz <= 10e3f) return 0.067f;
    if (hz <= 40e3f) return 0.067f + (0.159f - 0.067f) * log2f(hz / 10e3f) * 0.5f;
    if (hz <= 100e3f) return 0.159f + (0.080f - 0.159f) * log2f(hz / 40e3f) / 1.321928f;
    return 0.080f;
}

/* ---------- control ---------- */
static float lfo_value(int shape, float ph, uint32_t cyc, uint32_t seed) {
    if (shape == 0) return sinf(2.0f * PI_F * ph);
    if (shape == 1) return ph < 0.5f ? 1.0f : -1.0f;
    uint32_t h = (cyc + seed) * 2654435761u; h ^= h >> 15; h *= 2246822519u; h ^= h >> 13;
    return (float)(int32_t)h * (1.0f / 2147483648.0f);
}
static float base_ms(const ikarem_t *e, int side) {
    static const float DIV[3] = { 1.0f, 0.75f, 0.5f };
    const float div = DIV[(int)e->p[side ? IK_DIV_R : IK_DIV_L]];
    if (e->p[IK_TEMPO] > 0.5f && e->bpm > 1.0f) {             /* the note itself is kept, or halved until the chips can hold it */
        float ms = 60000.0f / e->bpm * div;
        while (ms > 1200.0f) ms *= 0.5f;
        while (ms < 80.0f) ms *= 2.0f;
        return ms;
    }
    return e->p[(side && e->p[IK_SYNC] > 0.5f) ? IK_TIME_R : IK_TIME] * div;
}
static void set_clock(side_t *s, float hz, float fs) {
    hz = clampf(hz, FCLK_MIN, FCLK_MAX);
    float count = floorf(MCU_HZ / hz + 0.5f);              /* timer counts */
    hz = MCU_HZ / count;
    s->clk_hz = hz; s->dt = hz / fs;
    float a = cti(hz), g = 1.0f / (1.0f + a + 0.5f * a * a);
    s->w0 = g; s->w1 = a * g; s->w2 = 0.5f * a * a * g;
}
static void control(ikarem_t *e, int snap) {
    const float *p = e->p;
    const int split = p[IK_SYNC] > 0.5f;
    static const float PH[3] = { 0.0f, 0.25f, 0.5f };
    if (p[IK_FILTER] != e->filt_now) {                       /* glides, so a jump does not click */
        float d = p[IK_FILTER] - e->filt_now;
        e->filt_now = snap || (d < 1.0f && d > -1.0f) ? p[IK_FILTER] : e->filt_now + d * e->k_ctl;
        stage(&e->lp, e->filt_now, e->fs);
        e->makeup = makeup_for(e->filt_now);
    }
    for (int i = 0; i < 2; i++) {
        side_t *s = &e->s[i];
        const int own = i && split;
        float rate = RATE_LO * powf(RATE_HI / RATE_LO, p[own ? IK_RATE_R : IK_RATE]);
        float depth = MOD_MAX * p[own ? IK_MOD_R : IK_MOD];
        int shape = (int)p[own ? IK_SHAPE_R : IK_SHAPE];
        s->lfo += rate * CTL / e->fs;
        if (s->lfo >= 1.0f) { s->lfo -= 1.0f; s->cyc++; }
        if (i && !split) { s->lfo = e->s[0].lfo; s->cyc = e->s[0].cyc; }     /* locked */
        float ph = s->lfo, sign = 1.0f; uint32_t cyc = s->cyc;
        if (i) {
            int k = (int)p[IK_PHASE];
            if (shape == 2) { if (k == 2) sign = -1.0f; else if (k == 1) { ph -= 0.25f; if (ph < 0) { ph += 1; cyc--; } } }
            else { ph += PH[k]; if (ph >= 1.0f) ph -= 1.0f; }
        }
        s->ms = base_ms(e, i);
        float target = logf(CHIPS * CELLS * 1000.0f / s->ms);
        if (snap) s->lclk = target;
        s->lclk += (target - s->lclk) * e->k_ctl;
        set_clock(s, MCU_HZ / (MCU_HZ * expf(-s->lclk) + sign * depth * lfo_value(shape, ph, cyc, own ? 77u : 0u)), e->fs);
    }
}

/* ---------- audio ---------- */
/* the four chips, once per clock period; x is the input voltage around the bias point */
static inline float bbd_tick(ikarem_t *e, side_t *s, float x, float off, float dc, float iq, float nz) {
    int w = s->pos;
    for (int k = 0; k < CHIPS; k++) {
        chip_t *c = &s->chip[k];
        float v = x + off;
        float o = c->buf[w];
        c->buf[w] = (window(v + BBD_A2 * v * v) - dc) * iq;
        x = s->w0 * o + s->w1 * c->o1 + s->w2 * c->o2;         /* charge left behind joins the next samples */
        c->o2 = c->o1; c->o1 = o;
    }
    s->pos = (w + 1) & (CELLS - 1);
    return x + nz * noise1(e);                                /* four chips' noise, added at the last output */
}
/* continuous-time side of the BBD: cubic sampling at each tick, held output with a 4-point BLEP (Gabrielli 2025) */
static inline float bbd_run(ikarem_t *e, side_t *s, float x, float off, float dc, float iq, float nz) {
    float c0 = 0, c1 = 0, c2 = 0, c3 = 0, dt = s->dt, inv = 1.0f / dt;
    const float a = s->x3, b = s->x2, c = s->x1, d = x;       /* sample between b and c */
    s->ph += dt;
    while (s->ph >= 1.0f) {
        float q = (s->ph - 1.0f) * inv, t = 1.0f - q;          /* q: time since the tick, in samples */
        float t1 = t + 1.0f, u = t - 1.0f, u2 = t - 2.0f;
        float xi = -a * t * u * u2 * (1 / 6.f) + b * t1 * u * u2 * 0.5f - c * t1 * t * u2 * 0.5f + d * t1 * t * u * (1 / 6.f);
        float o = bbd_tick(e, s, xi, off, dc, iq, nz), h = o - s->hold, q2 = q * q;
        s->hold = o;
        c0 += h * (q2 * (q2 * (1 / 24.f) - 1 / 12.f));
        c1 += h * (q2 * (-q2 * 0.125f + q * (1 / 6.f) + 0.5f) - 1 / 24.f);
        c2 += h * (q2 * (q2 * 0.125f - q * (1 / 3.f) - 0.25f) + q - 0.5f);
        c3 += h * (q2 * (-q2 * (1 / 24.f) + q * (1 / 6.f) - 1 / 6.f) + 1 / 24.f);
        s->ph -= 1.0f;
    }
    s->x3 = b; s->x2 = c; s->x1 = x;
    float out = s->y0 + c0;
    s->y0 = s->y1 + c1; s->y1 = s->hold + c2 + s->y2; s->y2 = c3;
    return out;
}
/* SA571 as compressor: the gain cell and rectifier listen to the output, so K*(avg+b)*|y| = |x| with avg containing y */
static inline float compress(float *st, float a, float x) {
    float ax = x < 0 ? -x : x, base = COMP_K * ((1.0f - a) * *st + COMP_BIAS), q = COMP_K * a;
    float y = 2.0f * ax / (base + sqrtf(base * base + 4.0f * q * ax));
    y = knee(y, RAIL);
    *st += a * (y - *st);                  /* y is |output| here */
    y = x < 0 ? -y : y;
    return y - CELL_A2 * y * y;
}
static inline float expand(float *st, float a, float mk, float x) {
    *st += a * ((x < 0 ? -x : x) - *st);
    return knee(mk * COMP_K * (*st + COMP_BIAS) * (x + CELL_A2 * x * x), RAIL);
}
/* first-order tilt around TILT_HZ: highs x g, lows / g */
static inline float tilt(float *st, float c, float g, float ig, float x) {
    *st += c * (x - *st);
    return g * (x - *st) + ig * *st;
}

void ik_render(ikarem_t *e, const float *il, const float *ir, float *ol, float *or_, int n) {
    const float *p = e->p;
    const float ks = e->k_sm;
    const int path = (int)p[IK_PATH], byp = p[IK_BYPASS] > 0.5f, trails = p[IK_TRAILS] > 0.5f, tone_out = p[IK_TONE_POS] > 0.5f;
    /* mix pot: the manual puts 50/50 at 2 o'clock = 0.7 of the travel */
    float m = powf(p[IK_MIX], 1.9434f);
    const float vol = powf(10.0f, p[IK_VOLUME] * 0.05f);                   /* not on the pedal */
    const float t_dry = byp ? 1.0f : (1.0f - m) * vol, t_wet = byp && !trails ? 0.0f : m * vol, t_in = byp ? 0.0f : 1.0f,
                t_on = byp && !trails ? 0.0f : 1.0f;                              /* true bypass: not even the dry path's hiss */
    const float hold = FB_MAX * (1.0f + 0.6f * p[IK_OSC_TRIM]);                       /* internal trims; never under the knob at full: the manual says "maximize" */
    const int osc = p[IK_OSC] > 0.5f && !byp;
    const float gl = osc ? hold : FB_MAX * p[IK_FB_L], gr = osc ? hold : FB_MAX * p[IK_FB_R];
    const float t_fbl = path == 1 ? 0 : gl, t_fbr = path == 1 ? 0 : gr;
    const float t_lr = path == 0 ? 0 : gl,   /* one switch serves both, so both take the signal after the Feedback L pot */
                 t_rl = path == 1 ? gr : 0;
    const float t_tone = powf(TILT_G, 2.0f * p[IK_TONE] - 1.0f), t_drv = powf(10.0f, p[IK_LEVEL] * 0.05f);
    /* the limiter keeps the signal within 1 V of a 2.6 V window: misbias is heard from about 1.5 V */
    const float t_off = p[IK_BIAS] > 0.001f ? 1.45f + 0.70f * p[IK_BIAS] : 0.0f, t_mono = p[IK_INPUT] > 0.5f || path != 0 ? 1.0f : 0.0f;   /* ping-pong and series feed the left line only [measured] */
    const float nz = (p[IK_NOISE] > 1e-6f ? p[IK_NOISE] : 1e-6f);          /* never exactly 0: keeps denormals away */
    const float n_mix = nz * MIX_NOISE, n_op = nz * OP_NOISE, n_bbd = nz * BBD_NOISE * 2.0f, n_exp = nz * EXP_NOISE, n_dry = nz * DRY_NOISE;
    const float tc = 1.0f - expf(-2.0f * PI_F * TILT_HZ / e->fs);

    for (int i = 0; i < n; i++) {
        if (e->ctl-- <= 0) { control(e, 0); e->ctl = CTL - 1; }
#define SM(v,t) (v) += ks * ((t) - (v))
        SM(e->g_dry, t_dry); SM(e->g_wet, t_wet); SM(e->g_in, t_in); SM(e->on, t_on); SM(e->fbl, t_fbl); SM(e->fbr, t_fbr);
        SM(e->cross_lr, t_lr); SM(e->cross_rl, t_rl); SM(e->tone, t_tone); SM(e->drive, t_drv); SM(e->offset, t_off); SM(e->mono, t_mono);
        const float dl = il[i], dr = ir[i], v = FS_V * e->drive * e->g_in;
        const float sl = dl + e->mono * 0.5f * (dr - dl), sr = dr * (1.0f - e->mono);
        const float wl = e->s[0].wet, wr = e->s[1].wet;
        const float in[2] = { v * sl + e->fbl * wl + e->cross_rl * wr, v * sr + e->fbr * wr + e->cross_lr * wl };
        float out[2];
        const float g = e->tone, ig = 1.0f / g, off = e->offset;
        const float dc = window(off + BBD_A2 * off * off), iq = 1.0f / (1.0f + 2.0f * BBD_A2 * off);   /* iq: the gain trim again */
        for (int k = 0; k < 2; k++) {
            side_t *s = &e->s[k];
            float x = knee(in[k] + n_mix * noise1(e), RAIL);
            s->hp1 += e->hp_a * (x - s->hp1); x -= s->hp1;
            x = diodes(compress(&s->comp, e->comp_a, x));        /* clips the overshoot of the attack */
            for (int j = 0; j < 4; j++) x = bq(&s->pre[j], &e->lp, x);
            x = bbd_run(e, s, x, off, dc, iq, n_bbd);
            for (int j = 0; j < 5; j++) x = bq(&s->post[j], &e->lp, x);
            s->hp2 += e->hp_a * (x - s->hp2); x -= s->hp2;
            x = expand(&s->expa, e->comp_a, e->makeup, x) + n_exp * noise1(e);
            s->dcb += e->dcb_a * (x - s->dcb); x -= s->dcb;
            float y = tilt(&s->tilt, tc, g, ig, x);
            s->wet = tone_out ? x : y;
            out[k] = y;
        }
        const float ov = 1.0f / (FS_V * e->drive);
        const float nd = ov * e->on * n_dry;
        const float pl = ov * e->g_wet * (out[0] + n_op * noise1(e)), pr = ov * e->g_wet * (out[1] + n_op * noise1(e));
        const float yl = e->g_dry * dl + pl + nd * noise1(e), yr = e->g_dry * dr + pr + nd * noise1(e);
        /* bend instead of clip while the repeats are heard or the dry is raised; the dry alone stays exact */
        const float al = fabsf(pl), ar = fabsf(pr), am = al > ar ? al : ar;
        e->tail = am > e->tail ? am : e->tail * 0.9998f;
        if (e->tail > 0.003f || e->g_dry > 1.0001f) e->bend = 1.0f; else SM(e->bend, 0.0f);
        ol[i] = yl + e->bend * (bend(yl) - yl);
        or_[i] = yr + e->bend * (bend(yr) - yr);
    }
    if (bad(e->s[0].wet) || bad(e->s[1].wet) || bad(e->s[0].comp) || bad(e->s[1].comp) || bad(e->s[0].hold) || bad(e->s[1].hold)
        || bad(e->s[0].hp1) || bad(e->s[1].hp1) || bad(e->tail)) {
        ik_reset(e);
        memset(ol, 0, (size_t)n * sizeof *ol); memset(or_, 0, (size_t)n * sizeof *or_);
    }
}

/* ---------- life cycle ---------- */
void ik_reset(ikarem_t *e) {
    memset(e->s, 0, sizeof e->s);
    e->rng = 0x1234567u; e->ctl = 0;
    e->g_dry = 1; e->g_wet = 0; e->g_in = 1; e->on = 1; e->bend = 0; e->tail = 0; e->fbl = e->fbr = e->cross_lr = e->cross_rl = 0;
    e->tone = 1; e->drive = 1; e->offset = 0; e->mono = 0;
    control(e, 1);
}
ikarem_t *ik_create(float fs) {
    ikarem_t *e = (ikarem_t *)calloc(1, sizeof *e);
    if (!e) return 0;
    e->fs = fs; e->bpm = 120;
    for (int i = 0; i < IK_COUNT; i++) e->p[i] = IK_INFO[i].def;
    e->comp_a = 1.0f - expf(-1.0f / (COMP_TAU * fs));
    e->hp_a = 1.0f - expf(-2.0f * PI_F * HP_HZ / fs);
    e->dcb_a = 1.0f - expf(-2.0f * PI_F * DCB_HZ / fs);
    e->k_ctl = 1.0f - expf(-CTL / (0.015f * fs));
    e->k_sm = 1.0f - expf(-1.0f / (0.005f * fs));
    ik_reset(e);
    return e;
}
void ik_destroy(ikarem_t *e) { free(e); }
void ik_set(ikarem_t *e, int id, float v) {
    if (id < 0 || id >= IK_COUNT || bad(v)) return;
    v = clampf(v, IK_INFO[id].min, IK_INFO[id].max);
    if (IK_INFO[id].names) v = floorf(v + 0.5f);
    e->p[id] = v;
}
float ik_get(const ikarem_t *e, int id) { return id < 0 || id >= IK_COUNT ? 0.0f : e->p[id]; }
void  ik_set_bpm(ikarem_t *e, float b) { if (!bad(b) && b >= 20.0f && b <= 400.0f) e->bpm = b; }
float ik_clock_hz(const ikarem_t *e, int i) { return e->s[i & 1].clk_hz; }
float ik_delay_ms(const ikarem_t *e, int i) { return base_ms(e, i & 1); }
