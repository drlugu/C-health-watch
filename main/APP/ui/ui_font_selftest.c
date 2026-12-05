/**
 * @file ui_font_selftest.c
 * @brief 开机自检：检查三套中文字体是否覆盖界面用到的全部字符
 *        （由 tools 生成，字符集与字库一致）
 */
#include "lvgl.h"
#include "esp_log.h"
#include "ui_theme.h"      /* lv_font_cn_16/20/28 声明 */

static const char *TAG = "FONTCHK";

/* 界面用到的全部非 ASCII 字符（含符号） */
static const char k_chars[] = "一三上下不中为久了事二五亮今从件似位体值偏健入全六冲出分切创到动势医厂发取右同后吧吸周呼四围图坐基复夜天失完小就屏左差已帧幕度康建开式弱强录心总恢息慢成截手打抬拖按换控提数断无日时最月期本机来析模次步每氧活浅测深温滑滚率界疑疗白监盘眠睡确稍约线绪续缓编置腕自良范血表解触认设诊译该败走起距身输辨运近连部配醒钟长间阈隔震静非面音页频鼾·×℃←→≈（），：";

static const lv_font_t *k_fonts[] = {&lv_font_cn_16, &lv_font_cn_20, &lv_font_cn_28};
static const char *k_names[] = {"cn_16", "cn_20", "cn_28"};

void ui_font_selftest(void)
{
    for (int f = 0; f < 3; f++) {
        lv_font_glyph_dsc_t dsc;
        int missing = 0;
        char buf[256];
        int n = 0;
        buf[0] = 0;

        const char *p = k_chars;
        while (*p) {
            /* UTF-8 解码一个码点 */
            uint32_t cp;
            unsigned char c = (unsigned char)*p;
            if (c < 0x80) { cp = c; p += 1; }
            else if ((c >> 5) == 0x6) { cp = ((c & 0x1F) << 6) | (p[1] & 0x3F); p += 2; }
            else if ((c >> 4) == 0xE) { cp = ((c & 0x0F) << 12) | ((p[1] & 0x3F) << 6) | (p[2] & 0x3F); p += 3; }
            else { cp = c; p += 1; }

            if (!lv_font_get_glyph_dsc(k_fonts[f], &dsc, cp, 0)) {
                missing++;
                if (n < 40) { buf[n++] = (char)c; buf[n] = 0; }
            }
        }
        if (missing == 0) {
            ESP_LOGI(TAG, "%s: 覆盖完整（0 缺失）", k_names[f]);
        } else {
            ESP_LOGE(TAG, "%s: 缺失 %d 个字符，前几个: %s", k_names[f], missing, buf);
        }
    }
}