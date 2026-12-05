/**
 ****************************************************************************************************
 * @file        ui_page_health.c
 * @brief       ② 健康（对应草图 02_健康，夜间版）
 *
 *   三张大卡（运动 / 心率血氧 / 体温）+ 今日步数·每小时柱状图
 ****************************************************************************************************
 */

#include "ui_page.h"

static lv_obj_t *s_steps, *s_dist, *s_cad;
static lv_obj_t *s_hr, *s_hr_l1, *s_hr_l2;
static lv_obj_t *s_temp, *s_temp_l1, *s_temp_l2;
static lv_obj_t *s_bar[17];
static lv_obj_t *s_u_steps, *s_u_hr, *s_u_temp;
static lv_obj_t *s_today;

/* 一张大卡：顶部色条 + 名称 + 大数字 + 两行说明 */
static void big_card(lv_obj_t *root, int x, uint32_t accent, const char *name,
                     lv_obj_t **val, const char *unit, lv_obj_t **unit_out,
                     lv_obj_t **line1, lv_obj_t **line2)
{
    lv_obj_t *c = ui_card(root, x, 130, 240, 168);

    lv_obj_t *bar = lv_obj_create(c);
    lv_obj_remove_style_all(bar);
    lv_obj_set_pos(bar, 14, 14);
    lv_obj_set_size(bar, 48, 4);
    lv_obj_set_style_radius(bar, 2, 0);
    lv_obj_set_style_bg_color(bar, lv_color_hex(accent), 0);
    lv_obj_set_style_bg_opa(bar, LV_OPA_COVER, 0);

    lv_obj_t *t = ui_text(c, &lv_font_cn_16, UI_C_DIM, name);
    lv_obj_set_pos(t, 14, 28);

    lv_obj_t *v = ui_text(c, &lv_font_num_40, UI_C_TEXT, "--");
    lv_obj_set_pos(v, 14, 52);
    *val = v;

    lv_obj_t *u = ui_text(c, &lv_font_cn_16, UI_C_DIM, unit);
    lv_obj_align_to(u, v, LV_ALIGN_OUT_RIGHT_BOTTOM, 6, -6);
    *unit_out = u;

    lv_obj_t *l1 = ui_text(c, &lv_font_cn_16, UI_C_DIM, "");
    lv_obj_set_pos(l1, 14, 108);
    *line1 = l1;

    lv_obj_t *l2 = ui_text(c, &lv_font_cn_16, UI_C_DIM, "");
    lv_obj_set_pos(l2, 14, 132);
    *line2 = l2;
}

static lv_obj_t *health_create(lv_obj_t *parent)
{
    lv_obj_t *root = lv_obj_create(parent);
    lv_obj_remove_style_all(root);
    lv_obj_set_size(root, LV_PCT(100), LV_PCT(100));
    lv_obj_clear_flag(root, LV_OBJ_FLAG_SCROLLABLE);

    ui_page_title(root, "健康", "运动 · 心率血氧 · 体温", NULL);
    s_today = ui_text(root, &lv_font_cn_16, UI_C_DIM, "今日 --/--");
    lv_obj_align(s_today, LV_ALIGN_TOP_RIGHT, -24, 78);

    big_card(root,  32, UI_C_ACCENT, "运动",     &s_steps, "步",  &s_u_steps, &s_dist,    &s_cad);
    big_card(root, 288, UI_C_RED,    "心率血氧", &s_hr,    "bpm", &s_u_hr,    &s_hr_l1,   &s_hr_l2);
    big_card(root, 544, UI_C_YELLOW, "体温",     &s_temp,  "℃",   &s_u_temp,  &s_temp_l1, &s_temp_l2);

    /* 今日步数·每小时 */
    lv_obj_t *t = ui_text(root, &lv_font_cn_16, UI_C_DIM, "今日步数 · 每小时");
    lv_obj_set_pos(t, 24, 318);

    lv_obj_t *area = lv_obj_create(root);
    lv_obj_remove_style_all(area);
    lv_obj_set_pos(area, 24, 344);
    lv_obj_set_size(area, 752, 66);
    lv_obj_clear_flag(area, LV_OBJ_FLAG_SCROLLABLE);

    const int n = 17;
    const int bar_w = 10, gap = 34;
    for (int i = 0; i < n; i++) {
        lv_obj_t *b = lv_obj_create(area);
        lv_obj_remove_style_all(b);
        lv_obj_set_size(b, bar_w, 8);
        lv_obj_set_pos(b, 44 + i * gap, 58 - 8);
        lv_obj_set_style_radius(b, 3, 0);
        lv_obj_set_style_bg_color(b, lv_color_hex(UI_C_ACCENT), 0);
        lv_obj_set_style_bg_opa(b, LV_OPA_COVER, 0);
        s_bar[i] = b;
    }

    /* 时间轴 */
    static const char *axis[] = {"0", "6", "12", "18", "24"};
    for (int i = 0; i < 5; i++) {
        lv_obj_t *a = ui_text(area, &lv_font_cn_16, UI_C_DIM, axis[i]);
        lv_obj_set_pos(a, i * 176 + 28, 70);
    }

    return root;
}

static void health_update(const app_data_t *d)
{
    lv_label_set_text_fmt(s_steps, "%lu", (unsigned long)d->steps);
    lv_label_set_text_fmt(s_dist, "%u.%02u km · %u kcal",
                          (unsigned)(d->distance100 / 100), (unsigned)(d->distance100 % 100),
                          (unsigned)d->kcal);
    lv_label_set_text_fmt(s_cad, "步频 %u spm", (unsigned)d->cadence);

    lv_label_set_text_fmt(s_hr, "%u", (unsigned)d->hr);
    lv_label_set_text_fmt(s_today, "今日 %02u/%02u", (unsigned)d->month, (unsigned)d->day);
    lv_label_set_text_fmt(s_hr_l1, "SpO2 %u%% · 静息", (unsigned)d->spo2);
    lv_label_set_text_fmt(s_hr_l2, "范围 %u~%u", (unsigned)d->hr_min, (unsigned)d->hr_max);

    if (d->temp_enabled) {
        lv_label_set_text_fmt(s_temp, "%u.%u", (unsigned)(d->temp10 / 10), (unsigned)(d->temp10 % 10));
    } else {
        lv_label_set_text(s_temp, "--");
    }
    lv_label_set_text_fmt(s_temp_l2, "偏差 +%u.%u ℃",
                          (unsigned)((d->temp10 - d->temp_base10) / 10),
                          (unsigned)((d->temp10 - d->temp_base10) % 10));
    lv_label_set_text_fmt(s_temp_l1, "基线 %u.%u ℃",
                          (unsigned)(d->temp_base10 / 10), (unsigned)(d->temp_base10 % 10));

    /* 数字位数变化后单位重新对齐 */
    lv_obj_align_to(s_u_steps, s_steps, LV_ALIGN_OUT_RIGHT_BOTTOM, 6, -6);
    lv_obj_align_to(s_u_hr,    s_hr,    LV_ALIGN_OUT_RIGHT_BOTTOM, 6, -6);
    lv_obj_align_to(s_u_temp,  s_temp,  LV_ALIGN_OUT_RIGHT_BOTTOM, 6, -6);

    /* 柱状图按数据高度 */
    for (int i = 0; i < 17; i++) {
        int h = d->hourly[i];
        if (h > 58) h = 58;
        if (h < 6)  h = 6;
        lv_obj_set_height(s_bar[i], h);
        lv_obj_set_y(s_bar[i], 58 - h);
    }
}

const ui_page_t ui_page_health = {
    .name   = "健康",
    .create = health_create,
    .update = health_update,
};
