# 第 10 课 · RGB 显示屏与 LVGL 入门

自建工程，**目录结构沿用导入工程** `02_health_band_ui`，界面按本组 P0 草图 01~07 实现。

## 快速开始

```bash
# 需要 ESP-IDF v5.3.5
idf.py build
idf.py -p COM4 flash monitor      # 本板当前接原生 USB（COM4）
```

## 硬件

| 项 | 值 |
|---|---|
| 屏幕 | ATK-MD0430R 4.3″ RGB LCD，800×480，RGB888 |
| 触摸 | GT9147，I²C1（SDA 39 / SCL 38 / INT 40） |
| 背光 | XL9555 P0_8（`LCD_BL_IO = 0x0100`） |
| IO 扩展 | XL9555 @ I²C0（SDA 41 / SCL 42，地址 0x20） |

> RGB 屏占用 IO6/IO7（B7/B6），与第 06–08 课 MPU6050 接线冲突，
> 接屏后传感器需改到 I²C 座（IO41/IO42）。

## 结构

```
main/
  main.c               入口：nvs → lvgl_demo()
  APP/
    lvgl_demo.c        移植层：显示 / 输入 / 时基 / 主循环
    ui/                界面层：6 页 + 弹窗 + 主题 + 数据
components/BSP/        板级驱动：RGBLCD / TOUCH / XL9555 / MYIIC / LED
docs/lesson10.md       详细说明（移植要点、草图对照、调试记录）
tools/                 字体/图标生成脚本
```

## 三个关键点

1. **先 `xl9555_init()`**：背光与触摸复位都走 IO 扩展，漏了会黑屏但日志正常
2. **手势挂在页面根对象上**：挂在容器上收不到事件（LVGL 事件不自动冒泡）
3. **flush 结束必须 `lv_disp_flush_ready()`**：否则画面卡死

详细说明见 `docs/lesson10.md`。
