# HomeGuard 上位机通讯对接

Vue 3、Vite 和 TypeScript 前端可以通过 Web Serial 直接接收固件，也可以订阅本机 Node.js 后端。同一个 TypeScript 解码器用于两种接法。请给实体板烧录 Keil 的 `HomeGuard_F429_Binary` 目标。串口助手、浏览器和后端应轮流打开同一 COM 口。

[单片机串口协议](../../stm32/Projects/HomeGuard_F429/Comm/PROTOCOL.md) · [API 与类型定义](src/telemetry.ts)

## Chrome／Edge 直连

把 `src/protocol.ts`、`src/telemetry.ts`、`src/web-serial.ts` 和 `src/index.ts` 复制到前端的 `src/telemetry/`。这四个文件可在浏览器运行。开发时通过 Vite 的 localhost 页面打开，并从「连接串口」按钮直接触发 `connectWebSerial()`。浏览器会弹出端口选择框。销毁组件或切换数据源时，取消订阅并调用 `disconnect()`。 [Chrome Web Serial 指南](https://developer.chrome.com/docs/capabilities/serial)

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

把 `onSnapshot` 的数据赋给 Vue 的 `shallowRef<TelemetrySnapshot | null>` 即可。连接按钮在选择端口和连接期间应防止重复点击；端口选择取消或打开失败会以 Promise 拒绝返回。

## 本地后端

在本目录使用 Node.js 20 或更新版。默认监听 `127.0.0.1:8787`。`COM8` 是示例，以 `--list` 结果为准。

```powershell
npm ci
npm run build
npm start -- --list
npm start -- --port COM8 --origin http://localhost:5173
```

前端没有开发板时，启动下列演示源。演示的二进制数据经过与实际串口相同的解码器。

```powershell
npm start -- --demo --origin http://localhost:5173
```

若 Vite 页面使用 `http://127.0.0.1:5173`，将 `--origin` 改为该地址。可重复指定 `--origin` 允许多个来源。后端串口断开时会尝试重新打开同一个 COM 口。 [Node SerialPort 文档](https://serialport.io/docs/api-serialport/)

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

`range` 和 `imu` 各自带 `sequence`、`uptimeMs` 和 `receivedAt`。绘图时按每个样本自己的序号去重。SSE 是最新状态推送，慢客户端会收到当时最新的快照。前端按 60 FPS 绘制时可在收到的新角度之间插值。开机事件会清空上一次的传感器快照；如果后端在板子开机后才连上，部分启动状态可能保持 `null`，后续测距和 IMU 数据仍会更新。串口断开时快照保留最后一次读数，状态栏可用 `connection.connected` 标记离线。

## 自检

运行 `npm test` 检查固件帧、拆包及 CRC 错误恢复、串口重连、Web Serial 适配器和 HTTP／SSE。
