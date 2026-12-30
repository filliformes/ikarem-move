/* Ikarem: Schwung audio FX adapter. Author: Filliformes. License: MIT.
 * Thin layer only: parameters, state, tempo and int16 audio. All the sound is
 * in ../engine/ikarem.c.
 * No malloc, lock, file or log in process_block, set_param or get_param. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "audio_fx_api_v2.h"
#include "../engine/ikarem.h"
#include "ui_tables.h"          /* generated: CHAIN_PARAMS, pages, knobs */

_Static_assert(UI_PARAM_COUNT == IK_COUNT, "IK_PARAMS changed: run scripts/gen_ui.py");

#define SAMPLE_RATE 44100.0f
#define BLOCK       128

static const host_api_v1_t *g_host;

typedef struct {
    ikarem_t *e;
    int page;                   /* knob page shown, for the knob_N_* keys */
    uint32_t rng;
} inst_t;

/* ---------- lifecycle ---------- */
static void *create_instance(const char *module_dir, const char *config_json) {
    (void)module_dir; (void)config_json;
    inst_t *s = calloc(1, sizeof *s);
    if (!s) return NULL;
    s->e = ik_create(SAMPLE_RATE);
    if (!s->e) { free(s); return NULL; }
    struct timespec now = {0};
    clock_gettime(CLOCK_MONOTONIC, &now);
    s->rng = ((uint32_t)now.tv_nsec ^ (uint32_t)now.tv_sec * 2654435761u ^ (uint32_t)(uintptr_t)s) | 1u;
    return s;
}

static void destroy_instance(void *instance) {
    inst_t *s = instance;
    if (!s) return;
    ik_destroy(s->e);
    free(s);
}

/* ---------- audio ---------- */
static inline int16_t to_i16(float x) {
    x *= 32768.0f;
    x = x > -32768.0f ? (x < 32767.0f ? x : 32767.0f) : -32768.0f;
    return (int16_t)(x < 0.0f ? x - 0.5f : x + 0.5f);
}

static void process_block(void *instance, int16_t *io, int frames) {
    inst_t *s = instance;
    float l[BLOCK], r[BLOCK];
    if (!s || !io || frames <= 0) return;
    if (g_host && g_host->get_bpm) ik_set_bpm(s->e, g_host->get_bpm());
    while (frames > 0) {
        int n = frames < BLOCK ? frames : BLOCK;
        for (int i = 0; i < n; i++) {
            l[i] = (float)io[2 * i] * (1.0f / 32768.0f);
            r[i] = (float)io[2 * i + 1] * (1.0f / 32768.0f);
        }
        ik_render(s->e, l, r, l, r, n);
        for (int i = 0; i < n; i++) {
            io[2 * i] = to_i16(l[i]);
            io[2 * i + 1] = to_i16(r[i]);
        }
        io += 2 * n;
        frames -= n;
    }
}

/* ---------- values ---------- */
static int find_key(const char *key) {
    for (int i = 0; i < IK_COUNT; i++)
        if (strcmp(key, IK_INFO[i].key) == 0) return i;
    return -1;
}

/* a plain decimal number and nothing else (no "nan" or "inf") */
static int parse_num(const char *val, float *out) {
    const char *p = val;
    while (*p == ' ') p++;
    if (*p == '-' || *p == '+') p++;
    if (*p == '.') p++;
    if (*p < '0' || *p > '9') return 0;
    char *end;
    float f = strtof(val, &end);
    while (*end == ' ') end++;
    if (*end || f < -1e6f || f > 1e6f) return 0;
    *out = f;
    return 1;
}

/* option i of "A|B|C": start and length, or NULL past the end */
static const char *option(const char *names, int i, int *len) {
    for (;;) {
        const char *bar = strchr(names, '|');
        if (i <= 0) {
            *len = bar ? (int)(bar - names) : (int)strlen(names);
            return i == 0 ? names : NULL;
        }
        if (!bar) return NULL;
        names = bar + 1;
        i--;
    }
}

/* option name first, then index; anything else changes nothing */
static void set_value(inst_t *s, int id, const char *val) {
    const ik_param_t *p = &IK_INFO[id];
    float f;
    /* up to 0.3.0 the choices were "On" (the effect is on) and "Bypassed": saved sounds must keep their meaning */
    if (id == IK_BYPASS) val = strcmp(val, "On") == 0 ? "No" : strcmp(val, "Bypassed") == 0 ? "Yes" : val;
    if (p->names) {
        const char *o;
        int len;
        for (int i = 0; (o = option(p->names, i, &len)) != NULL; i++)
            if ((int)strlen(val) == len && memcmp(val, o, (size_t)len) == 0) {
                ik_set(s->e, id, (float)i);
                return;
            }
        if (!parse_num(val, &f) || f < 0.0f || f > p->max) return;
    } else {
        if (!parse_num(val, &f)) return;
        if (p->step >= 1.0f) f = (float)(int)(f < 0.0f ? f - 0.5f : f + 0.5f);
    }
    ik_set(s->e, id, f);                    /* the engine clamps and rounds enums */
}

