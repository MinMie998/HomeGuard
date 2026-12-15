# 获取源码和构建产物

> **版本提示**　[三款上位机及 Node 后端源码](https://github.com/MinMie998/HomeGuard/tree/main/desktop) 已统一放在 main。最新裸机固件未随电脑端发布。接实机前先确认 HG1 或 v1 帧，只有普通日志时可先用 [C# 样例](./monitor.md) 或 [跨端自测](./desktop.md)。

从 [HomeGuard 仓库](https://github.com/MinMie998/HomeGuard) 查看对应版本的源代码。如果 [Releases](https://github.com/MinMie998/HomeGuard/releases) 中没有同版本文件，请从源码构建。此页列的是本机输出路径，不代表这些文件已上传。

![原型的页面预览](../../simulator/Simulator/preview.png)

## 固件和工具索引

| 教程 | 构建位置或输出 |
|---|---|
| [STM32 裸机](./hardware.md) | `MDK-ARM/Objects/LVGL/`，文本和 Binary 分开 |
| [FreeRTOS / RTT](./debug.md) | `MDK-ARM/Objects/RTOS_Debug/` 或 `RTOS_Release/` |
| [ESP32-S3 网关](./wireless.md) | `esp32/build/`，使用 IDF 按项目分区烧录 |
| [C# 监视器](./monitor.md) | `desktop/dist/HomeGuardMonitor.exe` |
| [Web](./web.md) / [Node 后端](./backend.md) | `desktop/frontend/start_ui.bat` 和 `desktop/backend/dist/server.js` |
| [彩色终端](./terminal.md) | `desktop/dist/HomeGuard.exe` |
| [Android](./android.md) | `app/mobile/build/outputs/apk/debug/mobile-debug.apk` |
| [板载 UI 模拟器](./display.md) | `PcSimulator/build/Release/HomeGuard_LVGL_SDL2.exe` |
| [暖色原型](./prototype.md) | `simulator/Simulator/build/Release/HomeGuard_UI_Validation.exe` |

Windows 模拟器运行时保留同目录的 SDL2.dll。终端和串口监视器的文件名相近，前者读二进制，后者读 HG1。拿到附带校验清单的压缩包时，可以用 `Get-FileHash 文件名 -Algorithm SHA256` 核对。

## 在本机预览文档站

使用 Node.js 24 和 npm，在仓库根目录执行以下命令。等待控制台显示地址，再访问其 /HomeGuard/ 路径。

```powershell
Set-Location website
npm.cmd ci
npm.cmd run build
npm.cmd run preview
```

教程的源文件在 `website/pages/`。配图用于区分界面原型、模拟状态和实机记录。公开前需核对实际提交中包含本页引用的源码，并检查各构建产物的分发许可。
