# HomeGuard Windows 界面验证

构建后打开 `build/Release/HomeGuard_UI_Validation.exe`，旁边保留 SDL2.dll。窗口按 240×320 原始尺寸显示。

- 在首页、传感器、设置页按住鼠标横拖，或点底部三个图标切页。
- 在设置页点 Touch test，按下或拖动以检查九宫格落点、坐标。
- 点 Touch calibration，依次点左右十字，然后点 Done。横拖到十字不会算作一次校准点击。
- 点 RFID test，点击中间卡片即可读到一个示例 UID。点击顶部 RC522 状态卡可以切换在线和离线。离线时保留最近一次 UID，但不会更新。
- 点 Buzzer test，再点 Test beep，图标高亮 120 ms 后恢复。此项仅模拟状态，不播放声音。

这是独立的 LVGL SDL2 原型。首页复用暖光玄关和测距刻度，并为主页面切换留出底部导航。距离、姿态、读卡和蜂鸣器均为模拟数据，触摸校准也不写入板载参数。STM32 固件和原 Windows 模拟器仍使用各自的工程。

## 编译与复测

需要 Visual Studio 2022 Build Tools、CMake 及安装 Pillow 的 Python。程序从板载 UI 模拟器引用同一份 LVGL 源码及 SDL2。先按 [依赖说明](../../docs/dependencies.md#sdl2-模拟器) 放置 SDL2 开发包，再从 `simulator/Simulator/` 执行。

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release --parallel 4
Push-Location build/Release
Start-Process .\HomeGuard_UI_Validation.exe -ArgumentList '--verify' -WindowStyle Hidden -Wait
Get-Content validation.txt
Pop-Location
```

复测生成的验证日志位于 `build/Release/validation.txt`。 [模拟器实图](preview.png)

## 局部刷新与性能监测

在首页点击 Wi-Fi 左边的柱形图按钮，可以显示或隐藏性能面板。面板默认关闭，随首页一起滑动，切页时暂停采样。返回首页会恢复进入切页前的开关状态。面板每秒显示绘制帧率、LVGL 忙碌比例、平均绘制耗时与 RGB565 像素提交量。这些读数来自 Windows 模拟器。

按空格重放门扇开合和测距变化。门扇使用 31 个预渲染姿态，在约 900 ms 内完成一次开门或关门，两端动作较慢。单张门扇图块为 67×117，玄关底图固定。测距数字依然每 120 ms 更新，圆点在两次读数之间移动。复测记录门扇与距离的实际 LVGL 刷新范围及提交字节数，并验证性能面板只在首页出现。真实传感器、STM32 帧率及资源占用仍需上板验证。

[门扇和性能面板实图](performance.png)
