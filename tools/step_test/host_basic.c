#include <stdio.h>
#include <math.h>
#include <stdint.h>
#include "step_counter.h"

static float noise(uint32_t *s) {
    *s = (*s) * 1103515245u + 12345u;
    return ((float)((*s >> 16) & 0x7FFF) / 32767.0f - 0.5f) * 0.06f;
}

static int run_walk(int count, float f, float amp, uint32_t seed) {
    step_reset();
    int dt = 50, dur = (int)((float)count * 1000.0f / f) + 2000;
    for (int t = 0; t <= dur; t += dt) {
        float svm = 1.0f + amp * sinf(2.0f * (float)M_PI * f * (t / 1000.0f)) + noise(&seed);
        step_update_svm(svm, t);
    }
    return (int)step_get()->steps;
}

int main(void) {
    const float f[5] = {1.40f, 1.70f, 2.00f, 2.30f, 2.70f};
    const float a[5] = {0.15f, 0.25f, 0.35f, 0.45f, 0.70f};
    const char *n[5] = {"slow  ", "normal", "normal", "fast  ", "run   "};
    int pass = 0;
    printf("=== v2 step counter host test ===\n");
    for (int r = 0; r < 5; r++) {
        int got = run_walk(100, f[r], a[r], 1234u + r * 777u);
        int err = got - 100; if (err < 0) err = -err;
        if (err <= 3) pass++;
        printf("  group%d %s %.2fHz %.2fg -> %3d steps  err %+d\n", r+1, n[r], f[r], a[r], got, got-100);
    }
    printf("  accuracy: %d/5 within 3 steps\n", pass);

    step_reset(); uint32_t s = 999u;
    for (int t = 0; t <= 30000; t += 50) step_update_svm(1.0f + noise(&s)*0.3f, t);
    printf("  static 30s -> %u steps (expect 0)\n", (unsigned)step_get()->steps);

    for (int k = 0; k < 2; k++) {
        float fh = (k == 0) ? 5.0f : 8.0f;
        step_reset(); s = 77u + k;
        for (int t = 0; t <= 10000; t += 50) {
            float svm = 1.0f + 0.15f * sinf(2.0f*(float)M_PI*fh*(t/1000.0f)) + noise(&s);
            step_update_svm(svm, t);
        }
        printf("  hand-shake 10s %.0fHz -> %u steps (expect <=3)\n", fh, (unsigned)step_get()->steps);
    }

    step_reset(); s = 55u; int muted = 0;
    for (int t = 0; t <= 20000; t += 50) {
        float svm = 1.0f + noise(&s)*0.3f;
        if (t >= 10000 && t < 12000) {
            if (!muted) { step_mute(2000); muted = 1; }
            svm += 0.8f * sinf(2.0f*(float)M_PI*30.0f*(t/1000.0f));
        }
        step_update_svm(svm, t);
    }
    printf("  vibration 2s (muted) -> %u steps (expect 0)\n", (unsigned)step_get()->steps);
    return 0;
}