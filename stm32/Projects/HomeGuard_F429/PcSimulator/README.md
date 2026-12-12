# HomeGuard Windows LVGL SDL2 模拟器

这是复用 STM32 板载界面源码的 Windows x64 模拟器。逻辑画布为 **240 × 320**，默认以 `2×` 整数缩放显示，可按 `Z` 切到原始尺寸。用鼠标模拟单指点按，安防场景由 Windows 宿主模拟。暖色玄关界面有 [独立 SDL2 原型](../../../../simulator/Simulator/README.md)。

## 文件结构

- `homeguard_ui.h` / `homeguard_ui.c` 是 STM32 固件和模拟器共用的 LVGL 9.2.3-dev 界面源码，包含启动页、安防首页、传感器详情、触摸九宫格和两点校准。
- `homeguard_assets.h` / `homeguard_assets.c`：由 `tools/gen_lvgl_assets.py` 从 `simulator/assets/` 生成的原生 LVGL `RGB565` / `RGB565A8` / `A8` 位图资源数组。
- `windows_widgets.c`：SDL2 桌面宿主入口、安防仿真状态机与键盘情景热键；支持 `--dump-screenshots <dir>` 导出各页面 BMP 截图。

## 键盘情景热键

| 按键 | 功能说明 |
| --- | --- |
| `1` | 正常待机（`426 mm`，门关，IMU 就绪） |
| `2` | 近距告警（`300 mm`，红灯开，蜂鸣器关） |
| `3` | 补测 `301 mm`（解除近距告警） |
| `4` | 切换 `No echo` / `Out of range` |
| `5` | 触发 `Test Auth` 4 秒授权倒计时 |
| `6` | 授权窗口内合法开门（`+24.0°`） |
| `7` | 未授权非法破门（声光锁存告警） |
| `8` | 模拟关门（保留破门锁存，等待界面点击 `Clear`） |
| `9` | IMU 校准中（`42%`，保留已锁存告警） |
| `0` | 切换 IMU 掉线／重新连上，恢复通信后需要在 Sensors 页确认关门并归零 |
| `O` / `C` | 模拟开门（`+24.0°`）/ 关门（`0.0°`） |
| `↑` / `↓` | 测距增减 `±10 mm` |
| `←` / `→` | 门体转角增减 `±5.0°` |
| `T` | 切换 `Touch unavailable` 触摸锁状态 |
| `B` | 模拟板载 `B1 USER` 按键进入两点校准 |
| `R` | 重播 Boot Splash 开机动画 |
| `Z` | 切换 `1× (240×320)` / `2× (480×640)` 显示倍率 |

## 本机重新编译

在本目录使用 CMake 和 Visual Studio 2022 C++ Build Tools。先按 [依赖说明](../../../../docs/dependencies.md#sdl2-模拟器) 放置 SDL2 开发包。

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
.\build\Release\HomeGuard_LVGL_SDL2.exe
```

## 自动验证

构建后在同一目录运行：

```powershell
Push-Location build/Release
Start-Process .\HomeGuard_LVGL_SDL2.exe -ArgumentList '--bench-feedback', 'feedback.txt' -WindowStyle Hidden -Wait
Get-Content feedback.txt
Pop-Location
```

报告包含导航、授权、消警、触摸取消和归零的自动检查，以及动效开启和关闭两组时间与像素统计。使用默认 CMake 配置可得到完整统计。新检出需先构建，exe 和 SDL2.dll 均生成在 `build/Release/`。

## 位图资源

如需从 PNG 重新生成位图 C 数组：

```powershell
python .\tools\gen_lvgl_assets.py
```
