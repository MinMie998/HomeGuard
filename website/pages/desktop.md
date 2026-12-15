# 上位机源码导航

**先看板子正在发什么。** 如果串口助手能读到以 HG1 开头的行，用 C#。如果数据头是 A5 5A，用 Web Serial、终端的 serial 模式或 Node 后端。只有开机日志时，先确认固件支持哪一种格式。

[GitHub · 打开 desktop](https://github.com/MinMie998/HomeGuard/tree/main/desktop)　·　[源码快照](https://github.com/MinMie998/HomeGuard/tree/5b11989809af6e2cebaa71ef9efc56d02edf29e6/desktop)　·　<a href="./demo/index.html" target="_blank" rel="noopener">网页沙盒 ↗</a>

## 源码快速跳转

点击工具名看编译教程，点击中间的处理步骤直接定位 GitHub 对应行。以下链接固定在同一个源代码版本，后续分支改动不会挪动行号。

| 工具与教程 | 输入 | GitHub · 从输入跟到画面 | 入口与构建 |
|---|---|---|---|
| [C# 监视器](./monitor.md) | HG1 文本 | [分行](https://github.com/MinMie998/HomeGuard/blob/5b11989809af6e2cebaa71ef9efc56d02edf29e6/desktop/monitor/Monitor.cs#L99-L108) → [校验字段](https://github.com/MinMie998/HomeGuard/blob/5b11989809af6e2cebaa71ef9efc56d02edf29e6/desktop/monitor/Monitor.cs#L14-L23) → [绘制窗口](https://github.com/MinMie998/HomeGuard/blob/5b11989809af6e2cebaa71ef9efc56d02edf29e6/desktop/monitor/Monitor.cs#L121-L159) | [build.ps1](https://github.com/MinMie998/HomeGuard/blob/5b11989809af6e2cebaa71ef9efc56d02edf29e6/desktop/monitor/build.ps1) · [sample.txt](https://github.com/MinMie998/HomeGuard/blob/5b11989809af6e2cebaa71ef9efc56d02edf29e6/desktop/monitor/sample.txt) |
| [Web 图形端](./web.md) | 沙盒 / v1 / SSE | [串口拆帧](https://github.com/MinMie998/HomeGuard/blob/5b11989809af6e2cebaa71ef9efc56d02edf29e6/desktop/frontend/js/transport.js#L188-L250) → [同步状态](https://github.com/MinMie998/HomeGuard/blob/5b11989809af6e2cebaa71ef9efc56d02edf29e6/desktop/frontend/js/store.js#L493-L565) → [逐帧绘制](https://github.com/MinMie998/HomeGuard/blob/5b11989809af6e2cebaa71ef9efc56d02edf29e6/desktop/frontend/js/app.js#L746-L767) | [start_ui.bat](https://github.com/MinMie998/HomeGuard/blob/5b11989809af6e2cebaa71ef9efc56d02edf29e6/desktop/frontend/start_ui.bat) · [index.html](https://github.com/MinMie998/HomeGuard/blob/5b11989809af6e2cebaa71ef9efc56d02edf29e6/desktop/frontend/index.html) |
| [Node 后端](./backend.md) | v1 → HTTP / SSE | [串口重连](https://github.com/MinMie998/HomeGuard/blob/5b11989809af6e2cebaa71ef9efc56d02edf29e6/desktop/backend/src/source.ts#L63-L84) → [校验帧](https://github.com/MinMie998/HomeGuard/blob/5b11989809af6e2cebaa71ef9efc56d02edf29e6/desktop/backend/src/protocol.ts#L219-L268) → [合并](https://github.com/MinMie998/HomeGuard/blob/5b11989809af6e2cebaa71ef9efc56d02edf29e6/desktop/backend/src/telemetry.ts#L97-L161) → [推送](https://github.com/MinMie998/HomeGuard/blob/5b11989809af6e2cebaa71ef9efc56d02edf29e6/desktop/backend/src/http.ts#L13-L44) | [server.ts](https://github.com/MinMie998/HomeGuard/blob/5b11989809af6e2cebaa71ef9efc56d02edf29e6/desktop/backend/src/server.ts) · [package.json](https://github.com/MinMie998/HomeGuard/blob/5b11989809af6e2cebaa71ef9efc56d02edf29e6/desktop/backend/package.json) |
| [彩色终端](./terminal.md) | v1 / HTTP / RTT / JSONL | [输入](https://github.com/MinMie998/HomeGuard/blob/5b11989809af6e2cebaa71ef9efc56d02edf29e6/desktop/backend/src/cli/inputs.ts#L12-L36) → [录制](https://github.com/MinMie998/HomeGuard/blob/5b11989809af6e2cebaa71ef9efc56d02edf29e6/desktop/backend/src/cli/main.ts#L116-L140) → [统计](https://github.com/MinMie998/HomeGuard/blob/5b11989809af6e2cebaa71ef9efc56d02edf29e6/desktop/backend/src/cli/model.ts#L138-L188) → [显示](https://github.com/MinMie998/HomeGuard/blob/5b11989809af6e2cebaa71ef9efc56d02edf29e6/desktop/backend/src/cli/view.ts#L59-L88) | [HomeGuard.cmd](https://github.com/MinMie998/HomeGuard/blob/5b11989809af6e2cebaa71ef9efc56d02edf29e6/desktop/HomeGuard.cmd) · [build.mjs](https://github.com/MinMie998/HomeGuard/blob/5b11989809af6e2cebaa71ef9efc56d02edf29e6/desktop/backend/packaging/build.mjs) |

## 沿着 123 mm 读一次代码

把一个挡板放在 12.3 cm 处。假设此时门处于关闭状态，近距红灯亮，蜂鸣器没有响。三款工具显示的是同一场景，但各自拿到的数据粒度不同。

**文本端** 收到一整行。监视器提取第一个整数 123，显示时除以 10。标志值 1 的最低位告诉它近距告警成立。

```text
HG1,123,2,3,1,1,0,0
```

**二进制端** 至少用两帧描述这里的距离与门状态。下面是构造的测试向量，可以在 [测试源文件](https://github.com/MinMie998/HomeGuard/blob/5b11989809af6e2cebaa71ef9efc56d02edf29e6/desktop/backend/test/walkthrough.test.mjs#L7-L11) 中找到。转角另由 03 帧给出，这两帧不能还原角度或静音位。

```text
A5 5A 01 02 03 01 00 4C 04 00 00 00 7B 00 56 20
A5 5A 01 06 03 02 00 B0 04 00 00 01 01 00 04 F1
```

| 偏移 | 第一帧 | 第二帧 | 怎么读 |
|---|---|---|---|
| 3 | 02 | 06 | 测距、安防 |
| 5–6 | 01 00 | 02 00 | 小端序号 1、2 |
| 7–10 | 4C 04 00 00 | B0 04 00 00 | 设备运行到 1100、1200 ms |
| 11–13 | 00 7B 00 | 01 01 00 | 有效、123 mm；门关、近距标志、授权 0 秒 |
| 14–15 | 56 20 | 04 F1 | CRC 分别为 0x2056 和 0xF104 |

**上位机该怎么组合？** 第一帧到了，先更新距离。第二帧晚了 100 ms，只更新门状态和标志。如果把最新帧当成整个屏幕，第二帧就会擦掉刚画出来的距离。这正是 [TelemetryStore 按类型更新](https://github.com/MinMie998/HomeGuard/blob/5b11989809af6e2cebaa71ef9efc56d02edf29e6/desktop/backend/src/telemetry.ts#L108-L134) 的用途。

![网页沙盒运行画面](./images/web.png)

## 无硬件复现

在仓库根目录打开 PowerShell。先准备 Node.js 24 和 npm。命令从锁文件安装依赖，在本机构建后加载真正的网页解码器、后端和终端渲染器。

```powershell
Set-Location desktop/backend
npm.cmd ci
npm.cmd run build
node --test test/walkthrough.test.mjs
```

测试名称以 `123 mm walkthrough` 开头。它把测距帧在第 8 字节后切开，第二次再把余下字节和安防帧拼起来。接着输入无回波、校验损坏的刷卡帧以及完整的新帧。通过时说明两套解码器能恢复同步，终端确实渲染过 12.3 cm。C# 有独立的 [样例回放](./monitor.md)，网页实际渲染可按 [开发者工具实验](./web.md) 检查。

## 想改一处功能，先打开哪个文件？

| 目标 | 改动入口 | 验证办法 |
|---|---|---|
| 距离保留两位小数 | [窗口](https://github.com/MinMie998/HomeGuard/blob/5b11989809af6e2cebaa71ef9efc56d02edf29e6/desktop/monitor/Monitor.cs#L145-L146)、[网页](https://github.com/MinMie998/HomeGuard/blob/5b11989809af6e2cebaa71ef9efc56d02edf29e6/desktop/frontend/js/app.js#L623-L632)、[终端](https://github.com/MinMie998/HomeGuard/blob/5b11989809af6e2cebaa71ef9efc56d02edf29e6/desktop/backend/src/cli/view.ts#L79-L82) | 只改格式化，协议仍用 mm，不会增加测量精度 |
| 调整雷达或 3D 视角 | [雷达](https://github.com/MinMie998/HomeGuard/blob/5b11989809af6e2cebaa71ef9efc56d02edf29e6/desktop/frontend/js/radar25d.js#L211-L230)、[视角与投影](https://github.com/MinMie998/HomeGuard/blob/5b11989809af6e2cebaa71ef9efc56d02edf29e6/desktop/frontend/js/imu3d.js#L93-L110) | 同一段模拟数据下比较图形，检查数字没有改变 |
| 图表断线后错误地掉到 0 | [采样入历史](https://github.com/MinMie998/HomeGuard/blob/5b11989809af6e2cebaa71ef9efc56d02edf29e6/desktop/frontend/js/store.js#L547-L566)、[波形绘制](https://github.com/MinMie998/HomeGuard/blob/5b11989809af6e2cebaa71ef9efc56d02edf29e6/desktop/frontend/js/charts.js#L215-L240) | 对照有效零值、无回波和没有第一帧三种状态 |
| 改 F8 标记时间窗 | [标记前](https://github.com/MinMie998/HomeGuard/blob/5b11989809af6e2cebaa71ef9efc56d02edf29e6/desktop/backend/src/cli/model.ts#L138-L150)、[标记后](https://github.com/MinMie998/HomeGuard/blob/5b11989809af6e2cebaa71ef9efc56d02edf29e6/desktop/backend/src/cli/model.ts#L190-L202) | 两边同时检查，运行 [tui.test.mjs](https://github.com/MinMie998/HomeGuard/blob/5b11989809af6e2cebaa71ef9efc56d02edf29e6/desktop/backend/test/tui.test.mjs) |
| 加一种消息类型 | [Node 类型表](https://github.com/MinMie998/HomeGuard/blob/5b11989809af6e2cebaa71ef9efc56d02edf29e6/desktop/backend/src/protocol.ts#L10-L18)、[浏览器类型表](https://github.com/MinMie998/HomeGuard/blob/5b11989809af6e2cebaa71ef9efc56d02edf29e6/desktop/frontend/js/transport.js#L12-L20)、[快照](https://github.com/MinMie998/HomeGuard/blob/5b11989809af6e2cebaa71ef9efc56d02edf29e6/desktop/backend/src/telemetry.ts#L97-L161) | 先写一条固定字节向量，再跑两端测试 |

## 多窗口同时观察

一个实际 COM 口一次只交给一个进程。需要两端同时看，让 [Node 后端](./backend.md) 打开串口，网页选后端 SSE，终端选菜单 5。单独启动两个模拟器时，它们各自生成数据，不要求数值同步。
