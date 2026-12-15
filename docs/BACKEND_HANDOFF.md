# HomeGuard 上位机后端交接文档

仓库内上位机位于 `desktop/frontend/`，由 HTML、CSS 和 JavaScript 组成。Node.js 后端提供 **只读遥测**，覆盖 HC-SR04、MPU6050、触摸校准和设备事件。页面支持本地沙盒、后端 SSE 和 Web Serial。板载 LCD 显示近距离和 IMU 破门告警，RTOS Release 扩展帧提供门禁和蜂鸣器状态。

## 1. 运行与接入方式

Windows 从仓库根目录运行 `.\desktop\frontend\start_ui.bat`，打开 `http://localhost:5173`。只看演示时选 **本地沙盒**。使用后端 SSE 时，在 `desktop/backend/` 用 Node.js 20 或更新版运行下方命令，再在前端数据源抽屉选 **后端 SSE** 并连接。

```powershell
npm.cmd ci
npm.cmd run build
npm.cmd start -- --demo --origin http://localhost:5173
```

| 接入方式 | 地址或入口 |
| --- | --- |
| HTTP 快照 | `GET http://127.0.0.1:8787/api/state` |
| SSE 实时推送 | `GET http://127.0.0.1:8787/api/events`，通过 `addEventListener("telemetry", ...)` 接收 |
| WebSocket / IPC | 当前无路径 |
| 浏览器串口直连 | Chrome／Edge 的 localhost 或 HTTPS 页面，从点击事件调用 `connectWebSerial()`，由用户授权端口 |

后端固定绑定 `127.0.0.1`，端口可用 `--http-port <端口>` 修改。HTTP 接口无应用层鉴权。同源可直接请求，跨源用可重复的 `--origin` 指定完整来源，例如 `http://localhost:5173` 和 `http://127.0.0.1:5173` 分别配置。来源未放行时返回 `403` 和 `{"error":"origin_not_allowed"}`。已知路径支持 `GET` 和 `OPTIONS`，预检成功为 `204`。

直连使用页面已有的 **浏览器直连**（Web Serial） 模式，传输代码在 `desktop/frontend/js/transport.js`。独立 TypeScript 应用可使用后端目录中的 Web Serial 适配器。 [现有页面传输代码](../desktop/frontend/js/transport.js) · [TypeScript 适配器](../desktop/backend/src/web-serial.ts)

## 2. 串口与设备管理接口

端口管理当前通过 **后端命令行或浏览器端口选择器**完成，HTTP 提供状态查询。后端与浏览器直连各自占用端口，同一 COM 口由串口助手、后端、浏览器中的一方打开。

| 操作 | 调用 | 返回或状态变化 |
| --- | --- | --- |
| 列出 COM 口 | `npm.cmd start -- --list` | 每行输出系统端口名和可选厂商，例如 `COM8  USB Serial Device`。空列表输出 `未检测到串口。`。这是终端文本 |
| 打开指定 COM 口 | `npm.cmd start -- --port COM8 --origin http://localhost:5173` | 进程启动后尝试打开端口。HTTP 可用后，以 `connection.connected` 与 `connection.error` 确认结果 |
| 断开或改用其他 COM 口 | 在运行终端按 `Ctrl+C`，再用新端口启动 | 进程关闭串口和 HTTP 服务。浏览器直连调用 `await connection.disconnect()` 释放端口，重新点击连接选口 |
| 查询当前连接和计数 | `GET /api/state`，或订阅 `/api/events` | 返回第三节所示完整快照。状态见 `connection`、`lastFrame`、`diagnostics` |

```powershell
curl.exe -s http://127.0.0.1:8787/api/state
```

串口打开失败时，实际快照中的 `connection` 形如 `{"source":"serial","port":"COM8","connected":false,"error":"Opening COM8: File not found"}`。这是字段摘录，错误文本由驱动和系统提供。浏览器直连时 `source` 为 `web_serial`，`port` 为 `null`，选口或打开失败通过 `connectWebSerial()` 的 Promise 拒绝返回。当前无 HTTP 端口列表、连接或断开接口。

**帧率与丢包**：服务未提供 `fps`、`packetLoss` 或丢包率字段。UI 可用滑动时间窗的 `diagnostics.frames` 增量除以经过秒数，得到接收帧率（帧/s）。`badFrames` 为坏帧候选计数，`discardedBytes` 为丢弃字节数。链路缺帧需要逐帧记录同一会话的 `sequence`，按 16 位回绕处理并在重连、设备重启时重置。SSE 是最新快照流，可能合并更新，快照间序号跳变无法用于确认串口丢包。

