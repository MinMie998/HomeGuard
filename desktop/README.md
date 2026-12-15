# HomeGuard 电脑端｜源码导航

[在线沙盒](https://minmie998.github.io/HomeGuard/demo/index.html) · [按场景选工具](../website/pages/desktop.md) · [交接协议](../docs/BACKEND_HANDOFF.md) · [统一测试向量](backend/test/walkthrough.test.mjs)

| 工具与教程 | 输入 | GitHub · 从输入跟到画面 | 入口与构建 |
|---|---|---|---|
| [C# 监视器](../website/pages/monitor.md) | HG1 文本 | [分行](https://github.com/MinMie998/HomeGuard/blob/5b11989809af6e2cebaa71ef9efc56d02edf29e6/desktop/monitor/Monitor.cs#L99-L108) → [校验字段](https://github.com/MinMie998/HomeGuard/blob/5b11989809af6e2cebaa71ef9efc56d02edf29e6/desktop/monitor/Monitor.cs#L14-L23) → [绘制窗口](https://github.com/MinMie998/HomeGuard/blob/5b11989809af6e2cebaa71ef9efc56d02edf29e6/desktop/monitor/Monitor.cs#L121-L159) | [build.ps1](https://github.com/MinMie998/HomeGuard/blob/5b11989809af6e2cebaa71ef9efc56d02edf29e6/desktop/monitor/build.ps1) · [sample.txt](https://github.com/MinMie998/HomeGuard/blob/5b11989809af6e2cebaa71ef9efc56d02edf29e6/desktop/monitor/sample.txt) |
| [Web 图形端](../website/pages/web.md) | 沙盒 / v1 / SSE | [串口拆帧](https://github.com/MinMie998/HomeGuard/blob/5b11989809af6e2cebaa71ef9efc56d02edf29e6/desktop/frontend/js/transport.js#L188-L250) → [同步状态](https://github.com/MinMie998/HomeGuard/blob/5b11989809af6e2cebaa71ef9efc56d02edf29e6/desktop/frontend/js/store.js#L493-L565) → [逐帧绘制](https://github.com/MinMie998/HomeGuard/blob/5b11989809af6e2cebaa71ef9efc56d02edf29e6/desktop/frontend/js/app.js#L746-L767) | [start_ui.bat](https://github.com/MinMie998/HomeGuard/blob/5b11989809af6e2cebaa71ef9efc56d02edf29e6/desktop/frontend/start_ui.bat) · [index.html](https://github.com/MinMie998/HomeGuard/blob/5b11989809af6e2cebaa71ef9efc56d02edf29e6/desktop/frontend/index.html) |
| [Node 后端](../website/pages/backend.md) | v1 → HTTP / SSE | [串口重连](https://github.com/MinMie998/HomeGuard/blob/5b11989809af6e2cebaa71ef9efc56d02edf29e6/desktop/backend/src/source.ts#L63-L84) → [校验帧](https://github.com/MinMie998/HomeGuard/blob/5b11989809af6e2cebaa71ef9efc56d02edf29e6/desktop/backend/src/protocol.ts#L219-L268) → [合并](https://github.com/MinMie998/HomeGuard/blob/5b11989809af6e2cebaa71ef9efc56d02edf29e6/desktop/backend/src/telemetry.ts#L97-L161) → [推送](https://github.com/MinMie998/HomeGuard/blob/5b11989809af6e2cebaa71ef9efc56d02edf29e6/desktop/backend/src/http.ts#L13-L44) | [server.ts](https://github.com/MinMie998/HomeGuard/blob/5b11989809af6e2cebaa71ef9efc56d02edf29e6/desktop/backend/src/server.ts) · [package.json](https://github.com/MinMie998/HomeGuard/blob/5b11989809af6e2cebaa71ef9efc56d02edf29e6/desktop/backend/package.json) |
| [彩色终端](../website/pages/terminal.md) | v1 / HTTP / RTT / JSONL | [输入](https://github.com/MinMie998/HomeGuard/blob/5b11989809af6e2cebaa71ef9efc56d02edf29e6/desktop/backend/src/cli/inputs.ts#L12-L36) → [录制](https://github.com/MinMie998/HomeGuard/blob/5b11989809af6e2cebaa71ef9efc56d02edf29e6/desktop/backend/src/cli/main.ts#L116-L140) → [统计](https://github.com/MinMie998/HomeGuard/blob/5b11989809af6e2cebaa71ef9efc56d02edf29e6/desktop/backend/src/cli/model.ts#L138-L188) → [显示](https://github.com/MinMie998/HomeGuard/blob/5b11989809af6e2cebaa71ef9efc56d02edf29e6/desktop/backend/src/cli/view.ts#L59-L88) | [HomeGuard.cmd](https://github.com/MinMie998/HomeGuard/blob/5b11989809af6e2cebaa71ef9efc56d02edf29e6/desktop/HomeGuard.cmd) · [build.mjs](https://github.com/MinMie998/HomeGuard/blob/5b11989809af6e2cebaa71ef9efc56d02edf29e6/desktop/backend/packaging/build.mjs) |

## 想改什么？

| 需求 | 先看这里 |
|---|---|
| 串口找不到、接收半行或乱码 | [C# 枚举到分行](https://github.com/MinMie998/HomeGuard/blob/5b11989809af6e2cebaa71ef9efc56d02edf29e6/desktop/monitor/Monitor.cs#L78-L108) · [Node 重连](https://github.com/MinMie998/HomeGuard/blob/5b11989809af6e2cebaa71ef9efc56d02edf29e6/desktop/backend/src/source.ts#L63-L84) · [Web Serial](https://github.com/MinMie998/HomeGuard/blob/5b11989809af6e2cebaa71ef9efc56d02edf29e6/desktop/frontend/js/transport.js#L490-L570) |
| CRC 或拆包有问题 | [TypeScript 解码](https://github.com/MinMie998/HomeGuard/blob/5b11989809af6e2cebaa71ef9efc56d02edf29e6/desktop/backend/src/protocol.ts#L219-L268) · [浏览器解码](https://github.com/MinMie998/HomeGuard/blob/5b11989809af6e2cebaa71ef9efc56d02edf29e6/desktop/frontend/js/transport.js#L188-L250) · [共同测试](https://github.com/MinMie998/HomeGuard/blob/5b11989809af6e2cebaa71ef9efc56d02edf29e6/desktop/backend/test/walkthrough.test.mjs#L1-L58) |
| 修改近距判断显示或 IMU | [状态](https://github.com/MinMie998/HomeGuard/blob/5b11989809af6e2cebaa71ef9efc56d02edf29e6/desktop/frontend/js/store.js#L493-L596) · [雷达](https://github.com/MinMie998/HomeGuard/blob/5b11989809af6e2cebaa71ef9efc56d02edf29e6/desktop/frontend/js/radar25d.js#L211-L245) · [姿态投影](https://github.com/MinMie998/HomeGuard/blob/5b11989809af6e2cebaa71ef9efc56d02edf29e6/desktop/frontend/js/imu3d.js#L81-L110) · [示波器](https://github.com/MinMie998/HomeGuard/blob/5b11989809af6e2cebaa71ef9efc56d02edf29e6/desktop/frontend/js/charts.js#L215-L246) |
| 页面已连接但读数不变 | [SSE 推送](https://github.com/MinMie998/HomeGuard/blob/5b11989809af6e2cebaa71ef9efc56d02edf29e6/desktop/backend/src/http.ts#L13-L44) · [订阅](https://github.com/MinMie998/HomeGuard/blob/5b11989809af6e2cebaa71ef9efc56d02edf29e6/desktop/frontend/js/transport.js#L454-L482) · [距离文本](https://github.com/MinMie998/HomeGuard/blob/5b11989809af6e2cebaa71ef9efc56d02edf29e6/desktop/frontend/js/app.js#L623-L635) |
| 换快捷键、主题、录制逻辑 | [按键](https://github.com/MinMie998/HomeGuard/blob/5b11989809af6e2cebaa71ef9efc56d02edf29e6/desktop/backend/src/cli/main.ts#L148-L168) · [颜色](https://github.com/MinMie998/HomeGuard/blob/5b11989809af6e2cebaa71ef9efc56d02edf29e6/desktop/backend/src/cli/view.ts#L20-L50) · [录制](https://github.com/MinMie998/HomeGuard/blob/5b11989809af6e2cebaa71ef9efc56d02edf29e6/desktop/backend/src/cli/main.ts#L116-L127) · [回放](https://github.com/MinMie998/HomeGuard/blob/5b11989809af6e2cebaa71ef9efc56d02edf29e6/desktop/backend/src/cli/main.ts#L182-L201) |

## 本机三步验证

从仓库根目录执行。Node.js 建议 24，Windows PowerShell 可用 npm.cmd。C# 另需 .NET Framework 4.x。

```powershell
node --test tests/host_ui.test.mjs
Set-Location desktop/backend
npm.cmd ci
npm.cmd test
npm.cmd run tui -- demo-rtt --record --duration 5
```

C# 的 [离线回放](../website/pages/monitor.md) 不需要 Node。请先确认实际固件输出 HG1，旧文本固件仅有普通日志时窗口会等待。接板前请区分软件支持的字段和固件实际发送的字段。

上方源码链接固定到 [5b11989](https://github.com/MinMie998/HomeGuard/commit/5b11989809af6e2cebaa71ef9efc56d02edf29e6)。最新源文件见 [监视器](monitor/)、[网页](frontend/)、[后端](backend/src/)、[终端](backend/src/cli/)。
