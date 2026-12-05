/**
 ****************************************************************************************************
 * @file        main.c
 * @brief       第 10 课 · RGB 显示屏与 LVGL 入门
 *
 * 工程结构沿用导入工程的目录组织：
 *   main/APP/lvgl_demo.c   移植层
 *   main/APP/ui 目录       界面层（6 页 + 弹窗，对应 P0 界面草图 01~07）
 ****************************************************************************************************
 */

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "nvs_flash.h"

#include "lvgl_demo.h"

void app_main(void)
{
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ESP_ERROR_CHECK(nvs_flash_init());
    }

    lvgl_demo();        /* 不返回：初始化 LVGL 并进入主循环 */
}
