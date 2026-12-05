/**
 ****************************************************************************************************
 * @file        ui_app.c
 * @brief       界面框架（loogic 夜间/白天草图）
 *
 *   时间：来自 app_time（编译时间起算，东八区走时）
 *   日夜：06:00~18:00 白天配色，其余夜间配色，跨过时间点自动重建界面
 ****************************************************************************************************
 */

#include "ui_app.h"

#include "esp_log.h"
#include "lvgl.h"

#include <math.h>

#include "app_time.h"
#include "motor.h"
#include "tmp117.h"
#include "ui_page.h"
#include "ui_popup.h"

static const char *TAG = "UI_APP";

static lv_obj_t *s_scr;
static lv_obj_t *s_time;
static lv_obj_t *s_area;
static lv_obj_t *s_roots[UI_PAGE_COUNT];
static lv_obj_t *s_dots[UI_PAGE_COUNT];
static int       s_cur = UI_PAGE_WATCHFACE;
static bool      s_manual = false;      /* 手动切换过主题，等下一个时段边界再交回自动 */
static int       s_auto_last = -1;

static void build_ui(void);             /* 前置声明：主题切换回调会用到 */

static const ui_page_t *const g_pages[UI_PAGE_COUNT] = {
    &ui_page_watchface,
    &ui_page_health,
    &ui_page_sedentary,
    &ui_page_sleep,
    &ui_page_settings,
};

const ui_page_t *ui_page_get(int id)
{
    if (id < 0 || id >= UI_PAGE_COUNT) return NULL;
    return g_pages[id];
}

static void dots_update(void)
{
    for (int i = 0; i < UI_PAGE_COUNT; i++) {
        const bool on = (i == s_cur);
        lv_obj_set_size(s_dots[i], on ? 22 : 8, 8);
        lv_obj_set_style_bg_color(s_dots[i],
            lv_color_hex(on ? UI_C_ACCENT : (ui_theme_is_day() ? 0xC7D2DE : 0x2A3648)), 0);
        lv_obj_set_style_bg_opa(s_dots[i], LV_OPA_COVER, 0);
    }
}

static void page_show(int id)
{
    if (id < 0) id = UI_PAGE_COUNT - 1;
    if (id >= UI_PAGE_COUNT) id = 0;
    if (id == s_cur) return;

    lv_obj_add_flag(s_roots[s_cur], LV_OBJ_FLAG_HIDDEN);
    lv_obj_clear_flag(s_roots[id], LV_OBJ_FLAG_HIDDEN);
    s_cur = id;
    dots_update();
    if (g_pages[id]->update) g_pages[id]->update(app_data_get());   /* 立即填数据 */
    ESP_LOGI(TAG, "page -> %d (%s)", id, g_pages[id]->name);
}

void ui_app_set_theme(bool day)
{
    s_manual = true;
    ui_theme_set_day(day);
    build_ui();
}

void ui_app_jump(int page) { page_show(page); }
void ui_app_next(void)     { page_show(s_cur + 1); }
void ui_app_prev(void)     { page_show(s_cur - 1); }

static void gesture_cb(lv_event_t *e)
{
    lv_indev_t *indev = lv_indev_get_act();
    if (indev == NULL || ui_popup_is_open()) return;

    lv_dir_t dir = lv_indev_get_gesture_dir(indev);
    if (dir == LV_DIR_LEFT)  { ui_app_next(); lv_indev_wait_release(indev); }
    if (dir == LV_DIR_RIGHT) { ui_app_prev(); lv_indev_wait_release(indev); }
}

static void dot_cb(lv_event_t *e)
{
    page_show((int)(uintptr_t)lv_event_get_user_data(e));
}

/* 点状态栏的太阳/月亮图标：手动切换日夜配色 */
static void theme_toggle_cb(lv_event_t *e)
{
    (void)e;
    s_manual = true;
    ui_theme_set_day(!ui_theme_is_day());
    build_ui();
}

/* ------------------------------------------------------------------------------------------------
 * 建界面（可重复调用：切换日夜配色时整体重建）
 * ---------------------------------------------------------------------------------------------- */

