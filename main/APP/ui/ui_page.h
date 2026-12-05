/**
 ****************************************************************************************************
 * @file        ui_page.h
 * @brief       五个页面（对应 loogic 夜间草图 01~05）
 ****************************************************************************************************
 */

#ifndef __UI_PAGE_H
#define __UI_PAGE_H

#include "lvgl.h"
#include "ui_theme.h"
#include "app_data.h"

typedef struct {
    const char *name;
    lv_obj_t *(*create)(lv_obj_t *parent);
    void (*update)(const app_data_t *d);
} ui_page_t;

extern const ui_page_t ui_page_watchface;   /* 01 表盘 */
extern const ui_page_t ui_page_health;      /* 02 健康 */
extern const ui_page_t ui_page_sedentary;   /* 03 久坐 */
extern const ui_page_t ui_page_sleep;       /* 04 睡眠 */
extern const ui_page_t ui_page_settings;    /* 05 设置 */

#define UI_PAGE_COUNT 5

enum {
    UI_PAGE_WATCHFACE = 0,
    UI_PAGE_HEALTH,
    UI_PAGE_SEDENTARY,
    UI_PAGE_SLEEP,
    UI_PAGE_SETTINGS,
};

const ui_page_t *ui_page_get(int id);

void ui_app_jump(int page);
void ui_app_next(void);
void ui_app_prev(void);

#endif
