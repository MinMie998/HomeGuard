# HomeGuard 项目开发过程

这份记录把项目对话整理成一条可以跟着复查的开发过程。每个阶段都说明当时提出的问题、讨论后采用的方案、留下的代码或资料，以及验证到了哪一步。原始消息的完整措辞和时间顺序仍保留在[对话档案](https://minmie998.github.io/HomeGuard/history.html)中，适合查找某次具体问答。

项目从课程任务书和 STM32F429I-Discovery 起步，逐步加入板载触摸、HC-SR04、MPU6050、LVGL、ESP32-S3 网关、Android App 和电脑端工具。开发过程包含多次方案讨论和返工，因此下文把“已经生成”“已编译”“模拟器验证”和“实板验证”分开写。

## 01　从任务书到能点准屏幕

**时间**　12 月 2 日上午

**当时要解决的问题**　先弄清课程任务、开发板自带什么，再创建独立工程。你选择先验证 LCD 和触摸，因为屏幕是后续传感器状态与告警反馈的主要入口。

**讨论与实现**　先对照任务书和 ST 固件包，区分板载 LCD、SDRAM、STMPE811 触摸、LED、按键与外接传感器。新工程定名为 `HomeGuard_F429`。第一版显示坐标，随后改成 3×3 方块，让点击位置、误触和漏触可以直接观察。你反馈触摸偏左后，流程进一步改为左右两点校准，并把校准读数通过串口打印。

**留下的产物**

- 独立 Keil 工程和板载 LCD、触摸驱动封装。
- 九宫格触摸测试界面与按压命中计数。
- 两点横向校准、固定默认参数和串口校准日志。
- [建工程与触摸校准手记](./journal.md)记录了具体坐标、换算方式和能复查的代码位置。

**验证到了哪一步**　你实际按屏测试过方块和校准，确认定位改善。Keil 构建与触摸逻辑模拟测试通过。触摸延迟没有采集到毫秒级测量值，因此记录为主观手感反馈，不当作性能基准。

## 02　接入超声波与 MPU6050，划清固件和上位机的接口

**时间**　12 月 2 日上午至晚上

**当时要解决的问题**　在屏幕显示之外，开始接 HC-SR04 和 IMU。你确认模块是 MPU6050，要求把读数显示在屏幕上，并逐步提出 IMU 零偏、滤波、模块职责和代码结构需要更完整。

**讨论与实现**　HC-SR04 和 MPU6050 分别加入 BSP 驱动。IMU 读数与门的相对角度分开处理，增加关门静置归零、陀螺仪零偏估计和按采样时间积分。固件整理为 App、BSP、UI、Comm 等模块，并预留后续模块入口。蜂鸣器接口也按短鸣、间隔和静音控制的需求整理。

你希望串口助手能读文本，同时图形化上位机能稳定解析数据。讨论后保留两个 Keil 编译目标，共用传感器和业务逻辑，通过条件编译选择文本 `HG1` 或二进制 v1 遥测。随后补齐后端交接格式，明确字段、单位、枚举和异常状态。前端由 Gemini 参与实现，Codex 负责 MCU 与后端对接部分。

**留下的产物**

- HC-SR04、MPU6050、蜂鸣器和串口模块，以及安防状态处理代码。
- `HomeGuard_LVGL` 文本目标和 `HomeGuard_LVGL_Binary` 二进制目标。
- [MCU 帧协议](https://github.com/MinMie998/HomeGuard/blob/main/stm32/Projects/HomeGuard_F429/Comm/PROTOCOL.md)与[上位机后端交接](https://github.com/MinMie998/HomeGuard/blob/main/docs/BACKEND_HANDOFF.md)。
- 可从 [HC-SR04 驱动](https://github.com/MinMie998/HomeGuard/blob/main/stm32/Projects/HomeGuard_F429/BSP/hc_sr04.c)、[MPU6050 驱动](https://github.com/MinMie998/HomeGuard/blob/main/stm32/Projects/HomeGuard_F429/BSP/mpu6050.c)、[门角处理](https://github.com/MinMie998/HomeGuard/blob/main/stm32/Projects/HomeGuard_F429/App/imu_motion.c)和[状态机](https://github.com/MinMie998/HomeGuard/blob/main/stm32/Projects/HomeGuard_F429/App/security.c)跟进传感器数据如何进入安防逻辑。
- [采样和告警说明](./firmware.md)、[串口协议实验室](./protocol.md)和[后端说明](./backend.md)。

**验证到了哪一步**　当时完成了屏幕显示传感器数据、串口输出、协议解析与模拟数据联调。具体每个外接模块在什么接线和固件版本下完成实板验收，应以[当前项目审查记录](https://github.com/MinMie998/HomeGuard/blob/main/docs/review.md)和对应模块说明为准。

## 03　先在电脑上试界面，再决定板端怎么呈现

**时间**　12 月 2 日晚、12 月 7 日至 8 日

**当时要解决的问题**　板载屏只有 240×320 像素，电阻触摸也不适合频繁做复杂交互。你先让 Gemini 用 HTML 探索界面，又要求用 Windows SDL2 模拟器按实际像素尺寸检查，避免放大后文字发糊。之后你要求先看效果稿、参考社区设计，并明确主界面与测试校准页面要分开考虑。

**讨论与实现**　先做门、距离雷达、RFID、Wi-Fi、蜂鸣器的视觉概念和动效，再把主界面、测试页、校准页和设置页拆开。板端 LVGL 界面用 Windows 模拟器复用代码验证；暖色玄关动画则保留为独立视觉原型。性能占用、局部刷新、动画流畅度和顶部性能监控入口也纳入了设计讨论。

同一阶段还梳理了 STM32、ESP32、电脑端和手机端的职责。FreeRTOS、Zephyr、LVGL 动效以及 OTA 都先经过讨论。OTA 后来按你的决定归档，RTOS 则保留为独立实验入口，实机验收优先使用裸机工程。

**留下的产物**

- [板端 LVGL 页面和 Windows 模拟器](./display.md)。
- 板端页面入口在 [screen_lvgl.c](https://github.com/MinMie998/HomeGuard/blob/main/stm32/Projects/HomeGuard_F429/UI/Lvgl/screen_lvgl.c)，模拟器使用同一套 UI 代码。
- [暖色门动画与独立 SDL2 原型](./prototype.md)。
- [ESP32 网关与配网页](./wireless.md)。
- Android App 由 Antigravity 参与完成，Codex 随后协助设备发现和接口联调。Kotlin 页面入口、NFC HCE、设备发现和版本更新说明见 [Android 页面](./android.md)及[App 源码目录](https://github.com/MinMie998/HomeGuard/tree/main/app/mobile/src/main)。
- ESP32 侧 UART 遥测接收入口见 [main.c](https://github.com/MinMie998/HomeGuard/blob/main/esp32/main/main.c)，配网页和状态 JSON 见 [ESP32 页面](./wireless.md)。
- OTA 原型保留在仓库归档目录，当前主线不依赖 OTA。

**验证到了哪一步**　界面通过 Windows 模拟器和网页沙盒进行过交互验证。视觉原型中的模拟数据和动效不代表传感器或手机链路已通过实板验证。App、ESP32 与 STM32 的端到端状态以对应交接文档中的实测记录为准。

## 04　把项目变成可交接、可诊断、可复现的工程

**时间**　12 月 11 日至 13 日

**当时要解决的问题**　你希望新接手的人能照文档构建和验证，也提出需要采集卡顿、总线等待和采样延迟。随后重点审查 STM32 与 ESP32，讨论 I²C、FreeRTOS 的必要性，以及哪些功能应该精简。

**讨论与实现**　交接文档开始区分编译、自动测试、模拟器和真机结果。诊断方案使用 ST-LINK 的 RTT 输出日志并保存为本地记录，配套终端提供实时查看、标记、录制和回放。终端的界面按你的反馈经过多次收敛，最终保留彩色主题和常用诊断入口，移除你认为用途不大的附加功能，并生成单文件 Windows EXE。

**留下的产物**

- [项目构建与接手入口](./start.md)及各模块 README。
- [RTT 诊断工具说明](https://github.com/MinMie998/HomeGuard/blob/main/tools/rtt/README.md)。
- [彩色终端 TUI 的源码、快捷键和构建步骤](./terminal.md)。
- 终端入口和页面绘制代码分别见 [main.ts](https://github.com/MinMie998/HomeGuard/blob/main/desktop/backend/src/cli/main.ts)与[view.ts](https://github.com/MinMie998/HomeGuard/blob/main/desktop/backend/src/cli/view.ts)。
- [STM32 与 ESP32 的审查和待验收项](./debug.md)。

**验证到了哪一步**　终端支持模拟数据、录制与回放，能够在无板环境检查界面和分析流程。RTT 实机采集、FreeRTOS 长时间稳定性与 I²C 总线表现必须由对应调试固件和硬件条件验证，模拟结果不能代替这些验收。

## 05　回到裸机逐项上板，把操作和现象对起来

**时间**　12 月 15 日

**当时要解决的问题**　你准备烧录测试，并明确先不启用 RTOS。触屏无反应时，先关闭其他模块做隔离测试，待触控恢复后再逐项接回。后续又检查 LVGL 上电首页、蜂鸣器触发条件、门角 `Unknown` 和上位机数据。

**讨论与实现**　实机流程回到裸机目标。蜂鸣器按低电平有效配置，非法转门角超过阈值时短响并间隔停顿，屏幕提供静音操作。RC522 从当前版本移除，合法开门改为屏幕按钮触发。对首页角度偶发 `Unknown`，修复方向是保留短时读错前的角度、重试 I²C，并在连续失败达到条件后才进入离线和要求重新归零。

你报告测试通过后，增加了简易 C# 串口监视器，并补充 ESP32 接收的 STM32 数据说明。最后整理了 HEX、上位机、调试文件、回退固件、截图和校验清单，形成便于检查的本地产物包。

**留下的产物**

- 裸机 LVGL 工程、当前 Keil 工程配置和遥测实现见 [STM32 工程说明](https://github.com/MinMie998/HomeGuard/blob/main/stm32/Projects/HomeGuard_F429/README.md)。
- [传感器调度](https://github.com/MinMie998/HomeGuard/blob/main/stm32/Projects/HomeGuard_F429/App/app_sensors.c)和[文本遥测发送](https://github.com/MinMie998/HomeGuard/blob/main/stm32/Projects/HomeGuard_F429/Comm/telemetry.c)可直接从源码核对。
- [C# 串口监视器源码与构建方法](./monitor.md)。
- [电脑端上位机总索引](./desktop.md)和[ESP32 网关接口](./wireless.md)。
- 本地验收包包含当前 HEX、调试文件、回退版本、截图和 SHA256 清单。固件与本地包不属于公开网站源码。

**验证到了哪一步**　对话记录了触屏恢复、蜂鸣器和合法开门测试通过，以及门角异常重试修复后的编译、烧录和短时实板观察。长时间稳定性和 ESP32 到 Android App 的完整联动仍标记为需要继续验收，当前可复现步骤见[构建与下载说明](./downloads.md)和[性能诊断记录](./debug.md)。

## 讨论过但没有作为当前演示功能启用

- HC-SR501 PIR 因调试成本较高，后续决定不接入当前演示。
- RC522 从当前固件版本移除，合法开门用屏幕按钮触发，便于验证门状态逻辑。
- ESP32-S3 采用 UART 连接 STM32。蓝牙作为备选讨论过，没有替代 Wi-Fi 网关方案。
- STM32 OTA 做过可行性讨论和原型安排，后来按你的决定归档。
- FreeRTOS 保留独立实验工程。12 月 15 日实板验证明确先用裸机目标。

这些取舍帮助读者区分“聊过的方案”和“当前工程确实启用的功能”。

## 怎样阅读这份记录

- 想看每阶段为何这样设计，读本页的时间线。
- 想按具体操作复现，打开各阶段链接的组件说明和 README。
- 想核对原始提问、回复时间或截图，查看[原始对话档案](https://minmie998.github.io/HomeGuard/history.html)。
- 想确认当前构建方式和验收边界，先看[项目总览](./start.md)、[构建与下载](./downloads.md)和[性能诊断](./debug.md)。

这份手记会按“讨论结论、代码产物、验证证据、未完成事项”更新。只有在对话或仓库中能找到依据的内容才标记为完成。对话里讨论过但没有实际落到代码或测试的方案，会保留为讨论，不写成已实现功能。
