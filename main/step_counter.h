/**
 ****************************************************************************************************
 * @file        step_counter.h
 * @brief       第 08 课：计步算法（动态阈值 + 峰谷对 + 时间窗 + 干扰屏蔽）
 *
 * 处理链：SVM → 低通 → 窗口均值/标准差 → 动态阈值 → 上穿检测 → 峰谷差 → 时间窗 → 记一步
 *
 * 四个概念对应四个函数/参数：
 *   动态阈值   threshold = mean + K * std        （K 可调，静止时 std 小、阈值自动抬高）
 *   峰谷对     peak - valley > MIN_DIFF          （微小抖动被这一步滤掉）
 *   时间窗     MIN_INTERVAL < Δt < MAX_INTERVAL  （过密/过疏都不计）
 *   干扰屏蔽   step_mute(ms)                     （马达震动期间暂停计数）
 ****************************************************************************************************
 */

#ifndef __STEP_COUNTER_H
#define __STEP_COUNTER_H

#include <stdbool.h>
#include <stdint.h>

/* 可调参数（第 08 课要交"参数表"，改这里即可） */
#define STEP_K              0.60f   /* 动态阈值系数：阈值 = 均值 + K×标准差 */
#define STEP_MIN_DIFF       0.12f   /* 峰谷差下限（g），小于它不算一步 */
#define STEP_MIN_INTERVAL   250     /* 相邻两步最短间隔（ms）→ 上限 240 步/分 */
#define STEP_MAX_INTERVAL   2000    /* 相邻两步最长间隔（ms）→ 下限 30 步/分 */
#define STEP_LPF_ALPHA      0.30f   /* 一阶低通系数，越小越平滑 */
#define STEP_WINDOW_N       50      /* 统计窗口长度（50 × 50 ms = 2.5 s） */
#define STEP_TH_MIN         1.02f   /* 动态阈值下限（g），防止静止时阈值过低 */
#define STEP_TH_MAX         1.60f   /* 动态阈值上限（g） */

typedef struct {
    uint32_t steps;         /* 累计步数 */
    float    cadence;       /* 步频（步/分钟），最近一步的平滑值 */
    float    intensity;     /* 活动强度：0~1，按步频归一（60 步/分 = 0.0，180 = 1.0） */
    float    last_th;       /* 最近一次使用的动态阈值，便于观察 */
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

/** 直接喂 SVM（供仿真测试用，跳过开方） */
bool step_update_svm(float svm, int64_t now_ms);

/** 屏蔽一段时间内不计数（马达震动、用户抖手等） */
void step_mute(uint32_t ms);

/** 取统计值 */
const step_stats_t *step_get(void);

#endif
