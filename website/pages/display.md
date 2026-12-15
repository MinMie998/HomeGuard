# LVGL · 板载界面模拟器

**C / LVGL 9.2.3-dev / SDL2 / Windows x64**。如果想修改开发板实际使用的控件，从这一套开始。[暖色玄关](./prototype.md) 有独立入口。

![模拟启动页面](./images/01_splash.png)
![模拟待机页](./images/02_security_standby.png)
![模拟授权页](./images/04_security_auth.png)

以上是 Windows 程序导出的启动、待机和授权画面。逻辑尺寸为 240 × 320，截图来自模拟器的整数缩放输出。

## 一份界面，两套宿主

在 `stm32/Projects/HomeGuard_F429/PcSimulator` 中，`homeguard_ui.c` 创建页面和回调，`homeguard_assets.c` 保存编译期图片。Windows 的 `windows_widgets.c` 接收 SDL 鼠标和键盘，提供模拟状态。板端由 `UI/Lvgl/screen_lvgl.c` 处理显示和输入。改共享控件后，两边都要重编译。只改 Windows 快捷键不会改变板端行为。

板端使用 SPI 配置显示控制器，LTDC 持续输出像素，FMC 接外部 SDRAM。RGB565 整屏占 240 × 320 × 2 = 153600 字节。更新一个标签时可只提交变化区域，换页时仍可能重画整屏。

## 从源码编译

准备 Visual Studio 2022 C++ Build Tools、CMake 和 [SDL2 2.32.10 VC 开发包](https://github.com/libsdl-org/SDL/releases/download/release-2.32.10/SDL2-devel-2.32.10-VC.zip)。把包中的 `SDL2-2.32.10` 目录解压到本工程的 `deps/`。从仓库根执行。

```powershell
Set-Location stm32/Projects/HomeGuard_F429/PcSimulator
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
.\build\Release\HomeGuard_LVGL_SDL2.exe
```

保留 EXE 旁的 SDL2.dll。按 Z 回到原始尺寸，鼠标模拟单指触摸。

## 用键盘做一次回归

| 按键 | 检查现象 |
|---|---|
| 1 → 2 → 3 | 待机 → 300 mm 红灯亮 → 301 mm 熄灭 |
| 5 → 6 | 授权窗口内打开 |
| 7 → 8 | 异常开门再关门，点 Clear 解锁存 |
| 0 | 断开或恢复 IMU，检查重新归零提示 |
| B | 点左右两个校准点 |
| R | 重播启动页 |

## 截图和性能

在同一项目目录执行以下命令，首次生成画面。已有输出时换一个新目录。

```powershell
New-Item -ItemType Directory frames
.\build\Release\HomeGuard_LVGL_SDL2.exe --dump-screenshots frames
```

![性能区域上方](./images/08_perf_top.png)
![性能区域下方](./images/09_perf_bottom.png)

这些统计用于比较界面改动。Windows 的绘制耗时不能直接预测 Cortex-M4 的帧率。
