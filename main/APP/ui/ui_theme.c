/**
 ****************************************************************************************************
 * @file        ui_theme.c
 * @brief       通用控件实现（对齐 loogic 夜间草图）
 ****************************************************************************************************
 */

#include "ui_theme.h"

/* 夜间配色：取自 loogic 夜间版草图 */
static const ui_palette_t k_night = {
    .bg = 0x09111B, .card = 0x162238, .border = 0x1E2A38,
    .text = 0xF8FAFC, .dim = 0x93A1B5,
    .accent = 0x2DD4BF, .red = 0xFF5A6E, .yellow = 0xFFC93C, .purple = 0x8B7BFF,
    .day = false,
};

/* 日间配色：取自 loogic 白天版草图 */
static const ui_palette_t k_day = {
    .bg = 0xEDF3F5, .card = 0xFDFEFF, .border = 0xE2E8F0,
    .text = 0x0F172A, .dim = 0x5B6B7C,
    .accent = 0x0F766E, .red = 0xE23B4E, .yellow = 0xD97706, .purple = 0x6D5BE0,
    .day = true,
};

static const ui_palette_t *s_pal = &k_night;

const ui_palette_t *ui_pal(void)  { return s_pal; }
void ui_theme_set_day(bool day)   { s_pal = day ? &k_day : &k_night; }
bool ui_theme_is_day(void)        { return s_pal->day; }

void ui_screen_init(lv_obj_t *scr)
{
    lv_obj_set_style_bg_color(scr, lv_color_hex(UI_C_BG), 0);
    lv_obj_set_style_bg_opa(scr, LV_OPA_COVER, 0);
    lv_obj_set_style_pad_all(scr, 0, 0);
    lv_obj_set_style_border_width(scr, 0, 0);
    lv_obj_clear_flag(scr, LV_OBJ_FLAG_SCROLLABLE);
}

lv_obj_t *ui_text(lv_obj_t *parent, const lv_font_t *font, uint32_t color, const char *txt)
{
    lv_obj_t *l = lv_label_create(parent);
    lv_obj_set_style_text_font(l, font, 0);
    lv_obj_set_style_text_color(l, lv_color_hex(color), 0);
    lv_label_set_text(l, txt);
    return l;
}

