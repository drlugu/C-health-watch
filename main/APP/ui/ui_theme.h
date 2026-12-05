/**
 ****************************************************************************************************
 * @file        ui_theme.h
 * @brief       配色、字体与通用控件（取值自 loogic 夜间模式草图）
 ****************************************************************************************************
 */

#ifndef __UI_THEME_H
#define __UI_THEME_H

#include "lvgl.h"

/* ---------------- 配色：运行时调色板（日间 / 夜间） ---------------- */
typedef struct {
    uint32_t bg;        /* 页面底色 */
    uint32_t card;      /* 卡片底 */
    uint32_t border;    /* 描边 / 分割线 */
    uint32_t text;      /* 主文字 */
    uint32_t dim;       /* 次要文字 */
    uint32_t accent;    /* 青绿：步数 / 强调 / 已选 */
    uint32_t red;       /* 红：心率 / 异常 */
    uint32_t yellow;    /* 黄：体温 / 久坐 */
    uint32_t purple;    /* 紫：深睡分期 */
    bool     day;       /* 是否白天模式 */
} ui_palette_t;

const ui_palette_t *ui_pal(void);
void ui_theme_set_day(bool day);
bool ui_theme_is_day(void);

#define UI_C_BG      (ui_pal()->bg)
#define UI_C_CARD    (ui_pal()->card)
#define UI_C_BORDER  (ui_pal()->border)
#define UI_C_TEXT    (ui_pal()->text)
#define UI_C_DIM     (ui_pal()->dim)
#define UI_C_ACCENT  (ui_pal()->accent)
#define UI_C_RED     (ui_pal()->red)
#define UI_C_YELLOW  (ui_pal()->yellow)
#define UI_C_PURPLE  (ui_pal()->purple)

/* ---------------- 字体 ---------------- */
LV_FONT_DECLARE(lv_font_cn_16);     /* 正文 / 标签 */
LV_FONT_DECLARE(lv_font_cn_20);
LV_FONT_DECLARE(lv_font_cn_28);     /* 页面标题 */
LV_FONT_DECLARE(lv_font_num_40);    /* 卡片大数字 */
LV_FONT_DECLARE(lv_font_num_96);    /* 表盘大时间 */
LV_FONT_DECLARE(lv_font_digit_64);

#define UI_W  800
#define UI_H  480

/* ---------------- 通用控件 ---------------- */

void      ui_screen_init(lv_obj_t *scr);

/** 文字 */
lv_obj_t *ui_text(lv_obj_t *parent, const lv_font_t *font, uint32_t color, const char *txt);

/** 卡片：深色底 + 1px 描边 + 圆角 */
lv_obj_t *ui_card(lv_obj_t *parent, int x, int y, int w, int h);

/** 顶部状态栏：左侧时间，右侧 月亮/蓝牙/WiFi/电池 */
void ui_status_bar(lv_obj_t *root, const char *time_str);

/** 页面标题区：标题 + 副标题，可选右侧文字 */
void ui_page_title(lv_obj_t *root, const char *title, const char *sub, const char *right);

/** 圆角胶囊 */
lv_obj_t *ui_pill(lv_obj_t *parent, int x, int y, int w, int h,
                  const char *txt, uint32_t bg, uint32_t fg, bool filled);

#endif
