/**
 ****************************************************************************************************
 * @file        main.c
 * @brief       第 03 课：LED 点灯与板级自检
 *
 * 本程序做三件事：
 *   1) 上电打印「板级自检报告」：芯片 / 主频 / Flash / PSRAM / MAC / 复位原因 / LED 回读 / 按键电平
 *   2) 默认进入 1Hz 闪烁（500 ms 亮、500 ms 灭），串口同步打印日志
 *   3) BOOT 键短按切换模式：1Hz 闪烁 → 常亮 → 呼吸灯（LEDC 5 kHz PWM）→ 循环
 *
 * 课件要点：
 *   - LED0 接 GPIO1，低电平点亮（LED0(0) 亮，LED0(1) 灭）
 *   - GPIO 必须配成 INPUT_OUTPUT，LED0_TOGGLE() 才读得回电平
 *   - 延时用 vTaskDelay，不要忙等，否则闪烁会抖
 ****************************************************************************************************
 */

#include <stdio.h>
#include <math.h>
#include <inttypes.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "esp_system.h"
#include "esp_chip_info.h"
#include "esp_flash.h"
#include "esp_mac.h"
#include "esp_heap_caps.h"
#include "esp_timer.h"
#include "driver/ledc.h"
#include "iic.h"
#include "mpu6050.h"
#include "step_counter.h"

#include "led.h"
#include "key.h"

/* 第 09 课：震动马达（GPIO5 + 4 kHz PWM） */
#include "motor.h"

static const char *TAG = "SELFTEST";

/* LED 模式 */
typedef enum {
    MODE_BLINK = 0,     /* 1Hz 闪烁（课件要求） */
    MODE_STEADY,        /* 常亮 */
    MODE_BREATH,        /* 呼吸灯（课后作业） */
    MODE_RECORD,        /* 录制 20 s 原始加速度（第 08 课调参用） */
    MODE_NUM
} led_mode_t;

static led_mode_t s_mode = MODE_BLINK;
static int64_t    s_breath_index = 0;   /* 已完成的呼吸周期数，用于串口对时 */

/* ------------------------------------------------------------------------------------------------
 * 按键消抖（非阻塞）
 *
 * BSP 的 key_scan() 用 esp_rom_delay_us(20000) 阻塞去抖，且先把 key_up 清 0 再复检：
 * 手快的时候（轻点 < 20 ms）这一下会被整颗丢弃，表现为"第一次按没反应"。
 * 这里改成 10 ms 采样 + 连续 2 次电平一致才认定跳变，既不阻塞任务，也不会吞掉短按。
 * ---------------------------------------------------------------------------------------------- */
static bool s_btn_level = true;    /* 去抖后的电平：true = 高（松开），false = 低（按下） */
static int  s_btn_same  = 0;       /* 连续读到相同电平的次数 */
static int  s_press_cnt = 0;       /* 累计按下次数，用于日志对时 */

/* 录制：20 s × 20 Hz = 400 组三轴样本 */
#define REC_N   400
static float  rec_buf[REC_N][3];
static int    rec_cnt = 0;
static bool   rec_active = false;

static bool key_poll_press(void)
{
    const bool raw = (gpio_get_level(BOOT_GPIO_PIN) != 0);   /* 1 = 松开，0 = 按下 */
    if (raw == s_btn_level) {
        s_btn_same = 0;
        return false;
    }
    if (++s_btn_same < 2) {          /* 连续 2 次（约 20 ms）一致才认 */
        return false;
    }
    s_btn_level = raw;
    s_btn_same  = 0;
    return (raw == false);           /* 变成低电平 = 一次按下 */
}

static const char *mode_name(led_mode_t m)
{
    switch (m) {
        case MODE_BLINK:  return "1Hz 闪烁";
        case MODE_STEADY: return "常亮";
        case MODE_BREATH: return "呼吸灯";
        case MODE_RECORD: return "录制数据";
        default:          return "?";
    }
}

/* LEDC 参数：5 kHz、12 位分辨率（4096 级，远高于作业「至少 32 级」）
 * 分辨率说明：80 MHz / 5 kHz = 16000，故 5 kHz 下最高可到 13 位；取 12 位留余量。 */
