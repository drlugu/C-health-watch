/**
 ****************************************************************************************************
 * @file        iic.c
 * @brief       I²C 协议软件实现（逐位模拟）
 ****************************************************************************************************
 */

#include "iic.h"

#include "esp_rom_sys.h"

/* ------------------------------------------------------------------------------------------------
 * 底层电平操作
 *   开漏输出：写 1 表示"释放"，总线靠上拉变高；写 0 表示"拉低"。
 *   这样从机才能在同一条线上把 SDA 拉低（ACK 就是靠这个）。
 * ---------------------------------------------------------------------------------------------- */
static inline void sda_out(int level) { gpio_set_level(IIC_SDA_GPIO_PIN, level); }
static inline int  sda_in(void)       { return gpio_get_level(IIC_SDA_GPIO_PIN); }
static inline void scl_out(int level) { gpio_set_level(IIC_SCL_GPIO_PIN, level); }
static inline void iic_delay(void)    { esp_rom_delay_us(IIC_DELAY_US); }

void iic_init(void)
{
    gpio_config_t cfg = {
        .pin_bit_mask = (1ull << IIC_SDA_GPIO_PIN) | (1ull << IIC_SCL_GPIO_PIN),
        .mode         = GPIO_MODE_INPUT_OUTPUT_OD,   /* 开漏，双向 */
        .pull_up_en   = GPIO_PULLUP_ENABLE,          /* 模块上也有 4.7k，双保险 */
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type    = GPIO_INTR_DISABLE,
    };
    ESP_ERROR_CHECK(gpio_config(&cfg));

    sda_out(1);     /* 释放两条线 → 空闲（两线都高） */
    scl_out(1);
    iic_delay();
}

bool iic_bus_idle(void)
{
    return (sda_in() == 1) && (gpio_get_level(IIC_SCL_GPIO_PIN) == 1);
}

/* ① 起始：SCL 高电平期间，SDA 由高变低 */
void iic_start(void)
{
    sda_out(1);
    scl_out(1);
    iic_delay();
    sda_out(0);      /* SDA 下降沿，此刻 SCL 仍为高 */
    iic_delay();
    scl_out(0);      /* 之后才拉低 SCL */
    iic_delay();
}

/* ② 停止：SCL 高电平期间，SDA 由低变高 */
void iic_stop(void)
{
    sda_out(0);
    iic_delay();
    scl_out(1);
    iic_delay();
    sda_out(1);      /* SDA 上升沿，此刻 SCL 为高 */
    iic_delay();
}

/* ④+⑤ 写一个字节（B7 先发），第 9 个时钟读 ACK */
bool iic_write_byte(uint8_t byte)
{
    for (int i = 0; i < 8; i++) {
        sda_out((byte & 0x80) ? 1 : 0);    /* ③ SCL 低电平期间改变 SDA */
        byte <<= 1;
        iic_delay();
        scl_out(1);                        /* 高电平期间数据必须保持稳定 */
        iic_delay();
        scl_out(0);
        iic_delay();
    }

    sda_out(1);        /* 释放 SDA，让从机回答 */
    iic_delay();
    scl_out(1);        /* 第 9 个时钟 */
    iic_delay();
    const bool ack = (sda_in() == 0);      /* 0 = ACK，1 = NACK */
    scl_out(0);
    iic_delay();

    return ack;
}

/* ④+⑤ 读一个字节，第 9 个时钟由主机给 ACK/NACK */
uint8_t iic_read_byte(bool ack)
{
    uint8_t byte = 0;

    sda_out(1);                            /* 主机释放 SDA，由从机驱动 */
    for (int i = 0; i < 8; i++) {
        iic_delay();
        scl_out(1);                        /* SCL 高电平期间读 SDA */
        iic_delay();
        byte = (uint8_t)((byte << 1) | (sda_in() ? 1 : 0));
        scl_out(0);
        iic_delay();
    }

    sda_out(ack ? 0 : 1);                  /* 主机应答：0=还要，1=够了 */
    iic_delay();
    scl_out(1);
    iic_delay();
    scl_out(0);
    iic_delay();
    sda_out(1);                            /* 释放总线 */

    return byte;
}

/* 写帧：S · 地址+W · A · 寄存器 · A · 数据 · A · P */
bool iic_write_reg(uint8_t dev, uint8_t reg, uint8_t val)
{
    bool ok = false;

    iic_start();
    if (iic_write_byte((uint8_t)(dev << 1))) {          /* 地址 + 写位 0 */
        if (iic_write_byte(reg)) {                      /* 寄存器地址 */
            ok = iic_write_byte(val);                   /* 数据 */
        }
    }
    iic_stop();

    return ok;
}

/* 读帧：S · 地址+W · A · 寄存器 · A · Sr · 地址+R · A · 数据 · N · P */
bool iic_read_reg(uint8_t dev, uint8_t reg, uint8_t *out)
{
    bool ok = false;

    iic_start();
    if (iic_write_byte((uint8_t)(dev << 1))) {          /* 先把寄存器指针设好 */
        if (iic_write_byte(reg)) {
            iic_start();                                /* 重复起始（Sr） */
            if (iic_write_byte((uint8_t)((dev << 1) | 1))) {   /* 地址 + 读位 1 */
                *out = iic_read_byte(false);            /* 最后一字节给 NACK */
                ok = true;
            }
        }
    }
    iic_stop();

    return ok;
}

/* 连续读（用于读三轴 6 个字节）：只有最后一个字节给 NACK */
bool iic_read_bytes(uint8_t dev, uint8_t reg, uint8_t *buf, uint16_t len)
{
    bool ok = false;

    iic_start();
    if (iic_write_byte((uint8_t)(dev << 1))) {
        if (iic_write_byte(reg)) {
            iic_start();
            if (iic_write_byte((uint8_t)((dev << 1) | 1))) {
                for (uint16_t i = 0; i < len; i++) {
                    buf[i] = iic_read_byte(i < (len - 1));   /* 中间 ACK，最后 NACK */
                }
                ok = true;
            }
        }
    }
    iic_stop();

    return ok;
}

/* 只发地址，看有没有人应答 */
bool iic_probe(uint8_t dev)
{
    iic_start();
    const bool ack = iic_write_byte((uint8_t)(dev << 1));
    iic_stop();
    return ack;
}
