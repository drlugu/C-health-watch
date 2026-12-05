/**
 ****************************************************************************************************
 * @file        tmp117.c
 * @brief       TMP117 温度传感器驱动实现
 ****************************************************************************************************
 */

#include "tmp117.h"

#include "esp_log.h"
#include "myiic.h"
#include "driver/i2c_master.h"

static const char *TAG = "TMP117";

#define TMP117_REG_TEMP     0x00    /* 温度结果（16 位，0.0078125 ℃/LSB） */
#define TMP117_REG_CONFIG   0x01    /* 配置 */
#define TMP117_REG_DEV_ID   0x0F    /* 器件 ID，应为 0x0117 */

#define TMP117_DEV_ID       0x0117

static i2c_master_dev_handle_t s_dev = NULL;
static uint8_t                 s_addr = 0;

/* ------------------------------------------------------------------------------------------------ */

static esp_err_t reg_read16(uint8_t reg, uint16_t *val)
{
    uint8_t buf[2] = {0};
    esp_err_t ret = i2c_master_transmit_receive(s_dev, &reg, 1, buf, 2, -1);
    if (ret == ESP_OK && val) *val = (uint16_t)((buf[0] << 8) | buf[1]);
    return ret;
}

static esp_err_t reg_write16(uint8_t reg, uint16_t val)
{
    uint8_t buf[3] = {reg, (uint8_t)(val >> 8), (uint8_t)(val & 0xFF)};
    return i2c_master_transmit(s_dev, buf, 3, -1);
}

void tmp117_bus_scan(void)
{
    if (bus_handle == NULL) return;

    char line[128] = {0};
    int  n = 0;
    for (uint8_t a = 0x08; a <= 0x77; a++) {
        if (i2c_master_probe(bus_handle, a, 50) == ESP_OK) {
            n += snprintf(line + n, sizeof(line) - n, " 0x%02X", a);
            if (n > (int)sizeof(line) - 8) break;
        }
    }
    if (n == 0) {
        ESP_LOGW(TAG, "I2C 总线上没有发现任何设备（检查 SDA=41 / SCL=42 接线）");
    } else {
        ESP_LOGI(TAG, "I2C 在线设备:%s", line);
    }
}

esp_err_t tmp117_init(void)
{
    if (bus_handle == NULL) {
        ESP_ERROR_CHECK(myiic_init());
    }

    tmp117_bus_scan();

    /* 依次尝试 0x48 ~ 0x4B */
    for (uint8_t addr = 0x48; addr <= 0x4B; addr++) {
        if (i2c_master_probe(bus_handle, addr, 50) != ESP_OK) continue;

        i2c_device_config_t conf = {
            .dev_addr_length = I2C_ADDR_BIT_LEN_7,
            .scl_speed_hz    = IIC_SPEED_CLK,
            .device_address  = addr,
        };
        if (i2c_master_bus_add_device(bus_handle, &conf, &s_dev) != ESP_OK) continue;

        uint16_t id = 0;
        if (reg_read16(TMP117_REG_DEV_ID, &id) == ESP_OK && id == TMP117_DEV_ID) {
            s_addr = addr;
            /* 配置：连续转换、8 次平均、1 Hz（默认 1 Hz 已足够显示） */
            reg_write16(TMP117_REG_CONFIG, 0x0220);     /* AVG=10(8 次), MODE=00 连续 */
            ESP_LOGI(TAG, "检测到 TMP117 @0x%02X（器件 ID=0x%04X）", addr, id);
            return ESP_OK;
        }

        i2c_master_bus_rm_device(s_dev);
        s_dev = NULL;
    }

    ESP_LOGW(TAG, "未检测到 TMP117（0x48~0x4B 都没找到）");
    return ESP_ERR_NOT_FOUND;
}

bool tmp117_present(void)
{
    return s_dev != NULL;
}

esp_err_t tmp117_read(float *celsius)
{
    if (s_dev == NULL || celsius == NULL) return ESP_ERR_INVALID_STATE;

    uint16_t raw = 0;
    esp_err_t ret = reg_read16(TMP117_REG_TEMP, &raw);
    if (ret != ESP_OK) return ret;

    /* 16 位有符号，0.0078125 ℃/LSB */
    const int16_t s16 = (int16_t)raw;
    *celsius = (float)s16 * 0.0078125f;
    return ESP_OK;
}
