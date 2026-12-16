# HomeGuard 电脑端上位机｜项目架构与目录说明

[在线 Web 沙盒](https://minmie998.github.io/HomeGuard/demo/index.html) · [文档站上位机总览](../website/pages/desktop.md) · [跨端接口协议](../docs/BACKEND_HANDOFF.md)

`desktop/` 目录包含 **3 款电脑端上位机** 和 **1 个共用后端**，覆盖“轻量文本查看 → 图形化仪表盘 → 终端录制与卡顿分析”三种场景。

## 一、电脑端整体架构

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

- **完全独立**：`desktop/monitor/`（C# WinForms）直接用系统 `.NET Framework 4.x` 编译，不依赖 Node。
- **可选共享后端**：`desktop/frontend/`（Web 图形端）是纯静态原生前端；单窗口可直接用 Web Serial 或本地沙盒，需要多窗口共享同一串口时再连接 `desktop/backend` 的 SSE。
- **与后端共用同一工程**：彩色终端 TUI 位于 `desktop/backend/src/cli/`，和 Node 后端共享同一份 `package.json` 与 `tsconfig.json`，直接复用上层 `protocol.ts`、`source.ts`、`telemetry.ts`。

## 二、目录结构

```text
desktop/
├── HomeGuard.cmd                    Windows 一键启动彩色终端菜单（自动安装依赖并 tsc 编译）
├── menu.ps1                         兼容旧入口（直接转发到 HomeGuard.cmd）
├── dist/                            本地编译/打包输出目录（不入 Git）
│   ├── HomeGuardMonitor.exe         C# 监视器编译产物
│   └── HomeGuard.exe                彩色终端单文件打包产物（附 .sha256）
│
├── monitor/                         【1. C# 串口监视器 · 独立工程】
│   ├── Monitor.cs                   唯一参与编译的 C# 源码（串口 + HG1 解析 + WinForms + 自测）
│   ├── build.ps1                    构建脚本（调用系统 csc.exe 单文件编译，无 .sln/.csproj）
│   ├── sample.txt                   离线自测样例文本（不参与编译）
│   └── README.md                    使用说明
│
├── frontend/                        【2. Web 图形端 · 纯静态原生前端，零编译】
│   ├── index.html                   页面骨架，按顺序加载 js/ 下 8 个脚本
│   ├── styles.css                   界面样式
│   ├── start_ui.bat                 启动本地静态服务 http://localhost:5173
│   ├── README.md                    使用说明
│   └── js/
│       ├── store.js                 前端状态模型与历史曲线缓存
│       ├── audio.js                 浏览器告警提示音
│       ├── transport.js             Web Serial 拆帧器 + 后端 SSE 订阅客户端
│       ├── radar25d.js              2.5D 超声波雷达画布
│       ├── imu3d.js                 3D 门体姿态投影画布
│       ├── charts.js                实时多通道波形示波器
│       ├── simulator.js             无硬件本地沙盒数据发生器
│       └── app.js                   主控制器、DOM 同步与交互事件
│
└── backend/                         【3. Node 共用后端 + 4. 彩色终端 TUI 共用工程】
    ├── package.json                 工程脚本（build / start / tui / pack:win / test）
    ├── package-lock.json            依赖锁文件
    ├── tsconfig.json                TypeScript 配置（统一编译 src/**/*.ts -> dist/）
    ├── README.md                    后端接口说明
    ├── TUI.md                       彩色终端操作说明
    ├── src/
    │   ├── protocol.ts              【共用】v1 二进制帧解析与 CRC16 校验
    │   ├── source.ts                【共用】串口打开、自动重连与模拟器源
    │   ├── telemetry.ts             【共用】按帧类型合并状态快照与订阅广播
    │   ├── http.ts                  【后端】HTTP /api/state 与 SSE /api/events 路由
    │   ├── server.ts                【后端】独立后端服务 CLI 启动入口（dist/server.js）
    │   ├── index.ts                 【共用】包导出入口
    │   ├── web-serial.ts            【辅助】Web Serial 适配模块
    │   └── cli/                     【4. 彩色终端 TUI 专属源码】
    │       ├── main.ts              TUI 入口、主循环、快捷键、录制与回放
    │       ├── menu.ts              交互式启动菜单（8 个模式入口）
    │       ├── inputs.ts            数据源接入（串口 / HTTP / RTT / 模拟数据）
    │       ├── model.ts             RTT 拆包、F8 时间窗标记与卡顿统计
    │       ├── view.ts              多主题 ANSI 彩色面板渲染与中文宽度对齐
    │       ├── platform.ts          数据目录选择与 SEA 内嵌资源释放
    │       └── README.md            CLI 模块说明
    ├── packaging/
    │   ├── build.mjs                Windows 单文件 EXE 打包脚本（esbuild + Node SEA）
    │   ├── package.json             打包专用依赖（esbuild、node-win-x64）
    │   └── package-lock.json        打包锁文件
    └── test/                        单元测试（不参与运行或打包）
        ├── telemetry.test.mjs       后端解码与快照测试
        ├── tui.test.mjs             终端统计与回放测试
        └── walkthrough.test.mjs     跨端统一测试向量
```

## 三、各上位机编译与运行清单

| 组件 | 参与编译 / 运行的文件 | 构建工具 / 脚本 | 输出产物 / 启动方式 |
|---|---|---|---|
| **C# 串口监视器** | `desktop/monitor/Monitor.cs`（仅此 1 个源文件） | `desktop/monitor/build.ps1` → 系统 `.NET 4.x` `csc.exe` | `desktop/dist/HomeGuardMonitor.exe` |
| **Web 图形端** | `index.html` + `styles.css` + `js/` 下 8 个 `.js` | **无需编译** | 运行 `desktop/frontend/start_ui.bat`，访问 `http://localhost:5173` |
| **Node 共用后端** | `desktop/backend/src/*.ts`（7 个 `.ts`） | `tsconfig.json` + `npm run build` (`tsc`) | `desktop/backend/dist/server.js`（`npm start`） |
| **彩色终端 TUI** | `src/cli/*.ts`（6 个）+ 复用上层 `protocol.ts`/`source.ts`/`telemetry.ts`；打包时额外嵌入 `serialport.node` 与 `tools/rtt/start.ps1` | 源码运行：`tsc`；单文件打包：`npm run pack:win` (`esbuild` + Node SEA) | 源码：`desktop/HomeGuard.cmd`；独立包：`desktop/dist/HomeGuard.exe` |

> **独立上位机交付包**：在本地打包的交付目录 `UpperComputers/` 中，上述 3 款上位机已按 `01-CSharp-Monitor/`（`HomeGuardMonitor.exe`）、`02-Web-Dashboard/`（静态前端 + `start_ui.bat`）、`03-Color-Terminal-TUI/`（单文件 `HomeGuard.exe`）分开整理，解压即可直接运行。
>
> **与其他 PC 工具的区分**：`stm32/Projects/HomeGuard_F429/PcSimulator/` 是复用板端界面的 LVGL+SDL2 桌面模拟器（CMake 编译），`simulator/` 是早期暖色玄关原型，二者均不是串口上位机。

## 四、快速验证命令

```powershell
# 1. 编译 C# 监视器（无需 Node）
.\desktop\monitor\build.ps1

# 2. 运行 Web 前端逻辑测试
node --test tests/host_ui.test.mjs

# 3. 编译并测试 Node 后端与彩色终端
Set-Location desktop/backend
npm.cmd ci
npm.cmd test
```
