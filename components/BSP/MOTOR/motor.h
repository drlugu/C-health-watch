/**
 ****************************************************************************************************
 * @file        motor.h
 * @brief       震动马达驱动（0830 扁平马达 + 2N7002 低边开关 + 1N4148 续流）
 *
 * 依据：《ESP32-S3 智能健康手环课程设计方案》第 3.4.6 节「按键与震动马达」
 *
 *   硬件连接
 *     马达正极  → 3V3
 *     马达负极  → 2N7002 漏极
 *     2N7002 源极 → GND
 *     2N7002 栅极 → GPIO5（经 1 kΩ），栅极对地 10 kΩ 下拉
 *     1N4148    → 反并联马达两端（阴极 3V3，阳极漏极）
 *
 *   驱动方式
 *     GPIO5 输出 4 kHz PWM（LEDC 定时器 0 / 通道 0），占空比 0–100% 调强度
 *
 *   行为约定（设计方案 3.4.6 + 课件第 08/09 课）
 *     · 久坐提醒：震动 2 s → 停 1 s → 共 3 次
 *     · 震动期间及结束后 300 ms 内，计步与跌倒判定必须暂停（motor_is_muted()）
 *     · 全部非阻塞：调用即返回，实际输出由内部任务完成
 ****************************************************************************************************
 */

#ifndef __MOTOR_H
#define __MOTOR_H

#include <stdbool.h>
#include <stdint.h>

/*------------------------------------------------------------------
 * 可调参数
 *----------------------------------------------------------------*/
#define MOTOR_GPIO              (5)         /* MOTOR_PWM，见引脚表 */
#define MOTOR_LEDC_TIMER        (0)         /* LEDC 定时器 0 */
#define MOTOR_LEDC_CHANNEL      (0)         /* LEDC 通道 0 */
#define MOTOR_PWM_FREQ_HZ       (4000)      /* 4 kHz：调强度，避开人声与 IMU 带宽 */

/* 强度档位（对应设置页"弱 / 中 / 强"） */
#define MOTOR_LEVEL_WEAK        (45)
#define MOTOR_LEVEL_MID         (70)
#define MOTOR_LEVEL_STRONG      (100)

/* 低于该占空比马达可能转不起来（0830 启动电压 2.7 V），做下限保护 */
#define MOTOR_PERCENT_MIN       (30)

/* 震动静默窗口：震动结束后再屏蔽这么久，避免自己把自己"震"出步数 */
#define MOTOR_MUTE_TAIL_MS      (300)

/*------------------------------------------------------------------
 * 接口
 *----------------------------------------------------------------*/

/**
 * @brief  初始化马达（创建 LEDC PWM + 后台任务），上电后可调用一次
 */
void motor_init(void);

/**
 * @brief  立即输出指定强度，不自动关闭（调试用，正常业务请用下面的模式函数）
 * @param  percent 0 = 停，1~100 = 强度（低于 MOTOR_PERCENT_MIN 会被抬到下限）
 */
void motor_set(uint8_t percent);

/** @brief  立即停止 */
void motor_stop(void);

/**
 * @brief  单次震动
 * @param  percent 强度 0~100
 * @param  on_ms   持续时间（ms）
 * @note   非阻塞；若当前正在执行另一个模式，本次请求会被排队
 */
void motor_pulse(uint8_t percent, uint16_t on_ms);

/**
 * @brief  久坐提醒：2 s 震动 → 1 s 间隔 → 共 3 次（设计方案 FR-05）
 */
void motor_alert_sedentary(void);

/**
 * @brief  跌倒提醒：长震 1.5 s（设计方案中"跌倒"与"久坐"共用马达）
 */
void motor_alert_fall(void);

/**
 * @brief  按键/操作反馈：短震 80 ms
 */
void motor_feedback_tap(void);

/**
 * @brief  设置页"试震"：按当前强度震 300 ms
 */
void motor_test(void);

/**
 * @brief  马达是否正在震动或处于静默窗口内
 * @retval true = 计步/跌倒判定应暂停
 * @note   计步任务里这样用：
 *             if (!motor_is_muted()) { step_feed_sample(...); }
 */
bool motor_is_muted(void);

#endif
