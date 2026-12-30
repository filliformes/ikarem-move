/* Ikarem: circuit model of a stereo analog delay (8 x MN3005, 2 x SA571).
 * Host-independent core, in volts. Author: Filliformes. License: MIT.
 * What is read, derived or guessed: docs/meraki-research.md, docs/components.md. */
#ifndef IKAREM_H
#define IKAREM_H
#ifdef __cplusplus
extern "C" {
#endif

/* X(ID, key, label, min, max, default, step, enum names or 0). Keys are append-only once released. */
#define IK_PARAMS(X) \
 X(TIME,    "time",     "Time",      160, 1200, 500, 5,    0) \
 X(FB_L,    "fb_l",     "Feedbk L",  0, 1, 0.40f, 0.01f,   0) \
 X(FB_R,    "fb_r",     "Feedbk R",  0, 1, 0.40f, 0.01f,   0) \
 X(MOD,     "mod",      "Mod",       0, 1, 0.15f, 0.01f,   0) \
 X(RATE,    "rate",     "Mod Rate",  0, 1, 0.74f, 0.01f,   0) \
 X(TONE,    "tone",     "Tone",      0, 1, 0.50f, 0.01f,   0) \
 X(PATH,    "path",     "Path",      0, 2, 0, 1,           "Parallel|Ping-Pong|Series") \
 X(MIX,     "mix",      "Mix",       0, 1, 0.50f, 0.01f,   0) \
 X(SYNC,    "sync",     "Sides",     0, 1, 0, 1,           "Sync|Split") \
 X(TIME_R,  "time_r",   "Time R",    160, 1200, 500, 5,    0) \
 X(DIV_L,   "div_l",    "Div L",     0, 2, 0, 1,           "1/4|1/8 dot|1/8") \
 X(DIV_R,   "div_r",    "Div R",     0, 2, 0, 1,           "1/4|1/8 dot|1/8") \
 X(MOD_R,   "mod_r",    "Mod R",     0, 1, 0.15f, 0.01f,   0) \
 X(RATE_R,  "rate_r",   "Rate R",    0, 1, 0.74f, 0.01f,   0) \
 X(PHASE,   "phase",    "Mod Phase", 0, 2, 0, 1,           "0|90|180") \
 X(INPUT,   "input",    "Input",     0, 1, 0, 1,           "Stereo|Left") \
 X(SHAPE,   "shape",    "Shape",     0, 2, 0, 1,           "Sine|Square|Random") \
 X(SHAPE_R, "shape_r",  "Shape R",   0, 2, 0, 1,           "Sine|Square|Random") \
 X(OSC,     "osc",      "Oscillate", 0, 1, 0, 1,           "Off|Hold") \
 X(TEMPO,   "tempo",    "Tempo",     0, 1, 0, 1,           "Free|Clock") \
 X(BYPASS,  "bypass",   "Bypass",    0, 1, 0, 1,           "On|Bypassed") \
 X(TRAILS,  "trails",   "Trails",    0, 1, 1, 1,           "Off|On") \
 X(LEVEL,   "level",    "Drive dB",  -12, 12, 0, 0.5f,     0) \
 X(OSC_TRIM,"osc_trim", "Osc Trim",  0, 1, 0.40f, 0.01f,   0) \
 X(BIAS,    "bias",     "BBD Bias",  0, 1, 0, 0.01f,       0) \
 X(FILTER,  "filter",   "Filter Hz", 2500, 8000, 4560, 10, 0) \
 X(NOISE,   "noise",    "Noise",     0, 2, 1, 0.01f,       0) \
 X(TONE_POS,"tone_pos", "Tone In",   0, 1, 0, 1,           "Loop|Output") \
 X(VOLUME,  "volume",   "Volume dB", -12, 12, 0, 0.5f,     0)

enum {
#define X(id,k,l,a,b,d,s,e) IK_##id,
    IK_PARAMS(X)
#undef X
    IK_COUNT
};
typedef struct { const char *key, *label; float min, max, def, step; const char *names; } ik_param_t;
extern const ik_param_t IK_INFO[IK_COUNT];

typedef struct ikarem ikarem_t;
ikarem_t *ik_create(float sample_rate);                 /* the only allocation */
void  ik_destroy(ikarem_t *e);
void  ik_reset(ikarem_t *e);                            /* empties the delay lines */
void  ik_set(ikarem_t *e, int id, float v);             /* clamped, enums rounded; realtime safe */
float ik_get(const ikarem_t *e, int id);
void  ik_set_bpm(ikarem_t *e, float bpm);               /* used when tempo = Clock */
void  ik_render(ikarem_t *e, const float *in_l, const float *in_r, float *out_l, float *out_r, int n); /* +-1 = full scale; may be in place */
float ik_clock_hz(const ikarem_t *e, int side);         /* BBD clock now, for tests and display */
float ik_delay_ms(const ikarem_t *e, int side);         /* nominal delay after division and tempo */
#ifdef __cplusplus
}
#endif
#endif