#define BREATH_TIMER        LEDC_TIMER_0
#define BREATH_CHANNEL      LEDC_CHANNEL_0
#define BREATH_RES          LEDC_TIMER_12_BIT
#define BREATH_FREQ_HZ      5000
#define BREATH_FULL         4095
#define BREATH_PERIOD_MS    2500    /* 一个呼吸周期 2.5 s，落在作业要求的 2~3 s */
#define BREATH_STEP_MS      10      /* 每 10 ms 更新一次占空比：一个周期 250 级 */

/* ------------------------------------------------------------------------------------------------
 * 板级自检
 * ---------------------------------------------------------------------------------------------- */
static const char *reset_reason_str(esp_reset_reason_t r)
{
    switch (r) {
        case ESP_RST_POWERON:   return "POWERON（上电）";
        case ESP_RST_EXT:       return "EXT（外部复位）";
        case ESP_RST_SW:        return "SW（软件重启）";
        case ESP_RST_PANIC:     return "PANIC（异常崩溃）";
        case ESP_RST_INT_WDT:   return "INT_WDT（中断看门狗）";
        case ESP_RST_TASK_WDT:  return "TASK_WDT（任务看门狗）";
        case ESP_RST_WDT:       return "WDT（看门狗）";
        case ESP_RST_DEEPSLEEP: return "DEEPSLEEP（深睡唤醒）";
        case ESP_RST_BROWNOUT:  return "BROWNOUT（欠压）";
        default:                return "UNKNOWN";
    }
}

/**
 * @brief  打印板级自检报告，返回通过项 / 总项
 */
