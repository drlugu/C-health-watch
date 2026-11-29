/**
 ****************************************************************************************************
 * @file        mpu6050.h
 * @brief       MPU6050 六轴 IMU 驱动（第 06–07 课）
 *
 *   - 初始化：唤醒、采样率 100 Hz、DLPF 44 Hz、±4 g、±500 °/s
 *   - 读取：三轴加速度（g）、三轴角速度（°/s），一次连读 14 字节
 *   - 校准：静止采样取平均，扣掉陀螺仪零偏
 *   - 姿态：加速度算 roll/pitch，再与陀螺仪积分做互补滤波
 *
 * 依赖：components/BSP/IIC（软件 I²C）
 ****************************************************************************************************
 */

#ifndef __MPU6050_H
#define __MPU6050_H

#include <stdbool.h>
#include <stdint.h>

#include "esp_err.h"

#define MPU6050_ADDR            0x68        /* AD0 接地时的 7 位地址 */

/* 量程与换算系数 */
#define MPU6050_ACC_LSB_G       8192.0f     /* ±4 g   → 8192 LSB/g   */
#define MPU6050_GYRO_LSB_DPS    65.5f       /* ±500°/s → 65.5 LSB/(°/s) */

typedef struct {
    int16_t ax_raw, ay_raw, az_raw;         /* 加速度原始值 */
    int16_t gx_raw, gy_raw, gz_raw;         /* 角速度原始值 */
    int16_t temp_raw;                       /* 片内温度原始值 */

    float ax, ay, az;                       /* g */
    float gx, gy, gz;                       /* °/s（已扣零偏） */
    float temp_c;                           /* ℃ */

    float roll, pitch;                      /* 互补滤波后的姿态角，单位 ° */
} mpu6050_data_t;

/**
 * @brief  初始化并校验 ID
 * @note   WHO_AM_I 不等于 0x68 时只警告不失败（兼容型号），仍返回 ESP_OK
 */
esp_err_t mpu6050_init(void);

/**
 * @brief  陀螺仪零偏校准：静止采样 samples 次求平均
 * @note   校准时板子必须静止平放
 */
void mpu6050_calibrate_gyro(int samples);

/**
 * @brief  读一次数据：加速度 + 角速度 + 温度，并更新姿态角
 * @param  out 输出结构体
 * @return true 成功
 */
bool mpu6050_update(mpu6050_data_t *out);

/**
 * @brief  静止自检：连续采样 1 秒，统计陀螺仪原始值范围与加速度模长
 * @note   用来判断"读数乱跳"是板子在动，还是传感器有问题
 */
void mpu6050_selftest(void);

#endif
