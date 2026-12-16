<div align="center">

# HomeGuard

**一套基于 STM32F429 的软硬件协同智能门禁与安防系统**

超声波防尾随测距 · 门角解算与破门告警 · 手机 NFC 虚拟门卡 · ESP32 无线网关 · 多端上位机实时监控

<p>
  <a href="https://minmie998.github.io/HomeGuard/"><img src="https://img.shields.io/badge/在线项目手册-VitePress-0f766e?style=for-the-badge" alt="在线项目手册"></a>
  <a href="https://minmie998.github.io/HomeGuard/demo/index.html"><img src="https://img.shields.io/badge/Web_仪表盘-在线沙盒体验-2563eb?style=for-the-badge" alt="Web 在线沙盒"></a>
  <a href="https://github.com/MinMie998/HomeGuard/releases"><img src="https://img.shields.io/badge/Android_App-下载_APK-16a34a?style=for-the-badge" alt="Android Releases"></a>
  <a href="https://minmie998.github.io/HomeGuard/journey.html"><img src="https://img.shields.io/badge/开发历程-完整实录-d97706?style=for-the-badge" alt="开发历程"></a>
</p>

</div>

---

## 这个项目能做什么？

HomeGuard 围绕“家门入口安全”打通了从**板端感知**到**无线传输**再到**手机/电脑多端监控**的完整链路：

- **门前靠近提醒**：通过 HC-SR04 超声波实时测距，人员靠近设定阈值时触发近距警戒。
- **门体姿态与破门告警**：通过 MPU6050 解算相对门角；未授权状态下强行推门会立即触发板载红光告警与蜂鸣器间歇短鸣，支持屏幕一键静音或合法开门授权。
- **手机 NFC 门卡与远程查看**：Android App 内置虚拟门卡册（HCE），并通过 ESP32-S3 Wi-Fi 网关实时查看门角、距离和告警状态，支持局域网自动寻址与多线路应用内更新。
- **三套电脑上位机，按需选用**：轻量看数用单文件 **C# 监视器**，图形演示用零编译 **Web 仪表盘**，高频录制与卡顿排查用 **Node 后端 + 彩色终端 TUI**。

---

## 界面与实机效果

<table>
  <tr>
    <td align="center" width="50%">
      <img src="website/pages/images/web.png" alt="Web 图形仪表盘" width="100%"><br/>
      <sub><b>Web 图形上位机</b>（3D 门态 + 2.5D 雷达 + 实时波形，支持浏览器直连或在线沙盒）</sub>
    </td>
    <td align="center" width="50%">
      <img src="website/pages/images/terminal3.png" alt="彩色终端 TUI" width="100%"><br/>
      <sub><b>彩色终端 TUI</b>（多主题切换、串口/RTT 实时采集、F8 标记与回放）</sub>
    </td>
  </tr>
  <tr>
    <td align="center" width="50%">
      <img src="website/pages/images/02_security_standby.png" alt="板载 LVGL 待机界面" width="46%">
      <img src="website/pages/images/03_security_alert_forced.png" alt="板载 LVGL 破门告警" width="46%"><br/>
      <sub><b>STM32 板载 LVGL 界面</b>（待机守卫 vs 破门告警，同步复用至 Windows 模拟器）</sub>
    </td>
    <td align="center" width="50%">
      <img src="website/pages/images/app-monitor-alert.jpg" alt="Android 实时监控" width="30%">
      <img src="website/pages/images/app-cards.jpg" alt="Android 虚拟门卡" width="30%">
      <img src="website/pages/images/app-updater.jpg" alt="Android 多线路更新" width="30%"><br/>
      <sub><b>Android 客户端</b>（实景门态监控 · 虚拟门卡册 · 多镜像测速更新）</sub>
    </td>
  </tr>
</table>

---

## 系统架构

```mermaid
flowchart LR
    STM32["STM32F429 主控<br/>测距 · 门角解算 · 告警 · LVGL 屏显"]
    ESP32["ESP32-S3 网关<br/>Wi-Fi 配网 · HTTP 状态接口"]
    APP["Android 手机端<br/>实时监控 · NFC 虚拟门卡"]
    CS["C# 串口监视器<br/>轻量单文件"]
    NODE["Node.js 共用后端<br/>串口独占 · HTTP / SSE"]
    WEB["Web 图形仪表盘<br/>沙盒 / Web Serial / SSE"]
    TUI["彩色终端 TUI<br/>实时监测 · 录制与回放"]

    STM32 -- "串口 (文本)" --> CS
    STM32 -- "串口 (二进制)" --> NODE
    STM32 -. "Web Serial 直连" .-> WEB
    NODE --> WEB
    NODE --> TUI
    STM32 -- "板间串口" --> ESP32
    ESP32 -- "Wi-Fi / HTTP" --> APP
```

> 硬件通信细节与帧格式见 [`stm32/Projects/HomeGuard_F429/Comm/PROTOCOL.md`](stm32/Projects/HomeGuard_F429/Comm/PROTOCOL.md) 与 [`docs/BACKEND_HANDOFF.md`](docs/BACKEND_HANDOFF.md)。

---

## 仓库目录一览

