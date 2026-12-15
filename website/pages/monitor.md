# C# · 简易串口监视器

**Windows Forms / .NET Framework 4.x**。只读 `HomeGuard_LVGL` 的 PA9 文本，不向板端下发操作。监视器源文件在 `desktop/monitor/Monitor.cs`。

![较早一次实板串口测试，距离为 12.3 cm](./images/Monitor-before-retry.png)

上图摄于 IMU 重试逻辑调整前。COM8 是当时的端口，请以本机实际枚举为准。

## 编译和运行

在具有 64 位 .NET Framework 编译器的 Windows 上，从仓库根目录打开 PowerShell。

```powershell
.\desktop\monitor\build.ps1
.\desktop\dist\HomeGuardMonitor.exe
```

脚本调用 Framework64 下的 `csc.exe` 生成窗口程序。关闭正在占用串口的助手，刷新列表，选择 USB 转串口设备后连接。串口设置为 115200 8N1。

## 跟着一行数据读代码

`LoadPorts` 枚举，`Connect` 打开端口，UI 定时器用 `ReadExisting` 读入字符块。`Feed` 拼行后交给 `Reading` 校验，最后 `OnPaint` 画卡片。单次读取可能只包含半行，也可能包含多行和普通日志。

```text
HG1,123,2,3,1,1,0,0
```

按顺序是标识、距离 mm、IMU 状态、相对角度 0.1°、门状态、标志、授权秒数、静音位。示例应显示 12.3 cm、+0.3°、门关、近距告警。距离 −1 无回波、−2 超量程、−3 等待。IMU 的 0 未就绪、1 校准中、2 就绪、3 需归零。其余枚举见 [协议](./protocol.md)。

**检查**　断开数据源后超过 1.5 s 应清空实时读数。若一直空白，先核对是否为二进制目标，再用文本助手单独检查 HG1。
