/**
 ****************************************************************************************************
 * @file        motor.h
 * @brief       震动马达驱动（LEDC PWM）
 *
 * 接线：马达正极 → 三极管/MOS 管集电极，马达负极 → GND，
 *       三极管基极/栅极 → MOTOR_GPIO_PIN（串 1 kΩ），马达两端并一只续流二极管。
 *       ESP32 GPIO 不能直接驱动马达，必须经三极管或现成马达模块。
 ****************************************************************************************************
 */

#ifndef __MOTOR_H
#define __MOTOR_H

#include <stdbool.h>
#include <stdint.h>

/* 默认引脚：IO2（工程里未被 RGB 屏/触摸/IO 扩展占用；按实际接线改这里即可） */
#define MOTOR_GPIO_PIN      2

/* 三档强度对应的占空比（%） */
#define MOTOR_DUTY_LOW      35
#define MOTOR_DUTY_MID      65
#define MOTOR_DUTY_HIGH     100

/** 初始化 PWM（5 kHz） */
void motor_init(void);

/** 设置强度：0=关，1=弱，2=中，3=强；返回实际占空比 */
int motor_set_level(int level);

/** 当前强度档位 */
int motor_get_level(void);

/** 按当前强度震动 ms 毫秒（非阻塞，靠定时器关断） */
void motor_pulse(uint32_t ms);

/** 开机试探：依次在 IO2/11/12/13 上各震一次，用于确定接线引脚 */
void motor_probe(void);

/** 立即停止 */
void motor_stop(void);

/** 是否已初始化成功 */
bool motor_ready(void);

#endif
