# Node 后端｜把一个串口分给多个窗口

[GitHub 源码总索引](https://github.com/MinMie998/HomeGuard/tree/main/desktop) · [上位机选型](./desktop.md) · [通信协议](./protocol.md)

[启动与参数](https://github.com/MinMie998/HomeGuard/blob/5b11989809af6e2cebaa71ef9efc56d02edf29e6/desktop/backend/src/server.ts#L20-L62) · [串口重连](https://github.com/MinMie998/HomeGuard/blob/5b11989809af6e2cebaa71ef9efc56d02edf29e6/desktop/backend/src/source.ts#L63-L84) · [帧解码](https://github.com/MinMie998/HomeGuard/blob/5b11989809af6e2cebaa71ef9efc56d02edf29e6/desktop/backend/src/protocol.ts#L219-L268) · [快照类型](https://github.com/MinMie998/HomeGuard/blob/5b11989809af6e2cebaa71ef9efc56d02edf29e6/desktop/backend/src/telemetry.ts#L26-L48) · [HTTP 路由](https://github.com/MinMie998/HomeGuard/blob/5b11989809af6e2cebaa71ef9efc56d02edf29e6/desktop/backend/src/http.ts#L46-L75) · [完整字段说明](https://github.com/MinMie998/HomeGuard/blob/main/docs/BACKEND_HANDOFF.md)

![Node 后端串口到浏览器的路径](./images/api.svg)

## 先跑一个没有硬件的后端

推荐 Node 24。PowerShell 窗口 A 在仓库根目录执行 `.\desktop\frontend\start_ui.bat`。窗口 B 执行下面的命令。打开本地网页，选后端 SSE，填 `http://127.0.0.1:8787`。

```powershell
Set-Location desktop/backend
npm.cmd ci
npm.cmd run build
npm.cmd start -- --demo --origin http://localhost:5173
```

在另一个终端检查两种读取方式。第一条看最新距离，第二条看连续推送。curl 约 3 秒后主动超时结束，观察前面是否已有 telemetry 事件。

```powershell
(Invoke-RestMethod http://127.0.0.1:8787/api/state).range
curl.exe -N --max-time 3 http://127.0.0.1:8787/api/events
```

切换真机前按 Ctrl+C 停掉模拟进程。在 desktop/backend 先运行 `npm.cmd start -- --list` 枚举端口，再用 `npm.cmd start -- --port COM5 --origin http://localhost:5173` 启动。替换实际端口。程序要求 --demo 和 --port 二选一。端口与模式通过启动参数决定，没有 HTTP 切换串口接口。

## 谁负责处理半帧和坏帧？

[串口事件](https://github.com/MinMie998/HomeGuard/blob/5b11989809af6e2cebaa71ef9efc56d02edf29e6/desktop/backend/src/source.ts#L9-L54)把二进制块送到 [TelemetryStore.push](https://github.com/MinMie998/HomeGuard/blob/5b11989809af6e2cebaa71ef9efc56d02edf29e6/desktop/backend/src/telemetry.ts#L97-L112)。在 [FrameDecoder.push](https://github.com/MinMie998/HomeGuard/blob/5b11989809af6e2cebaa71ef9efc56d02edf29e6/desktop/backend/src/protocol.ts#L219-L268) 内，先拼旧尾部和新字节，找 A5 5A，检查版本、长度、CRC。以下截取自校验失败分支。

```ts
if (invalidHeader || view.getUint16(crcOffset, true) !==
    crc16CcittFalse(bytes.subarray(offset + 2, crcOffset))) {
  this.badFrames++;
  this.discardedBytes++;
  offset++;
  continue;
}
```

不够长就等待。只有确认帧头非法或 CRC 不对时才向后滑一个字节，因为错误的长度可能把下一帧的帧头也包进来。`badFrames` 是解析失败次数，`discardedBytes` 是放弃的字节数，不能直接当无线丢包率。串口关闭时 [startSerial](https://github.com/MinMie998/HomeGuard/blob/5b11989809af6e2cebaa71ef9efc56d02edf29e6/desktop/backend/src/source.ts#L63-L84) 等待约 1 秒，再尝试打开原来的路径。

## 业务字段在哪里生成？

[06 消息解析](https://github.com/MinMie998/HomeGuard/blob/5b11989809af6e2cebaa71ef9efc56d02edf29e6/desktop/backend/src/protocol.ts#L175-L188) 把三个字节拆成几个独立字段。例子 `01 01 00` 表示关闭、近距告警、剩余授权 0 秒。即使门关着，红灯也可以亮。

```ts
const door = data.getUint8(0), flags = data.getUint8(1), seconds = data.getUint8(2);
const doorState = (["unknown", "closed", "authorized", "forced"] as const)[door];
if (!doorState || flags > 31 || seconds > 4) return null;
```

[按消息类型合并](https://github.com/MinMie998/HomeGuard/blob/5b11989809af6e2cebaa71ef9efc56d02edf29e6/desktop/backend/src/telemetry.ts#L105-L161) 为每个字段保留自己的序号、板端毫秒和电脑接收时间。以下为 **测试数据的部分字段**，省略时间和其他对象。demo 模式不保证产生门禁帧。

```json
{
  "range": {"sequence":1,"uptimeMs":1100,"status":"valid","distanceMm":123},
  "security": {"sequence":2,"uptimeMs":1200,"doorState":"closed","nearAlarm":true,
    "doorAlarm":false,"buzzerActive":false,"needsReference":false,
    "rfidOnline":false,"authorizationSeconds":0}
}
```

## 为什么打开网页就能看到数据？

[subscribe](https://github.com/MinMie998/HomeGuard/blob/5b11989809af6e2cebaa71ef9efc56d02edf29e6/desktop/backend/src/telemetry.ts#L72-L81) 注册后立即回调当前快照。[streamSnapshots](https://github.com/MinMie998/HomeGuard/blob/5b11989809af6e2cebaa71ef9efc56d02edf29e6/desktop/backend/src/http.ts#L13-L44) 将快照编码为具名 SSE 事件，浏览器使用 [eventSource.addEventListener](https://github.com/MinMie998/HomeGuard/blob/5b11989809af6e2cebaa71ef9efc56d02edf29e6/desktop/frontend/js/transport.js#L454-L482) 接收。前端没有必要先请求 state 再创建第二条连接。

```js
const events = new EventSource("http://127.0.0.1:8787/api/events")
events.addEventListener("telemetry", e => {
  const s = JSON.parse(e.data)
  console.log(s.revision, s.range?.distanceMm, s.security?.doorState)
})
// 在已允许的本地网页运行，结束时执行 events.close()
```

慢客户端写入受阻时，pending 仅保留最新快照，等 drain 再发送。15 秒一次的 heartbeat 证明连接尚在，不能证明传感器有更新。检查 lastFrame.receivedAt 与字段自身序号。

| 现象 | 第一处检查 |
|---|---|
| 403 origin_not_allowed | --origin 和前端协议、主机、端口是否一致，localhost 与 127.0.0.1 不相同 |
| /api/state 能读，网页没更新 | 确认选了后端 SSE、监听 telemetry、浏览器来源获准 |
| connected 为真，frames 不变 | 串口已打开，先查是否为二进制、115200 8N1，有没有实际字节 |
| 有距离但 security 为 null | 单独核对固件是否发送 06，缺字段不能当作“已关门” |

后端本地只读，允许 GET 和 OPTIONS。没有用户名密码登录，Origin 检查不能替代身份认证。运行 `npm.cmd test`，见 [telemetry.test.mjs](https://github.com/MinMie998/HomeGuard/blob/5b11989809af6e2cebaa71ef9efc56d02edf29e6/desktop/backend/test/telemetry.test.mjs) 与 [walkthrough.test.mjs](https://github.com/MinMie998/HomeGuard/blob/5b11989809af6e2cebaa71ef9efc56d02edf29e6/desktop/backend/test/walkthrough.test.mjs)。
