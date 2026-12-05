/**
 ****************************************************************************************************
 * @file        ui_page_settings.c
 * @brief       ⑤ 设置（对应草图 05_设置，夜间版）
 *
 *   标题在 y=62，第一行从 y=118 开始，行高 46，行间 1px 分割线
 ****************************************************************************************************
 */

#include "ui_page.h"

#include "esp_log.h"
#include "motor.h"

static const char *TAG = "SETTINGS";

/* 点「弱/中/强」：立刻切到该档位并震一下，方便手感确认 */
static void seg_cb(lv_event_t *e)
{
    const int idx = (int)(uintptr_t)lv_event_get_user_data(e);
    app_data_set_vibration((uint8_t)idx);
    const int duty = motor_set_level(idx + 1);
    motor_pulse(300);
    ESP_LOGI(TAG, "震动档位 -> %d（占空比 %d%%）", idx, duty);
}

/* 「试一下」按钮 */
static void test_cb(lv_event_t *e)
{
    (void)e;
    motor_pulse(400);
}

static lv_obj_t *s_duty_label;

static lv_obj_t *s_bright_val;
static lv_obj_t *s_slider;
static lv_obj_t *s_threshold;
static lv_obj_t *s_seg[3];
static lv_obj_t *s_sw_raise, *s_sw_sleep;

#define ROW_H     46
#define ROW_TOP   118

/* 一行：左侧名称（可选副标题），右侧控件容器，底部 1px 分割线 */
static lv_obj_t *row(lv_obj_t *root, int y, const char *name, const char *sub)
{
    lv_obj_t *l = ui_text(root, &lv_font_cn_20, UI_C_TEXT, name);
    lv_obj_set_pos(l, 24, y);

    if (sub) {
        lv_obj_t *s = ui_text(root, &lv_font_cn_16, UI_C_DIM, sub);
        lv_obj_set_pos(s, 24, y + 26);
    }

    lv_obj_t *line = lv_obj_create(root);
    lv_obj_remove_style_all(line);
    lv_obj_set_pos(line, 24, y + ROW_H - 1);
    lv_obj_set_size(line, 752, 1);
    lv_obj_set_style_bg_color(line, lv_color_hex(UI_C_BORDER), 0);
    lv_obj_set_style_bg_opa(line, LV_OPA_COVER, 0);

    lv_obj_t *r = lv_obj_create(root);
    lv_obj_remove_style_all(r);
    lv_obj_set_pos(r, 400, y - 2);
    lv_obj_set_size(r, 376, ROW_H);
    lv_obj_clear_flag(r, LV_OBJ_FLAG_SCROLLABLE);
    return r;
}

