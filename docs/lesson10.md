# 第 10 课 · RGB 显示屏与 LVGL 入门

> 工程：`10_lvgl`（**目录结构与导入工程 `02_health_band_ui` 完全一致**，内容为本组自己实现）
> 平台：正点原子 DNESP32S3（ESP32-S3-WROOM-1 N16R8，16 MB Flash / 8 MB PSRAM）
> 屏幕：ATK-MD0430R 4.3″ RGB LCD，800×480，GT9147 电容触摸
> 图形库：LVGL v8.4

---

## 一、工程结构（照搬导入工程）

```
10_lvgl/
├── CMakeLists.txt
├── sdkconfig                        esp32s3 / 16 MB Flash / PSRAM
├── partitions-16MiB.csv
├── components/
│   ├── BSP/
│   │   ├── RGBLCD/                  RGB 面板：读 ID、初始化、清屏
│   │   ├── TOUCH/                   GT9147（独立 I²C1）
│   │   ├── XL9555/                  IO 扩展：背光、触摸复位
│   │   ├── MYIIC/                   I²C0（SDA 41 / SCL 42）
│   │   └── LED/
│   └── Middlewares/
├── main/
│   ├── main.c                       nvs_flash_init() → lvgl_demo()
│   ├── CMakeLists.txt
│   ├── idf_component.yml            lvgl/lvgl: ^8.4.0
│   └── APP/
│       ├── lvgl_demo.c/.h           LVGL 移植层
│       └── ui/
│           ├── ui_app.c             顶部栏 + 6 页 + 页点 + 手势
│           ├── ui_app.h
│           ├── ui_page.h            ui_page_t 接口与页面索引
│           ├── ui_theme.c/.h        草图配色、字体、通用控件构造
│           ├── app_data.c/.h        数据模型（模拟，接口预留真实传感器）
│           ├── ui_watchface.c       ① 主界面
│           ├── ui_page_sport.c      ② 运动
│           ├── ui_page_hr.c         ③ 心率血氧
│           ├── ui_page_temp.c       ④ 体温
│           ├── ui_page_sedentary.c  ⑤ 久坐
│           ├── ui_page_settings.c   ⑥ 设置
│           ├── ui_popup.c/.h        ⑦ 久坐提醒弹窗
│           └── fonts/               中文字库 16/20 + 数字字库 64/112
├── docs/
└── tools/
```

**为什么这么组织**：把「硬件驱动（BSP）」「LVGL 移植（APP）」「界面（APP/ui）」三层分开，
换屏幕只改 BSP，换界面只改 ui 目录，互不影响。

---

## 二、LVGL 移植三件套（main/APP/lvgl_demo.c）

| 步骤 | 实现 | 说明 |
|---|---|---|
| ① `lv_init()` | 初始化图形库 | 必须在注册设备之前 |
| ② `disp_init()` | 双缓冲 93 KB×2 @PSRAM + `disp_flush_cb` | 送完调 `lv_disp_flush_ready()` |
| ③ `indev_init()` | `touchpad_read()` 读 `tp_dev` | 松开也保留最后坐标 |
| ④ `tick_init()` | `esp_timer` 每 1 ms 调 `lv_tick_inc(1)` | 缺它会动画不动、长按失灵 |
| ⑤ 主循环 | `lv_timer_handler()` + 10 ms 延时 | 持续喂 LVGL |

```c
static void disp_flush_cb(lv_disp_drv_t *drv, const lv_area_t *area, lv_color_t *color_p)
{
    esp_lcd_panel_draw_bitmap(lcddev.lcd_panel_handle,
                              area->x1, area->y1, area->x2 + 1, area->y2 + 1,
                              (void *)color_p);
    lv_disp_flush_ready(drv);          /* 漏了这句界面会卡死 */
}
```

---

## 三、界面（严格对应 P0 界面草图 01~07）

| 页面 | 草图 | 实现要点 |
|---|---|---|
| ① 主界面 | 01 | 112 px 大号时间、日期、**四方向胶囊**、步数/心率/体温三卡 |
| ② 运动 | 02 | **`lv_arc` 环形进度**（去掉旋钮、270°）＋ 三行指标 ＋ **`lv_chart` 柱状图**（近 7 天） |
| ③ 心率血氧 | 03 | 大号 BPM ＋ SpO₂/信号质量卡 ＋ **双序列折线**（PPG RED/IR）＋ 立即测量按钮 |
| ④ 体温 | 04 | 大号温度 ＋ 基线/偏差 ＋ **24 点趋势折线** ＋ 未接入提示 |
| ⑤ 久坐 | 05 | 两张数字卡 ＋ **7 根色块柱**（周三标红）＋ 已起身/稍后按钮 |
| ⑥ 设置 | 06 | 六行列表 ＋ **`lv_slider` 亮度** ＋ **`lv_switch` 抬腕亮屏** |
| ⑦ 弹窗 | 07 | 半透明遮罩 ＋ 圆角卡片 ＋ 两个胶囊按钮 |

配色取自草图：底 `#0B1220`、卡片 `#16233A`、青绿 `#4FE3C1`、红 `#FF5C6C`、琥珀 `#FFC93C`。

### 翻页机制

```c
/* ui_app.c：每个页面根对象各自挂手势回调 */
lv_obj_add_event_cb(s_roots[i], gesture_cb, LV_EVENT_GESTURE, NULL);
```

> 一开始挂在页面容器上，滑动无反应。原因是 **LVGL 的手势事件只发给被按下的对象**，
> 页面根对象默认可点击，事件不会冒泡到父对象。挂到页面本身即可。

