# HomeGuard 项目交接

## 2026-12-12 · FreeRTOS 联调分支

**[Node 开发终端](../desktop/backend/TUI.md)**　Windows x64 可用本地产物 desktop/dist/HomeGuard.exe，源码入口 desktop/HomeGuard.cmd。打包流程见 TUI.md。单文件版在独立临时目录移除 Node PATH 后已测菜单、模拟录制、报告、回放和空串口列表。主菜单按数字直达，Esc 返回，按 T 切换主题，仪表盘空格冻结对比。后端测试已增至 19 项，含 RTT 解码与窗口、HTTP 恢复和命令行测试。Windows 模拟录制、F8 标记、退出、报告、TCP 回环已验证。ST-LINK、串口、ESP32 仍待实机联调。

**升级顺序**　先更新 Android、上位机与 ESP32，最后更新 STM32。帧 07 长度保持 2 字节，结果码扩展为 0–5。旧网关和旧上位机会拒收 2–5，新客户端可读取旧数据。详见 [帧格式](../stm32/Projects/HomeGuard_F429/Comm/PROTOCOL.md)。

本轮回归通过网关 CTest 3 组、Node 10 项、浏览器 5 项、Android 25 项与 Debug APK、安防/读卡/IMU 主机测试和 RTT 离线回放。ESP32 应用分区余量约 15%。没有烧录或真机测量。

上板核对时先看 RTT 14/15，比较静止、连续切页、反复读卡和 IMU 掉线时的 Sensor 峰值。分别在未归零、门已开、告警锁存和正常关门时读合法卡，核对结果与授权倒计时。间歇鸣叫停顿期间手机应保持“间歇响铃”。检查网关重启后诊断页运行时间重新计数。


优先打开 [FreeRTOS 工程](../stm32/Projects/HomeGuard_F429/Experimental/FreeRTOS/README.md)。Debug 和 Release 以及两个裸机 LVGL 目标全量重编译均为 0 错误。Debug 与裸机文本各 78 条警告，Release 与裸机二进制各 76 条。ESP-IDF 6.1 构建通过，诊断步骤见 [RTT 工具](../tools/rtt/README.md)。下方 12 月 11 日数据保留为裸机基线。

尚未烧录本分支。先用 Debug 测连续切页、拔插 IMU、归零及栈余量。再用 Release 测合法卡、拒绝卡、连续贴卡、4 秒超时和消警，对照 LCD、PC、手机。最后断开路由器并恢复，检查自动热点关闭、错误密码回滚和 API 状态。无 ST-LINK 时无法验收实时 RTT。


2026-12-11 核对。代码与验证对应提交 `16c9198`。首次接手从 [根目录 README](../README.md) 启动需要的组件，环境和依赖安装见 [构建依赖](dependencies.md)。

## 系统和代码入口

| 组件 | 负责什么 | 从哪里读 |
| --- | --- | --- |
| STM32F429I-Discovery | 测距、门角、门状态、授权与本地声光告警、触摸 LCD | [main.c](../stm32/Projects/HomeGuard_F429/App/main.c)、[传感器调度](../stm32/Projects/HomeGuard_F429/App/app_sensors.c)、[安防状态机](../stm32/Projects/HomeGuard_F429/App/security.c)、[接线与 Keil 目标](../stm32/Projects/HomeGuard_F429/README.md) |
| ESP32-S3 | 收 STM32 二进制遥测、管理 Wi-Fi、提供只读 `GET /api/state` | [网关入口](../esp32/main/main.c)、[ESP32 说明](../esp32/README.md) |
| 电脑上位机 | 浏览器本地沙盒、Web Serial 直连，或通过 Node 后端接收 JSON/SSE | [静态前端](../desktop/frontend/index.html)、[前端通讯](../desktop/frontend/js/transport.js)、[后端接口](BACKEND_HANDOFF.md) |
| Android | 网关发现与监控、独立的 NFC 虚拟卡、APK 更新 | [App 说明](../app/README.md)、[NFC 协议与 MCU 待办](RFID_HCE_HANDOFF.md) |
| 两套 Windows SDL2 模拟器 | 一套复用板上 LVGL 源码，另一套演示暖色玄关、滑动翻页、门与测距动画 | [板载界面模拟器](../stm32/Projects/HomeGuard_F429/PcSimulator/README.md)、[暖色原型](../simulator/Simulator/README.md) |

STM32 的 `PA9 / USART1_TX` 接电脑 USB 转串口模块 RX。另一路 `PC12 / UART5_TX` 接 ESP32 的 `GPIO18 / UART1_RX`。两路均为 3.3 V、115200 8N1，各自共地。ESP32 通过 Wi-Fi 给手机读数。手机刷卡由 RC522 与 STM32 直接处理，链路独立于 Wi-Fi。 [STM32 遥测协议](../stm32/Projects/HomeGuard_F429/Comm/PROTOCOL.md)

