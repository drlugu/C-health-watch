/**
 ****************************************************************************************************
 * @file        ui_debug_dump.c
 * @brief       截图用：把整屏像素 RLE 压缩后打到串口
 *
 * 协议：DUMPB <w> <h> <mode>\n  之后每行 "D" + N 组 RLE（每组 3 字节：长度 + RGB565 小端）
 *       DUMPE
 * 序列：白天 5 页 + 弹窗，再夜间 5 页 + 弹窗
 ****************************************************************************************************
 */

#include <stdio.h>

#include "esp_lcd_panel_io.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "lvgl.h"

#include "lcd.h"
#include "ui_app.h"
#include "ui_page.h"
#include "ui_popup.h"

static const char *TAG = "SHOT";

#define SCR_W   800
#define SCR_H   480

static char s_buf[1024];

/** 打包一行 RLE 并输出 */
static void emit_runs(const uint16_t *px, int stride, int y, int x_start, int x_len, int row_idx, int half)
{
    int x = 0;
    int n = 0;
    n += snprintf(s_buf, sizeof(s_buf), "Y%03d%d:", row_idx, half);   /* 行号 + 半行号 */
    while (x < x_len) {
        const uint16_t v = px[y * stride + x_start + x];
        int cnt = 1;
        while (x + cnt < x_len && cnt < 255 && px[y * stride + x_start + x + cnt] == v) cnt++;

        if (n + 7 > (int)sizeof(s_buf)) {
            s_buf[n] = 0;
            printf("%s\n", (char *)s_buf);
            n = 0;
        }
        /* 每条 RLE 用 6 个十六进制字符：长度(2) + RGB565 小端(4) */
        static const char *hexd = "0123456789abcdef";
        s_buf[n++] = hexd[(cnt >> 4) & 0xF];
        s_buf[n++] = hexd[cnt & 0xF];
        s_buf[n++] = hexd[(v >> 4) & 0xF];
        s_buf[n++] = hexd[v & 0xF];
        s_buf[n++] = hexd[(v >> 12) & 0xF];
        s_buf[n++] = hexd[(v >> 8) & 0xF];
        x += cnt;
    }
    if (n > 0) {
        s_buf[n] = 0;
        printf("%s\n", (char *)s_buf);
    }
}

static void dump_screen(void)
{
    void  *fb = NULL;

    if (esp_lcd_rgb_panel_get_frame_buffer(lcddev.lcd_panel_handle, 1, &fb) != ESP_OK || fb == NULL) {
        ESP_LOGE(TAG, "取帧缓冲失败");
        return;
    }

    const uint16_t *px = (const uint16_t *)fb;
    const int      stride = (int)lcddev.width;
    const int      rows = (SCR_H < (int)lcddev.height) ? SCR_H : (int)lcddev.height;

    setvbuf(stdout, NULL, _IOFBF, 16384);

    /* 头部：用 B 前缀，避免与 RLE 行（D）混淆 */
    printf("BMPB %d %d\n", SCR_W, rows);

    for (int y = 0; y < rows; y++) {
        emit_runs(px, stride, y, 0, SCR_W / 2, y, 0);
        fflush(stdout);
        vTaskDelay(pdMS_TO_TICKS(2));
        emit_runs(px, stride, y, SCR_W / 2, SCR_W / 2, y, 1);
        fflush(stdout);
        vTaskDelay(pdMS_TO_TICKS(2));
    }
    printf("BMPE\n");
    fflush(stdout);
    ESP_LOGI(TAG, "截图已输出 %dx%d", SCR_W, rows);
}

/* 0..4 白天 5 页，5 = 弹窗，6..10 夜间 5 页，11 = 弹窗 */
static int s_step = 0;

/* 每屏两拍：第一拍切页面，第二拍再抓图（保证显存已重绘） */
static void tick_cb(lv_timer_t *t)
{
    const int screen = s_step / 2;
    const int phase  = s_step % 2;
    s_step++;

    if (screen >= 12) {
        lv_timer_del(t);
        ESP_LOGI(TAG, "全部截图完成");
        return;
    }
    if (phase == 1) {
        dump_screen();                 /* 第二拍：此时画面已更新 */
        return;
    }

    if (screen == 0) ui_app_set_theme(true);
    if (screen == 6) ui_app_set_theme(false);

    const int page = (screen < 5) ? screen : (screen == 5) ? -1
                   : (screen < 11) ? (screen - 6) : -1;
    if (page >= 0) {
        ui_popup_close();
        ui_app_jump(page);
    } else {
        ui_popup_open("该起身活动了", "已连续坐了 45 分钟，起来走 30 步吧", NULL);
    }
}

void ui_debug_dump_start(void)
{
    lv_timer_create(tick_cb, 700, NULL);
}
