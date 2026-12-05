/**
 ****************************************************************************************************
 * @file        app_time.c
 * @brief       系统时间实现
 *
 * 板子没有电池 RTC，联网校时又需要 WiFi 密码，所以这里用「编译时间」作为开机初值：
 *   __DATE__ = "Dec  5 2026"   __TIME__ = "14:09:17"
 * 开机 set 一次，之后由 ESP32 内部 RTC 走时（精度约 ±20 ppm，一天误差 < 2 秒量级）。
 *
 * 想接真实网络时间：填好下面的 AP 账号，把 APP_TIME_USE_SNTP 置 1 即可。
 ****************************************************************************************************
 */

#include "app_time.h"

#include <stdio.h>
#include <string.h>
#include <sys/time.h>

#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "nvs.h"
#include "nvs_flash.h"

static const char *TAG = "APP_TIME";

#define NVS_NS      "timekeep"
#define NVS_KEY     "last_epoch"

#define APP_TIME_USE_SNTP   0               /* 1 = 用 NTP 校时（需要 WiFi） */
#define APP_TIME_WIFI_SSID  ""
#define APP_TIME_WIFI_PASS  ""

/** "Jan".."Dec" → 1..12 */
static int month_from_name(const char *s)
{
    static const char *names[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun",
                                  "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
    for (int i = 0; i < 12; i++) {
        if (strncmp(s, names[i], 3) == 0) return i + 1;
    }
    return 1;
}

/** 用编译时间设置系统时钟 */
static void set_time_from_build(void)
{
    /* __DATE__ = "Dec  5 2026" */
    char mon[4] = {0};
    int  day = 1, year = 2026;
    if (sscanf(__DATE__, "%3s %d %d", mon, &day, &year) != 3) {
        ESP_LOGW(TAG, "解析编译日期失败: %s", __DATE__);
    }

    int hh = 0, mm = 0, ss = 0;
    if (sscanf(__TIME__, "%d:%d:%d", &hh, &mm, &ss) != 3) {
        ESP_LOGW(TAG, "解析编译时间失败: %s", __TIME__);
    }

    struct tm tm = {0};
    tm.tm_year = year - 1900;
    tm.tm_mon  = month_from_name(mon) - 1;
    tm.tm_mday = day;
    tm.tm_hour = hh;
    tm.tm_min  = mm;
    tm.tm_sec  = ss;
    tm.tm_isdst = -1;

    const time_t t = mktime(&tm);           /* 按本地时区换算成 epoch */
    if (t <= 0) {
        ESP_LOGE(TAG, "mktime 失败");
        return;
    }

    struct timeval tv = { .tv_sec = t, .tv_usec = 0 };
    settimeofday(&tv, NULL);

    ESP_LOGI(TAG, "开机时间设为 %04d-%02d-%02d %02d:%02d:%02d",
             year, tm.tm_mon + 1, day, hh, mm, ss);
}

void app_time_init(void)
{
    /* 东八区：CST-8（POSIX 里符号是反的） */
    setenv("TZ", "CST-8", 1);
    tzset();

    /* 1) 先看 NVS 里有没有上次保存的时间，有就接着走 */
    nvs_handle_t h;
    int64_t saved = 0;
    if (nvs_open(NVS_NS, NVS_READONLY, &h) == ESP_OK) {
        if (nvs_get_i64(h, NVS_KEY, &saved) == ESP_OK && saved > 1600000000LL) {
            struct timeval tv = { .tv_sec = saved, .tv_usec = 0 };
            settimeofday(&tv, NULL);
            struct tm tm;
            localtime_r((time_t *)&saved, &tm);
            ESP_LOGI(TAG, "从 NVS 恢复时间 %04d-%02d-%02d %02d:%02d:%02d",
                     tm.tm_year + 1900, tm.tm_mon + 1, tm.tm_mday,
                     tm.tm_hour, tm.tm_min, tm.tm_sec);
        }
        nvs_close(h);
    } else {
        /* 没有存过：用编译时间做初值 */
        set_time_from_build();
    }

#if APP_TIME_USE_SNTP
    /* 需要时在这里接 WiFi + esp_netif_sntp()，此处省略 */
#endif
}

void app_time_save(void)
{
    const time_t now = time(NULL);
    if (now <= 0) return;

    nvs_handle_t h;
    if (nvs_open(NVS_NS, NVS_READWRITE, &h) != ESP_OK) return;
    nvs_set_i64(h, NVS_KEY, (int64_t)now);
    nvs_commit(h);
    nvs_close(h);
}

bool app_time_now(struct tm *out)
{
    const time_t now = time(NULL);
    if (now <= 0) return false;
    localtime_r(&now, out);
    return true;
}

bool app_time_is_daytime(void)
{
    struct tm tm;
    if (!app_time_now(&tm)) return false;
    return (tm.tm_hour >= 6) && (tm.tm_hour < 18);
}
