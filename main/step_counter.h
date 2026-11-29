/**
 ****************************************************************************************************
 * @file        step_counter.h
 * @brief       第 08 课：计步算法（v2：带通滤波 + 峰谷配对 + 最小峰距 + 抖动抑制）
 *
 * 处理链：SVM → 带通(0.5–4 Hz) → 窗口峰峰值 → 自适应阈值 → 峰谷配对 → 峰距 → 抖动抑制 → 计一步
 *
 * 相比 v1 的改进：
 *   v1：SVM 直接上穿 mean+K·std 阈值（含 1 g 重力，阈值被低频拖偏）
 *   v2：先带通去掉重力与高频噪声，再用"峰谷配对 + 峰距 + 过零率"三重约束
 ****************************************************************************************************
 */

#ifndef __STEP_COUNTER_H
#define __STEP_COUNTER_H

#include <stdbool.h>
#include <stdint.h>

/* ---------------- 可调参数（第 08 课参数表，改这里即可） ---------------- */

#define STEP_HP_ALPHA       0.86f   /* 高通系数，fc ≈ 0.5 Hz @ 20 Hz 采样（去重力） */
#define STEP_LP_ALPHA       0.55f   /* 低通系数，fc ≈ 4 Hz @ 20 Hz 采样（去高频噪声） */
#define STEP_WIN_N          30      /* 统计窗口：30 × 50 ms = 1.5 s */
#define STEP_TH_RATIO       0.35f   /* 自适应阈值 = 窗口峰峰值 × 该比例 */
#define STEP_TH_FLOOR       0.05f   /* 阈值下限（g），防止静止时过小 */
#define STEP_MOTION_SPAN    0.10f   /* 峰峰值超过它才算"在动"（g） */
#define STEP_ZCR_MAX        10      /* 1.5 s 窗口内过零次数上限，超过判定为抖手 */
#define STEP_MIN_INTERVAL   300     /* 相邻两步最短间隔（ms）→ ≤200 步/分 */
#define STEP_MAX_INTERVAL   2000    /* 相邻两步最长间隔（ms）→ ≥30 步/分 */

typedef struct {
    uint32_t steps;         /* 累计步数 */
    float    cadence;       /* 步频（步/分钟），平滑值 */
    float    intensity;     /* 活动强度 0~1（按步频归一） */
    float    last_th;       /* 当前动态阈值，便于观察 */
} step_stats_t;

/** 初始化：mute_ms 为上电后的初始屏蔽时长 */
void step_init(uint32_t mute_ms);

/** 清零步数与内部状态（测试前调用） */
void step_reset(void);

/**
 * @brief  喂一个样本
 * @param  ax, ay, az  加速度（g）
 * @param  now_ms      时间戳（ms），必须单调递增
 * @return true 表示这一样本被判定为"走了一步"
 */
bool step_update(float ax, float ay, float az, int64_t now_ms);

/** 直接喂"竖直分量"标量（供仿真测试用） */
bool step_feed_signal(float vertical, int64_t now_ms);

/** 兼容旧接口：喂合加速度直�� */
bool step_update_svm(float svm, int64_t now_ms);

/** 屏蔽一段时间内不计数（马达震动、用户抖手等） */
void step_mute(uint32_t ms);

/** 取统计值 */
const step_stats_t *step_get(void);

#endif
