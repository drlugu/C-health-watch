/**
 ****************************************************************************************************
 * @file        motor.c
 * @brief       震动马达驱动实现（LEDC 4 kHz PWM + 非阻塞模式队列）
 ****************************************************************************************************
 */

#include "motor.h"

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"

#include "driver/ledc.h"
#include "esp_err.h"
#include "esp_log.h"
#include "esp_timer.h"

static const char *TAG = "MOTOR";

/* 10 位分辨率：0~1023，对应 0~100% 强度 */
#define MOTOR_DUTY_RES      LEDC_TIMER_10_BIT
#define MOTOR_DUTY_MAX      ((1 << 10) - 1)

typedef struct
{
    uint8_t  percent;      /* 强度 1~100 */
    uint16_t on_ms;        /* 每次震动时长 */
    uint16_t off_ms;       /* 两次之间间隔（最后一次不用） */
    uint8_t  repeat;       /* 重复次数，>=1 */
} motor_cmd_t;

static QueueHandle_t s_queue = NULL;
static volatile int64_t s_mute_until_ms = 0;
static bool s_inited = false;

/*----------------------------------------------------------------------------------
 * 底层：占空比
 *--------------------------------------------------------------------------------*/
static uint32_t percent_to_duty(uint8_t percent)
{
    if (percent == 0) {
        return 0;
    }
    if (percent < MOTOR_PERCENT_MIN) {
        percent = MOTOR_PERCENT_MIN;          /* 下限保护：避免堵转嗡嗡响 */
    }
    if (percent > 100) {
        percent = 100;
    }
    return (uint32_t)percent * MOTOR_DUTY_MAX / 100;
}

static void motor_apply(uint8_t percent)
{
    uint32_t duty = percent_to_duty(percent);

    ledc_set_duty(LEDC_LOW_SPEED_MODE, (ledc_channel_t)MOTOR_LEDC_CHANNEL, duty);
    ledc_update_duty(LEDC_LOW_SPEED_MODE, (ledc_channel_t)MOTOR_LEDC_CHANNEL);

    if (duty > 0) {
        /* 震动期间持续屏蔽计步 */
        int64_t now = esp_timer_get_time() / 1000;
        s_mute_until_ms = now + MOTOR_MUTE_TAIL_MS;
    }
}

/*----------------------------------------------------------------------------------
 * 模式执行（后台任务里跑，绝不阻塞调用者）
 *--------------------------------------------------------------------------------*/
static void motor_run_pattern(const motor_cmd_t *cmd)
{
    for (uint8_t i = 0; i < cmd->repeat; i++) {
        int64_t now = esp_timer_get_time() / 1000;

        motor_apply(cmd->percent);
        /* 震动期间 + 结束后 300 ms 内都算静默窗口 */
        s_mute_until_ms = now + cmd->on_ms + MOTOR_MUTE_TAIL_MS;

        vTaskDelay(pdMS_TO_TICKS(cmd->on_ms));
        motor_apply(0);

        if (i + 1 < cmd->repeat && cmd->off_ms > 0) {
            vTaskDelay(pdMS_TO_TICKS(cmd->off_ms));
        }
    }

    /* 收尾：保证任务结束后仍有一小段屏蔽窗口 */
    s_mute_until_ms = esp_timer_get_time() / 1000 + MOTOR_MUTE_TAIL_MS;
}

static void motor_task(void *arg)
{
    motor_cmd_t cmd;

    (void)arg;
    for (;;) {
        if (xQueueReceive(s_queue, &cmd, portMAX_DELAY) == pdTRUE) {
            ESP_LOGI(TAG, "vibrate %u%% x%u (%u ms / gap %u ms)",
                     (unsigned)cmd.percent, (unsigned)cmd.repeat,
                     (unsigned)cmd.on_ms, (unsigned)cmd.off_ms);
            motor_run_pattern(&cmd);
        }
    }
}

static void motor_post(uint8_t percent, uint16_t on_ms, uint16_t off_ms, uint8_t repeat)
{
    if (!s_inited) {
        ESP_LOGW(TAG, "motor not inited");
        return;
    }

    motor_cmd_t cmd = {
        .percent = percent,
        .on_ms   = on_ms,
        .off_ms  = off_ms,
        .repeat  = repeat,
    };

    /* 队列满时覆盖最旧请求：提醒类场景宁可丢旧的，也不要卡住调用者 */
    if (xQueueSend(s_queue, &cmd, 0) != pdTRUE) {
        motor_cmd_t drop;
        (void)xQueueReceive(s_queue, &drop, 0);
        (void)xQueueSend(s_queue, &cmd, 0);
    }
}

/*----------------------------------------------------------------------------------
 * 对外接口
 *--------------------------------------------------------------------------------*/
void motor_init(void)
{
    if (s_inited) {
        return;
    }

    ledc_timer_config_t timer = {
        .speed_mode      = LEDC_LOW_SPEED_MODE,
        .duty_resolution = MOTOR_DUTY_RES,
        .timer_num       = (ledc_timer_t)MOTOR_LEDC_TIMER,
        .freq_hz         = MOTOR_PWM_FREQ_HZ,
        .clk_cfg         = LEDC_AUTO_CLK,
    };
    ESP_ERROR_CHECK(ledc_timer_config(&timer));

    ledc_channel_config_t ch = {
        .gpio_num   = MOTOR_GPIO,
        .speed_mode = LEDC_LOW_SPEED_MODE,
        .channel    = (ledc_channel_t)MOTOR_LEDC_CHANNEL,
        .intr_type  = LEDC_INTR_DISABLE,
        .timer_sel  = (ledc_timer_t)MOTOR_LEDC_TIMER,
        .duty       = 0,
        .hpoint     = 0,
    };
    ESP_ERROR_CHECK(ledc_channel_config(&ch));

    s_queue = xQueueCreate(4, sizeof(motor_cmd_t));
    configASSERT(s_queue);

    xTaskCreate(motor_task, "motor", 3072, NULL, 4, NULL);

    s_mute_until_ms = 0;
    s_inited = true;

    ESP_LOGI(TAG, "init ok: GPIO%d, %d Hz, LEDC timer%d/ch%d",
             MOTOR_GPIO, MOTOR_PWM_FREQ_HZ, MOTOR_LEDC_TIMER, MOTOR_LEDC_CHANNEL);
}

void motor_set(uint8_t percent)
{
    if (!s_inited) {
        return;
    }
    motor_apply(percent);
}

void motor_stop(void)
{
    if (!s_inited) {
        return;
    }
    motor_apply(0);
    s_mute_until_ms = esp_timer_get_time() / 1000 + MOTOR_MUTE_TAIL_MS;
}

void motor_pulse(uint8_t percent, uint16_t on_ms)
{
    motor_post(percent, on_ms, 0, 1);
}

void motor_alert_sedentary(void)
{
    /* 久坐提醒：2 s 震动 + 1 s 间隔，共 3 次（设计方案 FR-05） */
    motor_post(MOTOR_LEVEL_STRONG, 2000, 1000, 3);
}

void motor_alert_fall(void)
{
    motor_post(MOTOR_LEVEL_STRONG, 1500, 0, 1);
}

void motor_feedback_tap(void)
{
    motor_post(MOTOR_LEVEL_WEAK, 80, 0, 1);
}

void motor_test(void)
{
    motor_post(MOTOR_LEVEL_MID, 300, 0, 1);
}

bool motor_is_muted(void)
{
    if (!s_inited) {
        return false;
    }
    return (esp_timer_get_time() / 1000) < s_mute_until_ms;
}
