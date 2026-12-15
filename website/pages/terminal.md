# 彩色终端 TUI｜共用工程架构与打包清单

[上位机总架构](./desktop.md) · [Node 共用后端](./backend.md) · [GitHub 目录](https://github.com/MinMie998/HomeGuard/tree/main/desktop/backend/src/cli)

## 一、架构定位

- 彩色终端（TUI）**不是独立仓库或独立 `package.json` 工程**，而是与 [Node 共用后端](./backend.md) **共用 `desktop/backend/` 工程**。
- 它直接复用上层 `src/protocol.ts`、`src/source.ts`、`src/telemetry.ts` 处理串口与 v1 帧，在 `src/cli/` 下扩展了多主题 ANSI 仪表盘、RTT 性能流诊断、F8 卡顿时间窗标记、JSONL 录制与离线回放，并支持打包为单文件 Windows x64 `HomeGuard.exe`。

![彩色终端 ANSI 输出界面](./images/terminal0.png)

## 二、参与编译与打包的文件清单

### 1. 源码编译（`npm run build` / `tsc`）

```text
desktop/
├── HomeGuard.cmd                    【启动脚本】双击自动检查依赖、tsc 编译并进入交互菜单
├── menu.ps1                         【兼容脚本】转发到 HomeGuard.cmd
└── backend/
    ├── package.json & tsconfig.json 【共用构建配置】
    └── src/
        ├── protocol.ts              【复用后端】v1 帧解析与 CRC16 校验
        ├── source.ts                【复用后端】串口打开、重连与模拟源
        ├── telemetry.ts             【复用后端】状态快照合并
        └── cli/                     【TUI 专属 6 个源文件】
            ├── main.ts              主入口（编译为 dist/cli/main.js）、主循环、快捷键、录制/回放
            ├── menu.ts              交互式启动菜单（1–8 入口）
            ├── inputs.ts            多输入源适配（串口 / HTTP / RTT / 模拟数据）
            ├── model.ts             RTT 20 字节记录拆包、F8 前后 5 秒统计与慢样本判定
            ├── view.ts              多套 ANSI 配色主题、实时面板与中文对齐渲染
            └── platform.ts          会话目录定位（源码模式 vs EXE 模式）与 SEA 资源释放
```

### 2. 单文件 EXE 打包管线（`npm run pack:win`）

由 [desktop/backend/packaging/build.mjs](https://github.com/MinMie998/HomeGuard/blob/main/desktop/backend/packaging/build.mjs) 串联完成（要求 Windows x64）：

| 步骤 | 输入文件 / 资源 | 工具 | 中间或最终产物 |
|---|---|---|---|
| 1. TS 编译 | `desktop/backend/src/**/*.ts` | `tsc -p tsconfig.json` | `desktop/backend/dist/cli/main.js` 等 |
| 2. JS 打包 | `dist/cli/main.js` + 运行依赖 | `esbuild`（CJS bundle） | `desktop/backend/dist/windows/app.cjs` |
| 3. SEA 封装 | `app.cjs` + `serialport.node`（x64 预编译原生插件）+ `tools/rtt/start.ps1` + `NOTICE.txt` | `node-win-x64` (`--build-sea`) | `desktop/dist/HomeGuard.exe` + `HomeGuard.exe.sha256` |

## 三、启动方式与 8 个模式入口

- **一键菜单**：直接双击仓库内的 `desktop/HomeGuard.cmd`。
- **源码命令行**：在 `desktop/backend` 执行 `npm.cmd run tui -- <模式>`。
- **独立 EXE**：打包后直接运行 `desktop/dist/HomeGuard.exe`。

| 菜单编号 | 命令行模式 | 数据来源与用途 |
|---|---|---|
| `1` / `2` | `demo` / `demo-rtt` | 模拟串口快照或模拟 RTT 性能流（无硬件体验与录制测试） |
| `3` | `rtt` | 连接板端 RTT 诊断流（需 Debug 固件、ST-LINK、OpenOCD 与 PowerShell 7；菜单可自动拉起本机 9090 服务） |
| `4` | `serial COM5` | 直接打开二进制串口（勿与网页 Web Serial 同时占用） |
| `5` | `http http://127.0.0.1:8787` | 轮询 [Node 共用后端](./backend.md) `/api/state`，适合与网页端同屏观察 |
| `6` / `7` / `8` | `replay last` / `analyze last` / 打开目录 | 原速回放上次录制、快速统计长记录、打开会话目录 |

### 常用快捷键
`1–4` 切换页面 · 方向键切分组 · `T` 切换主题（`5–8` 直选）· `Space` 冻结画面（后台录制不中断）· `F8` 标记卡顿窗口（前后各 5 秒）· `Esc` 返回菜单 · `Q` 退出。

![彩色终端霓虹主题效果](./images/terminal3.png)

## 四、无硬件验证与打包命令

```powershell
Set-Location desktop/backend
npm.cmd ci
npm.cmd run build

# 录制 5 秒模拟 RTT 并做统计分析
npm.cmd run tui -- demo-rtt --duration 5 --record
npm.cmd run tui -- analyze last

# 打包 Windows x64 单文件 EXE（输出到 desktop/dist/HomeGuard.exe）
npm.cmd run pack:win
```

> **录制会话保存位置**：源码模式存在 `desktop/backend/sessions/`；独立 `HomeGuard.exe` 存在 `%LOCALAPPDATA%\HomeGuard\sessions\`（见 [platform.ts](https://github.com/MinMie998/HomeGuard/blob/main/desktop/backend/src/cli/platform.ts)）。
