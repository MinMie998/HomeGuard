# HomeGuard 板载 LVGL 按键反馈与性能监测交接

实施对象是 STM32F429I-Discovery 的 **240×320** 板载 LVGL 界面。Windows SDL2 模拟器复用同一份界面源码。按键有两层反馈。有效触摸发生时立即提亮，操作提交后由实际页面或业务状态给出结果。

导航、Test Auth、Clear 与 Confirm Closed & Zero 的按键反馈已接入共享 UI，Windows 自动验证可复跑。板上触摸延迟与性能指标仍需实测。暖色原型独立使用首页顶部的性能面板按钮。 [复验记录](HANDOFF.md#当前功能与验证记录) · [暖色原型说明](../simulator/Simulator/README.md#局部刷新与性能监测)

## 第一阶段范围

| 按键 | 按下时 | 操作生效后的反馈 |
| --- | --- | --- |
| 右上角导航 | 立即提亮底色、描边 | 每次有效点击切换一页，页码和下一页标签同步更新 |
| `Test Auth` | 可用时立即提亮 | 授权成功后显示现有的 `Auth 4s` 倒计时，随后按 MCU 状态递减 |
| `Clear` | 可消警时立即提亮 | MCU 确认消警后，告警卡片退出破门告警样式，按键恢复禁用样式 |

传感器页的 **Confirm Closed & Zero** 也使用同样的反馈。固件开始校准后，按钮显示 `Calibrating (n%)`。门角和关门状态由固件更新。

## 动效参数和事件规则

- **有效按下**。在 `LV_EVENT_PRESSED` 后的首个可绘制帧提亮底色和描边。复用现有按键配色，保持文字可读，按钮位置、尺寸和命中区域固定。
- **正常松手**。从亮态用约 **120 ms** 缓出，恢复到按钮当时的外观。期间如果再次按下，取消上一段释放动画并立即显示新的按压反馈。
- **取消手势**。收到 `LV_EVENT_PRESS_LOST` 或 `LV_EVENT_INDEV_RESET` 时立即终止动画并恢复外观。本次手势应产生 **0 次**操作，即使松手前手指又移回按钮。触摸驱动发生 I²C 超时后会重置 LVGL 输入，并等待一次有效松手再接受下一次按压。
- **提交操作**。业务动作沿用 `LV_EVENT_CLICKED`。有效长按松手只提交一次。快速连续点击时，每次有效手势各提交一次。若按键在手势期间变为禁用或隐藏，取消当次反馈，并在提交前按最新状态检查可用性。
- **禁用状态**。灰色按键保持禁用外观。触摸不可用时沿用现有 `Touch unavailable` 界面。授权、消警和归零的可用性由现有条件决定。

## 代码入口

| 位置 | 用途 |
| --- | --- |
| [`PcSimulator/homeguard_ui.c`](../stm32/Projects/HomeGuard_F429/PcSimulator/homeguard_ui.c) | 通过 `feedback_init()` 注册共享按键反馈。操作入口为 `on_nav_event()`、`on_test_auth_event()`、`on_clear_alarm_event()`、`on_imu_zero_event()` |
| [`PcSimulator/homeguard_ui.h`](../stm32/Projects/HomeGuard_F429/PcSimulator/homeguard_ui.h) | 共享界面的状态和动作接口。继续使用 `HomeGuardUi_TakeAction()` 传递 `HG_ACTION_*` |
| [`UI/Lvgl/screen_lvgl.c`](../stm32/Projects/HomeGuard_F429/UI/Lvgl/screen_lvgl.c) | STM32 触摸输入、故障取消和 UI 动作转交。对照 `PollTouch()` 与 `Screen_Update()` 验收 |
| [`App/security.c`](../stm32/Projects/HomeGuard_F429/App/security.c) | 授权与消警的权威状态。授权有效期当前为 4 秒。消警成功后，近距离告警仍按实际测距显示 |

共享界面中 `HOMEGUARD_BUTTON_FEEDBACK_ANIM` 默认为 1，按键正常松手后约 120 ms 缓出。Windows 版可通过同名 CMake 选项控制。共享 UI 源码需兼容 Windows C11 和 Keil ARM Compiler 5 的 C99 配置。

## 验收步骤

**Windows SDL2 快速验收**

按 [Windows SDL2 构建说明](../stm32/Projects/HomeGuard_F429/PcSimulator/README.md) 配置后，从仓库根目录运行下方命令。

```powershell
Set-Location stm32/Projects/HomeGuard_F429/PcSimulator
cmake --build build --config Release
.\build\Release\HomeGuard_LVGL_SDL2.exe
```

自动检查和按键动效 A/B 测量使用 `--bench-feedback`，命令见 [模拟器自动验证](../stm32/Projects/HomeGuard_F429/PcSimulator/README.md#自动验证)。

| 场景 | 操作和预期 |
| --- | --- |
| 导航 | 鼠标按住右上角，观察提亮。原地松手只切一页。拖出按钮再松手，保持当前页 |
| Test Auth | 按键盘 `1` 进入门关且待机的场景。点 **Test Auth** 后才出现 `Auth 4s`。长按再松手只提交一次 |
| Clear | 按键盘 `7` 模拟破门，此时 **Clear** 禁用。再按 `8` 模拟关门，点 **Clear** 后锁存告警解除，按钮变灰 |
| 连点和禁用 | 快速连点导航，核对切页次数。按住时切换到按钮禁用的场景，松手时没有动作和残留高亮 |
| 触摸锁 | 按键盘 `T` 切换触摸可用状态，检查按键隐藏和恢复，确认恢复后的第一次正常点击有效 |

**STM32 上板验收**

1. 在 Keil 编译 `HomeGuard_LVGL` 和 `HomeGuard_LVGL_Binary`。用屏幕重复点按、长按、滑出取消和告警消除。
2. 用可控的触摸读失败注入验证 I²C 超时取消。已按下时发生超时应恢复样式、没有点击，随后确认真实松手，再测试下一次有效按压。
3. 按下节流程结合按键动效和性能监测，比较启用与关闭缓出的表现。

## 性能监测与动效联合验收

### 调试配置

Keil 的 `HomeGuard_LVGL` 文本版和 FreeRTOS 实验版已定义 `HOMEGUARD_PERF_MONITOR=1`，每秒通过 PA9 输出一行 `PERF`。二进制版默认关闭。板上 SysMon 屏显和独立内存角标默认关闭。Windows 板载模拟器的 CMake 默认启用性能和堆监测。 [板载 LVGL 配置](../stm32/Projects/HomeGuard_F429/UI/Lvgl/lv_conf.h) · [模拟器 CMake 选项](../stm32/Projects/HomeGuard_F429/PcSimulator/CMakeLists.txt)

SysMon 角标用于快速看趋势，可显示 LVGL 刷新速率、平均渲染时间和平均像素提交时间。默认的 `CPU%` 由 `lv_timer_handler()` 的忙碌时间估算。触摸 I²C、IMU 和串口耗时需要单独统计。堆监控记录 LVGL 堆池的当前用量、峰值和碎片率。

### 统计口径

| 指标 | 单位 | 测量方法 |
| --- | --- | --- |
| 按压反馈延迟 | ms | 从可用按键收到 `LV_EVENT_PRESSED` 开始，计到与该按钮区域相交的第一笔像素提交完成。切页的提交另计 |
| 绘制和提交耗时 | ms | 用 LVGL 渲染事件或计时点记录耗时。统计切页最慢一帧，单独记录 `FlushDisplay()` 复制像素的耗时 |
| 像素提交量 | KiB/次、KiB/s | 在板端 [`FlushDisplay()`](../stm32/Projects/HomeGuard_F429/UI/Lvgl/screen_lvgl.c) 按实际提交矩形累计 `宽 × 高 × 2` 字节，按更新场景和时间窗汇总 |
| IMU 采样间隔 | ms | 在 [`app_sensors.c`](../stm32/Projects/HomeGuard_F429/App/app_sensors.c) 记录相邻两次成功采样时间戳之差。在 IMU 在线且有连续采样的场景记录最大值和超过 **100 ms** 的次数。常规采样间隔目标为 **20 ms** |
| 资源占用 | KiB、% | Keil 记录 Flash 和片内 SRAM。LVGL 堆监控记录当前值、峰值和碎片率 |

STM32 端可用毫秒节拍统计采样间隔，用 DWT 周期计数细分渲染和复制耗时。正式统计时隐藏 SysMon 角标，避免角标的周期性重绘混入按键测量。通过调试器读累计计数，或在文本调试版每 **1 秒**输出汇总。二进制串口继续输出协议帧。

### 对照测试

1. 使用相同的传感器更新频率、页面和操作顺序，各跑一轮**关闭新增动效**和**开启新增动效**。两轮使用相同的计时设置。
2. 两轮都覆盖待机、连续数据更新时点按、快速连点、滑出取消和连续切页。建议每种按键至少做 **30 次**有效点击，记录样本数、延迟中位数、P95 和最大值。按键提亮与切页分开记录。
3. 对照两轮的像素提交量、绘制峰值和 IMU 最大采样间隔。特别记录新增动效是否引入大范围重绘，或在正常操作时导致超 **100 ms** 的间隔和门角参考失效。Windows 用于验证视觉、交互和刷新面积。板上耗时、IMU 间隔和实际堆水位由 STM32 运行结果给出。

## 记录实机结果

记录导航、授权、消警和归零的点按结果，注明取消手势的测试方法，附上动效开启和关闭时两组性能数据。记录固件目标与提交编号，实板未完成的项目标为待验证。
