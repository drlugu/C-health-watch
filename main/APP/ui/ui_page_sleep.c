/**
 ****************************************************************************************************
 * @file        ui_page_sleep.c
 * @brief       ④ 睡眠（对应草图 04_睡眠，夜间版）
 *
 *   左：睡眠评分环  右：深睡/REM/总时长 + 打鼾/呼吸事件
 *   底：睡眠分期时间轴 + 两个胶囊
 ****************************************************************************************************
 */

#include "ui_page.h"

static lv_obj_t *s_arc;
static lv_obj_t *s_score;
static lv_obj_t *s_deep, *s_rem, *s_total;
static lv_obj_t *s_snore, *s_apnea;

/* 分期条：0=醒 1=REM 2=浅睡 3=深睡 */
typedef struct { int start, len, stage; } phase_t;

static const phase_t k_phases[] = {
    {  0,  26, 2 }, { 26,  10, 1 }, { 36,  26, 2 }, { 62,  22, 3 },
    { 84,  18, 2 }, { 102, 12, 1 }, { 114, 26, 2 }, { 140, 22, 3 },
    { 162, 22, 2 }, { 184, 10, 1 }, { 194, 26, 2 }, { 220, 10, 0 },
};

static uint32_t stage_color(int stage)
{
    switch (stage) {
        case 0: return UI_C_RED;
        case 1: return UI_C_YELLOW;
        case 2: return UI_C_ACCENT;
        default: return UI_C_PURPLE;
    }
}

