/**
 ****************************************************************************************************
 * @file        mpu6050.c
 * @brief       MPU6050 驱动实现
 ****************************************************************************************************
 */

#include "mpu6050.h"

#include <math.h>

#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "iic.h"

static const char *TAG = "MPU6050";

/* 寄存器地址 */
#define REG_SMPLRT_DIV      0x19
#define REG_CONFIG          0x1A
#define REG_GYRO_CONFIG     0x1B
#define REG_ACCEL_CONFIG    0x1C
#define REG_ACCEL_XOUT_H    0x3B
#define REG_TEMP_OUT_H      0x41
#define REG_GYRO_XOUT_H     0x43
#define REG_PWR_MGMT_1      0x6B
#define REG_PWR_MGMT_2      0x6C
#define REG_WHO_AM_I        0x75

/* 换算与滤波参数 */
#define RAD_TO_DEG          57.29578f
#define FILTER_ALPHA        0.98f     /* 互补滤波：陀螺仪权重 98%，加速度 2% */

static float s_bias_gx = 0.0f;        /* 陀螺仪零偏（°/s） */
static float s_bias_gy = 0.0f;
static float s_bias_gz = 0.0f;
static float s_roll = 0.0f;           /* 滤波后的姿态角 */
static float s_pitch = 0.0f;
static int64_t s_last_us = 0;         /* 上一次更新时间，用于算 dt */
static bool s_ready = false;
static bool s_first = true;           /* 首次更新时用加速度角做初值，避免从 0 慢慢爬 */

static bool wr(uint8_t reg, uint8_t val) { return iic_write_reg(MPU6050_ADDR, reg, val); }
static bool rd(uint8_t reg, uint8_t *val) { return iic_read_reg(MPU6050_ADDR, reg, val); }

esp_err_t mpu6050_init(void)
{
    uint8_t id = 0;
    if (!rd(REG_WHO_AM_I, &id)) {
        ESP_LOGE(TAG, "读 WHO_AM_I 失败，检查接线（SDA=IO%d SCL=IO%d）",
                 IIC_SDA_GPIO_PIN, IIC_SCL_GPIO_PIN);
        return ESP_FAIL;
    }
    if (id == 0x68) {
        ESP_LOGI(TAG, "WHO_AM_I = 0x68（标准 MPU6050）");
    } else {
        ESP_LOGW(TAG, "WHO_AM_I = 0x%02X（非 0x68，按兼容型号处理，寄存器表一致即可）", id);
    }

    /* 复位 → 等 100 ms → 选 PLL 时钟 */
    wr(REG_PWR_MGMT_1, 0x80);
    vTaskDelay(pdMS_TO_TICKS(100));
    wr(REG_PWR_MGMT_1, 0x01);
    wr(REG_PWR_MGMT_2, 0x00);            /* 六轴都不休眠 */

    wr(REG_SMPLRT_DIV,   0x09);          /* 1 kHz / (1+9) = 100 Hz 采样率 */
    wr(REG_CONFIG,       0x03);          /* DLPF 44 Hz，压掉高频噪声 */
    wr(REG_GYRO_CONFIG,  0x08);          /* ±500 °/s */
    wr(REG_ACCEL_CONFIG, 0x08);          /* ±4 g */

    /* 回读确认配置真的写进去了 */
    uint8_t cfg = 0, gcfg = 0;
    rd(REG_ACCEL_CONFIG, &cfg);
    rd(REG_GYRO_CONFIG, &gcfg);
    ESP_LOGI(TAG, "配置回读：ACCEL_CONFIG=0x%02X GYRO_CONFIG=0x%02X %s",
             cfg, gcfg, (cfg == 0x08 && gcfg == 0x08) ? "✓" : "✗ 与写入不一致");

    s_last_us = esp_timer_get_time();
    s_ready = true;
    return ESP_OK;
}

void mpu6050_calibrate_gyro(int samples)
{
    if (samples <= 0) return;

    float sum[3] = {0.0f, 0.0f, 0.0f};
    uint8_t buf[6];

    for (int i = 0; i < samples; i++) {
        if (!iic_read_bytes(MPU6050_ADDR, REG_GYRO_XOUT_H, buf, 6)) {
            ESP_LOGE(TAG, "校准读取失败，跳过");
            return;
        }
        sum[0] += (float)(int16_t)((buf[0] << 8) | buf[1]) / MPU6050_GYRO_LSB_DPS;
        sum[1] += (float)(int16_t)((buf[2] << 8) | buf[3]) / MPU6050_GYRO_LSB_DPS;
        sum[2] += (float)(int16_t)((buf[4] << 8) | buf[5]) / MPU6050_GYRO_LSB_DPS;
        vTaskDelay(pdMS_TO_TICKS(5));    /* 5 ms × samples ≈ samples/200 秒 */
    }

    s_bias_gx = sum[0] / samples;
    s_bias_gy = sum[1] / samples;
    s_bias_gz = sum[2] / samples;

    ESP_LOGI(TAG, "陀螺仪零偏校准（%d 次）：bias = %.2f / %.2f / %.2f °/s",
             samples, s_bias_gx, s_bias_gy, s_bias_gz);
}

