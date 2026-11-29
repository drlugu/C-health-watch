#include <stdio.h>
#include <math.h>
#include <stdint.h>
#include "step_counter.h"

static uint32_t g_seed = 1;
static float noise(void) {
    g_seed = g_seed * 1103515245u + 12345u;
    return ((float)((g_seed >> 16) & 0x7FFF) / 32767.0f - 0.5f) * 0.06f;
}

int main(void) {
    /* 场景：走 50 步 → 站 5 秒 → 再走 50 步，期望 100 步 */
    step_reset();
    int t = 0;
    int phase_steps = 0;

    for (int k = 0; k < 50; k++) {           /* 第一段：1.8 Hz */
        for (int i = 0; i < 11; i++) {       /* 每步约 555 ms = 11 个 50ms 样本 */
            float svm = 1.0f + 0.30f * sinf(2*M_PI*1.8f*(t/1000.0f)) + noise();
            step_update_svm(svm, t); t += 50;
        }
    }
    phase_steps = (int)step_get()->steps;
    printf("  after walk-50 : %d steps\n", phase_steps);

    for (int i = 0; i < 100; i++) {          /* 站立 5 秒 */
        step_update_svm(1.0f + noise() * 0.3f, t); t += 50;
    }
    printf("  after 5s stand: %d steps\n", (int)step_get()->steps);

    for (int k = 0; k < 50; k++) {           /* 第二段 */
        for (int i = 0; i < 11; i++) {
            float svm = 1.0f + 0.30f * sinf(2*M_PI*1.8f*(t/1000.0f)) + noise();
            step_update_svm(svm, t); t += 50;
        }
    }
    printf("  after walk-50 again: %d steps (expect 100)\n", (int)step_get()->steps);
    return 0;
}