# 先跑起来，再拆开看

> **版本提示**　[三款上位机及 Node 后端源码](https://github.com/MinMie998/HomeGuard/tree/main/desktop) 已统一放在 main。最新裸机固件未随电脑端发布。接实机前先确认 HG1 或 v1 帧，只有普通日志时可先用 [C# 样例](./monitor.md) 或 [跨端自测](./desktop.md)。

HomeGuard 从一份 STM32 课程任务书开始。先让超声波在 30 cm 处点亮一盏灯，再把一扇模型门的转角送到 LCD、电脑和手机。这里以 **HomeGuard_LVGL 裸机演示** 为主线。当前实现适合教学桌面模型，触屏授权不提供身份验证。

![各端数据流与串口目标](./images/flow.svg)

## 没有开发板

1. 在文档站中打开 <a href="./demo/index.html" target="_blank" rel="noopener">Web 上位机沙盒 ↗</a>。直接阅读 Markdown 时可按 [Web 本地运行](./web.md) 启动。
2. 点「自动演示」，观察雷达、波形和事件时间。沙盒中的 PIR、读卡等场景是模拟数据。
3. 到 [串口协议实验室](./protocol.md) 比较 300 mm 和 301 mm。想点板载界面就使用 [Windows 模拟器](./display.md)。

## 有 STM32F429I-Discovery

从 [工程和接线](./hardware.md) 开始。先接 ST-LINK 和串口，验证屏幕能切页，再逐个加传感器。读到距离后才接网关，网络问题就不会和采样问题混在一起。

| 想做什么 | Keil 目标 | 接收端 |
|---|---|---|
| 读文本和门角 | `HomeGuard_LVGL` | [简易监视器](./monitor.md) |
| 画波形或录制 | `HomeGuard_LVGL_Binary` | [Web](./web.md)、[终端](./terminal.md) 或 [后端](./backend.md)，选一个占用 PA9 对应串口 |
| 手机看状态 | 上面任一目标 | PC12 → [ESP32](./wireless.md) → [Android](./android.md) |

![实机开机后，距离为 13.9 cm，门已关闭](./images/LCD-after-boot.png)

**读图练习**　实机上显示 NEAR，同时门为 Closed、蜂鸣器 OFF。距离告警和门告警是两个独立条件。前者单独点亮红灯。

## 验证边界

裸机文本版有烧录与启动记录。一次观察约 41 秒后出现 IMU 连续读取失败，随后 ST-LINK 失联，原因未确认。板端长期稳定性、当前手机全链路和 RTOS 实板表现仍需验证。页面配图分别注明原型、模拟及实机来源。