bool mpu6050_update(mpu6050_data_t *out)
{
    if (!s_ready || out == NULL) return false;

    /* 一次连读 14 字节：加速度 6 + 温度 2 + 角速度 6 */
    uint8_t buf[14];
    if (!iic_read_bytes(MPU6050_ADDR, REG_ACCEL_XOUT_H, buf, 14)) {
        return false;
    }

    out->ax_raw = (int16_t)((buf[0]  << 8) | buf[1]);
    out->ay_raw = (int16_t)((buf[2]  << 8) | buf[3]);
    out->az_raw = (int16_t)((buf[4]  << 8) | buf[5]);
    out->temp_raw = (int16_t)((buf[6] << 8) | buf[7]);
    out->gx_raw = (int16_t)((buf[8]  << 8) | buf[9]);
    out->gy_raw = (int16_t)((buf[10] << 8) | buf[11]);
    out->gz_raw = (int16_t)((buf[12] << 8) | buf[13]);

    /* 换算成物理量 */
    out->ax = out->ax_raw / MPU6050_ACC_LSB_G;
    out->ay = out->ay_raw / MPU6050_ACC_LSB_G;
    out->az = out->az_raw / MPU6050_ACC_LSB_G;

    out->gx = out->gx_raw / MPU6050_GYRO_LSB_DPS - s_bias_gx;
    out->gy = out->gy_raw / MPU6050_GYRO_LSB_DPS - s_bias_gy;
    out->gz = out->gz_raw / MPU6050_GYRO_LSB_DPS - s_bias_gz;

    out->temp_c = out->temp_raw / 340.0f + 36.53f;

    /* 加速度算出的绝对角度（长期不漂，但抖） */
    const float acc_roll  = atan2f(out->ay, out->az) * RAD_TO_DEG;
    const float acc_pitch = atan2f(-out->ax, sqrtf(out->ay * out->ay + out->az * out->az)) * RAD_TO_DEG;

    /* 互补滤波：陀螺仪积分负责快、加速度负责准 */
    const int64_t now_us = esp_timer_get_time();
    float dt = (now_us - s_last_us) / 1000000.0f;
    if (dt <= 0.0f || dt > 0.5f) dt = 0.02f;    /* 首次或异常时给 20 ms */
    s_last_us = now_us;

    if (s_first) {
        s_roll  = acc_roll;           /* 第一次直接用加速度角，省掉 2~3 s 的收敛过程 */
        s_pitch = acc_pitch;
        s_first = false;
    } else {
        s_roll  = FILTER_ALPHA * (s_roll  + out->gx * dt) + (1.0f - FILTER_ALPHA) * acc_roll;
        s_pitch = FILTER_ALPHA * (s_pitch + out->gy * dt) + (1.0f - FILTER_ALPHA) * acc_pitch;
    }

    out->roll  = s_roll;
    out->pitch = s_pitch;

    return true;
}
void mpu6050_selftest(void)
{
    enum { N = 100 };
    int16_t gmin[3] = { 32000,  32000,  32000};
    int16_t gmax[3] = {-32000, -32000, -32000};
    float   amag_min = 1e9f, amag_max = 0.0f;

    for (int i = 0; i < N; i++) {
        mpu6050_data_t d;
        if (!mpu6050_update(&d)) {
            ESP_LOGE(TAG, "自检读取失败");
            return;
        }
        const int16_t g[3] = { d.gx_raw, d.gy_raw, d.gz_raw };
        for (int k = 0; k < 3; k++) {
            if (g[k] < gmin[k]) gmin[k] = g[k];
            if (g[k] > gmax[k]) gmax[k] = g[k];
        }
        const float amag = sqrtf(d.ax * d.ax + d.ay * d.ay + d.az * d.az);
        if (amag < amag_min) amag_min = amag;
        if (amag > amag_max) amag_max = amag;

        vTaskDelay(pdMS_TO_TICKS(10));
    }

    /* 65.5 LSB/(°/s) → 换算成 °/s 的峰峰值 */
    const float span_x = (gmax[0] - gmin[0]) / MPU6050_GYRO_LSB_DPS;
    const float span_y = (gmax[1] - gmin[1]) / MPU6050_GYRO_LSB_DPS;
    const float span_z = (gmax[2] - gmin[2]) / MPU6050_GYRO_LSB_DPS;

    ESP_LOGI(TAG, "静止自检 %d 次(1 s)：", N);
    ESP_LOGI(TAG, "  陀螺仪原始值范围 X[%d,%d] Y[%d,%d] Z[%d,%d]",
             gmin[0], gmax[0], gmin[1], gmax[1], gmin[2], gmax[2]);
    ESP_LOGI(TAG, "  折合跳动峰峰值 %.1f / %.1f / %.1f °/s", span_x, span_y, span_z);
    ESP_LOGI(TAG, "  加速度模长 %.2f ~ %.2f g", amag_min, amag_max);

    if (amag_max - amag_min < 0.15f && span_x < 30.0f && span_y < 30.0f && span_z < 30.0f) {
        ESP_LOGI(TAG, "  判定：静止，传感器读数正常");
    } else {
        ESP_LOGW(TAG, "  判定：检测到晃动或读数异常（峰峰值大）");
    }
}