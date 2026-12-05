/**
 ****************************************************************************************************
 * @file        ui_page_sedentary.c
 * @brief       ③ 久坐（对应草图 03_久坐，夜间版）
 *
 *   左：环形进度（本次已坐 / 阈值）  右：今日提醒/已起身/上次提醒 + 距下次提醒 + 进度条
 *   底：今日久坐柱状图
 ****************************************************************************************************
 */

#include "ui_page.h"

static lv_obj_t *s_arc;
static lv_obj_t *s_sit;
static lv_obj_t *s_alerts, *s_standups, *s_last;
static lv_obj_t *s_next;
static lv_obj_t *s_bar;
static lv_obj_t *s_day[7];

static void ring_create(lv_obj_t *root)
{
    lv_obj_t *cap = ui_text(root, &lv_font_cn_16, UI_C_DIM, "本次已坐");
    lv_obj_set_pos(cap, 52, 128);

    s_arc = lv_arc_create(root);
    lv_obj_set_size(s_arc, 168, 168);
    lv_obj_set_pos(s_arc, 40, 148);
    lv_arc_set_rotation(s_arc, 135);
    lv_arc_set_bg_angles(s_arc, 0, 270);
    lv_arc_set_range(s_arc, 0, 45);
    lv_obj_remove_style(s_arc, NULL, LV_PART_KNOB);
    lv_obj_clear_flag(s_arc, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_arc_width(s_arc, 12, LV_PART_MAIN);
    lv_obj_set_style_arc_color(s_arc, lv_color_hex(UI_C_BORDER), LV_PART_MAIN);
    lv_obj_set_style_arc_width(s_arc, 12, LV_PART_INDICATOR);
    lv_obj_set_style_arc_color(s_arc, lv_color_hex(UI_C_YELLOW), LV_PART_INDICATOR);

    s_sit = ui_text(s_arc, &lv_font_num_96, UI_C_TEXT, "28");
    lv_obj_align(s_sit, LV_ALIGN_CENTER, 0, -8);
    lv_obj_t *u = ui_text(s_arc, &lv_font_cn_16, UI_C_DIM, "min");
    lv_obj_align(u, LV_ALIGN_CENTER, 0, 46);
}

static void stat(lv_obj_t *root, int x, const char *label, lv_obj_t **val, uint32_t color)
{
    lv_obj_t *l = ui_text(root, &lv_font_cn_16, UI_C_DIM, label);
    lv_obj_set_pos(l, x, 150);
    lv_obj_t *v = ui_text(root, &lv_font_cn_28, color, "--");
    lv_obj_set_pos(v, x, 172);
    *val = v;
}

static lv_obj_t *sedentary_create(lv_obj_t *parent)
{
    lv_obj_t *root = lv_obj_create(parent);
    lv_obj_remove_style_all(root);
    lv_obj_set_size(root, LV_PCT(100), LV_PCT(100));
    lv_obj_clear_flag(root, LV_OBJ_FLAG_SCROLLABLE);

    ui_page_title(root, "久坐", "连续 45 min 无活动触发提醒", NULL);

    /* 右上角阈值胶囊 */
    ui_pill(root, 560, 66, 216, 36, "阈值 45 min", UI_C_DIM, UI_C_TEXT, false);

    ring_create(root);

    stat(root, 350, "今日提醒", &s_alerts,   UI_C_TEXT);
    stat(root, 500, "已起身",   &s_standups, UI_C_TEXT);
    stat(root, 620, "上次提醒", &s_last,     UI_C_TEXT);

    /* 分割线 */
    lv_obj_t *line = lv_obj_create(root);
    lv_obj_remove_style_all(line);
    lv_obj_set_pos(line, 350, 222);
    lv_obj_set_size(line, 400, 1);
    lv_obj_set_style_bg_color(line, lv_color_hex(UI_C_BORDER), 0);
    lv_obj_set_style_bg_opa(line, LV_OPA_COVER, 0);

    lv_obj_t *cap = ui_text(root, &lv_font_cn_16, UI_C_DIM, "距下次提醒");
    lv_obj_set_pos(cap, 350, 240);

    s_next = ui_text(root, &lv_font_num_40, UI_C_YELLOW, "约 17 min");
    lv_obj_set_pos(s_next, 350, 262);

    /* 进度条：轨道 + 填充 */
    s_bar = lv_bar_create(root);
    lv_obj_remove_style_all(s_bar);
    lv_obj_set_pos(s_bar, 350, 318);
    lv_obj_set_size(s_bar, 400, 6);
    lv_bar_set_range(s_bar, 0, 45);
    lv_obj_set_style_bg_color(s_bar, lv_color_hex(UI_C_BORDER), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(s_bar, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_radius(s_bar, 3, LV_PART_MAIN);
    lv_obj_set_style_bg_color(s_bar, lv_color_hex(UI_C_YELLOW), LV_PART_INDICATOR);
    lv_obj_set_style_bg_opa(s_bar, LV_OPA_COVER, LV_PART_INDICATOR);
    lv_obj_set_style_radius(s_bar, 3, LV_PART_INDICATOR);

    lv_obj_t *hint = ui_text(root, &lv_font_cn_16, UI_C_DIM, "走动 30 步自动复位 · 睡眠模式不提醒");
    lv_obj_set_pos(hint, 350, 332);

    /* 今日久坐 */
    lv_obj_t *cap2 = ui_text(root, &lv_font_cn_16, UI_C_DIM, "今日久坐");
    lv_obj_set_pos(cap2, 24, 352);

    /* 底部条带背景 */
    lv_obj_t *strip = ui_card(root, 24, 372, 752, 52);
    lv_obj_set_style_bg_opa(strip, LV_OPA_30, 0);

    for (int i = 0; i < 7; i++) {
        lv_obj_t *b = lv_obj_create(root);
        lv_obj_remove_style_all(b);
        lv_obj_set_size(b, 92, 32);
        lv_obj_set_pos(b, 40 + i * 104, 382);
        lv_obj_set_style_radius(b, 4, 0);
        lv_obj_set_style_bg_color(b, lv_color_hex(i == 4 ? UI_C_YELLOW
                                                      : (ui_theme_is_day() ? 0xC99A2E : 0x8A6A1E)), 0);
        lv_obj_set_style_bg_opa(b, LV_OPA_COVER, 0);
        s_day[i] = b;
    }

    return root;
}

static void sedentary_update(const app_data_t *d)
{
    lv_label_set_text_fmt(s_sit, "%u", (unsigned)d->sit_min);
    lv_arc_set_value(s_arc, (int16_t)(d->sit_min > d->sit_threshold ? d->sit_threshold : d->sit_min));

    lv_label_set_text_fmt(s_alerts,   "%u 次", (unsigned)d->alerts_today);
    lv_label_set_text_fmt(s_standups, "%u 次", (unsigned)d->standups);
    lv_label_set_text_fmt(s_last,     "%02u:%02u", (unsigned)d->last_alert_h, (unsigned)d->last_alert_m);

    const int left = (d->sit_min >= d->sit_threshold) ? 0 : (d->sit_threshold - d->sit_min);
    lv_label_set_text_fmt(s_next, "约 %d min", left);
    lv_bar_set_value(s_bar, left > 45 ? 45 : left, LV_ANIM_OFF);

    for (int i = 0; i < 7; i++) {
        lv_obj_set_style_bg_color(s_day[i], lv_color_hex(i == 4 ? UI_C_YELLOW
                                                     : (ui_theme_is_day() ? 0xC99A2E : 0x8A6A1E)), 0);
    }
}

const ui_page_t ui_page_sedentary = {
    .name   = "久坐",
    .create = sedentary_create,
    .update = sedentary_update,
};
