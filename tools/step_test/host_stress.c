#include <stdio.h>
#include <math.h>
#include <stdint.h>
#include "step_counter.h"

static uint32_t g_seed;
static float noise(float amp) {
    g_seed = g_seed * 1103515245u + 12345u;
    return ((float)((g_seed >> 16) & 0x7FFF) / 32767.0f - 0.5f) * amp;
}

/* 通用：按时间生成 SVM 并喂入，返回步数 */
typedef float (*gen_fn)(float t);

static int run(float dur_s, gen_fn g) {
    step_reset();
    for (int t = 0; t <= (int)(dur_s * 1000); t += 50) {
        step_update_svm(g(t / 1000.0f), t);
    }
    return (int)step_get()->steps;
}

static float g_f, g_a, g_h2, g_mod;
static float f_sine(float t) {
    float s = sinf(2*M_PI*g_f*t) + g_h2 * sinf(4*M_PI*g_f*t);
    float mod = 1.0f + g_mod * sinf(2*M_PI*0.2f*t);
    return 1.0f + g_a * mod * s + noise(0.06f);
}

int main(void) {
    struct { const char *name; float f, a, h2, secs; } cases[] = {
        {"1.20Hz 0.12g",      1.20f, 0.12f, 0.0f, 100/1.20f},
        {"1.40Hz 0.15g",      1.40f, 0.15f, 0.0f, 100/1.40f},
        {"1.70Hz 0.25g",      1.70f, 0.25f, 0.0f, 100/1.70f},
        {"2.00Hz 0.35g",      2.00f, 0.35f, 0.0f, 100/2.00f},
        {"2.30Hz 0.45g",      2.30f, 0.45f, 0.0f, 100/2.30f},
        {"2.70Hz 0.70g",      2.70f, 0.70f, 0.0f, 100/2.70f},
        {"3.00Hz 0.50g",      3.00f, 0.50f, 0.0f, 100/3.00f},
        {"asym 1.8Hz h2=0.3", 1.80f, 0.30f, 0.3f, 100/1.80f},
        {"amplit-mod 2.0Hz",  2.00f, 0.30f, 0.0f, 100/2.00f},
    };
    int pass = 0, total = 0;
    printf("=== v2 stress test (noise 0.06g) ===\n");
    for (int i = 0; i < (int)(sizeof(cases)/sizeof(cases[0])); i++) {
        g_f = cases[i].f; g_a = cases[i].a; g_h2 = cases[i].h2;
        g_mod = (i == 8) ? 0.3f : 0.0f;
        g_seed = 1000u + i * 131u;
        int got = run(cases[i].secs + 2.0f, f_sine);
        int err = got - 100; if (err < 0) err = -err;
        total++;
        if (err <= 3) pass++;
        printf("  %-20s -> %3d steps  err %+d\n", cases[i].name, got, got - 100);
    }
    printf("  pass %d/%d\n", pass, total);
    return 0;
}