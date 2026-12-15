# Web 图形端｜架构与文件清单

[上位机总架构](./desktop.md) · [GitHub 目录](https://github.com/MinMie998/HomeGuard/tree/main/desktop/frontend) · <a href="./demo/index.html" target="_blank" rel="noopener">打开在线沙盒 ↗</a>

## 一、架构定位

- **纯静态原生前端**（HTML + CSS + Canvas + 原生 JS），**无需 Vite/Webpack/Vue 编译打包**，直接由静态 HTTP 服务提供给浏览器。
- **三种数据源模式**（运行时可在界面顶部切换）：
  1. **本地沙盒**：完全离线，由 `simulator.js` 生成模拟数据。
  2. **浏览器直连（Web Serial）**：不依赖后端，Chrome / Edge 通过 `transport.js` 直接打开 v1 二进制串口。
  3. **Node 后端 SSE**：接入 [Node 共用后端](./backend.md) 的 `/api/events`，实现多窗口共享同一串口。

```text
                   ┌── 本地沙盒 (simulator.js)
  数据源三选一 ────┼── 浏览器直连 (Web Serial -> transport.js 拆帧)
                   └── 后端 SSE (http://127.0.0.1:8787/api/events)
                                     │
                                     ▼
                         状态仓库 (store.js)
                    ┌────────┬───────┴────────┬────────┐
                    ▼        ▼                ▼        ▼
              radar25d.js  imu3d.js       charts.js  audio.js
             (2.5D 雷达)  (3D 门体姿态)   (波形示波器) (告警提示音)
                                     │
                                     ▼
                         主控与界面同步 (app.js)
```

![Web 图形端运行画面](./images/web.png)

## 二、目录结构与加载文件清单

全部运行文件位于 `desktop/frontend/`，无构建步骤；[index.html](https://github.com/MinMie998/HomeGuard/blob/main/desktop/frontend/index.html#L486-L493) 按下表顺序直接加载 `js/` 中的 8 个脚本：

```text
desktop/frontend/
├── index.html          页面骨架与 DOM 结构（入口文件）
├── styles.css          工业实验室风界面样式
├── start_ui.bat        Windows 一键启动脚本（用 Node 内置 http 模块起 localhost:5173）
├── README.md           目录说明
└── js/                 （以下 8 个脚本按 index.html 底部顺序加载）
    ├── store.js        1. 全局状态模型、历史采样缓存与去重
    ├── audio.js        2. Web Audio 告警提示音
    ├── transport.js    3. Web Serial v1 二进制拆帧器 + 后端 SSE 订阅客户端
    ├── radar25d.js     4. 2.5D 超声波雷达画布渲染
    ├── imu3d.js        5. 3D 门体姿态投影与交互旋转
    ├── charts.js       6. 实时高频示波器（转角 / 加速度 / 角速度）
    ├── simulator.js    7. 无硬件演示数据发生器
    └── app.js          8. 主控制器、数据源切换、DOM 刷新与事件列表
```

> **注意**：`transport.js` 内自带了一份面向浏览器的 v1 二进制解码器，与 `desktop/backend/src/protocol.ts` 保持协议一致但文件独立；修改协议字段时需同步更新两端并通过回归测试。

## 三、本地启动与测试

### 启动本地页面
在仓库根目录运行（需安装 Node.js 20+）：

```powershell
.\desktop\frontend\start_ui.bat
```

脚本会自动启动静态服务并打开 Chrome / Edge 访问 `http://localhost:5173`（保持命令行窗口开启即可）。

- 使用 **Web Serial 直连** 时，需确保开发板烧录的是二进制目标（`HomeGuard_LVGL_Binary`），且没有被串口助手、Node 后端或终端占用。
- 使用 **后端 SSE** 时，先按 [Node 后端](./backend.md) 启动本地服务，再在页面填入 `http://127.0.0.1:8787`。

### 运行前端回归测试

```powershell
# 在仓库根目录执行（覆盖连接切换、拆帧与状态更新逻辑）
node --test tests/host_ui.test.mjs
```

测试源文件位于 [tests/host_ui.test.mjs](https://github.com/MinMie998/HomeGuard/blob/main/tests/host_ui.test.mjs)。
