# HomeGuard

HomeGuard 是一个以 **STM32F429I-Discovery** 为主控的课程安防项目。STM32 读取 HC-SR04 和 MPU6050，执行距离告警、门状态判断和板载 LVGL 显示。ESP32-S3 将遥测提供给 Android 手机端。电脑端包含 C# 串口监视器、Web 图形界面、彩色终端，以及供 Web 和终端共享串口的 Node.js 服务。

## 项目入口

[在线项目手册](https://minmie998.github.io/HomeGuard/) · [项目开发过程](https://minmie998.github.io/HomeGuard/journey.html) · [电脑端工具总览](website/pages/desktop.md) · [串口协议实验室](https://minmie998.github.io/HomeGuard/protocol.html)

> **C# 串口监视器源码已经在仓库中。**入口是 [`desktop/monitor/Monitor.cs`](desktop/monitor/Monitor.cs)，用 [`build.ps1`](desktop/monitor/build.ps1) 编译。仓库不附带 `.exe`，本地构建会生成 `desktop/dist/HomeGuardMonitor.exe`，`dist/` 目录由 Git 忽略。

## 系统数据流

```mermaid
flowchart LR
    MCU[STM32F429]
    CSharp[C# WinForms 监视器]
    Web[Web 图形界面]
    Node[Node.js / TypeScript 遥测服务]
    TUI[彩色终端 TUI]
    ESP[ESP32-S3 Wi-Fi 网关]
    App[Android App]

    MCU -- "PA9 · HG1 文本" --> CSharp
    MCU -- "PA9 · 二进制 v1" --> Web
    MCU -- "PA9 · 二进制 v1" --> Node
    Node -- "HTTP / SSE" --> Web
    Node -- "HTTP" --> TUI
    MCU -- "PC12 · 二进制 v1" --> ESP
    ESP -- "HTTP /api/state" --> App
```

STM32 的 PA9 编译目标决定电脑串口输出文本还是二进制。C# 监视器读取文本 `HG1`，Web 直连和 TUI 串口模式读取二进制 v1。Web 与 TUI 如需同时查看同一个 COM 口，由 Node 服务独占串口并通过 HTTP/SSE 分发。

## 电脑端上位机

| 工具 | 代码与语言 | 数据与用途 | 快速启动 |
|---|---|---|---|
| **C# 串口监视器** | [`desktop/monitor/`](desktop/monitor/) · C# WinForms | 读取 STM32 的 `HG1` 文本行，显示测距、门角、门状态、告警和静音状态 | 运行 [`build.ps1`](desktop/monitor/build.ps1)，再启动 `desktop/dist/HomeGuardMonitor.exe` |
| **Web 图形界面** | [`desktop/frontend/`](desktop/frontend/) · HTML、CSS、JavaScript | 模拟数据、浏览器 Web Serial 直连，或订阅 Node 服务的 SSE | 双击 [`start_ui.bat`](desktop/frontend/start_ui.bat) |
| **Node 遥测服务** | [`desktop/backend/`](desktop/backend/) · Node.js、TypeScript | 独占二进制串口，解码 v1 帧，提供 `/api/state` 和 `/api/events` | 在目录内运行 `npm ci`、`npm run build`，再启动服务 |
| **彩色终端 TUI** | [`desktop/backend/src/cli/`](desktop/backend/src/cli/) · TypeScript | 实时查看串口、RTT 或 HTTP 数据，支持记录、标记、回放和分析 | 双击 [`HomeGuard.cmd`](desktop/HomeGuard.cmd) |

### C# 监视器快速开始

在 Windows PowerShell 中从仓库根目录执行：

```powershell
# 编译生成 desktop/dist/HomeGuardMonitor.exe
.\desktop\monitor\build.ps1

# 用仓库样例离线检查解析和界面输出，生成 PNG 到临时目录
$exe = (Resolve-Path .\desktop\dist\HomeGuardMonitor.exe).Path
$image = Join-Path $env:TEMP 'HomeGuardMonitor-sample.png'
& $exe --test $image .\desktop\monitor\sample.txt
if ($LASTEXITCODE -ne 0) { throw 'C# monitor sample check failed' }

# 连接开发板
& $exe
```

构建脚本使用 Windows 的 .NET Framework 4.x C# 编译器，监视器是独立单文件程序，不需要 Node.js、npm 或 Visual Studio。接板时选择实际 COM 口，开发板需烧录 `HomeGuard_LVGL` 文本目标，串口参数为 115200、8N1。USB 转串口模块的 RX 接 PA9，GND 共地，逻辑电平为 3.3 V。同一个 COM 口不能同时被串口助手和监视器打开。字段与单位见 [C# 监视器说明](website/pages/monitor.md)。

Web 和 Node 后端的目录、协议和编译关系见 [电脑端源码导航](desktop/README.md)。无开发板体验 Web 仪表盘可打开[在线沙盒](https://minmie998.github.io/HomeGuard/demo/index.html)。

## 子系统、语言与构建入口

| 子系统 | 目录 | 主要语言与工具 | 入口说明 |
|---|---|---|---|
| STM32 固件 | [`stm32/Projects/HomeGuard_F429/`](stm32/Projects/HomeGuard_F429/) | C、Keil µVision、ARM Compiler 5、LVGL | [`README`](stm32/Projects/HomeGuard_F429/README.md) · [接线与验收](website/pages/hardware.md) |
| ESP32-S3 网关 | [`esp32/`](esp32/) | C、ESP-IDF | [连线、配网与构建](esp32/README.md) |
| Android App | [`app/`](app/) | Kotlin、Jetpack Compose、Gradle | [架构、构建和 API](app/README.md) |
| C# 监视器 | [`desktop/monitor/`](desktop/monitor/) | C#、WinForms、.NET Framework 4.x | [源码](desktop/monitor/Monitor.cs) · [构建脚本](desktop/monitor/build.ps1) · [样例](desktop/monitor/sample.txt) |
| Web 上位机 | [`desktop/frontend/`](desktop/frontend/) | HTML、CSS、JavaScript | [页面](desktop/frontend/index.html) · [使用说明](desktop/frontend/README.md) |
| Node 后端与终端 | [`desktop/backend/`](desktop/backend/) | TypeScript、Node.js、npm | [后端说明](desktop/backend/README.md) · [终端操作](desktop/backend/TUI.md) |
| 板载界面模拟器 | [`stm32/Projects/HomeGuard_F429/PcSimulator/`](stm32/Projects/HomeGuard_F429/PcSimulator/) | C/C++、LVGL、SDL2、CMake | Windows 上复用板端 LVGL 界面，见[构建说明](website/pages/display.md) |
| 文档站 | [`website/`](website/) | Markdown、Vue、VitePress | [章节索引和本地预览](website/README.md) |

## 快速构建其他模块

### Web 与 Node 服务

```powershell
# 终端 A，在仓库根目录启动 Web 界面
.\desktop\frontend\start_ui.bat

# 终端 B，启动无硬件演示后端
Set-Location desktop\backend
npm.cmd ci
npm.cmd run build
npm.cmd start -- --demo --origin http://localhost:5173
```

要接开发板，将 `--demo` 换成 `--port COM5` 并填入实际端口。相同 COM 口不能同时交给 C# 监视器、串口助手或浏览器直连。

### STM32

在 Keil 打开 [`HomeGuard_LVGL.uvprojx`](stm32/Projects/HomeGuard_F429/MDK-ARM/HomeGuard_LVGL.uvprojx)。选择 `HomeGuard_LVGL` 可向 PA9 输出 `HG1` 文本，选择 `HomeGuard_LVGL_Binary` 输出二进制 v1。PC12 均向 ESP32 输出二进制 v1。首次构建需按[依赖说明](docs/dependencies.md#stm32-固件)导入 ST 官方固件包。

### ESP32-S3

在加载 ESP-IDF 的终端进入 `esp32`，运行 `idf.py build`。烧录前确认实际 COM 号，再执行 `idf.py -p COMx flash monitor`。接线和手机配网见 [ESP32 README](esp32/README.md)。

### Android

Android 工程位于 `app/mobile/`。JDK、Android SDK 和 Gradle 环境准备好后，在 `app` 目录运行：

```powershell
.\gradlew.bat :mobile:testDebugUnitTest :mobile:assembleDebug
```

完整环境、签名发布和网关 API 说明见 [App README](app/README.md)。

## 当前实现范围

- STM32 本地执行测距、门角与声光告警；触屏授权用于课程演示。
- `HomeGuard_LVGL` 文本目标供 C# 监视器和普通串口助手读取。C# 监视器当前只读 `HG1`，不解析二进制 v1，也不发送控制命令。
- Web 和终端支持二进制 v1，Node 服务可共享串口给多个客户端。
- ESP32 网关通过 UART 接收 STM32 状态并提供只读 HTTP API，Android 端连接网关。
- C# 和 Node 的可执行文件均在本机从仓库源码构建。`desktop/dist/` 属于忽略目录，GitHub 仓库发布源码、脚本与样例，不包含本机 EXE。
- PIR、RC522 实读卡和 STM32 OTA 不属于当前演示主流程。FreeRTOS 保留独立实验工程，实机主流程以裸机工程为准。

## 项目资料

- [项目开发过程与交付记录](https://minmie998.github.io/HomeGuard/journey.html)
- [完整目录与构建依赖](website/README.md) · [上位机源码导航](desktop/README.md)
- [MCU 串口协议](stm32/Projects/HomeGuard_F429/Comm/PROTOCOL.md) · [后端交接规范](docs/BACKEND_HANDOFF.md)
- [构建依赖](docs/dependencies.md) · [审查记录](docs/review.md)
