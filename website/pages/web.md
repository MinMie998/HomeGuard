# Web · 图形上位机

**原生 HTML、CSS、JavaScript 和 Canvas**。静态页面，无前端打包步骤。<a href="./demo/index.html" target="_blank" rel="noopener">打开在线上位机 ↗</a>。下图为浏览器运行本地沙盒时的截图。

![雷达、姿态和波形运行画面](./images/web.png)

## 本地启动

安装 Node.js 20 或更高版本，从 Windows 仓库根目录运行：

```powershell
.\desktop\frontend\start_ui.bat
```

访问 `http://localhost:5173`。保留服务窗口。默认是本地沙盒，点「自动演示」即可观察场景。若服务启动慢，刷新页面。

## 代码结构

| 文件，位于 desktop/frontend | 责任 |
|---|---|
| index.html、styles.css | 主面板、侧栏与响应式布局 |
| js/app.js、store.js | 注册交互、集中维护状态、安排绘制 |
| js/transport.js | Web Serial 选口、拆帧、CRC、后端 SSE |
| js/simulator.js、audio.js | 模拟输入和声音反馈 |
| js/radar25d.js、imu3d.js、charts.js | 雷达、姿态、历史波形 |

## 同一套界面切换三种来源

1. 本地沙盒无需串口。部分场景演示历史 RFID、PIR 功能。
2. 用支持 Web Serial 的 Chrome / Edge 打开 localhost 或 HTTPS，进入「浏览器直连」并点击「选择串口连接」。选 `HomeGuard_LVGL_Binary` 对应的 USB 串口。仅对可信网页授权。
3. 共享串口时在本地运行 [Node 后端](./backend.md)，页面选「后端 SSE」。公开站点不运行 Node 服务，访问本机 HTTP 服务建议配套使用本地页面。

**检查**　先确认来源标签已经变化，再对比实物移动时测距读数。沙盒中在动的波形不能证明板子已连接。