## 3. 实时遥测推送格式

### JSON 快照

`GET /api/state` 返回 JSON。SSE 连接后先发当前快照，再按状态更新推送。每条 SSE 的 `event` 为 `telemetry`，`id` 为快照 `revision`，`data` 是同形 JSON。空闲时每 15 秒发送一次 SSE 注释心跳。SSE 以最新快照为准，客户端较慢时可能跳过中间快照。

```ts
type Stamp = {
  sequence: number;   // MCU 全局帧序号，u16
  uptimeMs: number;   // MCU 发帧时的启动后毫秒数，u32
  receivedAt: string; // 主机接收时间，ISO 8601 UTC
};
type XYZ = { x: number; y: number; z: number };

type TelemetrySnapshot = {
  apiVersion: 1;
  protocolVersion: number; // 当前为 1
  revision: number;        // 快照更新次数，整数
  connection: {
    source: "serial" | "web_serial" | "demo";
    port: string | null;
    connected: boolean;
    error: string | null;
  };
  device: {
    ready: boolean | null;
    lcdReady: boolean | null;
    touchReady: boolean | null;
    imuStatus: "unknown" | "calibrating" | "ready" | "unavailable" | "needs_reference";
  };
  lastFrame: Stamp | null;
  security: (Stamp & {
    doorState: "unknown" | "closed" | "authorized" | "forced";
    nearAlarm: boolean; doorAlarm: boolean; buzzerActive: boolean;
    needsReference: boolean; rfidOnline: boolean; authorizationSeconds: number;
  }) | null;
  lastCard: (Stamp & { source: "physical" | "hce"; allowed: boolean;
    result: "denied" | "unknown" | "granted" | "no_reference" | "not_closed" | "alarm" }) | null;
  range: (Stamp & {
    status: "valid" | "no_echo" | "out_of_range";
    distanceMm: number | null; // u16 毫米，厘米显示时除以 10
  }) | null;
  imu: (Stamp & {
    calibrated: boolean;
    stationary: boolean | null;
    calibrationPercent: number; // 整数 0–100，单位 %
    accelRaw: XYZ;              // 每轴有符号 int16 原始计数，÷16384 得 g
    gyroRaw: XYZ;               // 每轴有符号 int16 原始计数，÷131 得 °/s
    anglesDeg: { roll: number; pitch: number; turn: number } | null; // 度
  }) | null;
  imuBias: (Stamp & { biasMdps: XYZ }) | null; // 每轴 int32，毫度每秒
  touchCalibration: (Stamp & {
    source: "default" | "measured";
    leftX: number;  // u16 触摸横坐标参考读数
    rightX: number; // u16 触摸横坐标参考读数
  }) | null;
  events: Array<Stamp & { code: number; name: string }>; // code 为 u8
  diagnostics: {
    frames: number;         // 合法 v1 帧数，含合法未知消息类型
    unknownFrames: number;  // CRC 合法但类型未知的帧数
    badFrames: number;      // 版本、长度、CRC 或负载校验失败计数
    discardedBytes: number; // 丢弃字节数
  }; // 均为会话程序生命周期内的累计整数，串口重连不清零
};
```

`null` 表示尚无可用值。启动事件未被接收到时，`ready`、`lcdReady`、`touchReady` 可能保持 `null`。IMU 校准中仍可上报原始轴数据，`anglesDeg` 和 `stationary` 为 `null`。`turn` 是相对零点的转角，固件在 ±180° 处回绕，可按实物安装方向映射到 Three.js。图表按各自样本的 `sequence` 和 `uptimeMs` 去重。HTTP 连接、串口打开、有效帧持续到达可分别显示。

| MCU 消息类型 | JSON 位置 | 发送时机 |
| --- | --- | --- |
| `0x01` 设备事件 | `events`、`device` | 启动、初始化、校准触发或故障。IMU 探测失败时约每秒重试，快照事件流合并持续重复的不可用事件 |
| `0x02` 测距 | `range` | 每次完成测距，约 120 ms 一次，约 8.3 Hz，含无效测量 |
| `0x03` IMU | `imu`、`device.imuStatus` | 读到有效样本时约 200 ms 一次，约 5 Hz，刚完成校准时可提前上报 |
| `0x04` IMU 零偏 | `imuBias` | 每轮零偏校准首次完成时 |
| `0x06` 安防 | `security` | 变化时及每秒一次，授权倒计时 0–4 秒 |
| `0x07` 刷卡 | `lastCard` | 每次读卡完成，保留最近一次 |
| `0x05` 触摸校准 | `touchCalibration` | 触摸初始化成功时发送默认值，完成实测校准后再发送 |
| 其他合法 v1 类型 | `diagnostics.unknownFrames` | 当前固件只发送上述五种。未知消息通过 CRC 后计数，负载不进入快照 |

