/**
 ****************************************************************************************************
 * @file        lvgl_demo.c
 * @brief       LVGL 移植层：显示 / 输入 / 时基 / 主循环（第 10 课，自己实现）
 *
 * 顺序不能颠倒：
 *   XL9555(背光/触摸复位) → LCD → 触摸 → lv_init → 显示 → 输入 → 时基 → 界面
 ****************************************************************************************************
 */

#include "lvgl_demo.h"

#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "lvgl.h"

#include "lcd.h"
#include "touch.h"
#include "xl9555.h"
#include "ui_app.h"
#include "tmp117.h"
#include "motor.h"

void ui_font_selftest(void);   /* 字库覆盖自检 */
void ui_debug_dump_start(void); /* 调试：打印屏幕像素 */

#include "ui_page.h"      /* ui_app_next / ui_app_prev */

static const char *TAG = "LVGL_PORT";

#define HOR_RES     800
#define VER_RES     480
#define BUF_LINES   60                              /* 800×60×2 = 93 KB / 块 */
#define BUF_PIXELS  (HOR_RES * BUF_LINES)

/* ------------------------------------------------------------------------------------------------
 * 显示：flush 回调
 * ---------------------------------------------------------------------------------------------- */

static void disp_flush_cb(lv_disp_drv_t *drv, const lv_area_t *area, lv_color_t *color_p)
{
    esp_lcd_panel_draw_bitmap(lcddev.lcd_panel_handle,
                              area->x1, area->y1,
                              area->x2 + 1, area->y2 + 1,
                              (void *)color_p);
    lv_disp_flush_ready(drv);       /* 必须调用，否则界面卡死 */
}

static void disp_init(void)
{
    const size_t buf_size = BUF_PIXELS * sizeof(lv_color_t);

    lv_color_t *buf1 = heap_caps_malloc(buf_size, MALLOC_CAP_SPIRAM);
    lv_color_t *buf2 = heap_caps_malloc(buf_size, MALLOC_CAP_SPIRAM);
    if (!buf1 || !buf2) {
        ESP_LOGE(TAG, "帧缓冲分配失败（%u B × 2）", (unsigned)buf_size);
        abort();
    }

    static lv_disp_draw_buf_t draw_buf;
    lv_disp_draw_buf_init(&draw_buf, buf1, buf2, BUF_PIXELS);

    static lv_disp_drv_t disp_drv;
    lv_disp_drv_init(&disp_drv);
    disp_drv.hor_res  = HOR_RES;
    disp_drv.ver_res  = VER_RES;
    disp_drv.flush_cb = disp_flush_cb;
    disp_drv.draw_buf = &draw_buf;
    lv_disp_drv_register(&disp_drv);

    ESP_LOGI(TAG, "draw_buf %u KB × 2 @PSRAM，分辨率 %d×%d",
             (unsigned)(buf_size / 1024), HOR_RES, VER_RES);
}

/* ------------------------------------------------------------------------------------------------
 * 输入：触摸回调
 * ---------------------------------------------------------------------------------------------- */

/* 自己实现滑动判定：不依赖 LVGL 的 GESTURE 事件
 *   —— LVGL 要求位移 >50 px 且释放速度 >3，且"控件滚动时手势不触发"，实际很难命中 */
#define SWIPE_MIN_DX     60      /* 水平位移阈值（像素） */
#define SWIPE_MAX_DY     70      /* 竖直位移不能太大，否则算上下动作 */
#define SWIPE_MAX_MS     900     /* 超过这个时间算"慢慢拖"，不算滑动 */