/* never hand back a truncated answer */
static int serve(char *buf, int buf_len, const char *str, int n) {
    if (n < 0 || n >= buf_len) return -1;
    memcpy(buf, str, (size_t)n);
    buf[n] = 0;
    return n;
}
static int serve_str(char *buf, int buf_len, const char *str) {
    return serve(buf, buf_len, str, (int)strlen(str));
}

/* the value as get_param and state give it */
static int get_value(const inst_t *s, int id, char *buf, int buf_len) {
    const ik_param_t *p = &IK_INFO[id];
    float f = ik_get(s->e, id);
    if (p->names) {
        int len;
        const char *o = option(p->names, (int)(f + 0.5f), &len);
        return o ? serve(buf, buf_len, o, len) : -1;
    }
    char tmp[32];
    if (p->step >= 1.0f) snprintf(tmp, sizeof tmp, "%d", (int)(f < 0.0f ? f - 0.5f : f + 0.5f));
    else                 snprintf(tmp, sizeof tmp, "%.3f", f);
    return serve_str(buf, buf_len, tmp);
}

/* the value as the knob overlay shows it, with its unit */
static int knob_text(const inst_t *s, int id, char *buf, int buf_len) {
    float f = ik_get(s->e, id);
    char tmp[32];
    if (IK_INFO[id].names) return get_value(s, id, buf, buf_len);
    switch (id) {
    case IK_TIME:
    case IK_TIME_R:
        if (ik_get(s->e, IK_TEMPO) > 0.5f)          /* the clock decides: show the real delay */
            snprintf(tmp, sizeof tmp, "Clk %.0f ms",
                     ik_delay_ms(s->e, id == IK_TIME_R));
        else
            snprintf(tmp, sizeof tmp, "%.0f ms", f);
        break;
    case IK_VOLUME:
    case IK_LEVEL:  snprintf(tmp, sizeof tmp, "%+.1f dB", f); break;
    case IK_FILTER: snprintf(tmp, sizeof tmp, "%.0f Hz", f); break;
    case IK_NOISE:  snprintf(tmp, sizeof tmp, "%.2f x", f); break;
    default:        snprintf(tmp, sizeof tmp, "%.0f%%", f * 100.0f); break;
    }
    return serve_str(buf, buf_len, tmp);
}

/* ---------- state ---------- */
/* value of "key" in a JSON object, quoted or bare; tolerant of white space */
static int state_get(const char *json, const char *key, char *out, int n) {
    char q[40];
    int ql = snprintf(q, sizeof q, "\"%s\"", key);
    for (const char *p = strstr(json, q); p; p = strstr(p, q)) {
        p += ql;
        const char *v = p;
        while (*v == ' ' || *v == '\t' || *v == '\r' || *v == '\n') v++;
        if (*v++ != ':') continue;                  /* matched a value, not a key */
        while (*v == ' ' || *v == '\t' || *v == '\r' || *v == '\n') v++;
        int quoted = *v == '"', i = 0;
        if (quoted) v++;
        while (*v && i < n - 1 &&
               (quoted ? *v != '"' : !strchr(",} \t\r\n", *v))) out[i++] = *v++;
        out[i] = 0;
        return i > 0;
    }
    return 0;
}

static void set_state(inst_t *s, const char *json) {
    char v[32];
    ik_set(s->e, IK_OSC, 0.0f);                     /* momentary: never restored as Hold */
    const int old = strstr(json, "\"filter\"") && !strstr(json, "\"volume\"");      /* saved by 0.1.0, whose Filter was another circuit */
    for (int id = 0; id < IK_COUNT; id++)
        if (id != IK_OSC && !(old && id == IK_FILTER) && state_get(json, IK_INFO[id].key, v, sizeof v))
            set_value(s, id, v);
    if (old) {
        ik_set(s->e, IK_FILTER, IK_INFO[IK_FILTER].def);
        ik_set(s->e, IK_VOLUME, 0.0f);
        /* its Mod was 2.5 % of the clock times the cube of the knob; now 30 timer counts, 3.906 counts per ms of delay */
        for (int k = 0; k < 2; k++) {
            int id = k ? IK_MOD_R : IK_MOD;
            float m = ik_get(s->e, id);
            if (state_get(json, IK_INFO[id].key, v, sizeof v))
                ik_set(s->e, id, 0.025f * m * m * m * 3.906f * ik_get(s->e, k ? IK_TIME_R : IK_TIME) / 30.0f);
        }
    }
}

