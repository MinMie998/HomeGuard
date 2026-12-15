# 项目总览与系统架构

**HomeGuard** 是一套基于 **STM32F429I-Discovery** 的多端智能门禁与桌面安防系统。系统在板端完成超声波测距、MPU6050 门角解算、安防告警与 LVGL 触控显示，并通过串口和无线网关将数据同步到 **3 款电脑端上位机** 与 **Android NFC 手机端**。

<a href="./demo/index.html" target="_blank" rel="noopener">在线体验 Web 上位机沙盒 ↗</a> · [电脑端上位机架构](./desktop.md) · [GitHub 仓库](https://github.com/MinMie998/HomeGuard)

## 一、系统整体架构

```text
                        ┌─────────────────────────────────────────┐
                        │        STM32F429I-Discovery 主控         │
                        │  HC-SR04 测距 · MPU6050 门角 · 蜂鸣器/LED │
                        │  板载 240×320 LVGL 触控屏 · 安防状态机    │
                        └───────────┬──────────────────┬──────────┘
                                    │ PA9 (UART)       │ PC12 (UART5 v1)
                  ┌─────────────────┴─────────┐        ▼
                  │ 文本 HG1           二进制 v1│  ┌─────────────────────┐
                  ▼                           ▼  │  ESP32-S3 Wi-Fi 网关 │
        ┌───────────────────┐     ┌──────────────────┐  HTTP /api/state
        │  C# 串口监视器     │     │   Node 共用后端   │        │
        │  (独立 WinForms)   │     │ (HTTP/SSE 分发)  │        ▼
        └───────────────────┘     └────┬────────┬────┘  ┌─────────────────────┐
                                       │ SSE    │ HTTP  │  Android 手机 App   │
                                       ▼        ▼       │ 监控 · 门卡 HCE NFC │
                                ┌──────────┐ ┌────────┐ └─────────────────────┘
                                │ Web 图形端│ │彩色终端 │
                                │(亦支持直连)│ │(亦直连/│
                                └──────────┘ │  RTT)  │
                                             └────────┘
```

![各端数据流与串口目标](./images/flow.svg)

## 二、仓库顶层目录结构

```text
HomeGuard/
├── stm32/          STM32F429 固件工程（Keil 裸机/FreeRTOS 目标 + LVGL PC 模拟器）
├── esp32/          ESP32-S3 Wi-Fi 网关固件（接收 UART5 遥测，提供配网页与 /api/state）
├── app/            Android 手机端（Jetpack Compose + NFC HCE 模拟门卡 + 局域网自动寻网关）
├── desktop/        电脑端上位机合集（C# 监视器 + Web 图形端 + Node 共用后端 + 彩色终端 TUI）
├── simulator/      独立 UI 动效原型（暖色玄关动画与 SDL2 交互原型，不直接烧录板端）
├── docs/           跨端交接文档、协议说明与依赖安装清单
├── tools/          RTT 诊断启动脚本与开发辅助工具
├── tests/          主机侧回归测试（C 逻辑测试与 Web 前端逻辑测试）
└── website/        本项目 VitePress 文档站源码
```

## 三、各子系统分工与入口

| 子系统 | 目录 | 核心职责 | 通信接口 | 详细文档 |
|---|---|---|---|---|
| **STM32 主控固件** | [stm32/](https://github.com/MinMie998/HomeGuard/tree/main/stm32) | 采集测距与门角、执行安防告警、驱动板载 LVGL 屏幕 | PA9 串口（文本 `HG1` / 二进制 `v1`）、PC12 串口（二进制 `v1`） | [Keil 工程与接线](./hardware.md) · [测距与告警](./firmware.md) |
| **LVGL PC 模拟器** | [stm32/.../PcSimulator](https://github.com/MinMie998/HomeGuard/tree/main/stm32/Projects/HomeGuard_F429/PcSimulator) | 复用板端 LVGL 界面源码，在 Windows 上直接调试 240×320 UI | 键盘情景热键模拟（非串口上位机） | [LVGL 与模拟器](./display.md) |
| **电脑端上位机** | [desktop/](https://github.com/MinMie998/HomeGuard/tree/main/desktop) | 3 款上位机（C# 监视器、Web 图形端、彩色终端）+ Node 共用后端 | 串口（`HG1` / `v1`）、HTTP/SSE、RTT、JSONL 回放 | [上位机架构与编译清单](./desktop.md) |
| **ESP32-S3 网关** | [esp32/](https://github.com/MinMie998/HomeGuard/tree/main/esp32) | 转发 STM32 状态到局域网，提供热点配网页 | UART5 接收 `v1` → HTTP `GET /api/state` | [ESP32 网关](./wireless.md) |
| **Android 手机端** | [app/](https://github.com/MinMie998/HomeGuard/tree/main/app) | 局域网实时看门与测距、NFC HCE 虚拟门卡、应用内多线路更新 | HTTP 轮询网关 + ISO 14443-4 APDU | [Android App](./android.md) |
| **暖色玄关原型** | [simulator/](https://github.com/MinMie998/HomeGuard/tree/main/simulator) | 早期 UI 视觉与交互实验原型 | 本地模拟 | [暖色玄关原型](./prototype.md) |

## 四、快速体验

### 没有开发板
1. 直接打开 <a href="./demo/index.html" target="_blank" rel="noopener">Web 上位机在线沙盒 ↗</a>，点击「自动演示」查看雷达、3D 姿态与波形。
2. 到 [串口协议实验室](./protocol.md) 直观对比文本 `HG1` 与二进制 `v1` 帧格式。
3. 需要体验板载触控界面或电脑端全套工具，按 [LVGL 与模拟器](./display.md) 或 [上位机架构](./desktop.md) 本地构建即可。

### 有 STM32F429I-Discovery 开发板
1. 按 [Keil 工程与接线](./hardware.md) 准备 ST 固件包与传感器连线。
2. 按需选择 Keil 编译目标：
   - `HomeGuard_LVGL`（PA9 输出文本 `HG1`）→ 配 [C# 串口监视器](./monitor.md) 或普通串口助手。
   - `HomeGuard_LVGL_Binary`（PA9 输出二进制 `v1`）→ 配 [Web 图形端](./web.md)、[彩色终端](./terminal.md) 或 [Node 后端](./backend.md)。
   - 两个目标的 PC12 均输出二进制 `v1` → 接 [ESP32 网关](./wireless.md) 与 [Android App](./android.md)。

![实机开机后，距离为 13.9 cm，门已关闭](./images/LCD-after-boot.png)

## 五、现状与已知边界

- **分支同步说明**：`desktop/` 下的三款上位机与 Node 后端已同步至 `main`；最新 RTOS 固件及部分板端改动仍在开发分支演进，接实机前请先用串口助手确认板端实际输出的是 `HG1` 还是 `A5 5A` 二进制帧。
- **定位说明**：本项目面向教学与桌面原型演示，板端触屏「授权」用于演示状态机流程，不包含生产级密码鉴权；网页沙盒中的部分事件按钮用于界面演示，不代表固件已开放串口下行控制。
- **待持续验证项**：裸机与 RTOS 长时间稳定性、无线全链路长时压测仍在持续完善中，性能排查工具见 [性能诊断与拓展](./debug.md)。
