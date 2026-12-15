# HomeGuard C# 串口监视器

轻量化 Windows 桌面串口监视器，单文件 C# 源码直编，**不需要安装 Node.js、npm 或 Visual Studio**。适合上板调试时快速查看 STM32 的测距、门角、门态、告警和静音状态。

<p align="center">
  <img src="../../website/pages/images/Monitor-before-retry.png" alt="C# 串口监视器界面" width="620">
</p>

## 目录文件

| 文件 | 说明 |
|---|---|
| [`Monitor.cs`](Monitor.cs) | 唯一参与编译的源码（串口读取、HG1 文本解析、WinForms 界面、离线自测） |
| [`build.ps1`](build.ps1) | 构建脚本，调用 Windows 自带 `.NET Framework 4.x` 的 `csc.exe` 编译 |
| [`sample.txt`](sample.txt) | 离线演示与解析自测用的样例数据 |

> 想对比全部 3 款电脑端上位机（C# / Web / TUI），见 [桌面端架构总览](../README.md)。

## 1. 一键编译

在仓库根目录的 Windows PowerShell 中运行：

```powershell
.\desktop\monitor\build.ps1
```

编译完成后会生成 `desktop/dist/HomeGuardMonitor.exe`（本地产物，`dist/` 不提交到 Git）。

## 2. 连接开发板

1. **烧录固件**：STM32 使用 Keil 的 `HomeGuard_LVGL` 文本目标（不要选 Binary 目标）。
2. **串口接线**：使用 3.3V USB 转串口模块，将模块 `RX` 接开发板 `PA9`，两侧 `GND` 共地。
3. **打开软件**：运行 `desktop/dist/HomeGuardMonitor.exe`，选择实际 COM 口后点击“连接串口”（固定 `115200 8N1`）。

## 3. 无硬件离线自测

<details>
<summary>展开查看离线样例解析与界面渲染命令</summary>

没有开发板时，可以用仓库里的 `sample.txt` 验证解析逻辑并输出一张界面截图到临时目录：

```powershell
$exe = (Resolve-Path .\desktop\dist\HomeGuardMonitor.exe).Path
$image = Join-Path $env:TEMP 'HomeGuardMonitor-sample.png'
& $exe --test $image .\desktop\monitor\sample.txt
if ($LASTEXITCODE -ne 0) { throw 'Monitor sample check failed' }
Write-Output $image
```

</details>

## 协议格式与注意事项

- **文本格式**：`HG1,距离mm,IMU状态,门角0.1度,门状态,标志,剩余授权秒数,静音`
  例如 `HG1,123,2,3,1,1,0,0` 表示距离 12.3 cm、IMU 就绪、门角 +0.3°、关门、近距告警、未授权、未静音。完整字段枚举见 [C# 监视器图文说明](../../website/pages/monitor.md) 和 [MCU 协议](../../stm32/Projects/HomeGuard_F429/Comm/PROTOCOL.md)。
- **串口独占**：同一个 COM 口不能同时被串口助手和本程序打开；连接前请先关闭其他串口工具。
- **断流保护**：超过 1.5 秒未收到合法 `HG1` 数据时，界面会自动清空读数并提示检查端口与接线。
- **只读安全**：本工具只接收串口数据，不会向开发板发送控制指令。