三种切换方式：左右滑动、表盘页四方向胶囊、底部 6 个页点（48×48 热区）。

---

## 四、调试记录

### 4.1 屏幕全黑（背光不亮）

| | |
|---|---|
| 现象 | 日志正常、触摸能读到 `GT9XXX: CTP:1158`，但屏幕不亮 |
| 关键线索 | `E i2c.master: i2c handle not initialized` ×12 |
| 根因 | `LCD_BL()` 与 `CT_RST()` 都走 XL9555，但 `xl9555_init()` 从未被调用 |
| 修复 | 在 `lcd_init()` 之前加 `ESP_ERROR_CHECK(xl9555_init());` |
| 结果 | I²C 错误 12 → 0，背光亮，界面显示 |

### 4.2 滑动不换页

| | |
|---|---|
| 现象 | 界面正常，左右滑动无反应 |
| 根因 | 手势回调挂在容器上，页面根对象吃掉了事件且不冒泡 |
| 修复 | 手势改挂在每个页面根对象上 |
| 验证 | `UI_APP: page -> 2 (心率血氧)` |

### 4.3 页点点不中

| | |
|---|---|
| 现象 | 5 次点击只有 1 次生效 |
| 根因 | 热区 40×34 且偏下（436~470），手指常点在 473 |
| 修复 | 热区放大到 **48×48** 并贴屏幕底部 |

### 4.4 诊断日志（已内置）

```
LVGL_PORT: 屏幕 800×480
LVGL_PORT: draw_buf 93 KB × 2 @PSRAM，分辨率 800×480
UI_APP: 界面就绪：6 页
TOUCH: 按下 (368, 441)        ← 触摸驱动是否上报
UI_APP: page -> 2 (心率血氧)   ← 翻页是否执行
```

---

## 五、编译与烧录

```bash
idf.py build
idf.py -p COM4 flash monitor      # 本板当前接原生 USB 口
```

实测：编译 0 错误 0 警告，固件 ~590 KB，分区余量 55%。

---

## 六、硬件约束

RGB 屏占用 18 个 IO，其中 **IO6/IO7 = B7/B6**，与第 06–08 课 MPU6050 的接线冲突，
接屏后传感器需改到 I²C 座（SDA 41 / SCL 42）。

| 信号 | GPIO |
|---|---|
| R3–R7 | 45, 48, 47, 21, 14 |
| G2–G7 | 10, 9, 46, 3, 8, 18 |
| B3–B7 | 17, 16, 15, **7, 6** |
| DE / PCLK | 4 / 5 |
| 触摸 | SDA 39 / SCL 38 / INT 40 |
| 背光 | XL9555 P0_8（0x0100） |

---

## 七、系统时间与日夜间主题

### 7.1 时间来源

板子没有电池 RTC，无法直接读硬件时间；联网校时又需要 WiFi 密码。因此按下面的优先级取时间：

| 优先级 | 来源 | 说明 |
|---|---|---|
| 1 | **NVS 保存的最后时间** | 每分钟写一次 `last_epoch`，重启后接着走 |
| 2 | **编译时间** | `__DATE__` / `__TIME__`，NVS 为空时使用 |

```c
/* app_time.c */
setenv("TZ", "CST-8", 1);          /* 东八区 */
tzset();

nvs_get_i64(h, "last_epoch", &saved);   /* ① 有存档就用存档 */
settimeofday(&tv, NULL);

/* ② 没有存档才用编译时间 */
sscanf(__DATE__, "%3s %d %d", mon, &day, &year);
sscanf(__TIME__, "%d:%d:%d", &hh, &mm, &ss);
settimeofday(&tv, NULL);
```

实测日志：

```
第 1 次启动：APP_TIME: 开机时间设为 2026-12-05 14:21:17
第 2 次启动：APP_TIME: 从 NVS 恢复时间 2026-12-05 14:22:01
```

**局限**：两次开机之间断电的时长无从得知，所以重启后时间会比真实时间慢「关机时长」。
要彻底解决必须联网 NTP：`esp_netif_sntp()` + WiFi 账号，代码里已留好 `APP_TIME_USE_SNTP` 开关。

### 7.2 日间 / 夜间主题

两套配色都取自 `loogic` 草图包（白天版 / 夜间版）：

| 元素 | 夜间 | 白天 |
|---|---|---|
| 背景 | `#09111B` | `#EDF3F5` |
| 卡片 | `#162238` | `#FDFEFF` |
| 描边 | `#1E2A38` | `#E2E8F0` |
| 主文字 | `#F8FAFC` | `#0F172A` |
| 次要文字 | `#93A1B5` | `#5B6B7C` |
| 青绿 | `#2DD4BF` | `#0F766E` |
| 红 | `#FF5A6E` | `#E23B4E` |
| 黄 | `#FFC93C` | `#D97706` |

**切换规则**：06:00–18:00 白天，其余夜间；跨过时间点自动重建界面（配色在创建控件时固化，重建最稳）。

**手动切换**：点状态栏右上角的**太阳/月亮图标**立即切换，下一次时段边界自动交回。

```c
/* ui_theme.h：配色改成运行时调色板 */
#define UI_C_BG   (ui_pal()->bg)
#define UI_C_TEXT (ui_pal()->text)
```

```c
/* ui_app.c：按时段自动切 */
const int auto_day = ((tm.tm_hour >= 6) && (tm.tm_hour < 18)) ? 1 : 0;
if (!s_manual && (bool)auto_day != ui_theme_is_day()) {
    ui_theme_set_day(auto_day);
    build_ui();              /* 整屏重建 */
}
```