static lv_obj_t *sleep_create(lv_obj_t *parent)
{
    lv_obj_t *root = lv_obj_create(parent);
    lv_obj_remove_style_all(root);
    lv_obj_set_size(root, LV_PCT(100), LV_PCT(100));
    lv_obj_clear_flag(root, LV_OBJ_FLAG_SCROLLABLE);

    ui_page_title(root, "睡眠", "11/06 夜 · 22:41 入睡", "最近 7 夜 >");

    /* 评分环 */
    s_arc = lv_arc_create(root);
    lv_obj_set_size(s_arc, 150, 150);
    lv_obj_set_pos(s_arc, 36, 126);
    lv_arc_set_rotation(s_arc, 135);
    lv_arc_set_bg_angles(s_arc, 0, 270);
    lv_arc_set_range(s_arc, 0, 100);
    lv_obj_remove_style(s_arc, NULL, LV_PART_KNOB);
    lv_obj_clear_flag(s_arc, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_arc_width(s_arc, 12, LV_PART_MAIN);
    lv_obj_set_style_arc_color(s_arc, lv_color_hex(UI_C_BORDER), LV_PART_MAIN);
    lv_obj_set_style_arc_width(s_arc, 12, LV_PART_INDICATOR);
    lv_obj_set_style_arc_color(s_arc, lv_color_hex(UI_C_ACCENT), LV_PART_INDICATOR);

    s_score = ui_text(s_arc, &lv_font_num_96, UI_C_TEXT, "78");
    lv_obj_align(s_score, LV_ALIGN_CENTER, 0, -10);
    lv_obj_t *q = ui_text(s_arc, &lv_font_cn_16, UI_C_DIM, "良");
    lv_obj_align(q, LV_ALIGN_CENTER, 0, 46);

    /* 右上四格 */
    struct { const char *label; lv_obj_t **val; int x; const char *init; } items[5] = {
        {"深睡",        &s_deep,  236, "1.6 h"},
        {"REM",         &s_rem,   368, "1.4 h"},
        {"总时长",      &s_total, 500, "7 h 12 m"},
        {"打鼾",        &s_snore, 236, "18 次 · 42 min"},
        {"疑似呼吸事件", &s_apnea, 500, "6 次 · AHI≈0.8"},
    };
    for (int i = 0; i < 3; i++) {
        lv_obj_t *l = ui_text(root, &lv_font_cn_16, UI_C_DIM, items[i].label);
        lv_obj_set_pos(l, items[i].x, 150);
        lv_obj_t *v = ui_text(root, &lv_font_num_40, UI_C_TEXT, items[i].init);
        lv_obj_set_pos(v, items[i].x, 172);
        *items[i].val = v;
    }
    for (int i = 3; i < 5; i++) {
        lv_obj_t *l = ui_text(root, &lv_font_cn_16, UI_C_DIM, items[i].label);
        lv_obj_set_pos(l, items[i].x, 228);
        lv_obj_t *v = ui_text(root, &lv_font_cn_20,
                              i == 4 ? UI_C_RED : UI_C_TEXT, items[i].init);
        lv_obj_set_pos(v, items[i].x, 250);
        *items[i].val = v;
    }

    /* 睡眠分期 */
    lv_obj_t *cap = ui_text(root, &lv_font_cn_16, UI_C_DIM, "睡眠分期");
    lv_obj_set_pos(cap, 24, 286);

    static const char *stage_name[] = {"醒", "REM", "浅睡", "深睡"};
    for (int i = 0; i < 4; i++) {
        lv_obj_t *l = ui_text(root, &lv_font_cn_16, UI_C_DIM, stage_name[i]);
        lv_obj_set_pos(l, 26, 304 + i * 18);
    }

    /* 分期条：x 从 70 到 770，共 240 个时间单位 */
    const int x0 = 70, span = 700;
    for (int i = 0; i < (int)(sizeof(k_phases) / sizeof(k_phases[0])); i++) {
        lv_obj_t *b = lv_obj_create(root);
        lv_obj_remove_style_all(b);
        int w = k_phases[i].len * span / 240;
        if (w < 6) w = 6;
        lv_obj_set_size(b, w, 14);
        lv_obj_set_pos(b, x0 + k_phases[i].start * span / 240, 302 + k_phases[i].stage * 18);
        lv_obj_set_style_radius(b, 3, 0);
        lv_obj_set_style_bg_color(b, lv_color_hex(stage_color(k_phases[i].stage)), 0);
        lv_obj_set_style_bg_opa(b, LV_OPA_COVER, 0);
    }

    /* 时间轴 22:00 ~ 08:00 */
    static const char *axis[] = {"22:00", "00:00", "02:00", "04:00", "06:00", "08:00"};
    for (int i = 0; i < 6; i++) {
        lv_obj_t *a = ui_text(root, &lv_font_cn_16, UI_C_DIM, axis[i]);
        lv_obj_set_pos(a, 44 + i * 140, 378);
    }

    /* 两个胶囊 */
    ui_pill(root, 24, 400, 120, 36, "打鼾 18", UI_C_ACCENT, UI_C_BG, true);
    ui_pill(root, 156, 400, 140, 36, "呼吸事件 6", UI_C_BORDER, UI_C_TEXT, false);

    lv_obj_t *note = ui_text(root, &lv_font_cn_16, UI_C_DIM, "非医疗诊断 · 不录音");
    lv_obj_set_pos(note, 556, 438);

    return root;
}

static void sleep_update(const app_data_t *d)
{
    lv_label_set_text_fmt(s_score, "%u", (unsigned)d->sleep_score);
    lv_arc_set_value(s_arc, d->sleep_score);

    lv_label_set_text_fmt(s_deep,  "%u.%u h", (unsigned)(d->deep_min / 60), (unsigned)((d->deep_min % 60) / 6));
    lv_label_set_text_fmt(s_rem,   "%u.%u h", (unsigned)(d->rem_min / 60),  (unsigned)((d->rem_min % 60) / 6));
    lv_label_set_text_fmt(s_total, "%u h %u m", (unsigned)(d->total_min / 60), (unsigned)(d->total_min % 60));
    lv_label_set_text_fmt(s_snore, "%u 次 · %u min", (unsigned)d->snore_times, (unsigned)d->snore_min);
    lv_label_set_text_fmt(s_apnea, "%u 次 · AHI≈%u.%u", (unsigned)d->apnea_cnt,
                          (unsigned)(d->ahi10 / 10), (unsigned)(d->ahi10 % 10));
}

const ui_page_t ui_page_sleep = {
    .name   = "睡眠",
    .create = sleep_create,
    .update = sleep_update,
};
