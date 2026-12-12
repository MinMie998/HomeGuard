# HomeGuard F429

当前分支优先用 [FreeRTOS 工程和上板步骤](Experimental/FreeRTOS/README.md)。Debug 支持 RTT 和 Test Auth，Release 关闭测试授权并在 PA9 发送二进制。以下裸机目标保留作对照，只有 RTOS 目标接入实际读卡与消息 06、07。

STM32F429I-Discovery 安防课程工程。主线使用 [裸机 LVGL 固件](#lvgl-固件)，支持 HC-SR04 测距、30 cm 红灯告警、IMU 开门声光告警、触摸 LCD 和串口遥测。RC522 现有 SPI4 版本寄存器单测，正式读卡与授权待接入。PIR 已退出演示，独立测试仍保留。 [项目交接与验证结果](../../../docs/HANDOFF.md)

## 工程入口

先按 [依赖说明](../../../docs/dependencies.md#stm32-固件) 导入 ST 固件包，在 Keil µVision 使用 ARM Compiler 5。需要对照普通 LCD 时打开 `MDK-ARM/HomeGuard_F429.uvprojx`。

| 构建目标 | 串口输出 | 固件路径 |
| --- | --- | --- |
| `HomeGuard_F429` | 文本日志 | `MDK-ARM/Objects/HomeGuard_F429.hex` |
| `HomeGuard_F429_Binary` | HomeGuard v1 二进制帧 | `MDK-ARM/Objects/Binary/HomeGuard_F429_Binary.hex` |

[串口协议](Comm/PROTOCOL.md) · [上位机后端接入](../../../desktop/backend/README.md) · [板载 LVGL 按键反馈与性能监测](../../../docs/LVGL_BUTTON_FEEDBACK_HANDOFF.md) · [Windows SDL2 模拟器](PcSimulator/README.md)

STM32 无线升级实验已归档，当前演示使用 ST‑LINK 烧录常规固件。 [OTA 实验归档](../../../experiments/ota/README.md)

| 目录 | 职责 |
| --- | --- |
| `App/` | `main.c` 初始化板卡并调度主循环，`app_sensors.c` 调度测距、IMU 采样和上报，`imu_motion.c` 处理姿态与零偏，`security.c` 管理安防状态和声光输出 |
| `UI/` | LCD 界面、触摸坐标校准和点击处理 |
| `BSP/` | 项目外设驱动及调试串口 |
| `Core/` | 系统时钟、1 ms 节拍、异常入口和标准外设库配置 |
| `Comm/` | 面向串口助手或上位机的统一遥测编码 |
| `MDK-ARM/` | Keil 工程、调试设置和编译输出 |

## LVGL 固件

在 Keil 打开 [HomeGuard_LVGL.uvprojx](MDK-ARM/HomeGuard_LVGL.uvprojx)。这个工程使用 ARM Compiler 5 和 C99，复用 Windows 模拟器中的 `homeguard_ui.c`、`homeguard_assets.c` 和同一版 LVGL。UI 页和图片后续可在这套共享源码中修改，两边重新编译即可。

| 构建目标 | PA9 / USART1 | PC12 / UART5 | 固件输出 |
| --- | --- | --- | --- |
| `HomeGuard_LVGL` | 115200 8N1 文本，含每秒的 `PERF` | v1 二进制 | `MDK-ARM/Objects/LVGL/HomeGuard_LVGL.hex` |
| `HomeGuard_LVGL_Binary` | 115200 8N1 v1 二进制 | v1 二进制 | `MDK-ARM/Objects/LVGL/Binary/HomeGuard_LVGL_Binary.hex` |

Keil 的二进制目标通过 `HOMEGUARD_BINARY_TELEMETRY` 选择 PA9 输出格式。两个裸机 LVGL 目标均定义 `HOMEGUARD_ESP32_GATEWAY`。 [ESP32 串口接线](../../../esp32/README.md#接线)

- 屏幕为 240×320 RGB565。LTDC 从 `0xD0000000` 扫描显示。LVGL 用 32 行片上绘制缓冲，每次更新逐行复制到 SDRAM。192 KiB LVGL 堆位于 `0xD0100000`，在 LCD BSP 初始化 SDRAM 后启用。两个 LVGL 目标的 4 KiB 主栈由 `MDK-ARM/startup_homeguard_lvgl.s` 分配。
- STMPE811 沿用原有触摸横坐标修正，默认参考读数为 79、160。按 **B1** 后依次点左右十字并抬起。两点实际读数用于计算修正，距离过近时要求重新采样。
- 界面接收真实测距、MPU6050 和安防状态。触摸 I²C 超时会取消当前手势，检测到有效松手后恢复点击。
- 上板先观察启动页与安防首页，再测试导航、九宫格和 B1 校准。最后用 30 cm 前后的物体及一次授权、一次未授权开门验证显示和声光。出现显示或触摸问题时，可重新烧录原工程的文本目标对照。

## 外设单测与蜂鸣器

PIR 和 RFID 的单测代码位于 `ModuleTests/`。使用独立的 [Keil 模块测试工程](MDK-ARM/HomeGuard_ModuleTests.uvprojx)，接线和预期输出见 [PIR 与 RFID 单测说明](ModuleTests/README.md)。

`Buzzer_PlayFor(1000U)` 播放一次 1 秒提示音。`Buzzer_StartRepeating(120U, 1000U)` 是破门告警的响停节奏，响 120 ms、停 1 秒，重复到消警。主循环通过 `Buzzer_Update(now)` 推进响停，调用 `Buzzer_SetEnabled(false)` 会立即停止。

## 基础功能验收

烧录文本构建目标后，用串口助手以 115200 8N1 查看距离。移动平面目标，确认有效距离 ≤30 cm 时板载红灯 LD4 点亮，距离 >30 cm 时熄灭。无回波和超量程时也熄灭。

## IMU 开门与 LCD 验收

- 上电时保持门模型关闭且静止，等待 MPU6050 校准。LCD 安防页显示 `Door: Closed` 后开始测试。
- 让测距读数保持在 30 cm 以外，再转动门模型。相对开门角绝对值达到 15° 会判定开门，回到 8° 以内判定关门。两阈值之间保持当前状态。
- 直接开门时，LCD 显示 `Forced open`，红灯常亮，蜂鸣器循环短响。关门后点 **Clear** 解除破门告警。
- 测试合法开门时，在门关闭且无破门告警时点 **Test Auth**，在 4 秒内开门一次。LCD 显示 `Authorized open`，本次开门不触发破门告警。这个触屏入口只用于课程演示，可将 `HOMEGUARD_ENABLE_TEST_AUTH` 设为 0 关闭。
- 近距离告警单独按任务一判定。测距 ≤30 cm 时红灯仍会亮，蜂鸣器由破门告警控制。
- LCD 上电默认为安防页。右上角依次切换 **Sensors**、**Touch**、**Security**。B1 仍可校准触摸横坐标。
- MPU6050 掉线或两次采样间隔超过 100 ms 时，门状态进入 **Unknown**，待使用的授权失效，已经触发的告警继续保持。传感器恢复后，先实际关门并保持静止，再进 **Sensors** 点 **Confirm Closed & Zero**（普通 LCD 版为 **Closed? Zero**）。校准完成显示 **Closed** 后，回安防页点 **Clear**。
- 陀螺仪使用关门归零时测得的零偏。低速转动也计入门角，静止标志用于显示。演示前保持门关闭并归零，长时间静置后核对门角漂移。

## IO 分配

| 模块 | STM32 引脚 | 说明 |
| --- | --- | --- |
| HC-SR04 | PC8 TRIG、PA5 ECHO | PA5 使用 TIM2_CH1，ECHO 经分压接入 |
| MPU6050 | PA8 SCL、PC9 SDA | 与板载触摸共用 I²C3，器件地址为 `0x68` |
| 调试串口 | PA9 TX、PA10 预留 | USART1 以 115200 8N1 输出日志 |
| 指示灯和按键 | PG14 红灯、PG13 绿灯、PA0 B1 | 使用板载资源 |
| HC-SR501 | PD7 OUT（P1-35） | 历史独立单测。输入高电平表示检测到运动 |
| 蜂鸣器 | PB7（P1-24） | 破门告警驱动 PB7。当前按高电平有效的有源蜂鸣器模块配置，可在 `App/security.c` 调整有效电平 |
| RFID（RC522 SPI 模块） | PE2 SCK（P1-15）、PE5 MISO（P1-14）、PE6 MOSI（P1-11）、PE4 SDA/CS（P1-13）、PE3 RST（P1-16）、PF6 IRQ（P2-3，预留）、3 V（P2-1）、GND（P2-63） | SPI4 模式 0，片选和复位低有效。当前单测轮询版本寄存器，IRQ 可悬空 |
| ESP32-S3 网关 | PC12 TX（P1-43）、PD2 RX（P1-40，预留） | 两个裸机 LVGL 目标通过 UART5 上送 v1 二进制。接 ESP32 的 GPIO18 RX 并共地 |

LCD、SDRAM 和 SWD 使用板载引脚。蜂鸣器按模块标称供电，控制输入接 PB7 并与开发板共地。RFID 启用前需确认模块型号、供电和接口。
