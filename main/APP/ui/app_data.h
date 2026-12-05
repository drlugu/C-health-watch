/**
 ****************************************************************************************************
 * @file        app_data.h
 * @brief       界面数据模型（字段与 loogic 夜间草图一致）
 ****************************************************************************************************
 */

#ifndef __APP_DATA_H
#define __APP_DATA_H

#include <stdbool.h>
#include <stdint.h>
#include <time.h>

typedef struct {
    /* 时间 */
    uint8_t hour, minute, second;
    uint8_t month, day, weekday;

    /* 运动（表盘 + 健康页） */
    uint32_t steps;
    uint16_t cadence;       /* 步/分 */
    uint16_t kcal;
    uint16_t distance100;   /* 距离 ×100，如 520 = 5.20 km */
    uint8_t  hourly[17];    /* 今日步数·每小时（0~16 点，最后一格为 17 以后合计） */

    /* 心率血氧 */
    uint8_t hr;
    uint8_t spo2;
    uint8_t hr_min, hr_max;

    /* 体温 */
    uint16_t temp10;        /* ×10，365 = 36.5 */
    uint16_t temp_base10;
    bool     temp_enabled;  /* 温度传感器是否接入 */

    /* 久坐 */
    uint16_t sit_min;       /* 本次已坐 */
    uint16_t sit_threshold; /* 阈值 */
    uint8_t  alerts_today;
    uint8_t  standups;
    uint8_t  last_alert_h, last_alert_m;
    uint8_t  week_sit[7];

    /* 睡眠 */
    uint8_t  sleep_score;
    uint8_t  sleep_in_h, sleep_in_m;
    uint16_t deep_min, rem_min, total_min;
    uint8_t  snore_times;
    uint16_t snore_min;
    uint8_t  apnea_cnt;
    uint8_t  ahi10;         /* ×10，8 = AHI≈0.8 */

    /* 设置 */
    uint8_t  brightness;
    uint8_t  vibration;     /* 0 弱 / 1 中 / 2 强 */
    bool     raise_wake;
    bool     sleep_monitor;
    uint8_t  sync_min;
} app_data_t;

void app_data_init(void);
void app_data_sync_time(const struct tm *tm);   /* 用真实时间覆盖 时/分/秒/日期 */

/** 写入真实温度（temp10 = ℃×10）；ok=false 表示传感器未接 */
void app_data_set_temp(int temp10, bool ok);

/** 设置震动档位 0=弱 1=中 2=强 */
void app_data_set_vibration(uint8_t level);
void app_data_tick(void);
const app_data_t *app_data_get(void);

#endif
