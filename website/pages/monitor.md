# C# 监视器｜把串口字符流拼成一行

[GitHub 源码总索引](https://github.com/MinMie998/HomeGuard/tree/main/desktop) · [上位机选型](./desktop.md) · [通信协议](./protocol.md)

[Reading.Parse](https://github.com/MinMie998/HomeGuard/blob/5b11989809af6e2cebaa71ef9efc56d02edf29e6/desktop/monitor/Monitor.cs#L14-L23) → [打开与关闭串口](https://github.com/MinMie998/HomeGuard/blob/5b11989809af6e2cebaa71ef9efc56d02edf29e6/desktop/monitor/Monitor.cs#L85-L98) · [Feed](https://github.com/MinMie998/HomeGuard/blob/5b11989809af6e2cebaa71ef9efc56d02edf29e6/desktop/monitor/Monitor.cs#L99-L108) · [OnPaint](https://github.com/MinMie998/HomeGuard/blob/5b11989809af6e2cebaa71ef9efc56d02edf29e6/desktop/monitor/Monitor.cs#L121-L159) · [自测入口](https://github.com/MinMie998/HomeGuard/blob/5b11989809af6e2cebaa71ef9efc56d02edf29e6/desktop/monitor/Monitor.cs#L167-L183) · [build.ps1](https://github.com/MinMie998/HomeGuard/blob/5b11989809af6e2cebaa71ef9efc56d02edf29e6/desktop/monitor/build.ps1)

这个 Windows Forms 程序只读 HG1。它不解析裸机普通启动日志，也不能用来读 A5 5A 二进制。公开的早期固件可能没有 HG1，先看实际串口内容。以下样例无需固件即可运行。

![较早一次实板串口测试，距离为 12.3 cm](./images/Monitor-before-retry.png)

## 自己编译，并让窗口读取已知数据

Windows 需要 .NET Framework 4.x 的 64 位 C# 编译器。打开 PowerShell，从仓库根运行。构建脚本用 `csc.exe` 编译单文件，输出到 `desktop/dist`。本次提供源代码，不分发 EXE。

```powershell
.\desktop\monitor\build.ps1
$exe = (Resolve-Path .\desktop\dist\HomeGuardMonitor.exe).Path
$img = Join-Path $env:TEMP ("hg-" + [guid]::NewGuid() + ".png")
$p = Start-Process $exe -ArgumentList '--test', ('"' + $img + '"'), 'desktop/monitor/sample.txt' -WindowStyle Hidden -PassThru -Wait
if ($p.ExitCode -ne 0) { throw "Monitor test failed: $($p.ExitCode)" }
$img
```

打开命令输出的 PNG。应看见 12.3 cm、+0.3°、已关门、近距离告警、蜂鸣器关闭。图来自 [样例文件](https://github.com/MinMie998/HomeGuard/blob/5b11989809af6e2cebaa71ef9efc56d02edf29e6/desktop/monitor/sample.txt#L1-L2)。程序还会自行检查半行拼接和非法门状态。若输入文件没有合法行，退出码为 3。

## 第一步：先拼行，再解析

[80 ms 窗口定时器](https://github.com/MinMie998/HomeGuard/blob/5b11989809af6e2cebaa71ef9efc56d02edf29e6/desktop/monitor/Monitor.cs#L58-L69)调用 `ReadExisting()`。这是 UI 线程的定时读取，单次可能收到半条、两条或夹杂调试日志。下面是 [Feed 的实际代码](https://github.com/MinMie998/HomeGuard/blob/5b11989809af6e2cebaa71ef9efc56d02edf29e6/desktop/monitor/Monitor.cs#L99-L108)。

```csharp
string[] lines=(partial+chunk).Split('\n');
partial=lines[lines.Length-1];
if(partial.Length>256)partial="";
for(int i=0;i<lines.Length-1;i++){
    Reading r=Reading.Parse(lines[i]);
    if(r==null)continue;
    data=r;last=clock.ElapsedMilliseconds;message="实时接收";Invalidate();
}
```

第一次收到 `LCD ready\nHG1,12`，完整日志被忽略，末尾 `HG1,12` 被留下。第二次收到 `3,2,3,1,1,0,0\r\n`，两部分合起来才是一条快照。最后一段超过 256 个字符就丢弃，防止无换行的噪声一直占内存。只有解析成功才刷新 last，持续输出无关日志也会触发 1.5 秒超时清空。

## 第二步：把七个数画在正确的位置

| HG1 后的顺序 | 类型与范围 | 样例含义 |
|---|---|---|
| 1　Mm | int，−3 至 4000 mm | 123 → 12.3 cm。−1 无回波，−2 超量程，−3 等待 |
| 2　Imu | int，0 未就绪、1 校准、2 就绪、3 需归零 | 只有 2 才显示有效角度 |
| 3　Angle | int，−1800 至 1800，单位 0.1° | 3 → +0.3° |
| 4　Door | int，0 未知、1 关闭、2 授权、3 未授权 | 1 → 已关门 |
| 5　Flags | int，0–31 | 从最低位依次表示近距、门告警、蜂鸣器输出、需归零、读卡器在线 |
| 6　Seconds | int，0–4 秒 | 0 表示没有剩余授权时间 |
| 7　Muted | int，0 否、1 是 | 单独表达静音，不等同于蜂鸣器当前没有响 |

试着在样例副本里把 Flags 换为 2、6，再把 Muted 改成 1。对照 [蜂鸣器显示分支](https://github.com/MinMie998/HomeGuard/blob/5b11989809af6e2cebaa71ef9efc56d02edf29e6/desktop/monitor/Monitor.cs#L152-L157)，分别观察“间歇中”“响铃”“已静音”。这只改变回放数据，不会向设备写入。

## 第三步：换成实机

执行 `.\desktop\dist\HomeGuardMonitor.exe`，刷新列表并连接实际 COM 口。PA9 接 3.3 V 逻辑串口的 RX，两端共地，115200 8N1。若显示未收到数据，先断开本程序，再用串口助手查找以 HG1 开头的完整行。只看到普通文字时不能靠切换波特率生成 HG1。