## 从检出到运行

下面每组命令都从仓库根目录另开一个 PowerShell 终端执行。首次构建需要按 [依赖说明](dependencies.md) 安装或导入工具和开发包。

### STM32

```powershell
.\stm32\import-sdk.ps1 -SdkPath 'D:\Path\STM32F429I-Discovery_FW_V1.0.1'
```

在 Keil µVision 打开 [HomeGuard_LVGL.uvprojx](../stm32/Projects/HomeGuard_F429/MDK-ARM/HomeGuard_LVGL.uvprojx)，使用 ARM Compiler 5，选目标后点 **Rebuild**。要烧录时，通过 ST-LINK 在 Keil 执行 **Download**。

| 主线目标 | PA9 给电脑 | PC12 给 ESP32 | HEX（相对 `MDK-ARM/`） |
| --- | --- | --- | --- |
| `HomeGuard_LVGL` | 文本日志，含每秒的 `PERF` | v1 二进制 | `Objects/LVGL/HomeGuard_LVGL.hex` |
| `HomeGuard_LVGL_Binary` | v1 二进制 | v1 二进制 | `Objects/LVGL/Binary/HomeGuard_LVGL_Binary.hex` |

普通 LCD 的两个 `HomeGuard_F429` 目标适合故障对照。RC522 版本寄存器和旧 PIR 单测使用 [独立模块工程](../stm32/Projects/HomeGuard_F429/ModuleTests/README.md)。FreeRTOS 使用单独的实验工程，传感器、LVGL、通信分为三个任务。OTA 源码已归档，STM32 日常烧录使用 ST-LINK。 [FreeRTOS 实验](../stm32/Projects/HomeGuard_F429/Experimental/FreeRTOS/README.md) · [OTA 归档](../experiments/ota/README.md)

### ESP32-S3

在加载了 ESP-IDF 6.1 的终端执行。首次检出已由 `sdkconfig.defaults` 指定 ESP32-S3。

```powershell
Set-Location esp32
idf.py build
# 确认可用的 ESP32 串口后，将 COM6 替换为实际端口
idf.py -p COM6 flash monitor
```

产物为 `esp32/build/HomeGuard_Gateway.bin`。先用 ESP32 热点打开配网页，再用热点或路由器 IP 访问 `GET /api/state`。热点密码从 ESP32 USB 日志读取。 [配网与联调说明](../esp32/README.md)

### 电脑上位机

启动界面后默认可在 **本地沙盒** 演示。只接实体板时也可从页面选 **浏览器直连**（Web Serial） 直接连串口。

```powershell
.\desktop\frontend\start_ui.bat
```

需要验证后端 SSE 时，在另一个终端运行：

```powershell
Set-Location desktop/backend
npm.cmd ci
npm.cmd run build
npm.cmd start -- --demo --origin http://localhost:5173
```

