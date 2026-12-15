# Node.js · 遥测后端

**TypeScript / Node.js / serialport / HTTP / SSE**。浏览器和终端同时读同一块板子时，由一个进程占用串口，其他客户端读这个进程的快照。

![后端从二进制串口到快照与事件流的路径](./images/api.svg)

## 搭建一条无硬件链路

先启动 [本地 Web](./web.md)，另开 PowerShell，从仓库根执行。使用 Node 20.3+。

```powershell
Set-Location desktop/backend
npm.cmd ci
npm.cmd run build
npm.cmd test
npm.cmd start -- --demo --origin http://localhost:5173
```

浏览器选后端 SSE，地址 `http://127.0.0.1:8787`。另开窗口运行 `Invoke-RestMethod http://127.0.0.1:8787/api/state`，观察连续请求的帧序号。切换实机时先 Ctrl+C 停掉模拟进程，再运行 `npm.cmd start -- --port COM5 --origin http://localhost:5173`，替换实际端口。

## 一条数据怎样到达页面

1. `src/server.ts` 读取启动参数，`source.ts` 连接模拟或串口输入。
2. `protocol.ts` 重组二进制帧并校验，`telemetry.ts` 更新最新有效状态。
3. `http.ts` 的 `GET /api/state` 返回 JSON 快照，`GET /api/events` 先给当前快照，后续推送名为 `telemetry` 的 SSE 事件。慢客户端可能只收到最新值。
4. 浏览器通过 `EventSource` 订阅。若能直接读 JSON 但页面空白，核对页面来源是否和 `--origin` 完全一致，尤其注意 localhost 与 127.0.0.1。

本服务用于本地联调。GitHub Pages 仅承载静态前端。