`events` 保存最近 32 条设备事件。事件码与 `name` 全表如下。

| code | name | 含义 |
| --- | --- | --- |
| 1 | `boot` | MCU 启动 |
| 2 | `board_ready` | 初始化完成 |
| 3 | `tick_failed` | SysTick 初始化失败 |
| 4 | `lcd_ready` | LCD 就绪 |
| 5 | `touch_ready` | 触摸就绪 |
| 6 | `touch_failed` | 触摸初始化失败 |
| 7 | `imu_found` | 探测到 IMU，掉线重连后等待本地确认归零 |
| 8 | `imu_zero_requested` | 板上触屏请求 IMU 归零 |
| 9 | `imu_unavailable` | IMU 探测失败 |
| 10 | `imu_read_failed` | IMU 运行中读失败 |
| 11 | `clock_failed` | STM32 主时钟未切到 PLL，设备保持未就绪 |
| 其他 | `unknown` | 保留数值事件码 |

示例为演示模式在 IMU 完成校准后实际生成的完整快照。

```json
{
  "apiVersion": 1,
  "protocolVersion": 1,
  "revision": 37,
  "connection": {"source":"demo","port":null,"connected":true,"error":null},
  "device": {"ready":true,"lcdReady":true,"touchReady":true,"imuStatus":"ready"},
  "lastFrame": {"sequence":35,"uptimeMs":2239,"receivedAt":"2026-12-02T05:04:19.827Z"},
  "range": {"status":"valid","distanceMm":599,"sequence":35,"uptimeMs":2239,"receivedAt":"2026-12-02T05:04:19.827Z"},
  "imu": {
    "calibrated": true,
    "calibrationPercent": 100,
    "stationary": false,
    "accelRaw": {
      "x": 0,
      "y": 0,
      "z": 16384
    },
    "gyroRaw": {
      "x": 0,
      "y": 0,
      "z": 132
    },
    "anglesDeg": {
      "roll": 8.5,
      "pitch": -7,
      "turn": 53.8
    },
    "sequence": 34,
    "uptimeMs": 2224,
    "receivedAt": "2026-12-02T05:04:19.811Z"
  },
  "imuBias": {"biasMdps":{"x":0,"y":0,"z":0},"sequence":31,"uptimeMs":2023,"receivedAt":"2026-12-02T05:04:19.611Z"},
  "touchCalibration": {"source":"default","leftX":79,"rightX":160,"sequence":5,"uptimeMs":0,"receivedAt":"2026-12-02T05:04:17.588Z"},
  "events": [
    {"code":1,"name":"boot","sequence":0,"uptimeMs":0,"receivedAt":"2026-12-02T05:04:17.588Z"},
    {"code":4,"name":"lcd_ready","sequence":1,"uptimeMs":0,"receivedAt":"2026-12-02T05:04:17.588Z"},
    {"code":5,"name":"touch_ready","sequence":2,"uptimeMs":0,"receivedAt":"2026-12-02T05:04:17.588Z"},
    {"code":2,"name":"board_ready","sequence":3,"uptimeMs":0,"receivedAt":"2026-12-02T05:04:17.588Z"},
    {"code":7,"name":"imu_found","sequence":4,"uptimeMs":0,"receivedAt":"2026-12-02T05:04:17.588Z"}
  ],
  "diagnostics": {"badFrames":0,"discardedBytes":0,"frames":36,"unknownFrames":0}
}
```

### 浏览器直连的二进制帧