static void build_ui(void)
{
    ui_popup_close();
    lv_obj_clean(lv_scr_act());

    s_scr = lv_scr_act();
    ui_screen_init(s_scr);

    s_area = lv_obj_create(s_scr);
    lv_obj_remove_style_all(s_area);
    lv_obj_set_pos(s_area, 0, 0);
    lv_obj_set_size(s_area, UI_W, UI_H);
    lv_obj_clear_flag(s_area, LV_OBJ_FLAG_SCROLLABLE);

    for (int i = 0; i < UI_PAGE_COUNT; i++) {
        s_roots[i] = g_pages[i]->create(s_area);
        if (s_roots[i] == NULL) {
            ESP_LOGE(TAG, "页面 %d 创建失败", i);
            continue;
        }
        lv_obj_set_size(s_roots[i], UI_W, UI_H);
        lv_obj_set_pos(s_roots[i], 0, 0);
        lv_obj_add_flag(s_roots[i], LV_OBJ_FLAG_GESTURE_BUBBLE);
        lv_obj_add_event_cb(s_roots[i], gesture_cb, LV_EVENT_GESTURE, NULL);
        if (i != s_cur) lv_obj_add_flag(s_roots[i], LV_OBJ_FLAG_HIDDEN);
    }

    /* 顶部状态栏 */
    s_time = ui_text(s_scr, &lv_font_cn_20, UI_C_TEXT, "--:--");
    lv_obj_set_pos(s_time, 24, 18);
    ui_status_bar(s_scr, NULL);

    /* 图标区可点：手动切主题 */
    lv_obj_t *hit = lv_obj_create(s_scr);
    lv_obj_remove_style_all(hit);
    lv_obj_set_pos(hit, 604, 8);
    lv_obj_set_size(hit, 76, 40);
    lv_obj_add_flag(hit, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(hit, theme_toggle_cb, LV_EVENT_CLICKED, NULL);

    /* 底部页点 */
    for (int i = 0; i < UI_PAGE_COUNT; i++) {
        lv_obj_t *hit = lv_obj_create(s_scr);
        lv_obj_remove_style_all(hit);
        lv_obj_set_size(hit, 40, 40);
        lv_obj_set_pos(hit, UI_W / 2 - (UI_PAGE_COUNT * 40) / 2 + i * 40, UI_H - 44);
        lv_obj_add_flag(hit, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_add_event_cb(hit, dot_cb, LV_EVENT_CLICKED, (void *)(uintptr_t)i);

        lv_obj_t *dot = lv_obj_create(hit);
        lv_obj_remove_style_all(dot);
        lv_obj_set_size(dot, 8, 8);
        lv_obj_center(dot);
        lv_obj_set_style_radius(dot, 4, 0);
        lv_obj_set_style_bg_opa(dot, LV_OPA_COVER, 0);
        lv_obj_clear_flag(dot, LV_OBJ_FLAG_CLICKABLE);
        s_dots[i] = dot;
    }
    dots_update();

    if (g_pages[s_cur]->update) g_pages[s_cur]->update(app_data_get());
}

/* ------------------------------------------------------------------------------------------------
 * 每秒刷新：同步真实时间 + 判断日夜
 * ---------------------------------------------------------------------------------------------- */

static void timer_cb(lv_timer_t *t)
{
    (void)t;

    struct tm tm;
    if (app_time_now(&tm)) {
        app_data_sync_time(&tm);

        const int auto_day = ((tm.tm_hour >= 6) && (tm.tm_hour < 18)) ? 1 : 0;
        if (s_auto_last != auto_day) {          /* 跨过时段边界：交回自动 */
            s_auto_last = auto_day;
            s_manual = false;
        }
        if (!s_manual && (bool)auto_day != ui_theme_is_day()) {
            ESP_LOGI(TAG, "切换到%s模式（%02d:%02d）", auto_day ? "白天" : "夜间",
                     tm.tm_hour, tm.tm_min);
            ui_theme_set_day(auto_day);
            build_ui();
            return;
        }
        lv_label_set_text_fmt(s_time, "%02d:%02d", tm.tm_hour, tm.tm_min);

        if (tm.tm_sec <= 1 && (tm.tm_min % 1 == 0)) app_time_save();   /* 每分钟存一次 */
    }

    /* 传感器没插时每 3 秒重试一次，插上无需重启 */
    static int retry = 0;
    if (!tmp117_present() && (retry++ % 3 == 0)) {
        if (tmp117_init() == ESP_OK) ESP_LOGI(TAG, "温度传感器已接入");
    }

    /* 读真实温度（TMP117） */
    float celsius = 0.0f;
    if (tmp117_read(&celsius) == ESP_OK) {
        app_data_set_temp((int)lroundf(celsius * 10.0f), true);
    } else {
        app_data_set_temp(0, false);
    }

    app_data_tick();
    if (g_pages[s_cur]->update) g_pages[s_cur]->update(app_data_get());
}

void ui_app_start(void)
{
    app_data_init();
    app_time_init();

    const bool day = app_time_is_daytime();
    ui_theme_set_day(day);

    /* 震动档位跟随上次设置（只记录，不通电） */
    motor_set_level((int)app_data_get()->vibration + 1);
    motor_stop();

    if (!tmp117_present()) {
        ESP_LOGW(TAG, "温度传感器未检测到，体温显示为「--」");
    }

    build_ui();
    lv_timer_create(timer_cb, 1000, NULL);

    ESP_LOGI(TAG, "界面就绪：%d 页，%s模式", UI_PAGE_COUNT, day ? "白天" : "夜间");
}