static int get_state(const inst_t *s, char *buf, int buf_len) {
    int n = 0;
    for (int id = 0; id < IK_COUNT; id++) {
        char v[32];
        if (id == IK_OSC || get_value(s, id, v, sizeof v) < 0) continue;
        int w = snprintf(buf + n, (size_t)(buf_len - n), "%c\"%s\":\"%s\"",
                         n ? ',' : '{', IK_INFO[id].key, v);
        if (w < 0 || w >= buf_len - n) return -1;
        n += w;
    }
    if (n >= buf_len - 1) return -1;
    buf[n++] = '}';
    buf[n] = 0;
    return n;
}

/* ---------- randomize ---------- */
#define RANDOMIZE_OFF "-"
#define RANDOMIZE_GO  "Go!"

static float rnd(inst_t *s, float lo, float hi) {
    uint32_t x = s->rng;
    x ^= x << 13; x ^= x >> 17; x ^= x << 5;
    s->rng = x;
    return lo + (hi - lo) * (float)(x >> 8) * (1.0f / 16777216.0f);
}
static int chance(inst_t *s, float p) { return rnd(s, 0.0f, 1.0f) < p; }
static void roll(inst_t *s, int id, float lo, float hi) {     /* on the knob's own steps */
    float st = IK_INFO[id].step, v = rnd(s, lo, hi);
    ik_set(s->e, id, st * (float)(int)(v / st + (v < 0.0f ? -0.5f : 0.5f)));
}

/* The highest Feedback that still dies away. Tone sits in the loop and moves it: measured with tests/audit.c, table 4. */
static float feedback_ceiling(const inst_t *s) {
    static const float RUNAWAY[5] = {0.43f, 0.61f, 0.82f, 0.76f, 0.57f};       /* Tone 0, 1/4, 1/2, 3/4, 1 */
    float t = ik_get(s->e, IK_TONE) * 4.0f, top = RUNAWAY[2];
    int i = t >= 4.0f ? 3 : (int)t;
    if (ik_get(s->e, IK_TONE_POS) < 0.5f) top = RUNAWAY[i] + (t - (float)i) * (RUNAWAY[i + 1] - RUNAWAY[i]);
    if (ik_get(s->e, IK_PATH) > 1.5f) top *= 0.8f;                             /* series: the right side swells */
    return 0.85f * top;
}

/* Everything that shapes the sound. Left alone, on purpose: Volume, Bypass, Trails, Oscillate, Osc Trim, Input, Tempo. */
static void randomize(inst_t *s) {
    ikarem_t *e = s->e;
    ik_set(e, IK_PATH, (float)(int)rnd(s, 0.0f, 2.999f));
    ik_set(e, IK_SYNC, chance(s, 0.5f) ? 1.0f : 0.0f);
    for (int k = 0; k < 2; k++) {
        float u = rnd(s, 0.0f, 1.0f);                                          /* short and long times alike */
        roll(s, k ? IK_TIME_R : IK_TIME, 160.0f + 1040.0f * u * u, 160.0f + 1040.0f * u * u);
        ik_set(e, k ? IK_DIV_R : IK_DIV_L, (float)(int)rnd(s, 0.0f, 2.999f));
        ik_set(e, k ? IK_SHAPE_R : IK_SHAPE, chance(s, 0.6f) ? 0.0f : chance(s, 0.35f) ? 1.0f : 2.0f);
        roll(s, k ? IK_RATE_R : IK_RATE, 0.15f, 0.95f);
    }
    ik_set(e, IK_PHASE, (float)(int)rnd(s, 0.0f, 2.999f));

    roll(s, IK_LEVEL, -6.0f, 8.0f);
    if (chance(s, 0.75f)) ik_set(e, IK_BIAS, 0.0f); else roll(s, IK_BIAS, 0.05f, 0.5f);
    if (chance(s, 0.5f)) ik_set(e, IK_FILTER, IK_INFO[IK_FILTER].def); else roll(s, IK_FILTER, 2800.0f, 7500.0f);
    roll(s, IK_NOISE, 0.5f, 1.5f);
    ik_set(e, IK_TONE_POS, chance(s, 0.25f) ? 1.0f : 0.0f);
    roll(s, IK_TONE, 0.15f, 0.90f);
    roll(s, IK_MIX, 0.45f, 0.80f);

    float top = feedback_ceiling(s);                                           /* after Tone, Tone In and Path */
    for (int k = 0; k < 2; k++) {                                              /* short delays need more of it to be heard */
        float ms = ik_delay_ms(e, k), least = ms < 150.0f ? 0.80f : ms < 300.0f ? 0.65f : k ? 0.30f : 0.45f;
        roll(s, k ? IK_FB_R : IK_FB_L, least * top, top - 0.005f);
    }

    for (int k = 0; k < 2; k++) {                                              /* same wobble in ear, whatever the delay */
        float m = 0.0025f * ik_delay_ms(e, k);
        if (ik_get(e, k ? IK_SHAPE_R : IK_SHAPE) > 0.5f) m *= 0.5f;            /* square and random jump: half as deep */
        if (m > 1.0f) m = 1.0f;
        float u = rnd(s, 0.0f, 1.0f);
        roll(s, k ? IK_MOD_R : IK_MOD, m * u * u, m * u * u);
    }
}

