/**
 ****************************************************************************************************
 * @file        app_time.h
 * @brief       系统时间：用编译时间做初值，之后由 RTC 走时；可选 NTP 校时
 ****************************************************************************************************
 */

#ifndef __APP_TIME_H
#define __APP_TIME_H

#include <stdbool.h>
#include <time.h>

/** 初始化时间（开机时调用一次） */
void app_time_init(void);

/** 取当前时间（本地时区，东八区）；失败返回 false */
bool app_time_now(struct tm *out);

/** 把当前时间写进 NVS（每分钟调用一次） */
void app_time_save(void);

/** 是否需要切到白天模式（06:00 ~ 18:00 为白天） */
bool app_time_is_daytime(void);

#endif
