# HomeGuard 开发终端

## Windows x64 单文件版

双击本机构建产物 `desktop/dist/HomeGuard.exe` 直接进入菜单。只复制这个文件即可，用户端无需 Node.js 或 npm。菜单 3 仍需 PowerShell 7、OpenOCD 和 ST-LINK。运行 `HomeGuard.exe licenses` 查看第三方许可。

EXE 将主题和录制保存在 `%LOCALAPPDATA%\HomeGuard\sessions`，菜单 8 可打开。原生串口库和诊断脚本按内容哈希释放到同级 runtime 目录。源码版记录目录独立，旧记录可用 `HomeGuard.exe replay "完整路径\events.jsonl"` 查看。

在 Windows x64 的 desktop/backend 下运行 `npm.cmd ci` 和 `npm.cmd run pack:win` 重新构建。需联网下载 packaging 目录锁定的工具、Node 运行时和对应许可，使用系统 curl.exe。输出 EXE 与 SHA256 文件仅在本地生成，未签名。构建结束会运行 devices 验证原生串口插件。

## 源码启动

Windows 双击 [HomeGuard.cmd](../HomeGuard.cmd)。需要 Node.js 20.3+（本机验证 24.21）和 npm。菜单 3 启动 OpenOCD 时需要 PowerShell 7。缺少本地编译器时首次启动会联网安装锁定依赖。菜单每次重新编译 TypeScript，不会烧录设备。

| 菜单 | 使用场景 |
| --- | --- |
| 1 / 2 | 模拟串口 / 模拟 RTT，自动录制。模拟 RTT 定期插入 34 ms 间隔，供练习定位 |
| 3 | 烧录好 Debug 后退出 Keil 调试会话，连接 ST-LINK，自动启动本机 OpenOCD 并录制，要求见 [RTT 说明](../../tools/rtt/README.md) |
| 4 | Release 的 PA9 接 USB 串口 RX 并共地，选择 COM 口，115200 8N1 二进制，自动录制 |
| 5 | 输入 ESP32 IP，或回车连接已运行的本机后端。每 400 ms 请求一次 /api/state，不占串口，不自动录制 |
| 6 / 7 / 8 | 原速回放最近一次录制 / 查看汇总 / 打开目录。模拟也会成为最近一次录制 |

主菜单按 1–8 直接进入，或用上下方向键选中后按 Enter。T 或 Tab 切换主题。Esc 从仪表盘、报告或输入框返回，主菜单按 Q 退出。串口页可以上下选择或输入端口号。报告可用方向键和 PageUp / PageDown 滚动。

## 比较主题

菜单选 1 或 2 进入模拟。仪表盘内按 T 或 Tab 循环，按 5 彩色监控、6 字符仪表、7 现代面板、8 霓虹终端。偏好保存在本机 sessions/theme.txt。空格冻结当前画面后仍可换主题、切页，再按空格恢复。采集和回放时钟继续。

1 概览优先显示一条提示和四项读数。2 性能或传感器、3 通信可用左右方向键翻组，4 查看最近事件。建议 80 列 × 24 行或更大，最小 38 列 × 16 行。字符仪表的距离尺上限 100 cm，间隔尺上限 50 ms，超出时指针停在右端，具体读数以文字为准。

实时模式按 F8 标记，建议操作前后各留 5 秒，再按 Q 退出。仅录制模式落盘。键盘焦点需在终端。主菜单按 Q 直接退出。

## 如何看数据

- 联调前先确认顶部来源和“接收中”。1.5 秒未见新帧时隐藏实时遥测。历史曲线、计数和 RTT 峰值仍保留。Debug PA9 是文本，不能用菜单 4。
- RTT 适合看任务栈余量、传感器耗时、I²C 等待、渲染和复制峰值。没有板端逐帧时长、触摸端到端延迟或 CPU 统计，不推算 FPS、P95 或 CPU 使用率。各峰值可能来自不同帧。
- 串口和 HTTP 使用快照。网页直连串口时不能再用菜单 4。需要同时查看时由后端独占串口，网页使用 SSE，终端选 5。HTTP 可能错过短事件，串口快照也可能合并同一批数据。诊断协议见 [接口文档](../../docs/BACKEND_HANDOFF.md)。
- RTT 和遥测每次选一个来源。严禁把模拟数字当成真机测试结果。模拟门状态只演示界面，不执行固件的实际判断。

## 命令行

在 desktop/backend 下先执行 npm.cmd ci 和 npm.cmd run build。交互终端会显示实时界面，非交互模式请指定时长。

~~~powershell
npm.cmd run tui -- demo
npm.cmd run tui -- demo-rtt --record --duration 15
npm.cmd run tui -- devices
npm.cmd run tui -- serial COM5 --record
npm.cmd run tui -- http http://127.0.0.1:8787
npm.cmd run tui -- http http://192.168.4.1 --record --duration 60
# 已经手动启动 OpenOCD RTT 服务时
npm.cmd run tui -- rtt --record --duration 60
npm.cmd run tui -- replay last
npm.cmd run tui -- analyze last
npm.cmd test
~~~

录制保存在 desktop/backend/sessions/UTC时间/，包含 events.jsonl 和 report.md。目录已忽略，可能包含本机端口、网络地址及门禁状态，长期录制请关注磁盘空间。replay 和 analyze 也可把 last 换成文件路径，包括原 Python 工具的 events.jsonl。新工具记录含来源和连接事件，请用本工具回放。原 Python 工具仍可独立输出 CSV。

F8 在所有实时模式记录电脑侧时间，RTT 模式另附标记前后各 5 秒统计，前段最多缓存 4096 条，断开重连时清空前段缓存。序号缺口不等于传感器漏采。观测间隔大于 30 ms 仅用于提醒排查。退出码 2 表示结束时没有有效遥测且没有收到 RTT 行。
