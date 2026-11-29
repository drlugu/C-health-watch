/**
 ****************************************************************************************************
 * @file        iic.h
 * @brief       第 05 课：I²C 协议（软件位操作实现）
 *
 * 不使用 ESP-IDF 的 I²C 外设驱动，而是用两个 GPIO 一位一位地模拟，
 * 目的是把课件里的六个信号完整落在代码上：
 *   ① 起始 S   SCL 高电平期间，SDA 由高变低
 *   ② 停止 P   SCL 高电平期间，SDA 由低变高
 *   ③ 数据有效性  SCL 低电平期间改变 SDA，高电平期间保持
 *   ④ 数据传输   按位发送，高位 B7 先发，共 8 位
 *   ⑤ 应答 A/N   第 9 个时钟：0 = ACK，1 = NACK
 *   ⑥ 空闲状态   SDA 与 SCL 同时为高
 *
 * 接线：SDA → IO7（黄线）、SCL → IO6（蓝线），模块自带上拉
 ****************************************************************************************************
 */

#ifndef __IIC_H
#define __IIC_H

#include <stdbool.h>
#include <stdint.h>

#include "driver/gpio.h"

/* 引脚定义：换线只改这两行 */
#define IIC_SDA_GPIO_PIN    GPIO_NUM_7      /* 黄线 */
#define IIC_SCL_GPIO_PIN    GPIO_NUM_6      /* 蓝线 */

/* 半周期延时（微秒）：5 µs 约等于 100 kHz */
#define IIC_DELAY_US        5

void    iic_init(void);                     /* 配成开漏输出 + 上拉，两线释放为高 */

/* 六个信号中的四个底层动作 */
void    iic_start(void);                    /* ① 起始 */
void    iic_stop(void);                     /* ② 停止 */
bool    iic_write_byte(uint8_t byte);       /* ④+⑤ 发 8 位，返回 true = 从机 ACK */
uint8_t iic_read_byte(bool ack);            /* ④+⑤ 读 8 位，ack=true 回 ACK，false 回 NACK */

/* 两张帧：写一字节 / 读一字节 */
bool    iic_write_reg(uint8_t dev, uint8_t reg, uint8_t val);
bool    iic_read_reg(uint8_t dev, uint8_t reg, uint8_t *out);
bool    iic_read_bytes(uint8_t dev, uint8_t reg, uint8_t *buf, uint16_t len);

/* 辅助 */
bool    iic_bus_idle(void);                 /* ⑥ 读两线电平，都为高即空闲 */
bool    iic_probe(uint8_t dev);             /* 只发地址 + W，收到 ACK 说明从机在线 */

#endif