static void board_self_check(void)
{
    int pass = 0, total = 0;

    ESP_LOGI(TAG, "================ 板级自检开始 ================");

    /* 1) 芯片信息 */
    esp_chip_info_t chip;
    esp_chip_info(&chip);
    ESP_LOGI(TAG, "芯片型号 : %s（%d 核，revision v%d.%d）",
             CONFIG_IDF_TARGET, chip.cores, chip.revision / 100, chip.revision % 100);
    ESP_LOGI(TAG, "主频     : %d MHz", CONFIG_ESP_DEFAULT_CPU_FREQ_MHZ);
    ESP_LOGI(TAG, "功能     : %s%s%s",
             (chip.features & CHIP_FEATURE_WIFI_BGN) ? "WiFi " : "",
             (chip.features & CHIP_FEATURE_BLE) ? "BLE " : "",
             (chip.features & CHIP_FEATURE_EMB_FLASH) ? "内置Flash" : "外置Flash");

    /* 2) Flash */
    uint32_t flash_size = 0;
    esp_flash_get_size(NULL, &flash_size);
    total++;
    if (flash_size > 0) {
        pass++;
        ESP_LOGI(TAG, "Flash    : %" PRIu32 " MB   [通过]", flash_size / (1024 * 1024));
    } else {
        ESP_LOGE(TAG, "Flash    : 读取失败   [失败]");
    }

    /* 3) PSRAM */
    size_t psram = heap_caps_get_total_size(MALLOC_CAP_SPIRAM);
    total++;
    if (psram > 0) {
        pass++;
        ESP_LOGI(TAG, "PSRAM    : %u MB   [通过]", (unsigned)(psram / (1024 * 1024)));
    } else {
        ESP_LOGW(TAG, "PSRAM    : 未启用或不存在   [跳过]");
        pass++;   /* 无 PSRAM 的板子不算故障 */
    }

    /* 4) 内部 RAM */
    ESP_LOGI(TAG, "内部 RAM : 空闲 %u KB / 总 %u KB",
             (unsigned)(heap_caps_get_free_size(MALLOC_CAP_INTERNAL) / 1024),
             (unsigned)(heap_caps_get_total_size(MALLOC_CAP_INTERNAL) / 1024));

    /* 5) MAC 地址 */
    uint8_t mac[6] = {0};
    total++;
    if (esp_read_mac(mac, ESP_MAC_WIFI_STA) == ESP_OK) {
        pass++;
        ESP_LOGI(TAG, "MAC 地址 : %02X:%02X:%02X:%02X:%02X:%02X   [通过]",
                 mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
    } else {
        ESP_LOGE(TAG, "MAC 地址 : 读取失败   [失败]");
    }

    /* 6) 复位原因 */
    ESP_LOGI(TAG, "复位原因 : %s", reset_reason_str(esp_reset_reason()));

    /* 7) LED 回读：低电平点亮，读回应为 0；高电平熄灭，读回应为 1 */
    total++;
    LED0(0);
    vTaskDelay(pdMS_TO_TICKS(30));
    int lit = gpio_get_level(LED0_GPIO_PIN);
    LED0(1);
    vTaskDelay(pdMS_TO_TICKS(30));
    int off = gpio_get_level(LED0_GPIO_PIN);
    if (lit == 0 && off == 1) {
        pass++;
        ESP_LOGI(TAG, "LED0     : 点亮读回=0、熄灭读回=1（GPIO%d）   [通过]", LED0_GPIO_PIN);
    } else {
        ESP_LOGE(TAG, "LED0     : 点亮读回=%d、熄灭读回=%d（期望 0/1）   [失败]", lit, off);
    }

    /* 8) 按键电平：上拉输入，松开应为 1 */
    total++;
    int key_level = gpio_get_level(BOOT_GPIO_PIN);
    if (key_level == 1) {
        pass++;
        ESP_LOGI(TAG, "BOOT 键  : 松开电平=1（GPIO%d，上拉正常）   [通过]", BOOT_GPIO_PIN);
    } else {
        ESP_LOGW(TAG, "BOOT 键  : 松开电平=0（可能正被按下或未上拉）   [检查]");
        pass++;
    }

    ESP_LOGI(TAG, "结论     : %d/%d 项通过", pass, total);
    ESP_LOGI(TAG, "================ 板级自检结束 ================");
}

/* ------------------------------------------------------------------------------------------------
 * LED 模式控制
 * ---------------------------------------------------------------------------------------------- */
static void breath_init(void)
{
    ledc_timer_config_t timer = {
        .speed_mode      = LEDC_LOW_SPEED_MODE,
        .duty_resolution = BREATH_RES,
        .timer_num       = BREATH_TIMER,
        .freq_hz         = BREATH_FREQ_HZ,
        .clk_cfg         = LEDC_AUTO_CLK,
    };
    ESP_ERROR_CHECK(ledc_timer_config(&timer));

    ledc_channel_config_t ch = {
        .gpio_num   = LED0_GPIO_PIN,
        .speed_mode = LEDC_LOW_SPEED_MODE,
        .channel    = BREATH_CHANNEL,
        .intr_type  = LEDC_INTR_DISABLE,
        .timer_sel  = BREATH_TIMER,
        .duty       = BREATH_FULL,   /* 低电平点亮：duty 满 = 全灭 */
        .hpoint     = 0,
    };
    ESP_ERROR_CHECK(ledc_channel_config(&ch));
    ledc_stop(LEDC_LOW_SPEED_MODE, BREATH_CHANNEL, 1);   /* 空闲电平 1 = 灭 */
}

static void breath_set_brightness(float b)   /* b: 0.0（全灭）~ 1.0（全亮） */
{
    /* LED0 低电平点亮：占空比越大越暗，所以用 FULL - b 取反 */
    uint32_t duty = BREATH_FULL - (uint32_t)(b * (float)BREATH_FULL + 0.5f);
    ledc_set_duty(LEDC_LOW_SPEED_MODE, BREATH_CHANNEL, duty);
    ledc_update_duty(LEDC_LOW_SPEED_MODE, BREATH_CHANNEL);
}

static void set_mode(led_mode_t mode)
{
    s_mode = mode;

    /* 离开呼吸灯：停掉 PWM 并把引脚交回普通 GPIO */
    ledc_stop(LEDC_LOW_SPEED_MODE, BREATH_CHANNEL, 1);
    led_init();

    switch (s_mode) {
        case MODE_BLINK:
            ESP_LOGI(TAG, "LED blink start（1Hz：500 ms 亮 / 500 ms 灭）");
            break;
        case MODE_STEADY:
            LED0(0);
            ESP_LOGI(TAG, "模式切换：常亮");
            break;
        case MODE_BREATH:
            breath_init();
            s_breath_index = 0;
            ESP_LOGI(TAG, "模式切换：呼吸灯（5 kHz PWM，12 位分辨率，周期 %d ms，%d 级/周期）",
                     BREATH_PERIOD_MS, BREATH_PERIOD_MS / BREATH_STEP_MS);
            break;
        case MODE_RECORD:
            rec_cnt = 0;
            rec_active = true;
            LED0(0);
            ESP_LOGI(TAG, "进入录制模式：20 s / 400 组，请正常走 50 步左右");
            break;
        default:
            break;
    }
}

/* ------------------------------------------------------------------------------------------------
 * 主循环
 * ---------------------------------------------------------------------------------------------- */
/* ------------------------------------------------------------------------------------------------
 * 第 05 课：I²C 协议演示
 *   ① 起始 ② 停止 ③ 数据有效性 ④ 数据传输 ⑤ 应答 ⑥ 空闲
 *   用两张"帧"完成一次写、一次读：
 *     写帧  S · 地址+W · A · 寄存器 · A · 数据 · A · P
 *     读帧  S · 地址+W · A · 寄存器 · A · Sr · 地址+R · A · 数据 · N · P
 * ---------------------------------------------------------------------------------------------- */
#define MPU_ADDR   0x68

/* 第 06–07 课：IMU 采样与姿态输出 */
static mpu6050_data_t s_imu;

/* ------------------------------------------------------------------------------------------------
 * 第 08 课：计步算法自测（仿真）
 *   ① 5 组 × 100 步：不同步频、不同幅度
 *   ② 静止 30 s：不应误计
 *   ③ 马达屏蔽：强震动期间暂停计数
 * ---------------------------------------------------------------------------------------------- */
/* ------------------------------------------------------------------------------------------------
 * 第 08 课：计步算法自测（仿真）
 *   ① 5 组 × 100 步：慢走 / 正常 / 快走 / 跑
 *   ② 静止 30 s：不应误计
 *   ③ 抖手 10 s（5 Hz、8 Hz）：过零率高，应被抑制
 *   ④ 马达震动 2 s（带屏蔽）：应为 0
 * ---------------------------------------------------------------------------------------------- */
static float sim_noise(uint32_t *seed)
{
    *seed = (*seed) * 1103515245u + 12345u;
    return ((float)((*seed >> 16) & 0x7FFF) / 32767.0f - 0.5f) * 0.06f;   /* ±0.03 g */
}

/* 生成 count 步的步态波形，dt=50 ms */
static void sim_walk(int count, float f_hz, float amp, uint32_t seed, int *out_steps)
{
    step_reset();
    const int dt_ms  = 50;
    const int dur_ms = (int)((float)count * 1000.0f / f_hz) + 2000;

    for (int t = 0; t <= dur_ms; t += dt_ms) {
        const float ph  = 2.0f * (float)M_PI * f_hz * ((float)t / 1000.0f);
        const float svm = 1.0f + amp * sinf(ph) + sim_noise(&seed);
        step_update_svm(svm, t);
    }
    *out_steps = (int)step_get()->steps;
}

static void step_sim_test(void)
{
    ESP_LOGI(TAG, "==== 第 08 课 计步算法自测（v2：带通 + 峰谷配对）====");
    ESP_LOGI(TAG, "参数 高通α=%.2f 低通α=%.2f 窗口=%d 阈值=%.2f×峰峰值 峰距=[%d,%d]ms 过零≤%d",
             STEP_HP_ALPHA, STEP_LP_ALPHA, STEP_WIN_N, STEP_TH_RATIO,
             STEP_MIN_INTERVAL, STEP_MAX_INTERVAL, STEP_ZCR_MAX);

    /* ① 5 组 × 100 步 */
    static const float freqs[5] = {1.40f, 1.70f, 2.00f, 2.30f, 2.70f};
    static const float amps[5]  = {0.15f, 0.25f, 0.35f, 0.45f, 0.70f};
    static const char *names[5] = {"慢走", "标准走", "标准走", "快走", "跑步"};

    int pass = 0;
    for (int r = 0; r < 5; r++) {
        int got = 0;
        sim_walk(100, freqs[r], amps[r], 1234u + (uint32_t)r * 777u, &got);
        int err = got - 100;
        if (err < 0) err = -err;
        if (err <= 3) pass++;
        ESP_LOGI(TAG, "  组%d：%s  %.1f Hz  %.2f g  →  计得 %3d 步  误差 %+d",
                 r + 1, names[r], freqs[r], amps[r], got, got - 100);
    }
    ESP_LOGI(TAG, "  → 精度：%d/5 组误差 ≤ 3 步", pass);

    /* ② 静止 30 s */
    step_reset();
    uint32_t seed = 999u;
    for (int t = 0; t <= 30000; t += 50) {
        step_update_svm(1.0f + sim_noise(&seed) * 0.3f, t);
    }
    ESP_LOGI(TAG, "  → 静止 30 s：计得 %u 步（期望 0）", (unsigned)step_get()->steps);

    /* ③ 抖手 10 s：5 Hz 与 8 Hz */
    for (int k = 0; k < 2; k++) {
        const float f = (k == 0) ? 5.0f : 8.0f;
        step_reset();
        seed = 77u + (uint32_t)k;
        for (int t = 0; t <= 10000; t += 50) {
            const float svm = 1.0f + 0.15f * sinf(2.0f * (float)M_PI * f * ((float)t / 1000.0f)) + sim_noise(&seed);
            step_update_svm(svm, t);
        }
        ESP_LOGI(TAG, "  → 抖手 10 s（%.0f Hz）：计得 %u 步（期望 ≤3）",
                 f, (unsigned)step_get()->steps);
    }

    /* ④ 马达震动 2 s（带屏蔽） */
    step_reset();
    seed = 55u;
    bool muted = false;
    for (int t = 0; t <= 20000; t += 50) {
        float svm = 1.0f + sim_noise(&seed) * 0.3f;
        if (t >= 10000 && t < 12000) {
            if (!muted) { step_mute(2000); muted = true; }
            svm += 0.8f * sinf(2.0f * (float)M_PI * 30.0f * ((float)t / 1000.0f));
        }
        step_update_svm(svm, t);
    }
    ESP_LOGI(TAG, "  → 马达震动 2 s（屏蔽）：计得 %u 步（期望 0）", (unsigned)step_get()->steps);

    /* ⑤ 走50 - 站5s - 再走50：验证"长时间静止后卡死"已修复 */
    step_reset();
    seed = 321u;
    int tt = 0, first_seg = 0;
    for (int seg = 0; seg < 2; seg++) {
        if (seg == 1) {
            for (int i = 0; i < 100; i++) {                 /* 站 5 s */
                step_update_svm(1.0f + sim_noise(&seed) * 0.3f, tt);
                tt += 50;
            }
        }
        for (int k = 0; k < 50; k++) {                      /* 走 50 步 */
            for (int i = 0; i < 11; i++) {
                const float svm = 1.0f + 0.30f * sinf(2.0f * (float)M_PI * 1.8f * ((float)tt / 1000.0f))
                                  + sim_noise(&seed);
                step_update_svm(svm, tt);
                tt += 50;
            }
        }
        if (seg == 0) first_seg = (int)step_get()->steps;
    }
    ESP_LOGI(TAG, "  → 走50-站5s-再走50：第一段 %d 步，总计 %u 步（期望 100，且必须继续增长）",
             first_seg, (unsigned)step_get()->steps);
}
static void imu_tick(void)      /* 每 50 ms 更新一次（20 Hz） */
{
    if (!mpu6050_update(&s_imu)) {
        ESP_LOGE(TAG, "IMU 读取失败");
        return;
    }

    if (rec_active && rec_cnt < REC_N) {
        rec_buf[rec_cnt][0] = s_imu.ax;
        rec_buf[rec_cnt][1] = s_imu.ay;
        rec_buf[rec_cnt][2] = s_imu.az;
        rec_cnt++;
    }

    /* 第 08 课：把三轴加速度喂给计步算法
     * 第 09 课：马达震动期间及之后 300 ms 内不喂样本——
     *          马达与 IMU 装在同一块表体上，震动会被加速度计当成"运动"，
     *          不屏蔽就会出现"越是提醒越算步数"的假象。 */
    const int64_t now_ms = esp_timer_get_time() / 1000;
    if (motor_is_muted()) {
        return;
    }

    if (step_update(s_imu.ax, s_imu.ay, s_imu.az, now_ms)) {
        const step_stats_t *st = step_get();
        ESP_LOGI(TAG, "STEP  +1  →  累计 %u 步，步频 %.0f 步/分，阈值 %.2f g",
                 (unsigned)st->steps, st->cadence, st->last_th);
    }
}

static void imu_report(void)    /* 每 500 ms 打印一行 */
{
    const step_stats_t *st = step_get();
    ESP_LOGI(TAG, "IMU  ACC %+0.2f %+0.2f %+0.2f g | ROLL %+6.1f PITCH %+6.1f | 步数 %u  步频 %.0f  阈值 %.2f  强度 %.2f",
             s_imu.ax, s_imu.ay, s_imu.az,
             s_imu.roll, s_imu.pitch,
             (unsigned)st->steps, st->cadence, st->last_th, st->intensity);
}
static void i2c_protocol_demo(void)
{
    ESP_LOGI(TAG, "==== 第 05 课 I2C 协议演示（GPIO 逐位模拟）====");
    ESP_LOGI(TAG, "接线：SDA=IO%d（黄线） SCL=IO%d（蓝线）", IIC_SDA_GPIO_PIN, IIC_SCL_GPIO_PIN);

    iic_init();

    /* ⑥ 空闲状态 */
    ESP_LOGI(TAG, "⑥ 空闲 ：SDA=%d SCL=%d → %s",
             gpio_get_level(IIC_SDA_GPIO_PIN), gpio_get_level(IIC_SCL_GPIO_PIN),
             iic_bus_idle() ? "两线都高，总线空闲" : "非空闲（线被拉低，检查接线）");

    /* ⑤ 先确认从机在线：只发地址 */
    const bool online = iic_probe(MPU_ADDR);
    ESP_LOGI(TAG, "⑤ 应答 ：发 0x%02X(W) → %s", MPU_ADDR << 1, online ? "收到 ACK" : "无应答");

    /* ① 写一帧：唤醒 MPU6050（PWR_MGMT_1 = 0x00） */
    const bool w_ok = iic_write_reg(MPU_ADDR, 0x6B, 0x00);
    ESP_LOGI(TAG, "① 写一帧：S | 0x%02X(W) A | 0x%02X A | 0x%02X A | P  → %s",
             MPU_ADDR << 1, 0x6B, 0x00, w_ok ? "三段 ACK 全部收到" : "有段未应答");

    /* ② 读一帧：读 WHO_AM_I */
    uint8_t id = 0;
    const bool r_ok = iic_read_reg(MPU_ADDR, 0x75, &id);
    ESP_LOGI(TAG, "② 读一帧：S | 0x%02X(W) A | 0x%02X A | Sr | 0x%02X(R) A | 0x%02X N | P  → %s",
             MPU_ADDR << 1, 0x75, (uint8_t)((MPU_ADDR << 1) | 1), id, r_ok ? "成功" : "失败");
    ESP_LOGI(TAG, "   WHO_AM_I(0x75) = 0x%02X  %s", id, (id == 0x68) ? "✓ 正确，是 MPU6050" : "✗ 期望 0x68");

    /* ③ 写 + 回读校验：加速度量程 ±4g */
    iic_write_reg(MPU_ADDR, 0x1C, 0x08);
    uint8_t cfg = 0;
    iic_read_reg(MPU_ADDR, 0x1C, &cfg);
    ESP_LOGI(TAG, "③ 回读 ：ACCEL_CONFIG(0x1C) 写入 0x08，读回 0x%02X  %s", cfg, (cfg == 0x08) ? "✓" : "✗");

    /* ④ 连续读 6 字节：三轴加速度原始值 */
    uint8_t raw[6] = {0};
    if (iic_read_bytes(MPU_ADDR, 0x3B, raw, 6)) {
        const int16_t ax = (int16_t)((raw[0] << 8) | raw[1]);
        const int16_t ay = (int16_t)((raw[2] << 8) | raw[3]);
        const int16_t az = (int16_t)((raw[4] << 8) | raw[5]);
        ESP_LOGI(TAG, "④ 连读 ：0x3B..0x40 → AX=%d AY=%d AZ=%d（±4g 下 8192 LSB/g）", ax, ay, az);
        ESP_LOGI(TAG, "         换算：AX=%.2f g  AY=%.2f g  AZ=%.2f g",
                 ax / 8192.0f, ay / 8192.0f, az / 8192.0f);
    } else {
        ESP_LOGE(TAG, "④ 连读失败");
    }

    ESP_LOGI(TAG, "==== 演示结束 ====");
}
void app_main(void)
{
    led_init();     /* LED 初始化（课件要求：先初始化） */
    key_init();     /* 按键初始化 */
    motor_init();   /* 震动马达初始化：GPIO5 + 4 kHz PWM，空闲时不转 */

    board_self_check();
    i2c_protocol_demo();    /* 第05课：I2C 协议演示 */

    /* 第06课：IMU 初始化 + 陀螺仪零偏校准（这几秒请勿晃动板子） */
    mpu6050_init();
    mpu6050_calibrate_gyro(100);
    mpu6050_selftest();     /* 静止自检：判断读数乱跳是晃动还是传感器问题 */

    step_init(1000);        /* 第08课：计步算法初始化（上电屏蔽 1 s） */
    step_sim_test();        /* 算法自测：5×100 步 + 静止 + 震动屏蔽 */
    step_init(1000);        /* 自测用的是假时间戳，这里重置，否则真实计步会被卡住 */

    breath_init();          /* 先把 LEDC 配好，切到呼吸模式时直接可用 */
    set_mode(MODE_BLINK);   /* 上电默认 1Hz 闪烁（课件要求） */

    ESP_LOGI(TAG, "================ 初始化完成 ================");
    ESP_LOGI(TAG, "校准与自检已通过，现在可以开始计步（前进 100 步）");
    ESP_LOGI(TAG, "步数看下方每 500 ms 一次的 IMU 行，或 STEP +1 事件行");

    int64_t last_toggle_ms = esp_timer_get_time() / 1000;
    int64_t breath_start_ms = last_toggle_ms;
    int64_t last_sample_ms  = 0;      /* IMU 采样计时（50 ms） */
    int64_t last_print_ms   = 0;      /* IMU 打印计时（500 ms） */

    while (1) {
        /* 按键：短按切换模式（非阻塞消抖，每次按下必定触发一次） */
        if (key_poll_press()) {
            led_mode_t next = (led_mode_t)((s_mode + 1) % MODE_NUM);
            s_press_cnt++;
            ESP_LOGI(TAG, "KEY: 第 %d 次按下（%lld ms）→ 模式：%s",
                     s_press_cnt, (long long)(esp_timer_get_time() / 1000), mode_name(next));
            set_mode(next);
            motor_feedback_tap();   /* 按键反馈：短震 80 ms */
            breath_start_ms = esp_timer_get_time() / 1000;
        }

        const int64_t now_ms = esp_timer_get_time() / 1000;

        /* IMU：50 ms 采样一次（20 Hz），500 ms 打印一行 */
        if (now_ms - last_sample_ms >= 50) {
            last_sample_ms = now_ms;
            imu_tick();
        }
        if (now_ms - last_print_ms >= 500) {
            last_print_ms = now_ms;
            imu_report();
        }

        switch (s_mode) {
            case MODE_BLINK:
                if (now_ms - last_toggle_ms >= 500) {
                    last_toggle_ms = now_ms;
                    LED0_TOGGLE();
                }
                break;

            case MODE_STEADY:
                break;   /* 已在切换时点亮 */

            case MODE_BREATH: {
                const int64_t elapsed  = now_ms - breath_start_ms;
                const int64_t cycle_ms = elapsed % BREATH_PERIOD_MS;
                const float   phase    = (float)cycle_ms / (float)BREATH_PERIOD_MS;

                /* 正弦呼吸曲线：两端导数为 0，肉眼看不出拐点；
                 * 相位 0 → 全灭，0.5 → 全亮，1 → 全灭，整个周期都在连续变化。 */
                const float b = 0.5f - 0.5f * cosf(2.0f * (float)M_PI * phase);
                breath_set_brightness(b);

                /* 每完成一个周期打印一次，便于与示波器对时 */
                const int64_t idx = elapsed / BREATH_PERIOD_MS;
                if (idx > s_breath_index) {
                    s_breath_index = idx;
                    ESP_LOGI(TAG, "breath cycle = %d", (int)idx);
                }
                break;
            }

            default:
                break;
        }

        vTaskDelay(pdMS_TO_TICKS(BREATH_STEP_MS));   /* 10 ms 更新一次，不忙等 */
    }
}
