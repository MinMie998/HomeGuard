# HomeGuard 项目开发过程

这一页按时间顺序串起 HomeGuard 从一份课程任务书、一块 STM32F429 开发板，一步步演进成“板端 + 无线网关 + 手机 App + 多端电脑上位机”的全过程。每个阶段只讲三件事：**当时卡在什么问题、最后选了什么方案、留下了哪些代码和验证结果**。

如果想翻看逐字逐句的原始聊天和截图，可以直接打开 [完整对话档案](https://minmie998.github.io/HomeGuard/history.html)。

> **协作耗时总览**：横跨 `12-02` 至 `12-15`（5 个主要开发日），共记录 **548 条原始问答**、**19 段连续协作会话**，有效协作时长约 **18.0 小时**（按相邻消息间隔 ≤ 25 分钟自动分段统计，排除隔夜与空闲时段）。

---

## 阶段 01 · 从任务书到能点准屏幕
> **12 月 2 日 08:48 – 09:22** · 有效协作约 **51 分钟**

刚拿到课程任务书和 STM32F429I-Discovery 开发板时，先把板子自带的资源（LCD、SDRAM、STMPE811 触摸、LED、按键）和需要外接的传感器分开，搭出了独立 Keil 工程 `HomeGuard_F429`。

最先攻克的是屏幕和触摸：第一版只打印坐标数字，测起来不直观，于是很快改成 **3×3 九宫格点击方块**，点偏、漏触一眼就能看出来。实测发现触点整体偏左后，把校准流程改成左右两点横向校准，并把默认读数和校准结果直接打到串口里留档。

- **阶段产物**：独立 Keil 工程、板载 LCD/触摸驱动封装、九宫格测试页、两点横向校准与串口日志（详见 [手记 01 · 建工程与触摸校准](./journal.md)）。
- **验证状态**：实板反复点按确认定位正常，Keil 编译与主机触摸逻辑测试通过。

---

## 阶段 02 · 接入传感器，划清板端与上位机协议
> **12 月 2 日 09:25 – 21:20** · 有效协作约 **4 小时 54 分钟**

屏幕点准后，陆续接上超声波模块（HC-SR04）和六轴传感器（MPU6050），并把板端代码拆分成 `App / BSP / UI / Comm` 四个清晰模块。针对门角漂移问题，加入了关门静置归零、陀螺仪零偏估计和按采样间隔积分的算法；蜂鸣器也补齐了短鸣、间隔和静音控制。

在讨论“上位机怎么收数据”时出现了一个很实际的分歧：串口助手看纯文本方便，但图形化上位机需要稳定高效的二进制帧。最后拍板**保留两个 Keil 编译目标**，共用一套传感器和业务逻辑，通过宏 `HOMEGUARD_BINARY_TELEMETRY` 切换 `HG1` 文本输出和 `v1` 二进制帧，并写清了跨端接口交接文档。

- **阶段产物**：
  - [HC-SR04 驱动](https://github.com/MinMie998/HomeGuard/blob/main/stm32/Projects/HomeGuard_F429/BSP/hc_sr04.c)、[MPU6050 驱动](https://github.com/MinMie998/HomeGuard/blob/main/stm32/Projects/HomeGuard_F429/BSP/mpu6050.c)、[门角解算](https://github.com/MinMie998/HomeGuard/blob/main/stm32/Projects/HomeGuard_F429/App/imu_motion.c) 与 [安防状态机](https://github.com/MinMie998/HomeGuard/blob/main/stm32/Projects/HomeGuard_F429/App/security.c)
  - 双 Keil 编译目标（`HomeGuard_LVGL` 文本版 / `HomeGuard_LVGL_Binary` 二进制版）
  - [MCU 串口协议](https://github.com/MinMie998/HomeGuard/blob/main/stm32/Projects/HomeGuard_F429/Comm/PROTOCOL.md) 与 [后端接口交接](https://github.com/MinMie998/HomeGuard/blob/main/docs/BACKEND_HANDOFF.md)
  - 延伸阅读：[测距、门角与告警](./firmware.md) · [串口协议实验室](./protocol.md) · [Node 后端说明](./backend.md)
- **验证状态**：双目标编译与主机逻辑测试通过，协议字段与上位机解码对齐。

---

## 阶段 03 · LVGL 界面重构、ESP32 网关与 Android 客户端
> **12 月 8 日 10:48 – 22:07** · 有效协作约 **6 小时 58 分钟**

板载屏幕只有 240×320，电阻触摸也不适合复杂操作。为了避免盲目在板子上反复烧录调 UI，这一阶段先用 Windows SDL2 模拟器按真实像素比例预览和打磨界面，把主守卫页、传感器页、触摸校准页和性能监控页拆开，板端和 PC 模拟器直接复用同一份 LVGL UI 代码；早期的暖色玄关动效则单独保留为视觉原型。

与此同时，系统向外扩展到了无线端和手机端：ESP32-S3 通过板间串口接收 STM32 数据，提供配网页和 HTTP 状态接口；Android App 实现了实景玄关监控、NFC HCE 虚拟门卡册、局域网自动搜索网关和多镜像线路应用内更新。期间也讨论了 OTA 和 RTOS——OTA 最终归档不纳入主线，FreeRTOS 保留为独立实验分支，实机演示以稳定可控的裸机工程为准。

- **阶段产物**：
  - [板载 LVGL 界面与 Windows 模拟器](./display.md)（源码：[screen_lvgl.c](https://github.com/MinMie998/HomeGuard/blob/main/stm32/Projects/HomeGuard_F429/UI/Lvgl/screen_lvgl.c)）
  - [暖色玄关动画原型](./prototype.md)
  - [ESP32-S3 网关与配网](./wireless.md)（源码：[main.c](https://github.com/MinMie998/HomeGuard/blob/main/esp32/main/main.c)）
  - [Android 客户端说明](./android.md)（源码：[app/mobile/src/main](https://github.com/MinMie998/HomeGuard/tree/main/app/mobile/src/main)）
- **验证状态**：Windows 模拟器、Web 沙盒与 Android 单元测试/真机安装验收通过；端到端长时间联调持续跟进。

---

## 阶段 04 · 工程可交接化、RTT 诊断与彩色终端 TUI
> **12 月 11 日 – 12 月 13 日** · 有效协作约 **3 小时 10 分钟**

随着模块增多，这一阶段的重点转向“好排查、好交接”。一方面建立起 ST-LINK RTT 诊断采集方案，用来抓总线等待、采样延迟和界面卡顿；另一方面围绕你的日常调试习惯，迭代出了一款支持多主题切换、F8 时间窗标记、本地录制与回放的彩色终端上位机（TUI），并去掉了花哨冗余的交互，支持直接打包成单文件 Windows EXE。

- **阶段产物**：
  - [项目总览与接手入口](./start.md) · [性能诊断与拓展](./debug.md)
  - [RTT 诊断工具](https://github.com/MinMie998/HomeGuard/blob/main/tools/rtt/README.md)
  - [彩色终端 TUI 说明](./terminal.md)（源码：[main.ts](https://github.com/MinMie998/HomeGuard/blob/main/desktop/backend/src/cli/main.ts) · [view.ts](https://github.com/MinMie998/HomeGuard/blob/main/desktop/backend/src/cli/view.ts)）
- **验证状态**：终端支持模拟数据源、录制与回放，可在无板环境下完整验证；RTT 实机抓包与总线压测需在硬件环境下运行。

---

## 阶段 05 · 回到裸机逐项上板，补齐 C# 监视器与文档站
> **12 月 15 日 08:09 – 16:53** · 有效协作约 **2 小时 5 分钟**

进入真机验收阶段，明确先用裸机目标逐项排查。遇到触屏失灵时先隔离其他外设定位恢复，随后按流程实测了蜂鸣器低电平触发与间歇短鸣、静音按钮、以及移除 RC522 后改由屏幕按钮触发合法开门的完整逻辑。

针对首页门角偶发显示 `Unknown` 的问题，优化了 I²C 容错策略：短时读错先保留上次角度并自动重试，只有连续失败达到阈值才判定离线。上板测试通过后，为了方便零依赖快速看串口数据，又补了一款单文件直编的 **C# 串口监视器**，并同步完善了在线文档站。

- **阶段产物**：
  - 裸机实板可用固件与容错改进：[app_sensors.c](https://github.com/MinMie998/HomeGuard/blob/main/stm32/Projects/HomeGuard_F429/App/app_sensors.c) · [telemetry.c](https://github.com/MinMie998/HomeGuard/blob/main/stm32/Projects/HomeGuard_F429/Comm/telemetry.c)
  - [C# 串口监视器](./monitor.md) · [电脑端上位机架构总览](./desktop.md)
- **验证状态**：实板完成了触屏恢复、蜂鸣器与合法开门测试、门角异常重试修复与短时实机观察；后续可按 [构建与下载](./downloads.md) 继续复现和长稳测试。

---

## 讨论过但未纳入主线的取舍

把这些“聊过但没上主线”的方案记下来，方便后续维护时不踩重复坑：

| 方案 | 最终决定 | 原因 |
|---|---|---|
| **HC-SR501 人体红外** | 不接入当前演示 | 现场误触发与调试成本较高 |
| **RC522 实体刷卡模块** | 当前版本移除 | 改由屏幕按钮触发合法开门，先跑通门状态闭环 |
| **STM32 无线 OTA** | 归档至 `experiments/` | 当前主线优先保证稳定可复现，不依赖 OTA |
| **FreeRTOS 多任务** | 保留独立实验工程 | 实机验收优先使用更易排查的裸机目标 |
| **ESP32 蓝牙通信** | 未替代 Wi-Fi | 统一采用 UART + Wi-Fi HTTP 网关，方便手机与电脑共用 |
