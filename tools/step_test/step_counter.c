/**
 ****************************************************************************************************
 * @file        step_counter.c
 * @brief       第 08 课：计步算法（v2：带通滤波 + 峰谷配对 + 最小峰距 + 抖动抑制）
 *
 * v1 的问题：直接用 SVM（含 1 g 重力）做"上穿阈值"判定，阈值用 mean+K·std。
 *   走路时重力分量与步态低频分量叠加，均值和标准差都被拖着走，阈值不稳，误差偏大。
 *
 * v2 参考开源实现与专利思路（见 docs/lesson08.md 参考文献）：
 *   ① 带通滤波（0.5–4 Hz）：高通去重力，低通去高频噪声 → 只留步态频率
 *   ② 自适应阈值：取窗口峰峰值 span 的 45%（而不是 mean+K·std），并设下限
 *   ③ 峰谷配对：一个峰必须配一个谷，且峰谷差 > 阈值 → 只有峰没有谷不算步
 *   ④ 最小峰距：相邻两步 250–2000 ms
 *   ⑤ 抖动抑制：2 s 内过零次数 > 14 次（≈7 Hz）判定为抖手，暂停计数
 *   ⑥ 静止复位：峰峰值 < 0.10 g 时不判步，避免噪声误计
 ****************************************************************************************************
 */

#include "step_counter.h"

#include <math.h>

static step_stats_t s_stats;

/* 滤波状态 */
static float s_hp_x1 = 0.0f, s_hp_y1 = 0.0f;   /* 高通：上一输入 / 上一输出 */
static float s_lp_y1 = 0.0f;                   /* 低通：上一输出 */

/* 窗口（存带通后的交流分量） */
static float s_buf[STEP_WIN_N];
static int   s_idx = 0;
static int   s_cnt = 0;

/* 三点极值检测用 */
static float s_ac = 0.0f, s_ac_prev = 0.0f, s_ac_prev2 = 0.0f;

/* 重力估计（一阶低通，三轴）；用于把动态加速度投影到竖直方向 */
static float s_gx = 0.0f, s_gy = 0.0f, s_gz = 1.0f;

/* 峰谷配对与计步 */
static float   s_last_valley = 0.0f;
static bool    s_have_valley = false;
static int64_t s_last_step_ms = 0;
static int64_t s_mute_until_ms = 0;
static int     s_still_cnt = 0;     /* 连续静止样本数，用于自动复位 */
static uint32_t s_mute_req_ms = 0;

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

    s_hp_x1 = s_hp_y1 = 0.0f;
    s_lp_y1 = 0.0f;

    for (int i = 0; i < STEP_WIN_N; i++) s_buf[i] = 0.0f;
    s_idx = 0;
    s_cnt = 0;

    s_ac = s_ac_prev = s_ac_prev2 = 0.0f;
    s_gx = 0.0f; s_gy = 0.0f; s_gz = 1.0f;
    s_last_valley = 0.0f;
    s_have_valley = false;
    s_last_step_ms = 0;
    s_mute_until_ms = 0;
    s_mute_req_ms = 0;
    s_still_cnt = 0;
}

void step_mute(uint32_t ms)
{
    s_mute_req_ms = ms;
}

bool step_update(float ax, float ay, float az, int64_t now_ms)
{
    /* ① 低通估计重力方向（α=0.96 ≈ 50 Hz 下 0.2 s 时间常数；20 Hz 下约 0.5 s） */
    s_gx = 0.96f * s_gx + 0.04f * ax;
    s_gy = 0.96f * s_gy + 0.04f * ay;
    s_gz = 0.96f * s_gz + 0.04f * az;

    /* ② 动态加速度 = 原始 - 重力 */
    const float dx = ax - s_gx;
    const float dy = ay - s_gy;
    const float dz = az - s_gz;

    /* ③ 投影到重力轴：只保留"竖直方向"的分量，消除手臂摆动方向变化的影响 */
    float gn = sqrtf(s_gx * s_gx + s_gy * s_gy + s_gz * s_gz);
    if (gn < 0.1f) gn = 0.1f;
    const float vertical = (dx * s_gx + dy * s_gy + dz * s_gz) / gn;

    return step_feed_signal(vertical, now_ms);
}

