# 构建依赖

## STM32 固件

使用 Keil µVision、ARM Compiler 5 和 STM32F4 设备包。将 ST 的 `STM32F429I-Discovery_FW_V1.0.1` 原厂固件包解压。在仓库根目录执行下方命令，参数填写包含 `Libraries` 和 `Utilities` 的那一层目录。

```powershell
.\stm32\import-sdk.ps1 -SdkPath 'D:\Path\STM32F429I-Discovery_FW_V1.0.1'
```

脚本导入 Keil 工程所需的 CMSIS、标准外设库、板卡 BSP 和公共字体。文件保留 ST 固件包内的相对目录，由本机管理。 [ST 开发板资料](https://www.st.com/en/evaluation-tools/32f429idiscovery.html)

LVGL 源码版本为 9.2.3-dev，对应提交 `933b2352bfec08b231e289546286aa0ef63d5ef8`，构建所需文件和 MIT 许可随仓库保存。FreeRTOS 实验使用 V11.1.0。 [LVGL 版本头文件](../stm32/Projects/HomeGuard_F429/PcSimulator/upstream/lvgl/lv_version.h) · [LVGL 上游提交](https://github.com/lvgl/lvgl/tree/933b2352bfec08b231e289546286aa0ef63d5ef8)

## ESP32、上位机和 Android

| 组件 | 环境 | 本地配置 |
| --- | --- | --- |
| ESP32 网关 | ESP-IDF 6.1、ESP32-S3 工具链 | 从已加载 ESP-IDF 的终端运行 `idf.py`。默认目标由 `esp32/sdkconfig.defaults` 指定，Wi-Fi 通过配网页配置 |
| 上位机 | Node.js 20 或更新版、Chrome 或 Edge | 后端从锁文件用 `npm.cmd ci` 安装依赖。前端为静态文件，`start_ui.bat` 用 Node 启动本地服务 |
| Android | JDK 21、Android SDK Platform 36 | 使用仓库内 Gradle Wrapper。SDK 由 `ANDROID_HOME` 或 `app/local.properties` 的 `sdk.dir` 指定 |

[ESP32 构建与配网](../esp32/README.md) · [上位机接入](BACKEND_HANDOFF.md) · [APK 构建与发布](../app/README.md)

## SDL2 模拟器

使用 Visual Studio 2022 C++ Build Tools、CMake 及 SDL2 2.32.10。暖色 UI 原型另需 Python 3 和 Pillow。

下载 [SDL2-devel-2.32.10-VC.zip](https://github.com/libsdl-org/SDL/releases/download/release-2.32.10/SDL2-devel-2.32.10-VC.zip)，将其中的 `SDL2-2.32.10` 目录解压到 `stm32/Projects/HomeGuard_F429/PcSimulator/deps/`。两个 CMake 工程共用这一份 SDL2。使用其他安装位置时，在 CMake 配置命令中用 `-DSDL2_DIR=...` 指向开发包中的 `cmake` 目录。
