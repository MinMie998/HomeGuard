# HomeGuard

**[在线图文手册](https://minmie998.github.io/HomeGuard/)** · [在线上位机沙盒](https://minmie998.github.io/HomeGuard/demo/index.html) · [Markdown 目录](website/README.md) · [LVGL 模拟器](website/pages/display.md)

基于 STM32F429I-Discovery 的课程安防项目。STM32 负责超声波测距、IMU 门状态、声光告警和板载 LVGL 界面。电脑通过串口接收遥测。ESP32-S3 网关可通过 Wi-Fi 向手机提供实时读数。

## 上位机快速跳转

[GitHub 源码导航](desktop/README.md) · [从 123 mm 到 12.3 cm](https://minmie998.github.io/HomeGuard/desktop.html) · [交互式协议实验](https://minmie998.github.io/HomeGuard/protocol.html) · [项目开发过程总结](https://minmie998.github.io/HomeGuard/journey.html) · [原始对话档案](https://minmie998.github.io/HomeGuard/history.html)

| 我想做什么 | 从这里打开代码 | 编译与实验 |
|---|---|---|
| 用 C# 读取 HG1 文本 | [监视器](desktop/monitor/) · [分行](https://github.com/MinMie998/HomeGuard/blob/5b11989809af6e2cebaa71ef9efc56d02edf29e6/desktop/monitor/Monitor.cs#L99-L108) · [样例](desktop/monitor/sample.txt) | [编译与样例回放](website/pages/monitor.md) |
| 在网页看雷达、3D 姿态和波形 | [Web](desktop/frontend/) · [串口解析](desktop/frontend/js/transport.js) · [渲染循环](https://github.com/MinMie998/HomeGuard/blob/5b11989809af6e2cebaa71ef9efc56d02edf29e6/desktop/frontend/js/app.js#L746-L767) | [浏览器拆包实验](website/pages/web.md) |
| 采集、标记、回放卡顿 | [彩色终端](desktop/backend/src/cli/) · [按键和录制](desktop/backend/src/cli/main.ts) · [统计](desktop/backend/src/cli/model.ts) | [复现 34 ms 间隔](website/pages/terminal.md) |
| 让网页和终端共享串口 | [Node 后端](desktop/backend/) · [解码](desktop/backend/src/protocol.ts) · [状态](desktop/backend/src/telemetry.ts) · [SSE](desktop/backend/src/http.ts) | [启动和接口](website/pages/backend.md) |
| 没接板，想验证三个客户端 | [跨端测试](desktop/backend/test/walkthrough.test.mjs) · [网页测试](tests/host_ui.test.mjs) · [C# 入口](desktop/monitor/build.ps1) | [按步骤验证](website/pages/desktop.md) |

电脑端均提供源代码。C# 需要 HG1 行，Web 直连和终端串口模式读二进制 v1。旧版 STM32 文本固件可能只有普通日志，本次更新未包含新版固件或编译好的 EXE。

| 目录 | 当前内容 |
| --- | --- |
| [stm32/](stm32/Projects/HomeGuard_F429/README.md) | 可构建的 Keil 工程、文本／二进制遥测、模块单测及 FreeRTOS 实验目标 |
| [esp32/](esp32/README.md) | ESP32-S3 网关，支持手机网页配网和 STM32 状态 API |
| [desktop/frontend/](desktop/frontend/) | 上位机页面，Windows 运行 `start_ui.bat` |
| [desktop/backend/](desktop/backend/README.md) | TypeScript 二进制解码、串口管理、HTTP 快照和 SSE 推送 |
| [app/](app/README.md) | 手机端对接入口 |
| [simulator/](simulator/Simulator/README.md) | 暖色 UI 的 Windows SDL2 模拟器、门动画和素材 |
| [experiments/ota/](experiments/ota/README.md) | 已归档的 ESP32-S3 转发 STM32 OTA 原型 |

## 从新检出开始

- **STM32**　用 [依赖说明](docs/dependencies.md#stm32-固件) 导入 ST 固件包。在 Keil µVision 打开 [HomeGuard_LVGL.uvprojx](stm32/Projects/HomeGuard_F429/MDK-ARM/HomeGuard_LVGL.uvprojx)。串口助手选 `HomeGuard_LVGL`，二进制上位机对接选 `HomeGuard_LVGL_Binary`。FreeRTOS 的独立入口见 [实验说明](stm32/Projects/HomeGuard_F429/Experimental/FreeRTOS/README.md)。
- **上位机**　在 `desktop/backend` 执行 `npm ci`、`npm run build` 和 `npm start -- --demo --origin http://localhost:5173`，默认监听 `http://127.0.0.1:8787`。运行 `desktop/frontend/start_ui.bat` 打开上位机。 [后端交接](docs/BACKEND_HANDOFF.md) · [串口协议](stm32/Projects/HomeGuard_F429/Comm/PROTOCOL.md)
- **模拟器**　安装 [SDL2 开发包](docs/dependencies.md#sdl2-模拟器) 后可分别构建 [板载 UI 模拟器](stm32/Projects/HomeGuard_F429/PcSimulator/README.md) 和 [暖色 UI 原型](simulator/Simulator/README.md)。暖色原型使用 240 × 320 原始画布。

[板载 IO 和验收步骤](stm32/Projects/HomeGuard_F429/README.md) · [LVGL 界面交接](docs/LVGL_UI_HANDOFF.md) · [按键反馈和性能监测](docs/LVGL_BUTTON_FEEDBACK_HANDOFF.md) · [审查记录](docs/review.md) · [固件发布规划](docs/releases.md)