static void touchpad_read(lv_indev_drv_t *drv, lv_indev_data_t *data)
{
    static lv_coord_t last_x = 0;
    static lv_coord_t last_y = 0;
    static bool       was_pressed = false;
    static lv_coord_t down_x = 0, down_y = 0;
    static uint32_t   down_ms = 0;

    tp_dev.scan(0);

    if (tp_dev.sta & TP_PRES_DOWN) {
        last_x = (lv_coord_t)tp_dev.x[0];
        last_y = (lv_coord_t)tp_dev.y[0];
        data->state = LV_INDEV_STATE_PRESSED;

        if (!was_pressed) {                       /* 按下瞬间：记住起点 */
            down_x  = last_x;
            down_y  = last_y;
            down_ms = lv_tick_get();
            ESP_LOGI("TOUCH", "按下 (%d, %d)", (int)last_x, (int)last_y);
            was_pressed = true;
        }
    } else {
        if (was_pressed) {                        /* 抬起瞬间：判定滑动 */
            const lv_coord_t dx = last_x - down_x;
            const lv_coord_t dy = last_y - down_y;
            const uint32_t   dt = lv_tick_get() - down_ms;

            ESP_LOGI("TOUCH", "抬起 dx=%d dy=%d dt=%u ms", (int)dx, (int)dy, (unsigned)dt);

            if (dt <= SWIPE_MAX_MS && LV_ABS(dx) >= SWIPE_MIN_DX && LV_ABS(dy) <= SWIPE_MAX_DY) {
                if (dx < 0) {
                    ESP_LOGI("TOUCH", "← 左滑，下一页");
                    ui_app_next();
                } else {
                    ESP_LOGI("TOUCH", "→ 右滑，上一页");
                    ui_app_prev();
                }
            }
        }
        data->state = LV_INDEV_STATE_RELEASED;
        was_pressed = false;
    }

    data->point.x = last_x;         /* 松开也保留最后坐标 */
    data->point.y = last_y;
}

static void indev_init(void)
{
    static lv_indev_drv_t indev_drv;
    lv_indev_drv_init(&indev_drv);
    indev_drv.type    = LV_INDEV_TYPE_POINTER;
    indev_drv.read_cb = touchpad_read;
    lv_indev_drv_register(&indev_drv);
}

/* ------------------------------------------------------------------------------------------------
 * 时基：1 ms
 * ---------------------------------------------------------------------------------------------- */

static void tick_cb(void *arg)
{
    (void)arg;
    lv_tick_inc(1);
}

static void tick_init(void)
{
    const esp_timer_create_args_t args = { .callback = &tick_cb, .name = "lv_tick" };
    esp_timer_handle_t timer = NULL;
    ESP_ERROR_CHECK(esp_timer_create(&args, &timer));
    ESP_ERROR_CHECK(esp_timer_start_periodic(timer, 1000));
}

/* ------------------------------------------------------------------------------------------------
 * 入口
 * ---------------------------------------------------------------------------------------------- */

void lvgl_demo(void)
{
    /* 1) IO 扩展：LCD 背光(LCD_BL) 与触摸复位(CT_RST) 都走 XL9555，必须先初始化 */
    ESP_ERROR_CHECK(xl9555_init());

    /* 2) 面板与触摸 */
    lcd_init();
    tp_dev.init();
    ESP_LOGI(TAG, "屏幕 %u×%u", (unsigned)lcddev.width, (unsigned)lcddev.height);

    /* 3) LVGL */
    lv_init();
    disp_init();
    indev_init();
    tick_init();

    /* 3.5) 外设：温度传感器 + 震动马达 */
    if (tmp117_init() != ESP_OK) {
        ESP_LOGW(TAG, "未检测到 TMP117，界面体温显示「--」");
    }
    motor_init();

    /* 4) 字库自检 + 界面 */
    ui_font_selftest();
    ui_app_start();

    /* motor_probe();   临时试探代码，确定引脚后再用 */
    /* ui_debug_dump_start();   // 需要抓屏时打开（见 docs/screenshots） */

    /* 5) 主循环 */
    while (1) {
        lv_timer_handler();
        vTaskDelay(pdMS_TO_TICKS(10));
    }
}
