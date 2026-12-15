# TypeScript · 彩色开发终端

**Node.js / TypeScript / ANSI 终端**。以下两幅图用终端实际 `view()` 输出的 ANSI 颜色在浏览器中排版，数据来自 demo。不同终端字体和行距会影响外观。

![彩色监控主题](./images/terminal0.png)
![霓虹主题](./images/terminal3.png)

## 从源代码启动

在 Windows 安装 Node.js 20.3+ 和 npm。建议本机采用 Node 24。进入 `desktop/backend`。

```powershell
Set-Location desktop/backend
npm.cmd ci
npm.cmd run build
npm.cmd run tui -- menu
```

选 1 模拟串口或 2 模拟 RTT。进入界面后，1–4 切页、5–8 切主题、空格冻结画面、F8 标记、Esc 返回。菜单 4 的实机输入需要 PA9 二进制固件。菜单 3 另需 RTOS Debug、ST-LINK、OpenOCD 和 PowerShell 7。

## 从录制到回放

退出菜单后在同一目录执行以下命令。第一条只录制模拟数据。

```powershell
npm.cmd run tui -- demo --record --duration 15
npm.cmd run tui -- replay last
npm.cmd run tui -- analyze
```

`src/cli/main.ts` 解析命令，`inputs.ts` 接入数据源，`model.ts` 汇总帧、峰值和标记，`view.ts` 按终端宽高布局，`menu.ts` 管理菜单。冻结只停留在当前画面，采集仍会继续。

## 打包

在 Windows x64 用仓库验证过的 Node 24.21 环境运行 `npm.cmd run pack:win`。构建会下载运行时和依赖，输出 `desktop/dist/HomeGuard.exe` 与 SHA256 文件。独立包记录放在 `%LOCALAPPDATA%\HomeGuard\sessions`，源码版在 `desktop/backend/sessions`。分享前检查录制中是否有私人信息。
