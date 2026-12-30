/* Randomize, through the module's own interface: what it must keep, and how 100 sounds per run behave. random SEED */
#include "../src/dsp/ikarem.c"
#include <math.h>
static int fails;
#define CHECK(c, ...) do { if (!(c)) { fails++; printf("FAIL "); printf(__VA_ARGS__); puts(""); } } while (0)
static double db(double x) { return 20 * log10(x + 1e-12); }
int main(int argc, char **argv) {
    static const int KEEP[] = {IK_VOLUME, IK_BYPASS, IK_TRAILS, IK_OSC, IK_OSC_TRIM, IK_INPUT, IK_TEMPO};
    uint32_t seed = argc > 1 ? (uint32_t)atoi(argv[1]) * 2654435761u | 1u : 1u;
    audio_fx_api_v2_t *a = move_audio_fx_init_v2(NULL);
    inst_t *s = a->create_instance(".", NULL);
    s->rng = seed;
    char v[8192], w[8192];
    /* what fires it, what does not */
    static const char *const NO[] = {"-", "0", "", "2", "go", "Idle"};
    a->get_param(s, "state", v, sizeof v);
    for (int i = 0; i < 6; i++) { a->set_param(s, "randomize", NO[i]); a->get_param(s, "state", w, sizeof w); CHECK(!strcmp(v, w), "fired on '%s'", NO[i]); }
    a->set_param(s, "randomize", "Go!"); a->get_param(s, "state", w, sizeof w); CHECK(strcmp(v, w), "Go! did nothing");
    a->set_param(s, "randomize", "1"); a->get_param(s, "state", v, sizeof v); CHECK(strcmp(v, w), "1 did nothing");
    CHECK(!strstr(v, "randomize"), "randomize is in the state");
    CHECK(a->get_param(s, "randomize", w, sizeof w) == 1 && w[0] == '-', "reads %s", w);
    a->set_param(s, "_level", "play"); CHECK(a->get_param(s, "knob_8_name", w, sizeof w) > 0 && !strcmp(w, "Randomize"), "knob 8 is %s", w);
    a->set_param(s, "knob_8_adjust", "0"); a->get_param(s, "state", w, sizeof w); CHECK(!strcmp(v, w), "a turn of 0 fired");
    a->set_param(s, "knob_8_adjust", "1"); a->get_param(s, "state", w, sizeof w); CHECK(strcmp(v, w), "a turn did nothing");
    { inst_t *b = a->create_instance(".", NULL), *c = a->create_instance(".", NULL); a->set_param(b, "randomize", "1"); a->set_param(c, "randomize", "1"); a->get_param(b, "state", v, sizeof v); a->get_param(c, "state", w, sizeof w); CHECK(strcmp(v, w), "two instances roll the same sound"); a->destroy_instance(b); a->destroy_instance(c); }

    /* 40 sounds: a chord for 1 s, then listen for 10 s */
    static const float KV[] = {-3, 0, 0, 0, .7f, 1, 0};
    for (int i = 0; i < 7; i++) ik_set(s->e, KEEP[i], KV[i]);
    float lo[IK_COUNT], hi[IK_COUNT]; for (int i = 0; i < IK_COUNT; i++) lo[i] = 1e9f, hi[i] = -1e9f;
    double quiet = 99, loud = -99, worst = -99, mn = 99, mx = -99; int n_loud = 0;
    for (int k = 0; k < 40; k++) {
        a->set_param(s, "randomize", "Go!");
        for (int i = 0; i < 7; i++) CHECK(ik_get(s->e, KEEP[i]) == KV[i], "%s moved", IK_INFO[KEEP[i]].key);
        for (int i = 0; i < IK_COUNT; i++) { float x = ik_get(s->e, i), q = (x - IK_INFO[i].min) / IK_INFO[i].step; if (x < lo[i]) lo[i] = x; if (x > hi[i]) hi[i] = x; CHECK(fabsf(q - roundf(q)) < .02f, "%s = %g is off its steps", IK_INFO[i].key, x); }
        ik_reset(s->e);
        int16_t io[256]; double e1 = 0, e2 = 0, dry = 0, wet = 0, gd = (1 - pow(ik_get(s->e, IK_MIX), 1.9434)) * pow(10, -3 / 20.); int pk = 0; float in[128];
        for (int b = 0; b < 11 * 344; b++) {
            for (int i = 0; i < 128; i++) { double t = (b * 128 + i) / 44100., g = t < 1 ? .1 * exp(-3 * fmod(t, .25)) : 0, x = g * (sin(1382.3 * t) + sin(2073.5 * t) + sin(2763. * t)); io[2 * i] = io[2 * i + 1] = (int16_t)(32767 * x); in[i] = io[2 * i] / 32768.f; dry += x * x; }
            a->process_block(s, io, 128);
            for (int i = 0; i < 256; i++) { double y = io[i] / 32768.; if (abs(io[i]) > pk) pk = abs(io[i]); if (b >= 20 && b < 3 * 344) { double q = y - gd * in[i / 2]; wet += q * q / 2; } if (b >= 3 * 344 && b < 5 * 344) e1 += y * y; if (b >= 9 * 344) e2 += y * y; }
        }
        double r = db(sqrt(wet / dry)), decay = db(sqrt(e2 + 1e-9)) - db(sqrt(e1 + 1e-9));
        if (r < quiet) quiet = r; if (r > loud) loud = r; if (decay > worst) worst = decay; (void)mn; (void)mx; n_loud += pk > 32000;
        a->get_param(s, "state", w, sizeof w);
        CHECK(decay < 0 || e2 / (2 * 344 * 256) < 1e-7, "does not die away (%.1f dB): %s", decay, w);
        CHECK(r > -26, "repeats hardly heard (%.1f dB): %s", r, w);
        CHECK(r < 6, "repeats far too loud (%.1f dB): %s", r, w);
    }
    CHECK(n_loud == 0, "%d sounds reach full scale", n_loud);
    static const int MOVES[] = {IK_TIME, IK_TIME_R, IK_FB_L, IK_FB_R, IK_MOD, IK_MOD_R, IK_RATE, IK_RATE_R, IK_TONE, IK_PATH, IK_MIX, IK_SYNC, IK_DIV_L, IK_DIV_R, IK_PHASE, IK_SHAPE, IK_SHAPE_R, IK_LEVEL, IK_BIAS, IK_FILTER, IK_NOISE, IK_TONE_POS};
    CHECK(sizeof MOVES / sizeof *MOVES + 7 == IK_COUNT, "a parameter is neither kept nor rolled");
    for (unsigned i = 0; i < sizeof MOVES / sizeof *MOVES; i++) { int id = MOVES[i]; CHECK(hi[id] - lo[id] > .2f * (IK_INFO[id].max - IK_INFO[id].min), "%s hardly moves: %g to %g", IK_INFO[id].key, lo[id], hi[id]); }
    /* pressed again and again while it sounds */
    int pk = 0; for (int b = 0; b < 4000; b++) { int16_t io[256]; for (int i = 0; i < 256; i++) io[i] = (int16_t)(8000 * sin((b * 128 + i / 2) * .05)); if (b % 9 == 0) a->set_param(s, "randomize", "1"); a->process_block(s, io, 128); for (int i = 0; i < 256; i++) if (abs(io[i]) > pk) pk = abs(io[i]); }
    CHECK(pk < 32767, "pressing fast clips");
    a->destroy_instance(s);
    printf("random seed %s: repeats %.1f to %.1f dB re the chord, slowest decay %.1f dB in 6 s, fast presses peak %.2f, %d failed\n", argc > 1 ? argv[1] : "-", quiet, loud, worst, pk / 32768., fails);
    return fails != 0;
}
