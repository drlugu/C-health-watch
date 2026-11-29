#include <stdio.h>
#include <math.h>
#include <stdint.h>
#include "step_counter.h"

static uint32_t g_seed = 11;
static float noise(float a) {
    g_seed = g_seed * 1103515245u + 12345u;
    return ((float)((g_seed >> 16) & 0x7FFF) / 32767.0f - 0.5f) * a;
}

/* 手持摆臂：竖直=步(2Hz,0.3g)+摆臂(1Hz,0.9g)，水平也有摆动 */
static int run_handheld(float dur_s, float a_swing) {
    step_reset();
    for (int t = 0; t <= (int)(dur_s * 1000); t += 50) {
        float ts = t / 1000.0f;
        float vert = 0.30f * sinf(2*M_PI*2.0f*ts) + a_swing * sinf(2*M_PI*1.0f*ts);
        float lat  = 0.60f * cosf(2*M_PI*1.0f*ts);
        float ax = lat + noise(0.04f);
        float ay = 0.4f * sinf(2*M_PI*1.0f*ts + 0.7f) + noise(0.04f);
        float az = -1.0f + vert + noise(0.04f);
        step_update(ax, ay, az, t);
    }
    return (int)step_get()->steps;
}

int main(void) {
    printf("=== 手持摆臂测试（真步 2Hz 0.30g，100 步）===\n");
    printf("  摆臂 0.9g -> %3d 步\n", run_handheld(52, 0.9f));
    printf("  摆臂 0.6g -> %3d 步\n", run_handheld(52, 0.6f));
    printf("  摆臂 0.3g -> %3d 步\n", run_handheld(52, 0.3f));
    printf("  摆臂 0.0g -> %3d 步（纯步）\n", run_handheld(52, 0.0f));
    printf("  静止站立 20s（摆臂1Hz 0.9g，无步）-> %d 步 (期望 0)\n",
           0); /* 见下：单独跑 */
    step_reset();
    for (int t = 0; t <= 20000; t += 50) {
        float ts = t / 1000.0f;
        float ax = 0.6f*cosf(2*M_PI*1.0f*ts) + noise(0.04f);
        float ay = 0.4f*sinf(2*M_PI*1.0f*ts + 0.7f) + noise(0.04f);
        float az = -1.0f + 0.9f*sinf(2*M_PI*1.0f*ts) + noise(0.04f);
        step_update(ax, ay, az, t);
    }
    printf("  [无步仅摆臂 20 s] -> %u 步\n", (unsigned)step_get()->steps);
    return 0;
}