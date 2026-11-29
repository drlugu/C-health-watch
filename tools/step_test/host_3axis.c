#include <stdio.h>
#include <math.h>
#include <stdint.h>
#include "step_counter.h"

static uint32_t g_seed = 7;
static float noise(float a) {
    g_seed = g_seed * 1103515245u + 12345u;
    return ((float)((g_seed >> 16) & 0x7FFF) / 32767.0f - 0.5f) * a;
}

static int run_3axis(float dur_s, float f_step, float a_vert, float f_swing, float a_lat) {
    step_reset();
    for (int t = 0; t <= (int)(dur_s * 1000); t += 50) {
        float ts = t / 1000.0f;
        float vert = a_vert * sinf(2*M_PI*f_step*ts);
        float lat  = (a_lat > 0) ? a_lat * sinf(2*M_PI*f_swing*ts) : 0.0f;
        float ax = lat + noise(0.04f);
        float ay = noise(0.04f);
        float az = -1.0f + vert + noise(0.04f);
        step_update(ax, ay, az, t);
    }
    return (int)step_get()->steps;
}

int main(void) {
    printf("=== 三轴 + 重力投影测试 ===\n");
    printf("  A. 纯竖直 1.8Hz 0.30g, 100 step   -> %d\n", run_3axis(100/1.8f + 2, 1.8f, 0.30f, 0, 0));
    printf("  B. 竖直0.25g + 摆臂0.8Hz 0.35g    -> %d (expect ~100)\n",
           run_3axis(100/1.8f + 2, 1.8f, 0.25f, 0.8f, 0.35f));
    printf("  C. 静止 + 摆臂0.8Hz 0.40g         -> %d (expect 0)\n",
           run_3axis(20, 1.8f, 0.0f, 0.8f, 0.40f));
    printf("  D. 竖直 2.0Hz 0.20g               -> %d (expect ~100)\n",
           run_3axis(100/2.0f + 2, 2.0f, 0.20f, 0, 0));
    return 0;
}