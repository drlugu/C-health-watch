/**
 ****************************************************************************************************
 * @file        motor.c
 * @brief       震动马达 PWM 驱动
 *
 * 用 LEDC 产生 5 kHz PWM：
 *   强度 = 占空比（35% / 65% / 100%）
 *   震动时长由 esp_timer 单次定时器控制，到点自动关断，不阻塞界面
 ****************************************************************************************************
 */

#include "motor.h"

#include "driver/ledc.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG = "MOTOR";

#define MOTOR_LEDC_MODE     LEDC_LOW_SPEED_MODE
#define MOTOR_LEDC_TIMER    LEDC_TIMER_0
#define MOTOR_LEDC_CHANNEL  LEDC_CHANNEL_0
#define MOTOR_PWM_HZ        5000
#define MOTOR_PWM_RES       LEDC_TIMER_10_BIT       /* 0~1023 */

static bool              s_ready = false;
static int               s_level = 0;
static esp_timer_handle_t s_off_timer = NULL;

static uint32_t duty_of(int level)
{
    switch (level) {
        case 1:  return (MOTOR_DUTY_LOW  * 1023) / 100;
        case 2:  return (MOTOR_DUTY_MID  * 1023) / 100;
        case 3:  return (MOTOR_DUTY_HIGH * 1023) / 100;
        default: return 0;
    }
}

static void off_cb(void *arg)
{
    (void)arg;
    motor_stop();
}

static void channel_on_pin(int gpio)
{
    ledc_stop(MOTOR_LEDC_MODE, MOTOR_LEDC_CHANNEL, 0);
    ledc_channel_config_t ccfg = {
        .gpio_num   = gpio,
        .speed_mode = MOTOR_LEDC_MODE,
        .channel    = MOTOR_LEDC_CHANNEL,
        .timer_sel  = MOTOR_LEDC_TIMER,
        .duty       = 0,
        .hpoint     = 0,
    };
    ledc_channel_config(&ccfg);
}

void motor_init(void)
{
    ledc_timer_config_t tcfg = {
        .speed_mode      = MOTOR_LEDC_MODE,
        .timer_num       = MOTOR_LEDC_TIMER,
        .duty_resolution = MOTOR_PWM_RES,
        .freq_hz         = MOTOR_PWM_HZ,
        .clk_cfg         = LEDC_AUTO_CLK,
    };
    if (ledc_timer_config(&tcfg) != ESP_OK) {
        ESP_LOGE(TAG, "LEDC 定时器配置失败");
        return;
    }

    channel_on_pin(MOTOR_GPIO_PIN);

    const esp_timer_create_args_t args = { .callback = &off_cb, .name = "motor_off" };
    if (esp_timer_create(&args, &s_off_timer) != ESP_OK) {
        ESP_LOGE(TAG, "定时器创建失败");
        return;
    }

    s_ready = true;
    ESP_LOGI(TAG, "马达 PWM 就绪：GPIO%d，%d Hz", MOTOR_GPIO_PIN, MOTOR_PWM_HZ);
}

void motor_probe(void)
{
    static const int cand[] = {2, 11, 12, 13};

    if (!s_ready) return;

    ESP_LOGW(TAG, "开始试探马达引脚，共 4 次，每次 0.6 秒");

    for (int i = 0; i < (int)(sizeof(cand) / sizeof(cand[0])); i++) {
        ESP_LOGW(TAG, "==== 第 %d/4 次：IO%d ====", i + 1, cand[i]);

        channel_on_pin(cand[i]);
        ledc_set_duty(MOTOR_LEDC_MODE, MOTOR_LEDC_CHANNEL, 1023);
        ledc_update_duty(MOTOR_LEDC_MODE, MOTOR_LEDC_CHANNEL);
        vTaskDelay(pdMS_TO_TICKS(600));

        ledc_set_duty(MOTOR_LEDC_MODE, MOTOR_LEDC_CHANNEL, 0);
        ledc_update_duty(MOTOR_LEDC_MODE, MOTOR_LEDC_CHANNEL);
        vTaskDelay(pdMS_TO_TICKS(900));
    }

    channel_on_pin(MOTOR_GPIO_PIN);
    ESP_LOGW(TAG, "试探结束，恢复默认 IO%d", MOTOR_GPIO_PIN);
}

bool motor_ready(void) { return s_ready; }

/* 只记录档位，不通电（通电只发生在 motor_pulse） */
int motor_set_level(int level)
{
    if (level < 0) level = 0;
    if (level > 3) level = 3;
    s_level = level;
    return (int)((duty_of(level) * 100) / 1023);
}

/* 内部：真正驱动输出 */
static void motor_output(bool on)
{
    if (!s_ready) return;
    const uint32_t duty = on ? duty_of(s_level) : 0;
    ledc_set_duty(MOTOR_LEDC_MODE, MOTOR_LEDC_CHANNEL, duty);
    ledc_update_duty(MOTOR_LEDC_MODE, MOTOR_LEDC_CHANNEL);
}

int motor_get_level(void) { return s_level; }

void motor_stop(void)
{
    motor_output(false);
}

void motor_pulse(uint32_t ms)
{
    if (!s_ready) return;

    if (s_level == 0) s_level = 2;      /* 没选过档位时默认中档 */
    motor_output(true);
    ESP_LOGI(TAG, "震动 %u ms，强度档位 %d", (unsigned)ms, s_level);

    if (s_off_timer) {
        esp_timer_stop(s_off_timer);
        esp_timer_start_once(s_off_timer, (uint64_t)ms * 1000ULL);
    }
}