lv_obj_t *ui_card(lv_obj_t *parent, int x, int y, int w, int h)
{
    lv_obj_t *c = lv_obj_create(parent);
    lv_obj_remove_style_all(c);
    lv_obj_set_pos(c, x, y);
    lv_obj_set_size(c, w, h);
    lv_obj_set_style_bg_color(c, lv_color_hex(UI_C_CARD), 0);
    lv_obj_set_style_bg_opa(c, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(c, 1, 0);
    lv_obj_set_style_border_color(c, lv_color_hex(UI_C_BORDER), 0);
    lv_obj_set_style_radius(c, 12, 0);
    lv_obj_set_style_pad_all(c, 0, 0);
    lv_obj_clear_flag(c, LV_OBJ_FLAG_SCROLLABLE);
    return c;
}

/* 简单的圆形/线形图标，避免依赖图标字库 */
static void icon_dot(lv_obj_t *p, int x, int y, int d, uint32_t color)
{
    lv_obj_t *o = lv_obj_create(p);
    lv_obj_remove_style_all(o);
    lv_obj_set_pos(o, x, y);
    lv_obj_set_size(o, d, d);
    lv_obj_set_style_radius(o, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(o, lv_color_hex(color), 0);
    lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
    lv_obj_clear_flag(o, LV_OBJ_FLAG_CLICKABLE);
}

void ui_status_bar(lv_obj_t *root, const char *time_str)
{
    (void)time_str;                    /* 时间由 ui_app 统一绘制 */

    if (ui_theme_is_day()) {
        /* 太阳：圆 + 八条光线 */
        icon_dot(root, 618, 22, 14, UI_C_YELLOW);
        for (int i = 0; i < 8; i++) {
            lv_obj_t *ray = lv_obj_create(root);
            lv_obj_remove_style_all(ray);
            lv_obj_set_size(ray, 2, 5);
            lv_obj_set_style_bg_color(ray, lv_color_hex(UI_C_YELLOW), 0);
            lv_obj_set_style_bg_opa(ray, LV_OPA_COVER, 0);
            const int r = 12;
            const int dx = (i == 0) ? 0 : (i == 1) ? 8 : (i == 2) ? r : (i == 3) ? 8 :
                           (i == 4) ? 0 : (i == 5) ? -8 : (i == 6) ? -r : -8;
            const int dy = (i == 0) ? -r : (i == 1) ? -8 : (i == 2) ? 0 : (i == 3) ? 8 :
                           (i == 4) ? r : (i == 5) ? 8 : (i == 6) ? 0 : -8;
            lv_obj_set_pos(ray, 625 + dx, 29 + dy);
        }
    } else {
        /* 月亮：大圆挖掉一个小圆（用背景色盖） */
        lv_obj_t *moon = lv_obj_create(root);
        lv_obj_remove_style_all(moon);
        lv_obj_set_pos(moon, 616, 20);
        lv_obj_set_size(moon, 18, 18);
        lv_obj_set_style_radius(moon, LV_RADIUS_CIRCLE, 0);
        lv_obj_set_style_bg_color(moon, lv_color_hex(UI_C_DIM), 0);
        lv_obj_set_style_bg_opa(moon, LV_OPA_COVER, 0);
        icon_dot(root, 621, 17, 15, UI_C_BG);      /* 挖出月牙 */
    }

    /* 蓝牙：小菱形 */
    lv_obj_t *bt = lv_obj_create(root);
    lv_obj_remove_style_all(bt);
    lv_obj_set_pos(bt, 656, 20);
    lv_obj_set_size(bt, 12, 12);
    lv_obj_set_style_bg_color(bt, lv_color_hex(UI_C_DIM), 0);
    lv_obj_set_style_bg_opa(bt, LV_OPA_COVER, 0);
    lv_obj_set_style_transform_angle(bt, 450, 0);

    /* WiFi：三段同心弧 */
    for (int i = 0; i < 3; i++) {
        lv_obj_t *arc = lv_arc_create(root);
        lv_obj_remove_style_all(arc);
        lv_obj_set_size(arc, 8 + i * 7, 8 + i * 7);
        lv_obj_set_pos(arc, 688 - (8 + i * 7) / 2 + 4, 30 - (8 + i * 7) / 2 + 4);
        lv_arc_set_bg_angles(arc, 135, 225);
        lv_arc_set_angles(arc, 135, 225);
        lv_obj_set_style_arc_width(arc, 2, LV_PART_MAIN);
        lv_obj_set_style_arc_color(arc, lv_color_hex(UI_C_DIM), LV_PART_MAIN);
        lv_obj_clear_flag(arc, LV_OBJ_FLAG_CLICKABLE);
    }

    /* 电池：外框 + 内填充 + 正极 */
    lv_obj_t *bat = lv_obj_create(root);
    lv_obj_remove_style_all(bat);
    lv_obj_set_pos(bat, 728, 20);
    lv_obj_set_size(bat, 30, 15);
    lv_obj_set_style_border_width(bat, 2, 0);
    lv_obj_set_style_border_color(bat, lv_color_hex(UI_C_DIM), 0);
    lv_obj_set_style_radius(bat, 4, 0);
    icon_dot(bat, 3, 3, 20, UI_C_ACCENT);          /* 电量 70% 左右 */
    lv_obj_set_style_radius(lv_obj_get_child(bat, 0), 2, 0);
    lv_obj_set_height(lv_obj_get_child(bat, 0), 9);
    icon_dot(root, 760, 25, 3, UI_C_DIM);          /* 正极凸起 */
}

void ui_page_title(lv_obj_t *root, const char *title, const char *sub, const char *right)
{
    lv_obj_t *t = ui_text(root, &lv_font_cn_28, UI_C_TEXT, title);
    lv_obj_set_pos(t, 24, 62);

    if (sub) {
        lv_obj_t *s = ui_text(root, &lv_font_cn_16, UI_C_DIM, sub);
        lv_obj_set_pos(s, 24, 100);
    }
    if (right) {
        lv_obj_t *r = ui_text(root, &lv_font_cn_16, UI_C_DIM, right);
        lv_obj_align(r, LV_ALIGN_TOP_RIGHT, -24, 78);
    }
}

lv_obj_t *ui_pill(lv_obj_t *parent, int x, int y, int w, int h,
                  const char *txt, uint32_t bg, uint32_t fg, bool filled)
{
    lv_obj_t *b = lv_btn_create(parent);
    lv_obj_remove_style_all(b);
    lv_obj_set_pos(b, x, y);
    lv_obj_set_size(b, w, h);
    lv_obj_set_style_radius(b, h / 2, 0);

    if (filled) {
        lv_obj_set_style_bg_color(b, lv_color_hex(bg), 0);
        lv_obj_set_style_bg_opa(b, LV_OPA_COVER, 0);
    } else {
        lv_obj_set_style_bg_opa(b, LV_OPA_TRANSP, 0);
        lv_obj_set_style_border_width(b, 1, 0);
        lv_obj_set_style_border_color(b, lv_color_hex(UI_C_BORDER), 0);
    }

    lv_obj_t *l = ui_text(b, &lv_font_cn_16, filled ? fg : bg, txt);
    lv_obj_center(l);
    return b;
}
