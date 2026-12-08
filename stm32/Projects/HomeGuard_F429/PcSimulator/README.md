# HomeGuard Windows LVGL SDL2 模拟器

在 Windows x64 直接运行 [HomeGuard_LVGL_SDL2.exe](build/Release/HomeGuard_LVGL_SDL2.exe)（依赖同目录 `SDL2.dll`）。程序以 **240 × 320** LVGL v9.2 逻辑画布运行完整 HomeGuard 车载式板载界面（默认 `2×` 整数缩放 `480 × 640` 显示，可按 `Z` 切换 `1×` / `2×`），使用鼠标模拟单指触摸点按，并与 `App/security.c` 保持相同的安防状态机逻辑。

## 文件结构

- `homeguard_ui.h` / `homeguard_ui.c`：纯 LVGL v9.2 C11 界面模块（无 SDL 依赖，便于后续直接移植到 STM32F429 工程），包含 Boot Splash 启动页、安防首页、传感器详情页、触摸九宫格页与两点触摸校准层。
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

如需从 PNG 重新生成位图 C 数组：

```powershell
python .\tools\gen_lvgl_assets.py
```