static void seg_button(lv_obj_t *parent, int idx, int x, const char *txt)
{
    lv_obj_t *b = lv_obj_create(parent);
    lv_obj_remove_style_all(b);
    lv_obj_set_pos(b, x, 8);
    lv_obj_set_size(b, 48, 30);
    lv_obj_set_style_radius(b, 15, 0);
    lv_obj_set_style_bg_opa(b, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(b, lv_color_hex(idx == 1 ? UI_C_ACCENT : UI_C_CARD), 0);
    lv_obj_add_flag(b, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(b, seg_cb, LV_EVENT_CLICKED, (void *)(uintptr_t)idx);
    lv_obj_t *l = ui_text(b, &lv_font_cn_16, idx == 1 ? UI_C_BG : UI_C_TEXT, txt);
    lv_obj_center(l);
    s_seg[idx] = b;
}

static lv_obj_t *settings_create(lv_obj_t *parent)
{
    lv_obj_t *root = lv_obj_create(parent);
    lv_obj_remove_style_all(root);
    lv_obj_set_size(root, LV_PCT(100), LV_PCT(100));
    lv_obj_clear_flag(root, LV_OBJ_FLAG_SCROLLABLE);

    ui_page_title(root, "设置", NULL, NULL);

    int y = ROW_TOP;

    /* 1 亮度：滑块 */
    lv_obj_t *r1 = row(root, y, "亮度", NULL);
    s_slider = lv_slider_create(r1);
    lv_obj_set_size(s_slider, 250, 8);
    lv_obj_align(s_slider, LV_ALIGN_LEFT_MID, 0, 0);
    lv_slider_set_range(s_slider, 10, 100);
    lv_slider_set_value(s_slider, 60, LV_ANIM_OFF);
    lv_obj_set_style_bg_color(s_slider, lv_color_hex(UI_C_BORDER), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(s_slider, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_radius(s_slider, 4, LV_PART_MAIN);
    lv_obj_set_style_bg_color(s_slider, lv_color_hex(UI_C_ACCENT), LV_PART_INDICATOR);
    lv_obj_set_style_bg_opa(s_slider, LV_OPA_COVER, LV_PART_INDICATOR);
    lv_obj_set_style_radius(s_slider, 4, LV_PART_INDICATOR);
    lv_obj_set_style_bg_color(s_slider, lv_color_hex(UI_C_TEXT), LV_PART_KNOB);
    lv_obj_set_style_bg_opa(s_slider, LV_OPA_COVER, LV_PART_KNOB);
    s_bright_val = ui_text(r1, &lv_font_cn_16, UI_C_TEXT, "60%");
    lv_obj_align(s_bright_val, LV_ALIGN_RIGHT_MID, 0, 0);
    y += ROW_H;

    /* 2 久坐阈值：- 45 min + */
    lv_obj_t *r2 = row(root, y, "久坐阈值", NULL);
    ui_pill(r2, 130, 6, 46, 34, "-", UI_C_BORDER, UI_C_TEXT, false);
    s_threshold = ui_text(r2, &lv_font_cn_20, UI_C_TEXT, "45 min");
    lv_obj_set_pos(s_threshold, 188, 11);
    ui_pill(r2, 274, 6, 46, 34, "+", UI_C_BORDER, UI_C_TEXT, false);
    y += ROW_H;

    /* 3 震动强度：弱 / 中 / 强（点击立即生效并震动）+ 试一下 */
    lv_obj_t *r3 = row(root, y, "震动强度", NULL);
    seg_button(r3, 0, 84, "弱");
    seg_button(r3, 1, 138, "中");
    seg_button(r3, 2, 192, "强");

    s_duty_label = ui_text(r3, &lv_font_cn_16, UI_C_DIM, "");
    lv_obj_set_pos(s_duty_label, 250, 14);

    lv_obj_t *btn_test = ui_pill(r3, 298, 8, 74, 30, "试一下", UI_C_ACCENT, UI_C_BG, true);
    lv_obj_add_event_cb(btn_test, test_cb, LV_EVENT_CLICKED, NULL);
    y += ROW_H;

    /* 4 抬腕亮屏 */
    lv_obj_t *r4 = row(root, y, "抬腕亮屏", NULL);
    s_sw_raise = lv_switch_create(r4);
    lv_obj_set_size(s_sw_raise, 56, 28);
    lv_obj_align(s_sw_raise, LV_ALIGN_RIGHT_MID, 0, 0);
    lv_obj_add_state(s_sw_raise, LV_STATE_CHECKED);
    lv_obj_set_style_bg_color(s_sw_raise, lv_color_hex(UI_C_ACCENT), LV_PART_INDICATOR | LV_STATE_CHECKED);
    y += ROW_H;

    /* 5 睡眠监测 */
    lv_obj_t *r5 = row(root, y, "睡眠监测", "22:00-08:00");
    s_sw_sleep = lv_switch_create(r5);
    lv_obj_set_size(s_sw_sleep, 56, 28);
    lv_obj_align(s_sw_sleep, LV_ALIGN_RIGHT_MID, 0, 0);
    lv_obj_add_state(s_sw_sleep, LV_STATE_CHECKED);
    lv_obj_set_style_bg_color(s_sw_sleep, lv_color_hex(UI_C_ACCENT), LV_PART_INDICATOR | LV_STATE_CHECKED);
    y += ROW_H;

    /* 6 同步间隔 */
    lv_obj_t *r6 = row(root, y, "同步间隔", NULL);
    lv_obj_t *v6 = ui_text(r6, &lv_font_cn_16, UI_C_DIM, "15 min >");
    lv_obj_align(v6, LV_ALIGN_RIGHT_MID, 0, 0);
    y += ROW_H;

    /* 7 恢复出厂 */
    lv_obj_t *l7 = ui_text(root, &lv_font_cn_20, UI_C_RED, "恢复出厂");
    lv_obj_set_pos(l7, 24, y);
    lv_obj_t *v7 = ui_text(root, &lv_font_cn_16, UI_C_DIM, "二次确认");
    lv_obj_align(v7, LV_ALIGN_TOP_RIGHT, -24, y + 4);

    return root;
}

static void settings_update(const app_data_t *d)
{
    lv_label_set_text_fmt(s_bright_val, "%u%%", (unsigned)d->brightness);
    lv_slider_set_value(s_slider, d->brightness, LV_ANIM_OFF);
    lv_label_set_text_fmt(s_threshold, "%u min", (unsigned)d->sit_threshold);

    for (int i = 0; i < 3; i++) {
        const bool on = (i == d->vibration);
        lv_obj_set_style_bg_color(s_seg[i], lv_color_hex(on ? UI_C_ACCENT : UI_C_CARD), 0);
        lv_obj_t *l = lv_obj_get_child(s_seg[i], 0);
        if (l) lv_obj_set_style_text_color(l, lv_color_hex(on ? UI_C_BG : UI_C_TEXT), 0);
    }

    if (s_duty_label) {
        static const uint8_t duty_pct[3] = {MOTOR_DUTY_LOW, MOTOR_DUTY_MID, MOTOR_DUTY_HIGH};
        lv_label_set_text_fmt(s_duty_label, "%u%%", (unsigned)duty_pct[d->vibration > 2 ? 2 : d->vibration]);
    }

    if (d->raise_wake) lv_obj_add_state(s_sw_raise, LV_STATE_CHECKED);
    else               lv_obj_clear_state(s_sw_raise, LV_STATE_CHECKED);
    if (d->sleep_monitor) lv_obj_add_state(s_sw_sleep, LV_STATE_CHECKED);
    else                  lv_obj_clear_state(s_sw_sleep, LV_STATE_CHECKED);
}

const ui_page_t ui_page_settings = {
    .name   = "设置",
    .create = settings_create,
    .update = settings_update,
};
