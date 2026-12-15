# HomeGuard C# 串口监视器

这是仓库内的 C# WinForms 上位机源码。GitHub 存放源码、构建脚本和离线样例。运行程序需要先在 Windows 本机编译，生成的 EXE 放在被 Git 忽略的 `desktop/dist/` 目录。

## 文件说明

| 文件 | 用途 |
|---|---|
| [`Monitor.cs`](Monitor.cs) | 唯一 C# 编译输入，包含串口连接、HG1 行解析和监视界面 |
| [`build.ps1`](build.ps1) | 调用 Windows .NET Framework 4.x `csc.exe` 编译 |
| [`sample.txt`](sample.txt) | 无硬件解析与界面回放样例 |
| [`desktop/README.md`](../README.md) | 三款电脑端工具和共享后端的总览 |
| [C# 构建与协议讲解](../../website/pages/monitor.md) | 完整构建说明、字段单位和离线回放步骤 |

本工程采用单文件直编，没有 `.sln`、`.csproj` 或第三方 NuGet 依赖。程序只读取串口，不发送控制命令。

## 编译

在仓库根目录运行：

```powershell
.\desktop\monitor\build.ps1
```

成功后输出为 `desktop/dist/HomeGuardMonitor.exe`。本程序使用 Windows 64 位 `.NET Framework 4.x` C# 编译器。

## 无硬件样例检查

```powershell
$exe = (Resolve-Path .\desktop\dist\HomeGuardMonitor.exe).Path
$image = Join-Path $env:TEMP 'HomeGuardMonitor-sample.png'
& $exe --test $image .\desktop\monitor\sample.txt
if ($LASTEXITCODE -ne 0) { throw 'Monitor sample check failed' }
Write-Output $image
```

程序验证 `HG1` 文本拆行和字段解析，并将样例界面绘制为 PNG。它不需要连接开发板。

## 连接开发板

1. 在 Keil 烧录 `HomeGuard_LVGL` 文本目标，确认 PA9 输出 `HG1` 行。Binary 目标输出二进制 v1，C# 监视器不解析该格式。
2. 使用 3.3 V USB 转串口模块，将 RX 接 STM32 `PA9`，并将两侧 GND 共地。
3. 运行 `desktop/dist/HomeGuardMonitor.exe`，选择设备管理器中的实际 COM 口并点“连接串口”。参数固定为 115200、8N1。

同一个 COM 口同一时间只能由一个程序打开。串口助手若已连接，请先断开再运行监视器。1.5 秒没有收到合法 `HG1` 行时，界面会清空实时读数并提示检查固件、端口和接线。

每行格式为 `HG1,距离mm,IMU状态,门角0.1度,门状态,标志,授权秒数,静音`。字段范围、枚举和样例解释见[协议与编译讲解](../../website/pages/monitor.md)及[MCU 协议](../../stm32/Projects/HomeGuard_F429/Comm/PROTOCOL.md)。
