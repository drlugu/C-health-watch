/**
 ****************************************************************************************************
 * @file        ui_popup.c
 * @brief       久坐提醒弹窗（对应草图 06_提醒弹窗，夜间版）
 *
 *   遮罩 + 圆角卡片：标题 / 说明 / 稍后 10 分钟（描边）/ 已起身（填充）/ 60 秒自动稍后
 ****************************************************************************************************
 */

#include "ui_popup.h"

#include "ui_page.h"

static lv_obj_t *s_mask;

bool ui_popup_is_open(void) { return s_mask != NULL; }

void ui_popup_close(void)
{
    if (s_mask) {
        lv_obj_del(s_mask);
        s_mask = NULL;
    }
}

static void ok_cb(lv_event_t *e)    { (void)e; ui_popup_close(); }
static void later_cb(lv_event_t *e) { (void)e; ui_popup_close(); }

void ui_popup_open(const char *title, const char *line1, const char *line2)
{
    (void)line2;
    if (s_mask) return;

    s_mask = lv_obj_create(lv_scr_act());
    lv_obj_remove_style_all(s_mask);
    lv_obj_set_size(s_mask, LV_PCT(100), LV_PCT(100));
    lv_obj_set_style_bg_color(s_mask, lv_color_hex(ui_theme_is_day() ? 0x0F172A : 0x000000), 0);
    lv_obj_set_style_bg_opa(s_mask, LV_OPA_60, 0);
    lv_obj_clear_flag(s_mask, LV_OBJ_FLAG_SCROLLABLE);

    /* 弹窗卡片：居中 600×330 */
    lv_obj_t *box = lv_obj_create(s_mask);
    lv_obj_remove_style_all(box);
    lv_obj_set_size(box, 600, 330);
    lv_obj_center(box);
    lv_obj_set_style_bg_color(box, lv_color_hex(UI_C_CARD), 0);
    lv_obj_set_style_bg_opa(box, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(box, 1, 0);
    lv_obj_set_style_border_color(box, lv_color_hex(UI_C_BORDER), 0);
    lv_obj_set_style_radius(box, 20, 0);

    /* 图标：圆角矩形表身 + 双圆角表带 + 两侧弧线 */
    lv_obj_t *body = lv_obj_create(box);
    lv_obj_remove_style_all(body);
    lv_obj_set_pos(body, 276, 26);
    lv_obj_set_size(body, 48, 66);
    lv_obj_set_style_radius(body, 12, 0);
    lv_obj_set_style_border_width(body, 3, 0);
    lv_obj_set_style_border_color(body, lv_color_hex(UI_C_ACCENT), 0);

    lv_obj_t *screen = lv_obj_create(body);
    lv_obj_remove_style_all(screen);
    lv_obj_set_size(screen, 24, 34);
    lv_obj_center(screen);
    lv_obj_set_style_radius(screen, 6, 0);
    lv_obj_set_style_bg_color(screen, lv_color_hex(UI_C_ACCENT), 0);
    lv_obj_set_style_bg_opa(screen, LV_OPA_COVER, 0);

    lv_obj_t *st1 = lv_obj_create(box);
    lv_obj_remove_style_all(st1);
    lv_obj_set_pos(st1, 286, 14);
    lv_obj_set_size(st1, 28, 10);
    lv_obj_set_style_radius(st1, 4, 0);
    lv_obj_set_style_bg_color(st1, lv_color_hex(UI_C_ACCENT), 0);
    lv_obj_set_style_bg_opa(st1, LV_OPA_COVER, 0);

    lv_obj_t *st2 = lv_obj_create(box);
    lv_obj_remove_style_all(st2);
    lv_obj_set_pos(st2, 286, 94);
    lv_obj_set_size(st2, 28, 10);
    lv_obj_set_style_radius(st2, 4, 0);
    lv_obj_set_style_bg_color(st2, lv_color_hex(UI_C_ACCENT), 0);
    lv_obj_set_style_bg_opa(st2, LV_OPA_COVER, 0);

    lv_obj_t *t = ui_text(box, &lv_font_cn_28, UI_C_TEXT, title);
    lv_obj_align(t, LV_ALIGN_TOP_MID, 0, 118);

    lv_obj_t *l1 = ui_text(box, &lv_font_cn_16, UI_C_DIM, line1);
    lv_obj_align(l1, LV_ALIGN_TOP_MID, 0, 166);

    lv_obj_t *later = ui_pill(box, 44, 208, 240, 56, "稍后 10 分钟", UI_C_TEXT, UI_C_TEXT, false);
    lv_obj_add_event_cb(later, later_cb, LV_EVENT_CLICKED, NULL);
    lv_obj_set_style_border_color(later, lv_color_hex(UI_C_BORDER), 0);

    lv_obj_t *ok = ui_pill(box, 316, 208, 240, 56, "已起身", UI_C_ACCENT, 0x0A2A26, true);
    lv_obj_add_event_cb(ok, ok_cb, LV_EVENT_CLICKED, NULL);

    lv_obj_t *hint = ui_text(box, &lv_font_cn_16, UI_C_DIM, "60 s 后自动稍后");
    lv_obj_align(hint, LV_ALIGN_BOTTOM_MID, 0, -18);
}