| 目录 | 负责什么 | 技术栈 | 详细文档 |
|---|---|---|---|
| [`stm32/`](stm32/Projects/HomeGuard_F429/README.md) | 主控固件、传感器驱动、安防状态机、LVGL 界面及 Windows 模拟器 | C · Keil µVision · LVGL · SDL2 | [STM32 工程说明](stm32/Projects/HomeGuard_F429/README.md) |
| [`esp32/`](esp32/README.md) | Wi-Fi 无线网关、手机配网页、HTTP 状态接口 | C · ESP-IDF | [ESP32 网关说明](esp32/README.md) |
| [`app/`](app/README.md) | Android 监控与 NFC 门卡客户端 | Kotlin · Jetpack Compose | [Android App 说明](app/README.md) |
| [`desktop/`](desktop/README.md) | 电脑端工具集：C# 监视器（`monitor/`）、Web 仪表盘（`frontend/`）、Node 后端与彩色终端（`backend/`） | C# · HTML/JS · TypeScript/Node | [桌面端架构与导航](desktop/README.md) |
| [`simulator/`](simulator/Simulator/README.md) | 早期暖色玄关动画独立原型（SDL2） | C/C++ · SDL2 | [暖色原型说明](simulator/Simulator/README.md) |
| [`website/`](website/README.md) | VitePress 在线图文手册、交互协议实验室与开发实录 | VitePress · Vue · Markdown | [文档站说明](website/README.md) |
| [`tests/`](tests/) · [`tools/`](tools/rtt/README.md) | 主机侧逻辑单元测试、RTT 卡顿诊断采集脚本 | C · Python · PowerShell | [RTT 诊断说明](tools/rtt/README.md) |
| [`docs/`](docs/dependencies.md) | 环境依赖清单、跨端协议交接与代码审查记录 | Markdown | [构建依赖清单](docs/dependencies.md) |

---

## 快速开始

没有硬件也能直接体验；需要连开发板时按目标模块进入对应 README 即可。

### 1. 无硬件直接试玩
- **在线体验**：直接打开 [Web 仪表盘在线沙盒](https://minmie998.github.io/HomeGuard/demo/index.html) 或 [交互式串口协议实验室](https://minmie998.github.io/HomeGuard/protocol.html)。
- **本地启动 Web 仪表盘**：双击 [`desktop/frontend/start_ui.bat`](desktop/frontend/start_ui.bat)，访问 `http://localhost:5173`。

### 2. 启动电脑端上位机（Windows）
三款上位机源码分别位于 `desktop/` 下（独立交付压缩包中另附开箱即用的 `UpperComputers/` 目录，按 `01-CSharp-Monitor` / `02-Web-Dashboard` / `03-Color-Terminal-TUI` 分开存放）：

- **01 · C# 轻量串口监视器**（无需 Node.js / VS，单文件直编）：
  ```powershell
  .\desktop\monitor\build.ps1
  .\desktop\dist\HomeGuardMonitor.exe
  ```
  > 详细接线、COM 口要求与无硬件离线自测见 [`desktop/monitor/README.md`](desktop/monitor/README.md)。
- **02 · Web 图形仪表盘**（纯静态零编译）：双击 [`desktop/frontend/start_ui.bat`](desktop/frontend/start_ui.bat)，访问 `http://localhost:5173`。
- **03 · 彩色终端 TUI / 多窗共享串口**：双击 [`desktop/HomeGuard.cmd`](desktop/HomeGuard.cmd)（或使用已打包的单文件 `HomeGuard.exe`）；如需多窗共享串口，进入 [`desktop/backend/`](desktop/backend/README.md) 运行 `npm ci && npm run build`。

### 3. 编译固件与手机端
- **STM32**：按 [构建依赖](docs/dependencies.md) 准备好 ST 官方固件包后，用 Keil 打开 [`HomeGuard_LVGL.uvprojx`](stm32/Projects/HomeGuard_F429/MDK-ARM/HomeGuard_LVGL.uvprojx) 编译烧录（`HomeGuard_LVGL` 输出文本，`HomeGuard_LVGL_Binary` 输出二进制）。
- **ESP32-S3**：在 ESP-IDF 终端进入 `esp32/` 执行 `idf.py build` 与 `idf.py -p COMx flash monitor`。
- **Android App**：直接到 [GitHub Releases](https://github.com/MinMie998/HomeGuard/releases) 下载成品 APK，或在 `app/` 目录运行 `.\gradlew.bat :mobile:assembleDebug`。

---

## 更多文档与记录

- **在线图文手册**：[https://minmie998.github.io/HomeGuard/](https://minmie998.github.io/HomeGuard/)
- **项目开发历程**：[5 个阶段演进路线（含耗时统计）](https://minmie998.github.io/HomeGuard/journey.html) · [完整原始对话实录](https://minmie998.github.io/HomeGuard/history.html)
- **桌面端全量说明**：[三款上位机架构与编译清单](desktop/README.md)
- **环境与协议**：[构建依赖](docs/dependencies.md) · [跨端接口交接](docs/BACKEND_HANDOFF.md) · [串口协议](stm32/Projects/HomeGuard_F429/Comm/PROTOCOL.md)
