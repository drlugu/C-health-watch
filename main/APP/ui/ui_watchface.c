/**
 ****************************************************************************************************
 * @file        ui_watchface.c
 * @brief       ① 表盘（对应草图 01_表盘，夜间版）
 *
 *   顶部状态栏 → 大号时间 96px → 日期 → 三张卡（步数/心率/体温）
 ****************************************************************************************************
 */

#include "ui_page.h"

static lv_obj_t *s_time;
static lv_obj_t *s_date;
static lv_obj_t *s_steps, *s_hr, *s_temp;
static lv_obj_t *s_u_steps, *s_u_hr, *s_u_temp;

static void card_metric(lv_obj_t *root, int x, uint32_t dot_color,
                        const char *label, const char *unit,
                        lv_obj_t **val_out, lv_obj_t **unit_out)
{
    lv_obj_t *c = ui_card(root, x, 295, 240, 95);

    /* 左上角小圆点 + 标签 */
    lv_obj_t *d = lv_obj_create(c);
    lv_obj_remove_style_all(d);
    lv_obj_set_pos(d, 18, 20);
    lv_obj_set_size(d, 8, 8);
    lv_obj_set_style_radius(d, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(d, lv_color_hex(dot_color), 0);
    lv_obj_set_style_bg_opa(d, LV_OPA_COVER, 0);

    lv_obj_t *lb = ui_text(c, &lv_font_cn_16, UI_C_DIM, label);
    lv_obj_set_pos(lb, 34, 16);

    lv_obj_t *v = ui_text(c, &lv_font_num_40, UI_C_TEXT, "--");
    lv_obj_set_pos(v, 18, 42);

    lv_obj_t *u = ui_text(c, &lv_font_cn_16, UI_C_DIM, unit);
    lv_obj_align_to(u, v, LV_ALIGN_OUT_RIGHT_BOTTOM, 6, -6);

    *val_out  = v;
    *unit_out = u;
}

static lv_obj_t *watchface_create(lv_obj_t *parent)
{
    lv_obj_t *root = lv_obj_create(parent);
    lv_obj_remove_style_all(root);
    lv_obj_set_size(root, LV_PCT(100), LV_PCT(100));
    lv_obj_clear_flag(root, LV_OBJ_FLAG_SCROLLABLE);

    s_time = ui_text(root, &lv_font_num_96, UI_C_TEXT, "22:41");
    lv_obj_align(s_time, LV_ALIGN_TOP_MID, 0, 72);

    s_date = ui_text(root, &lv_font_cn_20, UI_C_DIM, "11 月 7 日 · 周六");
    lv_obj_align(s_date, LV_ALIGN_TOP_MID, 0, 196);

    card_metric(root,  32, UI_C_ACCENT, "步数", "步",  &s_steps, &s_u_steps);
    card_metric(root, 288, UI_C_RED,    "心率", "bpm", &s_hr,    &s_u_hr);
    card_metric(root, 544, UI_C_YELLOW, "体温", "℃",   &s_temp,  &s_u_temp);

    return root;
}

static void watchface_update(const app_data_t *d)
{
    lv_label_set_text_fmt(s_time, "%02u:%02u", (unsigned)d->hour, (unsigned)d->minute);

    static const char *week[] = {"周日", "周一", "周二", "周三", "周四", "周五", "周六"};
    lv_label_set_text_fmt(s_date, "%u 月 %u 日 · %s",
                          (unsigned)d->month, (unsigned)d->day,
                          week[d->weekday % 7]);

    lv_label_set_text_fmt(s_steps, "%lu", (unsigned long)d->steps);
    lv_label_set_text_fmt(s_hr, "%u", (unsigned)d->hr);
    lv_label_set_text_fmt(s_temp, "%u.%u", (unsigned)(d->temp10 / 10), (unsigned)(d->temp10 % 10));

    /* 数字位数变化后，单位要重新对齐，否则会压在数字上 */
    lv_obj_align_to(s_u_steps, s_steps, LV_ALIGN_OUT_RIGHT_BOTTOM, 6, -6);
    lv_obj_align_to(s_u_hr,    s_hr,    LV_ALIGN_OUT_RIGHT_BOTTOM, 6, -6);
    lv_obj_align_to(s_u_temp,  s_temp,  LV_ALIGN_OUT_RIGHT_BOTTOM, 6, -6);
}

const ui_page_t ui_page_watchface = {
    .name   = "表盘",
    .create = watchface_create,
    .update = watchface_update,
};
