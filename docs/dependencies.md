# 构建依赖

## STM32 固件

使用 Keil µVision、ARM Compiler 5 和 STM32F4 设备包。将 ST 的 `STM32F429I-Discovery_FW_V1.0.1` 原厂固件包解压。在仓库根目录执行下方命令，参数填写包含 `Libraries` 和 `Utilities` 的那一层目录。

```powershell
.\stm32\import-sdk.ps1 -SdkPath 'D:\Path\STM32F429I-Discovery_FW_V1.0.1'
```

脚本导入 Keil 工程所需的 CMSIS、标准外设库、板卡 BSP 和公共字体。文件保留 ST 固件包内的相对目录，由本机管理。 [ST 开发板资料](https://www.st.com/en/evaluation-tools/32f429idiscovery.html)

LVGL 源码采用上游提交 `933b2352bfec08b231e289546286aa0ef63d5ef8`，构建所需文件和 MIT 许可随仓库保存。FreeRTOS 实验使用 V11.1.0，保留内核许可及源码头部声明。 [LVGL 上游提交](https://github.com/lvgl/lvgl/tree/933b2352bfec08b231e289546286aa0ef63d5ef8)

## SDL2 模拟器

使用 Visual Studio 2022 C++ Build Tools、CMake 及 SDL2 2.32.10。暖色 UI 原型另需 Python 3 和 Pillow。

下载 [SDL2-devel-2.32.10-VC.zip](https://github.com/libsdl-org/SDL/releases/download/release-2.32.10/SDL2-devel-2.32.10-VC.zip)，将其中的 `SDL2-2.32.10` 目录解压到 `stm32/Projects/HomeGuard_F429/PcSimulator/deps/`。两个 CMake 工程共用这一份 SDL2。使用其他安装位置时，在 CMake 配置命令中用 `-DSDL2_DIR=...` 指向开发包中的 `cmake` 目录。
