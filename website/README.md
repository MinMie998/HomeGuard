# HomeGuard 图文开发手册

直接阅读以下 Markdown 或在本地构建 VitePress 站点。命令均按 Windows PowerShell 书写。主线为 STM32 裸机文本版本，实验版另列。

| 章节 | 语言与入口 |
| --- | --- |
| [快速开始](pages/start.md) · [项目开发过程总览](pages/journey.md) · [从建工程到触摸校准](pages/journal.md) · [多端联调手记](pages/integration.md) | 需求、讨论、交付和验证记录 |
| [STM32 工程、接线和下载](pages/hardware.md) · [采样与状态机](pages/firmware.md) | C、启动汇编、Keil |
| [板载版 LVGL 模拟器](pages/display.md) · [暖色原型](pages/prototype.md) | C、SDL2、CMake、Python |
| [协议实验室](pages/protocol.md) · [上位机源码索引](pages/desktop.md) | HG1、二进制 v1、CRC |
| [窗口监视器](pages/monitor.md) · [Web 图形端](pages/web.md) | C#、JavaScript、Canvas |
| [彩色终端](pages/terminal.md) · [遥测后端](pages/backend.md) | Node.js、TypeScript |
| [无线网关](pages/wireless.md) · [Android](pages/android.md) | ESP-IDF C、Kotlin、Compose |
| [诊断、RTOS、RTT](pages/debug.md) · [构建与下载](pages/downloads.md) | C、Python、PowerShell |

## 编辑与预览

使用 Node 24，从仓库根目录执行 `cd website`、`npm ci`、`npm run dev`。发布前用 `npm run build` 检查静态路径，再用 `npm run preview` 打开输出目录。访问终端显示的 /HomeGuard/ 地址。交互实验需要运行网站。直接在 GitHub 上阅读时，网页沙盒请按 [Web 章节](pages/web.md) 本地启动。

## 部署范围

站点基路径为 /HomeGuard/。网站导航在 .vitepress/config.mjs。构建仅带上教程、引用的素材和 desktop/frontend 的 index.html、styles.css、js 脚本，不打包会话、固件、APK 或 Node 服务。项目改名时同步修改 config.mjs 和 check.mjs 的路径及仓库链接。

工作流位于 [.github/workflows/pages.yml](../.github/workflows/pages.yml)。仓库被批准发布后，在 Pages 的 Build and deployment 选择 GitHub Actions。main 上站点、前端或指定图片发生变更时构建部署，也支持在 main 手动触发。其他分支的手动运行只构建。参考 [GitHub Pages 自定义工作流](https://docs.github.com/en/pages/getting-started-with-github-pages/using-custom-workflows-with-github-pages)。

## 图片来源

images 中 01–09 为共享 UI 程序的截图导出，LCD-after-boot 和 Monitor-before-retry 来自两次板端联调记录。web 为本地沙盒，setup 使用模拟扫描结果，terminal 为终端渲染器的示例 ANSI 输出。矢量图为接线、协议和数据流示意。暖色玄关沿用仓库 simulator 的动画与图片。