打开 [上位机](http://localhost:5173)，在数据源抽屉切换 **后端 SSE**。后端默认是 `http://127.0.0.1:8787`。实体串口模式将 `--demo` 换成 `--port COMx`，烧录 `HomeGuard_LVGL_Binary`。串口助手、Web Serial 和 Node 后端轮流占用同一 COM 口。 [接口、异常与控制边界](BACKEND_HANDOFF.md)

### Android 和模拟器

```powershell
Set-Location app
.\gradlew.bat :mobile:testDebugUnitTest :mobile:assembleDebug
```

APK 路径为 `app/mobile/build/outputs/apk/debug/mobile-debug.apk`。可先选本地 Mock 演示，再连接网关。签名发布工作流和 OTA 实验各自独立。两个 SDL2 工程的 CMake 构建、运行和验证参数各见对应文档。 [Android 构建与发布](../app/README.md) · [板载模拟器](../stm32/Projects/HomeGuard_F429/PcSimulator/README.md) · [暖色模拟器](../simulator/Simulator/README.md)

## 当前功能与验证记录

| 项目 | 2026-12-11 复验结果 | 实机证据或待验 |
| --- | --- | --- |
| STM32 固件 | Keil 重建 7 个目标，均为 0 错误。普通 LCD 两版和两项模块单测为 0 警告。LVGL 文本、二进制和 FreeRTOS 实验分别有 78、76、78 个警告 | 早期实板由用户确认屏幕、触摸、串口和屏幕上的传感器读数正常。当前基线尚未烧录复测 |
| 板载 UI、开门和声光 | 共享 UI 的 SDL2 自动验证 8 项通过，按键缓出开关两组测量均生成报告 | 近距灯、门角归零、授权到期、破门锁存、蜂鸣器和触摸故障恢复属于实机验收 |
| RFID 与 Android HCE | RC522 SPI4 单测目标构建通过。Android 单测覆盖 HCE APDU 5 项 | RC522 单测只读 `VersionReg`，硬件读数待确认。STM32 的选卡、实体 UID 与手机 ISO-DEP/APDU、白名单和 4 秒授权联动已在 RTOS 分支实现，仍待真机确认。Release 禁用 **Test Auth** |
| ESP32 网关 | 使用仓库 `sdkconfig.defaults` 从空构建目录编译成功。ESP-IDF 6.1 下固件为 886080 B，默认 1 MiB 应用分区约剩 15%。主机 3 项测试分别覆盖遥测快照、配网表单和热点 DNS | 此前实机已确认连热点后弹出配网页，用户确认联网。当前版的配网页打开 App、局域网发现和双板串口遥测还要一起测 |
| 电脑上位机 | 后端 8 项及前端 3 项测试通过，覆盖解码、CRC、模拟串口重连、Web Serial 适配器和 HTTP/SSE | 用真实 PA9 串口确认 Web Serial、后端 SSE 和拔插恢复 |
| Android | Debug APK 构建通过，22 项单测通过。覆盖 APDU 5、更新 12、发现 3、JSON 解析 2 项 | 手机 HCE、自动发现、打开 App 的配网链接、接收真实遥测以及签名 APK 升级仍需实机确认 |
| 暖色动画原型 | Windows SDL2 `--verify` 52 项通过，覆盖滑动切页、性能面板、局部门动画和测距显示 | 距离、姿态、RFID 和蜂鸣器均为模拟数据。暖色界面移植与板端性能另行验证 |

PIR 已退出当前演示范围，独立测试保留。距离、门角与告警由 MCU 判定。当前 v1 遥测提供距离、IMU、触摸校准和设备事件，RTOS 目标另发门状态、RFID、授权倒计时和蜂鸣器，LED 无独立帧。手机和上位机的归零、消警、阈值调节暂无设备下行入口。 [状态归属与接口](BACKEND_HANDOFF.md#5-状态判定归属说明)

### 复跑主机验证

从根目录分别运行各组。两个 LVGL 模拟器的构建和自动验证命令见对应 README。

```powershell
Push-Location desktop/backend
npm.cmd ci
npm.cmd test
Pop-Location
node --test tests/host_ui.test.mjs

cmake -S esp32/tests -B esp32/build/host-tests
cmake --build esp32/build/host-tests --config Debug
ctest --test-dir esp32/build/host-tests -C Debug --output-on-failure

Push-Location app
.\gradlew.bat :mobile:testDebugUnitTest :mobile:assembleDebug
Pop-Location
```

## 建议实机验收顺序

1. **单板基线**。烧录 `HomeGuard_LVGL`，以 115200 8N1 查启动日志。点按导航、运行触摸九宫格和 B1 校准。移动目标跨过 30 cm，制造无回波，记录距离和 LD4。门关闭静止时做 IMU 初始校准，验证未授权开门、关门消警、Test Auth 后 4 秒内开门和授权超时。 [板上验收步骤](../stm32/Projects/HomeGuard_F429/README.md)
2. **采样、触摸与性能**。运行真实触摸和 MPU6050，记录串口 `PERF` 的按键反馈（`nav`）、复制和 IMU 间隔，切页耗时另读调试器中的 `g_homeguardPerf.pageSwitchLastUs`。拔掉 IMU 后核对门状态变为 Unknown、触摸仍可操作，接回后按确认关门与归零流程恢复。真实 LCD 的触摸延迟和帧率在此测。 [性能监测说明](LVGL_BUTTON_FEEDBACK_HANDOFF.md)
3. **双板和客户端**。烧录当前 ESP32 固件，接 PC12→GPIO18 和 GND。先用手机访问 `/api/state`，观察 `connection.connected`、距离与 IMU，断开 UART 后确认约 1.5 秒进入离线、接回后恢复。再测 App 热点、局域网发现与配网页打开 App。最后用 `HomeGuard_LVGL_Binary` 验证电脑两种连接方式，确认它们能与 ESP32 遥测并行。
4. **RFID**。单独烧录 `HomeGuard_RFID_Test` 获得稳定的版本号。在 RTOS 工程中，分别测实体卡 UID、手机 APDU、有效卡和未知卡、授权窗口内外开门及同卡长时间贴靠。 [RC522 接线和单测](../stm32/Projects/HomeGuard_F429/ModuleTests/README.md#任务三-rfid)
5. **独立验收项**。需要展示 FreeRTOS 时检查 RTT 数据流、任务栈余量和与裸机相同场景的采样数据。需要展示 Android 自更新时使用同签名的两个版本，验证手机能访问发布资产、失败换线和覆盖安装。分别记下固件或 APK 版本、接线、复现步骤和日志。 [FreeRTOS 实验](../stm32/Projects/HomeGuard_F429/Experimental/FreeRTOS/README.md) · [Android 发布](../app/README.md#应用内更新github-releases-自动打包签名)

[2026-12-08 代码审查记录](review.md) 保留原审查过程与故障修复。后续验收状态更新到本页。
