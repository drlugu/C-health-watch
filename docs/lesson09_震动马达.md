# 第 09 课 · 震动马达驱动说明

> 配套代码：`components/BSP/MOTOR/motor.c`、`motor.h`
> 设计依据：《ESP32-S3 智能健康手环课程设计方案》第 3.4.6 节「按键与震动马达」
> 对应功能需求：F-04（马达震动与强度调节）、FR-05（提醒执行：震动 2 s×3 + 弹窗）

---

## 1. 硬件连接

| 器件 | 连接 |
|---|---|
| 0830 扁平马达 正极 | 3V3 |
| 0830 扁平马达 负极 | 2N7002 漏极（D） |
| 2N7002 源极（S） | GND |
| 2N7002 栅极（G） | **GPIO5**，串 1 kΩ；栅极对地 10 kΩ 下拉 |
| 1N4148 | 反并联马达两端：阴极接 3V3，阳极接漏极（续流） |

```
       3V3 ──┬───────────────┐
             │               │
           马达             1N4148(阴极→3V3)
             │               │
   GPIO5 ─[1k]─┤G             │
            2N7002(D)─────────┘
   GND ──[10k]─┤S
```

要点：

- ESP32-S3 的 GPIO 只能输出几毫安，**不能直接驱动马达**，必须用 MOSFET 做低边开关；
- 马达是感性负载，关断瞬间会产生反电动势，**必须加续流二极管**，否则容易打坏 MOSFET 或复位主控；
- 马达与大电流走线尽量远离 IMU，装配时中间加泡棉隔振（软件侧另有 300 ms 屏蔽，见第 5 节）。

## 2. PWM 参数

| 项 | 取值 | 理由 |
|---|---|---|
| 频率 | **4 kHz** | 高于人耳敏感区（避免啸叫），又远低于 IMU 采样带宽，不会污染加速度数据 |
| 分辨率 | 10 位（0~1023） | 对应 0~100% 强度，够用且计算简单 |
| 定时器 / 通道 | LEDC **Timer0 / Channel0** | 与引脚表的 MOTOR_PWM 定义一致 |
| 占空比 | 0~100% | 0 = 停，100 = 最强 |

> 说明：0830 的启动电压约 2.7 V（≈82% 占空比），但 4 kHz PWM 有机械惯性平滑，实测 30~45% 即可起转。代码里用 `MOTOR_PERCENT_MIN` 做了下限保护，避免低占空比下"堵转嗡嗡响但不转"。

## 3. 软件结构

```
motor_init()
 ├─ LEDC 定时器 / 通道配置（GPIO5, 4 kHz, 0%）
 ├─ 创建命令队列（深度 4）
 └─ 创建 motor_task（优先级 4）

调用方（业务）
   motor_alert_sedentary() / motor_feedback_tap() / motor_pulse()
        └─ motor_post()  →  队列  →  motor_task  →  motor_run_pattern()
                                                        └─ motor_apply() → ledc_set_duty()
```

设计要点：

- **全非阻塞**：业务调用只是把一条命令塞进队列就返回，震动时长由后台任务用 `vTaskDelay` 完成，不会卡住 UI 或主循环；
- **队列满时丢旧保新**：提醒场景宁可丢弃过期的震动请求，也不让调用方阻塞；
- **静默窗口**：震动开始时记录 `s_mute_until_ms = now + on_ms + 300`，业务通过 `motor_is_muted()` 查询。

## 4. 接口一览

| 函数 | 用途 | 说明 |
|---|---|---|
| `motor_init()` | 初始化 | 上电调用一次 |
| `motor_alert_sedentary()` | 久坐提醒 | **2 s 震 → 1 s 停 → 共 3 次**（FR-05） |
| `motor_alert_fall()` | 跌倒提醒 | 长震 1.5 s |
| `motor_feedback_tap()` | 按键/操作反馈 | 短震 80 ms |
| `motor_test()` | 设置页试震 | 300 ms，中等强度 |
| `motor_pulse(percent, ms)` | 自定义 | 任意强度 + 时长 |
| `motor_set(percent)` / `motor_stop()` | 立即设置 / 停止 | 调试用，不排队 |
| `motor_is_muted()` | 查询静默窗口 | `true` 表示计步/跌倒判定应暂停 |

强度档位（`motor.h`）：

```c
#define MOTOR_LEVEL_WEAK    45
#define MOTOR_LEVEL_MID     70
#define MOTOR_LEVEL_STRONG  100
```

## 5. 与计步算法的联动（关键）

马达和 IMU 装在同一块表体上，震动会被加速度计当成"运动"，如果不处理会出现：

- 久坐提醒一响，步数猛涨；
- 震动被误判成"活动"，久坐计时被错误复位。

因此 `main.c` 的 `imu_tick()` 里加了屏蔽：

```c
const int64_t now_ms = esp_timer_get_time() / 1000;
if (motor_is_muted()) {
    return;                      /* 震动期间及之后 300 ms 不喂样本 */
}
if (step_update(s_imu.ax, s_imu.ay, s_imu.az, now_ms)) { ... }
```

> 300 ms 的取值来自设计方案 3.4.6：马达余振 + 机械结构传振的衰减时间。

## 6. 编译与验证

```bash
idf.py build
idf.py -p COM3 flash monitor
```

**串口预期**：

```
I (xxx) MOTOR: init ok: GPIO5, 4000 Hz, LEDC timer0/ch0
I (xxx) MOTOR: vibrate 100% x3 (2000 ms / gap 1000 ms)     ← 久坐提醒触发时
I (xxx) MOTOR: vibrate 45% x1 (80 ms)                       ← 按一下 BOOT 键
```

**手动验证**：

1. 上电后按一下 BOOT 键 → 应短震 80 ms（同时 LED 切换模式）；
2. 用万用表/示波器量 GPIO5：静止时 0 V，震动时 4 kHz 方波；
3. 拔掉马达只量电压，也能判断是驱动问题还是马达问题。

## 7. 常见问题

| 现象 | 可能原因 | 排查 |
|---|---|---|
| 完全不震 | MOSFET 装反 / 漏极源极接反 | 万用表二极管档量体二极管方向 |
| 一直震不停 | 栅极 10 kΩ 下拉漏装 | GPIO5 悬空时会被干扰误触发 |
| 只嗡不转 | 占空比过低 | 把 `MOTOR_PERCENT_MIN` 调到 45 |
| 震动时板子复位 | 没加续流二极管 / 电源跌落 | 补 1N4148，马达电源并 100 µF |
| 步数在震动时乱涨 | 屏蔽窗口太短 | 加大 `MOTOR_MUTE_TAIL_MS` |
| 引脚不是 GPIO5 | — | 改 `motor.h` 的 `MOTOR_GPIO` 一处即可 |

## 8. 后续（第 09 课剩余部分）

本仓库目前只完成了**执行器**部分（马达能震、能按模式震）。久坐状态机（计时、阈值、稍后 10 分钟、复位）尚未实现，接入时只需：

```c
/* 进入 Alerting 状态时 */
motor_alert_sedentary();
/* 用户点"已起身"时 */
motor_stop();
```
