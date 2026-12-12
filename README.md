# HomeGuard

本分支用于 [FreeRTOS 双板联调](stm32/Projects/HomeGuard_F429/Experimental/FreeRTOS/README.md)。先用 Debug 观察 [RTT 诊断](tools/rtt/README.md)，再用 Release 接电脑上位机。裸机工程保留作对照。实板验收进度见 [交接记录](docs/HANDOFF.md)。

基于 STM32F429I-Discovery 的课程安防项目。STM32 负责超声波测距、IMU 门状态、声光告警和板载 LVGL 界面。电脑通过串口接收遥测。ESP32-S3 网关可通过 Wi-Fi 向手机提供实时读数。

首次接手先看 [项目交接](docs/HANDOFF.md)，里面有各组件的构建命令、验证记录和实机验收顺序。AI 协作入口见 [AGENTS.md](AGENTS.md)。

| 目录 | 当前内容 |
| --- | --- |
| [stm32/](stm32/Projects/HomeGuard_F429/README.md) | 可构建的 Keil 工程、文本／二进制遥测、模块单测及 FreeRTOS 实验目标 |
| [esp32/](esp32/README.md) | ESP32-S3 网关，支持手机网页配网和 STM32 状态 API |
| [desktop/frontend/](desktop/frontend/) | 上位机页面，Windows 运行 `start_ui.bat` |
| [desktop/backend/](desktop/backend/README.md) | TypeScript 二进制解码、串口管理、HTTP 快照和 SSE 推送 |
| [app/](app/README.md) | Android 原生 App，支持网关发现与监控、HCE 虚拟门禁卡和 APK 更新 |
| [simulator/](simulator/Simulator/README.md) | 暖色 UI 的 Windows SDL2 模拟器、门动画和素材 |
| [experiments/ota/](experiments/ota/README.md) | 已归档的 ESP32-S3 转发 STM32 OTA 原型 |

## 从新检出开始

- **STM32**　用 [依赖说明](docs/dependencies.md#stm32-固件) 导入 ST 固件包。在 Keil µVision 打开 [HomeGuard_LVGL.uvprojx](stm32/Projects/HomeGuard_F429/MDK-ARM/HomeGuard_LVGL.uvprojx)。串口助手选 `HomeGuard_LVGL`，上位机对接选 `HomeGuard_LVGL_Binary`。FreeRTOS 的独立入口见 [实验说明](stm32/Projects/HomeGuard_F429/Experimental/FreeRTOS/README.md)。
- **[开发终端](desktop/backend/TUI.md)**　双击 [HomeGuard.cmd](desktop/HomeGuard.cmd)，选 1 或 2 模拟，3 录制 Debug RTT，4 录制 Release 二进制串口，5 查看 HTTP。
- **上位机**　运行 `desktop/frontend/start_ui.bat`，默认可用本地沙盒。体验 SSE 时在 `desktop/backend` 执行 `npm.cmd ci`、`npm.cmd run build` 和 `npm.cmd start -- --demo --origin http://localhost:5173`，界面选 **后端 SSE**，地址为 `http://127.0.0.1:8787`。 [后端交接](docs/BACKEND_HANDOFF.md) · [串口协议](stm32/Projects/HomeGuard_F429/Comm/PROTOCOL.md)
- **ESP32 和 Android**　在已加载 ESP-IDF 6.1 的终端，从 `esp32/` 执行 `idf.py build`。在 `app/` 用 JDK 21 和 Android SDK 36 执行 `.\gradlew.bat :mobile:testDebugUnitTest :mobile:assembleDebug`。 [ESP32 烧录和配网](esp32/README.md) · [Android 构建和接入](app/README.md)
- **模拟器**　安装 [SDL2 开发包](docs/dependencies.md#sdl2-模拟器) 后可分别构建 [板载 UI 模拟器](stm32/Projects/HomeGuard_F429/PcSimulator/README.md) 和 [暖色 UI 原型](simulator/Simulator/README.md)。暖色原型使用 240 × 320 原始画布。

[板载 IO 和验收步骤](stm32/Projects/HomeGuard_F429/README.md) · [RFID / HCE 对接](docs/RFID_HCE_HANDOFF.md) · [按键反馈和性能监测](docs/LVGL_BUTTON_FEEDBACK_HANDOFF.md) · [历史 UI 设计稿](docs/LVGL_UI_HANDOFF.md) · [历史审查记录](docs/review.md) · [发布说明](docs/releases.md)
