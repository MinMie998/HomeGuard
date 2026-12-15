# HomeGuard 上位机通讯对接

[源码总索引](../README.md) · [从半帧到 SSE](../../website/pages/backend.md) · [终端源码说明](src/cli/README.md) · [跨端测试](test/walkthrough.test.mjs)

从仓库根目录运行 `.\desktop\frontend\start_ui.bat` 打开 `http://localhost:5173`。这套静态页面可选本地沙盒、Web Serial 或本机 Node.js 后端 SSE。实体板通常烧录 `HomeGuard_LVGL_Binary`。串口助手、浏览器和后端应轮流打开同一 COM 口。

[单片机串口协议](../../stm32/Projects/HomeGuard_F429/Comm/PROTOCOL.md) · [完整接口交接](../../docs/BACKEND_HANDOFF.md) · [API 与类型定义](src/telemetry.ts)

## Chrome／Edge 直连

仓库页面有 **浏览器直连**（Web Serial） 选项。按 **选择串口连接** 后，浏览器会弹出端口选择框。页面自身使用 JavaScript 实现 v1 解码。 [前端传输代码](../frontend/js/transport.js) · [Chrome Web Serial 指南](https://developer.chrome.com/docs/capabilities/serial)

另有一个 TypeScript 适配器供独立前端集成。以下示例假定已将 `src/protocol.ts`、`src/telemetry.ts`、`src/web-serial.ts` 和 `src/index.ts` 复制到目标项目的 `src/telemetry/`。从用户点击事件调用连接，切换数据源时清理订阅并断开。

```ts
import { connectWebSerial, hasWebSerial } from "./telemetry/index.js";
import type { TelemetrySnapshot } from "./telemetry/index.js";

async function connectFromClick(onSnapshot: (value: TelemetrySnapshot) => void) {
  if (!hasWebSerial()) throw new Error("当前浏览器不支持 Web Serial");
  const connection = await connectWebSerial();
  const unsubscribe = connection.store.subscribe(onSnapshot);
  return async () => {
    unsubscribe();
    await connection.disconnect();
  };
}
```

用 `onSnapshot` 更新前端状态。选口和连接期间限制重复点击，选择取消或打开失败时处理 Promise 拒绝。

## 本地后端

在本目录使用 Node.js 20 或更新版。默认监听 `127.0.0.1:8787`。`COM8` 是示例，以 `--list` 结果为准。

```powershell
npm.cmd ci
npm.cmd run build
npm.cmd start -- --list
npm.cmd start -- --port COM8 --origin http://localhost:5173
```

前端没有开发板时，启动下列演示源。演示的二进制数据经过与实际串口相同的解码器。

```powershell
npm.cmd start -- --demo --origin http://localhost:5173
```

如果自行托管的前端使用其他来源，将 `--origin` 设为页面的协议、主机和端口。可重复指定 `--origin`。后端串口断开后会尝试重新打开同一个 COM 口。 [Node SerialPort 文档](https://serialport.io/docs/api-serialport/)

| 接口 | 返回 |
| --- | --- |
| `GET /api/state` | 最新快照 JSON |
| `GET /api/events` | SSE。连接时先发当前快照，之后以名为 `telemetry` 的事件推送更新 |

```ts
import type { TelemetrySnapshot } from "./telemetry/index.js";

function subscribeBackend(onSnapshot: (snapshot: TelemetrySnapshot) => void) {
  const stream = new EventSource("http://127.0.0.1:8787/api/events");
  stream.addEventListener("telemetry", (event) => {
    const message = event as MessageEvent<string>;
    onSnapshot(JSON.parse(message.data) as TelemetrySnapshot);
  });
  return () => stream.close();
}
```

## 界面取值

| 字段 | 用途 |
| --- | --- |
| `connection.source`、`connection.connected`、`connection.error` | 标识数据来源、端口是否打开，以及打开或读取错误 |
| `lastFrame.receivedAt` | 最后一帧到达的 UTC 时间，可显示数据是否在更新。端口打开后如果一直没有有效帧，检查是否烧录了二进制固件 |
| `range.status`、`range.distanceMm` | 测距状态和最新距离。无效距离为 `null` |
| `device.imuStatus`、`imu.calibrationPercent` | IMU 检测和校准状态 |
| `imu.anglesDeg` | 校准后供 Three.js 使用的 `roll`、`pitch`、`turn`（度）。Three.js 旋转需要弧度 |
| `imu.accelRaw`、`imu.gyroRaw` | 两组三轴原始值，供波形图使用 |
| `imuBias.biasMdps`、`touchCalibration` | 零偏和触摸校准读数 |
| `events`、`diagnostics` | 最近 32 条设备事件，以及累计帧数、坏帧和丢弃字节数 |

`range` 和 `imu` 各自带 `sequence`、`uptimeMs` 和 `receivedAt`。绘图时按每个样本自己的序号去重。SSE 是最新状态推送，慢客户端会收到当时最新的快照。收到开机事件时清空上一次的传感器快照。后端若在板子开机后才连上，部分启动状态可能保持 `null`，后续测距和 IMU 数据仍会更新。串口断开时立即清空实时读数和设备就绪状态，保留历史事件与诊断累计值。

## 自检

在本目录运行 `npm.cmd test` 检查固件帧、CRC 错误恢复、模拟串口重连、Web Serial 适配器和 HTTP／SSE。在仓库根目录运行 `node --test tests/host_ui.test.mjs` 检查页面连接切换和断线处理。
