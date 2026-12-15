# 彩色终端｜录下来，再找卡顿发生在哪

[GitHub 源码总索引](https://github.com/MinMie998/HomeGuard/tree/main/desktop) · [上位机选型](./desktop.md) · [通信协议](./protocol.md)

[HomeGuard.cmd](https://github.com/MinMie998/HomeGuard/blob/5b11989809af6e2cebaa71ef9efc56d02edf29e6/desktop/HomeGuard.cmd) · [菜单](https://github.com/MinMie998/HomeGuard/blob/5b11989809af6e2cebaa71ef9efc56d02edf29e6/desktop/backend/src/cli/menu.ts#L186-L228) · [数据源](https://github.com/MinMie998/HomeGuard/blob/5b11989809af6e2cebaa71ef9efc56d02edf29e6/desktop/backend/src/cli/inputs.ts#L12-L113) · [主循环与快捷键](https://github.com/MinMie998/HomeGuard/blob/5b11989809af6e2cebaa71ef9efc56d02edf29e6/desktop/backend/src/cli/main.ts#L116-L168) · [统计](https://github.com/MinMie998/HomeGuard/blob/5b11989809af6e2cebaa71ef9efc56d02edf29e6/desktop/backend/src/cli/model.ts#L138-L220) · [界面](https://github.com/MinMie998/HomeGuard/blob/5b11989809af6e2cebaa71ef9efc56d02edf29e6/desktop/backend/src/cli/view.ts#L59-L88) · [打包](https://github.com/MinMie998/HomeGuard/blob/5b11989809af6e2cebaa71ef9efc56d02edf29e6/desktop/backend/packaging/build.mjs#L56-L75)

![彩色终端 demo 的 ANSI 输出排版](./images/terminal0.png)

## 先跑一次能得到已知结果的录制

Windows 推荐 Node 24。仓库根双击 `desktop/HomeGuard.cmd` 可以直接进入菜单。也可以按以下步骤从源码编译。这个练习使用模拟 RTT，不要求开发板。最后一次录制会随新录制变化，复盘时也可以把 last 换成具体的 events.jsonl 文件路径。

```powershell
Set-Location desktop/backend
npm.cmd ci
npm.cmd run build
npm.cmd run tui -- demo-rtt --duration 5 --record
npm.cmd run tui -- analyze last
npm.cmd run tui -- replay last
```

先找报告里的 34 ms。打开 [模拟数据发生器](https://github.com/MinMie998/HomeGuard/blob/5b11989809af6e2cebaa71ef9efc56d02edf29e6/desktop/backend/src/cli/inputs.ts#L41-L66)，它在一组 50 次采样的第 43 次故意延长间隔。`tick += i === 42 ? 34 : 20` 产生这条读数，所以它只验证工具能发现慢样本。实板结论要用自己的 RTT 记录。

## 不同入口共用同一套显示

| 菜单 | 命令行模式 | 数据怎么进入界面 |
|---|---|---|
| 1 / 2 | demo、demo-rtt | 串口快照或 20 字节模拟性能记录 |
| 3 | rtt | 配合 Debug、ST-LINK、OpenOCD 和 PowerShell 7。菜单代启服务，直接用 rtt 需要已监听本机 9090 |
| 4 | serial COM5 | 直接打开二进制串口。不要同时开网页直连 |
| 5 | http http://127.0.0.1:8787 | 每约 400 ms 读取一次 /api/state，错误后约 1 秒再试 |
| 6 / 7 / 8 | replay last、analyze last、打开目录 | 原速重放、静态统计、查看记录文件 |

[串口与 demo](https://github.com/MinMie998/HomeGuard/blob/5b11989809af6e2cebaa71ef9efc56d02edf29e6/desktop/backend/src/cli/inputs.ts#L12-L36) 产生 state，[RTT 解码器](https://github.com/MinMie998/HomeGuard/blob/5b11989809af6e2cebaa71ef9efc56d02edf29e6/desktop/backend/src/cli/model.ts#L48-L80) 把二进制拆成时间、序号和指标。[accept](https://github.com/MinMie998/HomeGuard/blob/5b11989809af6e2cebaa71ef9efc56d02edf29e6/desktop/backend/src/cli/main.ts#L116-L127) 同时喂给统计对象和录制文件。JSONL 每行一个事件，录制写入积压超过 4 MiB 会停止。

```ts
at = e.host_ms;
monitor.add(e);
if (out) {
  out.write(JSON.stringify(e) + "\n");
  // 磁盘积压检查见源码
}
```

## 按空格时，为什么记录还在增长？

[按键处理](https://github.com/MinMie998/HomeGuard/blob/5b11989809af6e2cebaa71ef9efc56d02edf29e6/desktop/backend/src/cli/main.ts#L148-L168) 冻结的是显示快照。[draw](https://github.com/MinMie998/HomeGuard/blob/5b11989809af6e2cebaa71ef9efc56d02edf29e6/desktop/backend/src/cli/main.ts#L128-L146) 选择 frozen.data 或实时 monitor。接收和写文件仍然使用原对象。暂停时切换主题，看到的就是同一组数据。

```ts
frozen = frozen
  ? undefined
  : { data: structuredClone(monitor), time: fromFile ? Math.max(now(), at) : now() };
```

1–4 切页面，方向键换组，T 循环主题，5–8 直选，空格冻结，F8 标记，Esc 返回。想调整配色先看 [主题表](https://github.com/MinMie998/HomeGuard/blob/5b11989809af6e2cebaa71ef9efc56d02edf29e6/desktop/backend/src/cli/view.ts#L20-L50)，中文对齐看 [显示宽度](https://github.com/MinMie998/HomeGuard/blob/5b11989809af6e2cebaa71ef9efc56d02edf29e6/desktop/backend/src/cli/view.ts#L4-L19)。下图和上图来自同一个终端渲染器的模拟输出。

![霓虹主题 ANSI 输出排版](./images/terminal3.png)

## 怎样定位一段卡顿？

1. 运行 `npm.cmd run tui -- demo-rtt --record`。等待 5 秒，按 F8，再等 5 秒按 Q。标记记录的是电脑端 host_ms。
2. [mark 分支](https://github.com/MinMie998/HomeGuard/blob/5b11989809af6e2cebaa71ef9efc56d02edf29e6/desktop/backend/src/cli/model.ts#L138-L150) 把最近 5 秒的 RTT 数据加入统计窗口，[后续输入](https://github.com/MinMie998/HomeGuard/blob/5b11989809af6e2cebaa71ef9efc56d02edf29e6/desktop/backend/src/cli/model.ts#L190-L202) 再把之后 5 秒的数据追加进去。普通串口快照没有同等粒度的任务耗时。
3. [IMU 间隔计算](https://github.com/MinMie998/HomeGuard/blob/5b11989809af6e2cebaa71ef9efc56d02edf29e6/desktop/backend/src/cli/model.ts#L205-L215) 只比较同一 session 的相邻样本。无符号差值处理计数回绕，超过 30 ms 就记为慢样本。序号缺口也会拉大观测间隔，不能直接判定传感器漏采。
4. [replay 和 analyze](https://github.com/MinMie998/HomeGuard/blob/5b11989809af6e2cebaa71ef9efc56d02edf29e6/desktop/backend/src/cli/main.ts#L182-L201) 都逐行解析 JSONL。只有 replay 按 host_ms 等待，所以 analyze 可快速汇总长记录。

## EXE 和录制放在哪里

在 desktop/backend 使用 Node 24.21 的 Windows x64 环境运行 `npm.cmd run pack:win`。构建会下载打包依赖。输出 `desktop/dist/HomeGuard.exe` 与 SHA256 文件。独立 EXE 的会话在 `%LOCALAPPDATA%\HomeGuard\sessions`，源码模式在 `desktop/backend/sessions`。切换运行方式后请传入完整回放路径。目录选择见 [platform.ts](https://github.com/MinMie998/HomeGuard/blob/5b11989809af6e2cebaa71ef9efc56d02edf29e6/desktop/backend/src/cli/platform.ts#L8-L14)。
