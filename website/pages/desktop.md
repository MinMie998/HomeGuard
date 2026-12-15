# 电脑端上位机｜项目架构与目录结构

[GitHub · 打开 desktop 目录](https://github.com/MinMie998/HomeGuard/tree/main/desktop) · <a href="./demo/index.html" target="_blank" rel="noopener">在线体验 Web 沙盒 ↗</a> · [接口交接规范](https://github.com/MinMie998/HomeGuard/blob/main/docs/BACKEND_HANDOFF.md)

`desktop/` 目录下共有 **3 款电脑端上位机** 与 **1 个共用后端**。它们按协议和用途分层组织：轻量文本看数用独立 C# 程序，图形仪表盘用纯静态 Web 前端，多窗口共享串口与高频录制由同一个 Node/TypeScript 工程统一承接。

## 一、整体架构与共用关系

```text
                         STM32F429 (PA9 串口 / RTT)
                    ┌──────────────────┴──────────────────┐
                    │ 文本 HG1 (115200 8N1)                │ 二进制 v1 (A5 5A) / RTT
                    ▼                                     ▼
        ┌───────────────────────┐            ┌─────────────────────────────┐
        │   1. C# 串口监视器     │            │    3. Node 共用后端工程      │
        │   desktop/monitor/    │            │    desktop/backend/         │
        │   (完全独立，不依赖Node)│            │  ┌───────────────────────┐  │
        └───────────────────────┘            │  │ src/*.ts 共用核心与服务│  │
                                             │  │ 串口拆帧 · 状态合并    │  │
                                             │  │ HTTP /api/state & SSE │  │
                                             │  └─────┬───────────┬─────┘  │
                                             │        │           │ 直接复用│
                                             │   SSE  │           ▼        │
                                             │        │  ┌──────────────┐  │
                                             │        │  │ src/cli/*.ts │  │
                                             │        │  │ 4. 彩色终端  │  │
                                             │        │  │ TUI (可打包) │  │
                                             │        │  └──────────────┘  │
                                             └────────┼────────────────────┘
                                                      ▼
                                        ┌───────────────────────────┐
                                        │   2. Web 图形端上位机      │
                                        │   desktop/frontend/       │
                                        │ 沙盒 / Web Serial / SSE   │
                                        └───────────────────────────┘
```

- **什么时候选哪款？**
  - 板子发 **`HG1` 文本行**（Keil `HomeGuard_LVGL` 目标）→ 用 **[C# 串口监视器](./monitor.md)**。
  - 板子发 **`A5 5A` 二进制 v1**（Keil `HomeGuard_LVGL_Binary` 目标）→ 看雷达/3D 姿态/波形用 **[Web 图形端](./web.md)**；做 RTT/串口录制回放与卡顿统计用 **[彩色终端](./terminal.md)**。
  - **多窗口同时看同一个 COM 口** → 先启动 **[Node 共用后端](./backend.md)** 独占串口，Web 端接后端 SSE、彩色终端选菜单 5（HTTP 模式）。

## 二、`desktop/` 完整目录结构

```text
desktop/
├── HomeGuard.cmd                    Windows 一键启动彩色终端菜单（自动安装依赖 + tsc 编译）
├── menu.ps1                         旧入口兼容脚本（转发到 HomeGuard.cmd）
├── README.md                        电脑端总索引
├── dist/                            本地编译输出目录（Git 忽略）
│   ├── HomeGuardMonitor.exe         C# 监视器编译产物
│   └── HomeGuard.exe                彩色终端单文件打包产物（附 .sha256）
│
├── monitor/                         【1. C# 串口监视器 · 独立工程】
│   ├── Monitor.cs                   唯一参与编译的 C# 源码（串口 + HG1 + WinForms + 自测）
│   ├── build.ps1                    构建脚本（调用系统 .NET 4.x csc.exe，无 .sln/.csproj）
│   ├── sample.txt                   离线自测样例（不参与编译）
│   └── README.md                    目录说明
│
├── frontend/                        【2. Web 图形端 · 纯静态原生前端，零编译】
│   ├── index.html                   页面入口，按顺序加载 js/ 下 8 个脚本
│   ├── styles.css                   界面样式表
│   ├── start_ui.bat                 启动本机静态服务 http://localhost:5173
│   ├── README.md                    目录说明
│   └── js/
│       ├── store.js                 状态模型与历史曲线缓存
│       ├── audio.js                 浏览器告警提示音
│       ├── transport.js             Web Serial 拆帧 + 后端 SSE 订阅
│       ├── radar25d.js              2.5D 超声波雷达画布
│       ├── imu3d.js                 3D 门体姿态投影画布
│       ├── charts.js                实时多通道波形示波器
│       ├── simulator.js             无硬件本地沙盒发生器
│       └── app.js                   主控制器与界面交互
│
└── backend/                         【3. Node 共用后端 + 4. 彩色终端 TUI 共用工程】
    ├── package.json                 构建、运行、打包、测试脚本
    ├── package-lock.json            依赖锁文件
    ├── tsconfig.json                TypeScript 编译配置（src/**/*.ts -> dist/）
    ├── README.md                    后端接口说明
    ├── TUI.md                       彩色终端操作说明
    ├── src/
    │   ├── protocol.ts              【共用】v1 二进制帧解码与 CRC16 校验
    │   ├── source.ts                【共用】串口管理、断线重连与模拟源
    │   ├── telemetry.ts             【共用】快照合并与状态订阅总线
    │   ├── http.ts                  【后端】HTTP /api/state 与 SSE /api/events
    │   ├── server.ts                【后端】独立服务启动入口（dist/server.js）
    │   ├── index.ts                 【共用】模块导出入口
    │   ├── web-serial.ts            【辅助】Web Serial 适配模块
    │   └── cli/                     【4. 彩色终端 TUI】
    │       ├── main.ts              TUI 入口、主循环、快捷键、录制与回放
    │       ├── menu.ts              8 模式交互菜单
    │       ├── inputs.ts            多数据源接入（串口 / HTTP / RTT / 模拟）
    │       ├── model.ts             RTT 拆包、F8 标记窗与统计模型
    │       ├── view.ts              多主题 ANSI 面板绘制
    │       ├── platform.ts          会话目录选择与 SEA 资源释放
    │       └── README.md            CLI 模块说明
    ├── packaging/
    │   ├── build.mjs                Windows 单文件 EXE 打包脚本（esbuild + Node SEA）
    │   ├── package.json             打包依赖（esbuild、node-win-x64）
    │   └── package-lock.json        打包锁文件
    └── test/                        回归测试（不参与构建产物）
        ├── telemetry.test.mjs       后端协议与快照测试
        ├── tui.test.mjs             终端统计与回放测试
        └── walkthrough.test.mjs     跨端统一测试向量
```

## 三、各上位机编译 / 运行文件清单总览

| 组件 | 架构关系 | 参与编译 / 运行的文件 | 构建脚本 / 工具 | 输出产物 / 启动入口 |
|---|---|---|---|---|
| **[C# 串口监视器](./monitor.md)** | 完全独立 | 仅 [Monitor.cs](https://github.com/MinMie998/HomeGuard/blob/main/desktop/monitor/Monitor.cs)（1 个文件） | [build.ps1](https://github.com/MinMie998/HomeGuard/blob/main/desktop/monitor/build.ps1)（系统 `csc.exe`） | `desktop/dist/HomeGuardMonitor.exe` |
| **[Web 图形端](./web.md)** | 独立运行或接后端 SSE | [index.html](https://github.com/MinMie998/HomeGuard/blob/main/desktop/frontend/index.html) + `styles.css` + `js/` 下 8 个脚本 | **无需编译** | [start_ui.bat](https://github.com/MinMie998/HomeGuard/blob/main/desktop/frontend/start_ui.bat)（`localhost:5173`） |
| **[Node 共用后端](./backend.md)** | 公共核心 + HTTP/SSE 服务 | `desktop/backend/src/*.ts`（7 个文件） | [tsconfig.json](https://github.com/MinMie998/HomeGuard/blob/main/desktop/backend/tsconfig.json) + `npm run build` | `desktop/backend/dist/server.js` |
| **[彩色终端 TUI](./terminal.md)** | 与 Node 后端共用工程 | `src/cli/*.ts`（6 个）+ 复用上层 `src/*.ts`；打包另含 `serialport.node`、`tools/rtt/start.ps1` | 源码：`tsc`；打包：[build.mjs](https://github.com/MinMie998/HomeGuard/blob/main/desktop/backend/packaging/build.mjs)（`esbuild` + Node SEA） | 源码：[HomeGuard.cmd](https://github.com/MinMie998/HomeGuard/blob/main/desktop/HomeGuard.cmd)；独立包：`desktop/dist/HomeGuard.exe` |

![Web 图形端运行画面](./images/web.png)

## 四、不要混淆的仓库内其他 PC 工具

仓库里另外还有两处桌面程序，它们**不属于 `desktop/` 串口上位机**：
- **[LVGL Windows 模拟器](./display.md)**（`stm32/Projects/HomeGuard_F429/PcSimulator/`）：用 CMake + Visual Studio 编译板端 LVGL 界面源码，用来在电脑上调试 240×320 屏幕 UI。
- **[暖色玄关原型](./prototype.md)**（`simulator/`）：独立的视觉与交互实验原型。

## 五、本机一键验证

```powershell
# C# 监视器（无需 Node，需 Windows .NET Framework 4.x）
.\desktop\monitor\build.ps1

# Web 前端逻辑测试（仓库根目录）
node --test tests/host_ui.test.mjs

# Node 后端 + 彩色终端编译与测试
Set-Location desktop/backend
npm.cmd ci
npm.cmd test
```