有对应实验固件时可选 `HomeGuard_RTOS_Release`，裸机对照选 `HomeGuard_LVGL_Binary`。USART1 为 **115200 8N1**，`PA9 TX` 接 **3.3 V USB 转串口模块的 RX**，两端共地。文本目标 `HomeGuard_LVGL` 用于串口助手。普通 LCD 的 `HomeGuard_F429_Binary` 也兼容 v1 帧。 [Keil 目标与固件路径](../stm32/Projects/HomeGuard_F429/README.md#lvgl-固件)

| 帧内偏移（十进制） | 类型 | 字段或值 |
| --- | --- | --- |
| 0–1 | 2 字节 | 帧头 `A5 5A` |
| 2 | u8 | 版本 `01` |
| 3 | u8 | CMD，取值见下表 |
| 4 | u8 | 负载长度 N，0–32 字节，总长 13 + N |
| 5–6 | u16 | 序号，开机第 0 帧为 0，65535 后回绕 |
| 7–10 | u32 | 启动后毫秒数，溢出回绕，SysTick 初始化前为 0 |
| 11 起 | N 字节 | 负载 |
| 11+N、12+N | u16 | CRC |

多字节字段为小端序，有符号数为二进制补码。下表偏移从整帧开头计算。

| CMD / N | 字段偏移与线协议类型 |
| --- | --- |
| `01` / 1 | `11 code:u8`，枚举见设备事件表 |
| `02` / 3 | `11 status:u8`，0 有效、1 无回波、2 超量程。 `12 distanceMm:u16`（mm），无效时为 0 |
| `03` / 26 | `11 flags:u8`，bit 0 已校准、bit 1 静止，可出现 `0/1/3`。 `12 calibrationPercent:u8`（0–100%）。 `13 ax`、`15 ay`、`17 az`、`19 gx`、`21 gy`、`23 gz` 均为 i16 原始计数。 `25 roll`、`29 pitch`、`33 turn` 均为 i32，单位 0.1°，转成度需除以 10，未校准填 0 |
| `04` / 12 | `11 x`、`15 y`、`19 z` 均为 i32 毫度每秒，除以 1000 得 °/s |
| `06` / 3 | `11 door:u8` 0 未知、1 关、2 授权开、3 未授权开。`12 flags:u8` bit 0–4 依次为近距告警、门告警、蜂鸣器输出、待归零、读卡器在线。`13 seconds:u8` 剩余 0–4 秒 |
| `07` / 2 | `11 source:u8` 1 实体、2 手机。`12 result:u8` 0 denied 卡片不在名单、1 unknown 旧固件仅确认命中名单、2 granted 本次已授权、3 no_reference 门状态未知、4 not_closed 门未关、5 alarm 告警未解除 |
| `05` / 5 | `11 source:u8`，0 默认、1 实测。 `12 leftX:u16`、`14 rightX:u16` 为触摸参考读数 |

校验为 CRC-16/CCITT-FALSE。覆盖偏移 2 至负载末尾，排除帧头及 CRC。多项式 `0x1021`、初值 `0xFFFF`、输入输出均不反射、输出异或 `0x0000`。`123456789` 的校验值为 `0x29B1`。帧头字节可能出现在帧内，按长度与 CRC 验证候选帧。以下是固件生成的序号 5、时间 120 ms、距离 286 mm 示例。

```text
A5 5A 01 02 03 05 00 78 00 00 00 00 1E 01 AD C6
```

[协议源文件](../stm32/Projects/HomeGuard_F429/Comm/PROTOCOL.md) · [快照类型与状态逻辑](../desktop/backend/src/telemetry.ts) · [TypeScript 解码器](../desktop/backend/src/protocol.ts)

## 4. 前端下发控制指令

当前下行控制命令和 ACK 均未实现，MCU 串口只发遥测，`PA10 RX` 预留。以下表格给出已有操作入口及可观察结果。HTTP 仅开放上一节所列的读取路径。

| 前端控件或操作 | 当前可用入口 | 请求与结果 |
| --- | --- | --- |
| IMU 归零 | 实际关门后，点 STM32 的 Sensors 页 **Confirm Closed & Zero**（普通 LCD 版为 **Closed? Zero**） | 本地触屏操作。有效时上报 `imu_zero_requested`，随后上报校准进度和零偏。前端按钮暂无控制请求 |
| 复位消警 | 关门后通过 STM32 安防页 **Clear** 清除破门告警 | 本地触屏操作，无串口控制请求或 ACK |
| 调整距离阈值／开门角度阈值 | 前端可保留本地设置 | 无设备读写或持久化接口。仅本地预览时，界面应明确提示 |
| 切换模拟模式 | 页面选 **本地沙盒**，或重启后端并改用 `--demo` 或 `--port <COM>` | 本地沙盒在浏览器生成。后端通过 `connection.source` 标识 `demo` 或 `serial` |
| 串口连接／断开 | Node 命令行或浏览器直连 | 见第二节。浏览器路径的打开和关闭返回 Promise |

对 `POST /api/state` 的请求返回 `405 {"error":"method_not_allowed"}`。请求不存在的路径，例如 `POST /api/imu/zero`，返回 `404 {"error":"not_found"}`。HTTP 失败体为 `{ error: string }`，其中已定义的值为 `method_not_allowed`、`not_found`、`origin_not_allowed`。

## 5. 状态判定归属说明

| 状态或算法 | 当前权威来源 | 前端取值方式 |
| --- | --- | --- |
| 超声波测量有效性、距离 | MCU 按回波时序判定，后端解码 | 直接使用 `range.status` 和 `range.distanceMm`。界面可显示距离刻度，超声波当前上报单个传感器方向的距离 |
| 姿态、零偏、静止与校准进度 | MCU 计算，后端解码及整理掉线状态 | 直接使用 `imu`、`imuBias` 和 `device.imuStatus` |
| 近距告警 | MCU 根据有效距离 ≤300 mm 判定 | `security.nearAlarm`。未使用 PIR，不推断人员身份 |
| RFID 与授权 | MCU 匹配名单，关门且无门告警时授予 4 秒单次开门权限 | `lastCard.allowed` 表示名单结果，`lastCard.result === "granted"` 才表示本次授权成功，`security.authorizationSeconds` 为权限剩余时间 |
| 门与告警 | MCU 在 15° 开门、8° 关门，按绝对值判定 | `security.doorState` 和 `doorAlarm` 分开显示。`needs_reference` 提示关门后手动归零 |
| 指示灯与蜂鸣器 | MCU 控制 | 红灯按两种告警的逻辑或推导，绿灯无独立遥测，`buzzerActive` 为采样时输出。间歇响铃模式由 `doorAlarm` 表示 |

旧固件无扩展时两个字段均为 `null`。新帧持续到达且安防状态超过 1500 ms 未更新时清空 `security`。浏览器额外检查接收时间。串口没有数据时，Node 快照可能保留末次数据，客户端应核对 `receivedAt`。刷卡和蜂鸣器为快照，慢客户端可能错过中间事件。

## 6. 异常与断线行为

| 情况 | 快照与恢复行为 |
| --- | --- |
| 串口拔出、无法打开或被占用 | Node 更新 `connection.connected=false` 和 `connection.error`，立即清空实时读数和就绪状态，保留历史事件与累计诊断。SSE 继续推送，Node 约每秒重试原端口。浏览器直连释放端口，重新连接时由用户选口 |
| MPU6050 掉线或探测失败 | `device.imuStatus="unavailable"`，`imu=null`、`imuBias=null`。事件为 `imu_read_failed` 或 `imu_unavailable`。持续不可用的重复探测事件合并。恢复后上报 `imu_found` 和原始采样。等待本地确认归零期间，上位机沿用 `calibrating`，`calibrationPercent=0`，`anglesDeg=null` |
| 超声波无回波或超量程 | 分别推送 `range.status="no_echo"` 或 `"out_of_range"`，`range.distanceMm=null`。这是测量状态，串口继续接收 |
| CRC、帧格式或负载校验失败 | 拒收坏帧，更新 `diagnostics.badFrames` 与相应的 `discardedBytes`，继续寻找帧头。保留上一次有效数据和时间。坏帧通过诊断计数呈现，无单独设备事件 |
| 串口已打开但无有效帧 | `connection.connected` 可为 `true`，`lastFrame` 仍为 `null` 或时间停滞。可用 `lastFrame.receivedAt` 显示等待数据或数据停更。排查固件是否为二进制目标及串口接线 |
| MCU 重启 | 收到 `boot` 后清空上次测距、IMU 和触摸校准快照。序号重新从 0 开始，累计诊断计数保留 |
| 无硬件测试或回放 | `--demo` 生成距离、无回波、IMU 校准进度和姿态，通过同一二进制解码链路发布，`connection.source="demo"`。当前无录制文件回放或导入接口 |

交接验证覆盖文本与二进制固件编译、固件帧与 TypeScript 解码、模拟串口重连、HTTP/SSE 和 Web Serial 适配器。对接时先用 `--demo` 验证界面，再用 `HomeGuard_LVGL_Binary` 连接实体板。实板串口联调待验证。 [跨端复验与源码索引](../desktop/README.md)
