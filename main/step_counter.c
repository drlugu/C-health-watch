/**
 ****************************************************************************************************
 * @file        step_counter.c
 * @brief       第 08 课：计步算法实现
 *
 * 判定链（对应课件的五个动作）：
 *   ① 更新阈值  mean/std 滑动窗口 + K
 *   ② 寻找峰谷  持续记录当前段的 peak / valley
 *   ③ 检查幅度  peak - valley > STEP_MIN_DIFF
 *   ④ 检查间隔  STEP_MIN_INTERVAL < Δt < STEP_MAX_INTERVAL
 *   ⑤ 确认一步  累计、算步频、更新强度
 ****************************************************************************************************
 */

#include "step_counter.h"

#include <math.h>

static step_stats_t s_stats;

/* 平滑与阈值 */
static float  s_lpf = 1.0f;          /* 低通后的 SVM */
static float  s_prev = 1.0f;         /* 上一拍的 lpf，用于判断上穿 */
static float  s_win[STEP_WINDOW_N];  /* 窗口样本 */
static int    s_win_idx = 0;
static int    s_win_cnt = 0;

/* 峰谷对 */
static float  s_peak = 0.0f;
static float  s_valley = 9.9f;

/* 时间 */
static int64_t s_last_step_ms = 0;
static int64_t s_mute_until_ms = 0;
static uint32_t s_mute_req_ms = 0;   /* 待生效的屏蔽时长，下次 update 时换算成绝对时间 */

void step_init(uint32_t mute_ms)
{
    step_reset();
    s_mute_req_ms   = mute_ms;
    s_mute_until_ms = 0;
}

void step_reset(void)
{
    s_stats.steps     = 0;
    s_stats.cadence   = 0.0f;
    s_stats.intensity = 0.0f;
    s_stats.last_th   = 0.0f;

    s_lpf = 1.0f;
    s_prev = 1.0f;
    s_win_idx = 0;
    s_win_cnt = 0;
    s_peak = 0.0f;
    s_valley = 9.9f;
    s_last_step_ms = 0;
}

void step_mute(uint32_t ms)
{
    s_mute_req_ms = ms;               /* 下次 update 时换算成绝对时间 */
}

bool step_update(float ax, float ay, float az, int64_t now_ms)
{
    return step_update_svm(sqrtf(ax * ax + ay * ay + az * az), now_ms);
}

bool step_update_svm(float svm, int64_t now_ms)
{
    /* 屏蔽请求：从"现在"开始计时 */
    if (s_mute_req_ms > 0) {
        s_mute_until_ms = now_ms + (int64_t)s_mute_req_ms;
        s_mute_req_ms = 0;
    }

    /* ① 低通 */
    s_lpf += STEP_LPF_ALPHA * (svm - s_lpf);

    /* ① 窗口统计：均值 + 标准差 */
    s_win[s_win_idx] = s_lpf;
    s_win_idx = (s_win_idx + 1) % STEP_WINDOW_N;
    if (s_win_cnt < STEP_WINDOW_N) s_win_cnt++;

    float sum = 0.0f;
    for (int i = 0; i < s_win_cnt; i++) sum += s_win[i];
    const float mean = sum / (float)s_win_cnt;

    float var = 0.0f;
    for (int i = 0; i < s_win_cnt; i++) {
        const float d = s_win[i] - mean;
        var += d * d;
    }
    var /= (float)s_win_cnt;
    const float std = sqrtf(var);

    /* ① 动态阈值：静止时 std≈0 → 阈值落在下限；走路时 std 大 → 阈值抬高 */
    float th = mean + STEP_K * std;
    if (th < STEP_TH_MIN) th = STEP_TH_MIN;
    if (th > STEP_TH_MAX) th = STEP_TH_MAX;
    s_stats.last_th = th;

    /* ② 峰谷：持续跟踪当前段的极值 */
    if (s_lpf > s_peak)   s_peak   = s_lpf;
    if (s_lpf < s_valley) s_valley = s_lpf;

    bool stepped = false;

    /* 上穿阈值 */
    const bool rising_cross = (s_prev <= th) && (s_lpf > th);
    if (rising_cross) {
        const float diff = s_peak - s_valley;
        const int64_t dt = now_ms - s_last_step_ms;

        const bool amplitude_ok = (diff > STEP_MIN_DIFF);
        const bool interval_ok  = (s_last_step_ms == 0) ||
                                  (dt > STEP_MIN_INTERVAL && dt < STEP_MAX_INTERVAL);
        const bool not_muted    = (now_ms >= s_mute_until_ms);
        const bool init_done    = (s_win_cnt >= STEP_WINDOW_N / 2);   /* 窗口半满才判 */

        if (amplitude_ok && interval_ok && not_muted && init_done) {
            s_stats.steps++;
            stepped = true;

            if (s_last_step_ms != 0) {
                const float inst = 60000.0f / (float)dt;              /* 瞬时步频 */
                s_stats.cadence = (s_stats.cadence <= 0.1f)
                                  ? inst
                                  : 0.6f * s_stats.cadence + 0.4f * inst;
            }
            s_last_step_ms = now_ms;

            float inten = (s_stats.cadence - 60.0f) / 120.0f;
            if (inten < 0.0f) inten = 0.0f;
            if (inten > 1.0f) inten = 1.0f;
            s_stats.intensity = inten;
        }

        /* 无论是否计步，上穿后都重新开始一段峰谷 */
        s_peak = s_lpf;
        s_valley = s_lpf;
    }

    s_prev = s_lpf;
    return stepped;
}

const step_stats_t *step_get(void)
{
    return &s_stats;
}
