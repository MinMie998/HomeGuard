# Node 共用后端｜架构、编译与接口清单

[上位机总架构](./desktop.md) · [GitHub 目录](https://github.com/MinMie998/HomeGuard/tree/main/desktop/backend) · [完整交接规范](https://github.com/MinMie998/HomeGuard/blob/main/docs/BACKEND_HANDOFF.md)

## 一、架构定位

`desktop/backend/`（包名 `@homeguard/telemetry`）是一个 **TypeScript 共用工程**，同时承担两项职责：

1. **独立 HTTP/SSE 遥测服务（`dist/server.js`）**：独占一个 COM 口读取 `A5 5A` 二进制 v1 帧，聚合最新状态后通过 `/api/state` 和 `/api/events` (SSE) 同时分发给 [Web 图形端](./web.md) 和 [彩色终端](./terminal.md)（HTTP 模式），解决单串口不能被多进程同时打开的问题。
2. **共用底层核心库**：`src/protocol.ts`、`src/source.ts`、`src/telemetry.ts` 直接被同一工程内的 [彩色终端 TUI](./terminal.md)（`src/cli/`）复用，避免串口管理与协议解析代码重复维护。

![Node 后端串口到浏览器的路径](./images/api.svg)

## 二、目录结构与编译文件清单

由 [package.json](https://github.com/MinMie998/HomeGuard/blob/main/desktop/backend/package.json) 和 [tsconfig.json](https://github.com/MinMie998/HomeGuard/blob/main/desktop/backend/tsconfig.json)（`include: ["src/**/*.ts"]`）统一用 `tsc` 将 `src/` 编译到 `dist/`：

```text
desktop/backend/
├── package.json            脚本定义（build / start / tui / pack:win / test）与依赖（serialport）
├── package-lock.json       依赖锁文件
├── tsconfig.json           TS 编译配置（ES2022 / NodeNext，rootDir: src -> outDir: dist）
├── src/
│   ├── protocol.ts         【共用核心】v1 二进制拆帧、CRC16-CCITT-FALSE 校验与消息解码
│   ├── source.ts           【共用核心】serialport 串口打开、断线自动重连与演示数据源
│   ├── telemetry.ts        【共用核心】TelemetryStore：按帧类型合并快照与订阅者推送
│   ├── http.ts             【后端服务】HTTP /api/state、SSE /api/events 与 CORS Origin 校验
│   ├── server.ts           【后端入口】命令行参数解析与 HTTP 服务启动（编译为 dist/server.js）
│   ├── index.ts            【模块导出】统一导出公共类型与核心类（dist/index.js + .d.ts）
│   ├── web-serial.ts       【辅助模块】Web Serial 适配工具
│   └── cli/                【共用工程 · 彩色终端 TUI】详见「彩色终端」页
├── packaging/              【仅用于彩色终端单文件 EXE 打包，后端服务本身不打包】
└── test/                   【不参与运行打包】自动化测试
    ├── telemetry.test.mjs  后端协议与快照合并测试
    ├── tui.test.mjs        终端统计与回放测试
    └── walkthrough.test.mjs 跨端统一测试向量
```

| 项目 | 说明 |
|---|---|
| 编译命令 | `npm.cmd run build`（执行 `tsc -p tsconfig.json`） |
| 后端运行入口 | `desktop/backend/dist/server.js`（由 `npm.cmd start -- ...` 启动） |
| 运行依赖 | 仅 `serialport`（开发依赖 `typescript`、`@types/node`） |

## 三、对外接口与启动参数

### HTTP 接口（只读，允许 `GET` / `OPTIONS`）

| 路径 | 方式 | 用途 |
|---|---|---|
| `GET /api/state` | JSON 轮询 | 返回当前合并后的完整遥测快照（距离、IMU、门状态、刷卡、帧计数） |
| `GET /api/events` | SSE 事件流 | 订阅具名事件 `telemetry` 实时推送快照；每 15 秒发送 `heartbeat` 保活 |

### 命令行参数

- `--demo`：启用内置模拟数据（无需开发板）。
- `--port COMx`：指定实际串口（与 `--demo` 二选一；端口不可通过 HTTP 动态切换）。
- `--list`：枚举本机可用串口后退出。
- `--origin http://localhost:5173`：配置允许跨域访问的浏览器来源（`localhost` 与 `127.0.0.1` 需严格匹配）。

## 四、构建、运行与测试

```powershell
Set-Location desktop/backend
npm.cmd ci
npm.cmd run build

# 1. 无硬件模拟启动（供本地 Web 端 http://localhost:5173 接入）
npm.cmd start -- --demo --origin http://localhost:5173

# 2. 枚举串口并连接实机（替换实际 COM 号）
npm.cmd start -- --list
npm.cmd start -- --port COM5 --origin http://localhost:5173

# 3. 跑完整单元测试
npm.cmd test
```

验证接口是否正常：

```powershell
(Invoke-RestMethod http://127.0.0.1:8787/api/state).range
curl.exe -N --max-time 3 http://127.0.0.1:8787/api/events
```

## 五、常见问题速查

| 现象 | 排查点 |
|---|---|
| `403 origin_not_allowed` | 核对 `--origin` 与浏览器地址栏的协议、主机名、端口是否完全一致 |
| `/api/state` 正常但网页无刷新 | 确认网页切到「后端 SSE」模式且 Origin 已放行 |
| `connected` 为真但帧数不变 | 确认板端烧录的是二进制目标（`115200 8N1`）且 PA9 接线正确 |
