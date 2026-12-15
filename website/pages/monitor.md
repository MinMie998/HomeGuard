# C# 串口监视器｜架构与编译清单

[上位机总架构](./desktop.md) · [GitHub 目录](https://github.com/MinMie998/HomeGuard/tree/main/desktop/monitor) · [通信协议](./protocol.md)

## 一、架构定位

- **完全独立的小型 Windows Forms 桌面程序**，不依赖 Node.js、不经过 `desktop/backend`，也没有任何第三方 NuGet 依赖。
- **单向只读**：只监听 STM32 裸机文本目标（`HomeGuard_LVGL`）在 PA9 输出的 `HG1` 文本行，不发送下行控制命令，也不解析 `A5 5A` 二进制帧。

![实板串口测试画面（距离 12.3 cm）](./images/Monitor-before-retry.png)

## 二、目录结构与编译文件清单

本程序**没有 `.sln` 解决方案和 `.csproj` 工程文件**，采用单文件直编方案：

```text
desktop/monitor/
├── Monitor.cs       【参与编译 · 唯一源码】串口读写、HG1 解析、WinForms 界面绘制与 --test 自测
├── build.ps1        【构建脚本】调用系统 .NET Framework 4.x 的 csc.exe 编译单文件
├── sample.txt       【不参与编译】离线自测输入样例（HG1 文本行）
└── README.md        【不参与编译】目录使用说明
```

| 角色 | 文件 | 说明 |
|---|---|---|
| 编译输入 | [Monitor.cs](https://github.com/MinMie998/HomeGuard/blob/main/desktop/monitor/Monitor.cs) | 唯一参与编译的 C# 源文件（UTF-8，`/codepage:65001`） |
| 编译器 | `%WINDIR%\Microsoft.NET\Framework64\v4.0.30319\csc.exe` | Windows 自带 `.NET Framework 4.x` 64 位编译器，无需安装 Visual Studio |
| 构建脚本 | [build.ps1](https://github.com/MinMie998/HomeGuard/blob/main/desktop/monitor/build.ps1) | 执行 `csc.exe /target:winexe /optimize+ /out:..\dist\HomeGuardMonitor.exe Monitor.cs` |
| 编译产物 | `desktop/dist/HomeGuardMonitor.exe` | 独立可执行文件（不随 Git 提交，本地一键生成） |
| 测试样例 | [sample.txt](https://github.com/MinMie998/HomeGuard/blob/main/desktop/monitor/sample.txt) | 配合 `--test` 参数离线渲染 PNG 验图，不打进 EXE |

## 三、编译、自测与实机运行

在仓库根目录打开 PowerShell：

```powershell
# 1. 编译生成 desktop/dist/HomeGuardMonitor.exe
.\desktop\monitor\build.ps1

# 2. 无硬件离线自测（读取 sample.txt 并输出界面截图 PNG）
$exe = (Resolve-Path .\desktop\dist\HomeGuardMonitor.exe).Path
$img = Join-Path $env:TEMP ("hg-" + [guid]::NewGuid() + ".png")
$p = Start-Process $exe -ArgumentList '--test', ('"' + $img + '"'), 'desktop/monitor/sample.txt' -WindowStyle Hidden -PassThru -Wait
if ($p.ExitCode -ne 0) { throw "Monitor test failed: $($p.ExitCode)" }
$img

# 3. 接实机运行
.\desktop\dist\HomeGuardMonitor.exe
```

- **实机接线**：USB 转串口（3.3 V 电平）的 `RX` 接开发板 `PA9`，`GND` 共地，波特率 `115200 8N1`。
- **注意**：同一 COM 口不能与串口助手同时打开；超过 1.5 秒未收到合法 `HG1` 行会自动清空界面读数。

## 四、输入格式速查（`HG1`）

每行格式：`HG1,Mm,Imu,Angle,Door,Flags,Seconds,Muted`（示例：`HG1,123,2,3,1,1,0,0`）。

| 序号 | 字段 | 范围与含义 |
|---|---|---|
| 1 | `Mm` | 距离（mm，`−1` 无回波、`−2` 超量程、`−3` 等待） |
| 2 | `Imu` | IMU 状态（`0` 未就绪、`1` 校准中、`2` 就绪、`3` 需归零） |
| 3 | `Angle` | 相对门角（单位 `0.1°`，仅 `Imu=2` 有效） |
| 4 | `Door` | 门状态（`0` 未知、`1` 关闭、`2` 授权、`3` 未授权） |
| 5 | `Flags` | 位标志 `0–31`（从低到高：近距、门告警、蜂鸣器输出、需归零、读卡器在线） |
| 6 | `Seconds` | 剩余授权秒数（`0–4`） |
| 7 | `Muted` | 静音开关（`0` 否、`1` 是） |
