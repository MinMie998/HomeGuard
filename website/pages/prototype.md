# LVGL · 暖色玄关原型

**C / LVGL / SDL2 / Python + Pillow**。从早期动效到可以点按的界面，目标是看清门的转角、距离刻度和触摸目标。这个原型没有连接真实传感器。

![暖色界面原型与七个交互页面](../../simulator/Simulator/preview.png)

## 源码怎么分工

- `simulator/DoorAnimation/build_preview.py` 负责离线制作门动画预览。下面的 GIF 展示视觉思路。
- `simulator/Simulator/prepare_art.py` 准备素材。`main.c` 的 `build_ui` 创建界面，`mouse_event` 接收操作，`verify` 检查模拟场景。
- CMake 复用 [板载版模拟器](./display.md) 的 LVGL 源码和 SDL2 依赖。两者的页面实现分别维护。

![开门、关门和清除告警的设计动画](../../simulator/DoorAnimation/HomeGuard_Door_Animation.gif)

## 构建和体验

先按板载版说明安装 C++ 工具链、CMake 和 SDL2。准备 Python 3，建议在虚拟环境中安装 Pillow。

```powershell
Set-Location simulator/Simulator
python -m pip install Pillow
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release --parallel 4
Set-Location build/Release
.\HomeGuard_UI_Validation.exe
```

用鼠标横拖切页，或点底部图标。进入 Settings → Touch test 检查九宫格，再进入 Buzzer test 点 Test beep，图标短亮，无实际声音。RFID test 只生成示例卡片。关闭窗口后运行 `.\HomeGuard_UI_Validation.exe --verify` 做脚本复测，确认退出码为 0。

![原型性能监控示例](../../simulator/Simulator/performance.png)

## 如何转到实机

先在 1× 原始尺寸检查可读性。拆分静态背景和变化区域，核算每张图的字节数，再移到共享的 `homeguard_ui.c`，用板端状态替换模拟值。当前裸机仍使用蓝色界面。