/* ---------- parameters ---------- */
/* "knob_3_value": returns 2 (the knob, 0-based) and leaves "value" in *what */
static int parse_knob(const char *key, const char **what) {
    if (strncmp(key, "knob_", 5) != 0) return -1;
    if (key[5] < '1' || key[5] > '8' || key[6] != '_') return -1;
    *what = key + 7;
    return key[5] - '1';
}

static void set_param(void *instance, const char *key, const char *val) {
    inst_t *s = instance;
    if (!s || !key || !val) return;
    if (strcmp(key, "state") == 0) { set_state(s, val); return; }
    if (strcmp(key, "_level") == 0) {               /* page shown, by level key or name */
        s->page = 0;
        for (int i = 1; i < UI_PAGES; i++)
            if (strcmp(val, UI_PAGE_KEY[i]) == 0 || strcmp(val, UI_PAGE_NAME[i]) == 0) s->page = i;
        return;
    }
    const char *what;
    int knob = parse_knob(key, &what);
    if (knob >= 0) {
        int id = UI_KNOBS[s->page][knob];
        float d;
        if (id < 0 || strcmp(what, "adjust") != 0 || !parse_num(val, &d)) return;
        if (id == IK_BUTTON) { if (d != 0.0f) randomize(s); return; }
        ik_set(s->e, id, ik_get(s->e, id) + d * IK_INFO[id].step);
        return;
    }
    if (strcmp(key, "randomize") == 0) {            /* the name or the index of the second option, nothing else */
        if (strcmp(val, RANDOMIZE_GO) == 0 || strcmp(val, "1") == 0) randomize(s);
        return;
    }
    int id = find_key(key);
    if (id >= 0) set_value(s, id, val);
}

static int get_param(void *instance, const char *key, char *buf, int buf_len) {
    inst_t *s = instance;
    if (!s || !key || !buf || buf_len < 1) return -1;

    const char *what;
    int knob = parse_knob(key, &what);
    if (knob >= 0) {
        int id = UI_KNOBS[s->page][knob];
        if (id < 0) return -1;
        if (id == IK_BUTTON) return strcmp(what, "name") == 0 ? serve_str(buf, buf_len, "Randomize")
                                  : strcmp(what, "value") == 0 ? serve_str(buf, buf_len, RANDOMIZE_OFF) : -1;
        if (strcmp(what, "name") == 0)  return serve_str(buf, buf_len, IK_INFO[id].label);
        if (strcmp(what, "value") == 0) return knob_text(s, id, buf, buf_len);
        return -1;
    }
    if (strcmp(key, "chain_params") == 0) return serve_str(buf, buf_len, CHAIN_PARAMS);
    if (strcmp(key, "randomize") == 0)    return serve_str(buf, buf_len, RANDOMIZE_OFF);
    if (strcmp(key, "name") == 0)         return serve_str(buf, buf_len, "Ikarem");
    if (strcmp(key, "state") == 0)        return get_state(s, buf, buf_len);

    int id = find_key(key);
    /* unknown keys must answer -1 (0 breaks Master FX editing) */
    return id >= 0 ? get_value(s, id, buf, buf_len) : -1;
}

/* ---------- export ---------- */
audio_fx_api_v2_t *move_audio_fx_init_v2(const host_api_v1_t *host) {
    static audio_fx_api_v2_t api = {
        .api_version      = AUDIO_FX_API_VERSION_2,
        .create_instance  = create_instance,
        .destroy_instance = destroy_instance,
        .process_block    = process_block,
        .set_param        = set_param,
        .get_param        = get_param,
        .on_midi          = NULL,
    };
    g_host = host;
    return &api;
}
