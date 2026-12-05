/**
 ****************************************************************************************************
 * @file        app_data.c
 * @brief       数据模型实现（模拟数据；接真实传感器时只改本文件）
 ****************************************************************************************************
 */

#include "app_data.h"

static app_data_t s_d;
static uint32_t   s_rand = 0x2468ACE0u;
static uint32_t   s_sec  = 0;

static uint32_t rnd(uint32_t max)
{
    s_rand = s_rand * 1103515245u + 12345u;
    return ((s_rand >> 16) & 0x7FFF) % max;
}

void app_data_init(void)
{
    s_d.hour = 22;
    s_d.minute = 41;
    s_d.second = 0;
    s_d.month = 11;
    s_d.day = 7;
    s_d.weekday = 6;                    /* 周六 */

    s_d.steps = 8432;
    s_d.cadence = 112;
    s_d.kcal = 236;
    s_d.distance100 = 520;              /* 5.20 km */
    static const uint8_t h[17] = {2, 6, 18, 42, 68, 55, 92, 70, 48, 88, 62, 40, 24, 12, 5, 2, 0};
    for (int i = 0; i < 17; i++) s_d.hourly[i] = h[i];

    s_d.hr = 72;
    s_d.spo2 = 98;
    s_d.hr_min = 60;
    s_d.hr_max = 100;

    s_d.temp10 = 365;
    s_d.temp_base10 = 364;

    s_d.sit_min = 28;
    s_d.sit_threshold = 45;
    s_d.alerts_today = 3;
    s_d.standups = 2;
    s_d.last_alert_h = 14;
    s_d.last_alert_m = 10;
    static const uint8_t w[7] = {38, 22, 61, 34, 45, 18, 30};
    for (int i = 0; i < 7; i++) s_d.week_sit[i] = w[i];

    s_d.sleep_score = 78;
    s_d.sleep_in_h = 22;
    s_d.sleep_in_m = 41;
    s_d.deep_min = 96;                  /* 1.6 h */
    s_d.rem_min  = 84;                  /* 1.4 h */
    s_d.total_min = 432;                /* 7 h 12 m */
    s_d.snore_times = 18;
    s_d.snore_min = 42;
    s_d.apnea_cnt = 6;
    s_d.ahi10 = 8;

    s_d.brightness = 60;
    s_d.vibration = 1;
    s_d.raise_wake = true;
    s_d.sleep_monitor = true;
    s_d.sync_min = 15;

    s_sec = 0;
}

void app_data_set_temp(int temp10, bool ok)
{
    s_d.temp_enabled = ok;
    if (ok && temp10 > -400 && temp10 < 1250) {
        s_d.temp10 = (uint16_t)temp10;
    }
}

void app_data_set_vibration(uint8_t level)
{
    s_d.vibration = (uint8_t)(level > 2 ? 2 : level);
}

void app_data_sync_time(const struct tm *tm)
{
    s_d.hour    = (uint8_t)tm->tm_hour;
    s_d.minute  = (uint8_t)tm->tm_min;
    s_d.second  = (uint8_t)tm->tm_sec;
    s_d.month   = (uint8_t)(tm->tm_mon + 1);
    s_d.day     = (uint8_t)tm->tm_mday;
    s_d.weekday = (uint8_t)tm->tm_wday;
}

void app_data_tick(void)
{
    s_sec++;

    /* 运动：20 秒一阶段 */
    const uint32_t phase = (s_sec / 20) % 3;
    s_d.cadence = (uint16_t)(phase == 0 ? 0 : (96 + rnd(30)));
    if (s_d.cadence > 0) {
        s_d.steps += s_d.cadence / 60 + (rnd(2) ? 1 : 0);
        s_d.distance100 = (uint16_t)((uint32_t)s_d.steps * 65 / 1000);   /* 0.65 m/步 */
        s_d.kcal = (uint16_t)(s_d.steps / 36);
        s_d.hourly[(s_d.hour < 17) ? s_d.hour : 16]++;
    }

    /* 久坐 */
    if (s_d.cadence > 60) {
        if (s_d.sit_min > 0) { s_d.standups++; }
        s_d.sit_min = 0;
    } else if (s_d.sit_min < 999) {
        s_d.sit_min++;
    }

    /* 生理 */
    s_d.hr = (uint8_t)(68 + rnd(10) + (phase == 2 ? 8 : 0));
    s_d.spo2 = (uint8_t)(96 + rnd(3));
    /* 温度由 TMP117 提供，这里不再伪造 */
}

const app_data_t *app_data_get(void)
{
    return &s_d;
}