bool step_feed_signal(float s_in, int64_t now_ms)
{
    if (s_mute_req_ms > 0) {
        s_mute_until_ms = now_ms + (int64_t)s_mute_req_ms;
        s_mute_req_ms = 0;
    }

    /* ---------- ① 带通滤波：高通去直流 + 低通去噪声 ---------- */
    if (s_cnt == 0) {                 /* 首样本：直接把直流初值对上，消除启动瞬态 */
        s_hp_x1 = s_in;
        s_hp_y1 = 0.0f;
    }
    const float hp = STEP_HP_ALPHA * (s_hp_y1 + s_in - s_hp_x1);
    s_hp_x1 = s_in;
    s_hp_y1 = hp;

    s_lp_y1 += STEP_LP_ALPHA * (hp - s_lp_y1);
    const float ac = s_lp_y1;

    /* 三点极值需要前两拍 */
    s_ac_prev2 = s_ac_prev;
    s_ac_prev  = s_ac;
    s_ac       = ac;

    /* ---------- ② 窗口统计：峰峰值 + 过零次数 ---------- */
    s_buf[s_idx] = ac;
    s_idx = (s_idx + 1) % STEP_WIN_N;
    if (s_cnt < STEP_WIN_N) s_cnt++;

    float mn = 1e9f, mx = -1e9f;
    int zc = 0;
    float prev = 0.0f;
    for (int i = 0; i < s_cnt; i++) {
        const float v = s_buf[i];
        if (v < mn) mn = v;
        if (v > mx) mx = v;
        if (i > 0 && ((v > 0.0f) != (prev > 0.0f))) zc++;
        prev = v;
    }
    if (mn > mx) { mn = 0.0f; mx = 0.0f; }

    const float span = mx - mn;
    float diff_th = STEP_TH_RATIO * span;
    if (diff_th < STEP_TH_FLOOR) diff_th = STEP_TH_FLOOR;
    s_stats.last_th = diff_th;

    if (s_cnt < STEP_WIN_N) return false;   /* 窗口填满再判，避免起步阶段阈值过低乱计 */

    /* ---------- ③④⑤⑥ 峰谷配对 + 峰距 + 抖动抑制 ---------- */
    /* 静止自动复位：连续静止 2 s（40 个样本）就清掉计时与配对状态。
     * 否则"上一步"的时间戳会一直变旧，间隔检查永远失败，导致再也不计数。 */
    if (span < STEP_MOTION_SPAN) {
        if (s_still_cnt < 1000) s_still_cnt++;
        if (s_still_cnt == 40) {
            s_last_step_ms = 0;
            s_have_valley  = false;
            s_stats.cadence = 0.0f;
        }
    } else {
        s_still_cnt = 0;
    }

    const bool is_peak   = (s_ac_prev > s_ac_prev2) && (s_ac_prev > s_ac);
    const bool is_valley = (s_ac_prev < s_ac_prev2) && (s_ac_prev < s_ac);

    bool stepped = false;

    if (is_valley) {
        s_last_valley = s_ac_prev;          /* 记下最近的谷（用于和后面的峰配对） */
        s_have_valley = (s_ac_prev < 0.0f); /* 只在负半轴找谷，避免周期内小凹坑被当成谷 */
    }

    if (is_peak && s_have_valley) {
        const float    diff = s_ac_prev - s_last_valley;       /* 峰谷差 */
        const int64_t  dt   = now_ms - s_last_step_ms;

        const bool amp_ok    = (diff > diff_th) && (diff > 0.60f * span);
        const bool polarity  = (s_ac_prev > 0.0f);        /* 峰必须在正半轴 */
        const bool moving    = (span > STEP_MOTION_SPAN);
        const bool steady    = (zc <= STEP_ZCR_MAX);                /* 过零太密 = 抖手 */
        /* 长时间没走（> MAX）视为重新开始，绝不能因为间隔太长而永久拒绝 */
        const bool fresh      = (s_last_step_ms == 0) || (dt > STEP_MAX_INTERVAL);
        const bool interval  = fresh || (dt > STEP_MIN_INTERVAL);
        const bool not_muted = (now_ms >= s_mute_until_ms);

        if (amp_ok && polarity && moving && steady && interval && not_muted) {
            s_stats.steps++;
            stepped = true;

            if (s_last_step_ms != 0 && dt <= STEP_MAX_INTERVAL) {
                const float inst = 60000.0f / (float)dt;
                s_stats.cadence = (s_stats.cadence <= 0.1f) ? inst
                                 : 0.6f * s_stats.cadence + 0.4f * inst;
            }
            s_last_step_ms = now_ms;

            float inten = (s_stats.cadence - 60.0f) / 120.0f;
            if (inten < 0.0f) inten = 0.0f;
            if (inten > 1.0f) inten = 1.0f;
            s_stats.intensity = inten;
        }

        s_have_valley = false;              /* 一个谷只配一个峰 */
        s_last_valley = 0.0f;
    }

    return stepped;
}

/* 兼容入口：仿真时直接喂"标量信号"（等价于竖直分量） */
bool step_update_svm(float svm, int64_t now_ms)
{
    return step_feed_signal(svm - 1.0f, now_ms);
}

const step_stats_t *step_get(void)
{
    return &s_stats;
}
