# STM32 · 从官方例程到独立工程

**语言与环境**　C、启动汇编、Keil µVision、ARM Compiler 5、STM32F4 设备包。板卡为 STM32F429I-Discovery，使用标准外设库。工程根目录为 `stm32/Projects/HomeGuard_F429`。

## 准备依赖

从 [ST 开发板资源](https://www.st.com/en/evaluation-tools/32f429idiscovery.html) 准备 `STM32F429I-Discovery_FW_V1.0.1`。解压后确认同一级有 Libraries 和 Utilities。在仓库根目录的 PowerShell 执行，路径改为本机实际位置。

```powershell
.\stm32\import-sdk.ps1 -SdkPath 'D:\SDK\STM32F429I-Discovery_FW_V1.0.1'
Set-Location stm32/Projects/HomeGuard_F429/MDK-ARM
.\HomeGuard_LVGL.uvprojx
```

导入脚本补齐 CMSIS、标准外设库、Discovery BSP 和字体。LVGL 随仓库提供。Windows 模拟器的 SDL2 不参与板端编译。

## 想自己建一遍工程

1. 在独立目录复制官方板卡 LCD 例程的工程骨架，先验证未修改的时钟、启动文件、下载算法和屏幕。选用与实板一致的 F429 型号，避免同时加入两份启动文件。
2. 按下面的分层建 Group，用 Add Existing Files 加入源文件。Group 只管工程视图。C/C++ 的 Include Paths 决定头文件搜索位置，必须随实际路径调整。
3. 对照 `HomeGuard_F429.uvprojx` 保留 `USE_STDPERIPH_DRIVER`、`STM32F429_439xx` 等工程定义，先做普通 LCD、触摸和串口。另建 LVGL 目标，对照 `HomeGuard_LVGL.uvprojx` 加入 LVGL、共享 UI、配置头和板端移植层，开启 C99。
4. 复制文本目标，给副本定义 `HOMEGUARD_BINARY_TELEMETRY`，分开 Objects 目录和输出文件名。对照 `Comm/telemetry.c` 理解编译分支。复现现成工程直接选择已有目标即可。

## 接线

![MCU 信号方向图，I²C 为共享双向总线](./images/wiring.svg)

断电接线，模块按各自规格供电，所有信号共地。HC-SR04 的 ECHO 经分压接 PA5。MPU6050 地址为 `0x68`，与板载触摸共用 I²C3。PG14 是板载红灯。电脑端用 3.3 V 逻辑的 USB 转串口，RX 接 PA9，PA10 留空。网关另接 PC12，不占电脑串口。

## 编译和烧录

在 Keil 选择 `HomeGuard_LVGL`，Rebuild 后看错误和警告。默认产物为 `Objects/LVGL/HomeGuard_LVGL.hex`。二进制目标 `HomeGuard_LVGL_Binary` 输出到 `Objects/LVGL/Binary/`。先确认工程、目标板、已有固件备份和 ST-LINK 的 SWD 设备，再用 Download 写入并复位。烧录会替换原固件。

**首次验证**　看启动画面，点右上角依次切 Sensors、Touch，再回首页。串口选 115200、8N1，看是否出现 HG1。若只有二进制字节，先核对目标。没有传感器时不要求门角有效。

## 从哪里读代码

| 目录 | 从这里追踪 |
|---|---|
| Core | 时钟、节拍和异常入口 |
| BSP | `hc_sr04.c`、`mpu6050.c`、`i2c_bus.c`、`touch.c` 和 `uart.c` |
| App | `main.c` 调度，`app_sensors.c` 采样，`imu_motion.c` 解算，`security.c` 判定 |
| UI / PcSimulator | `UI/Lvgl/screen_lvgl.c` 连接板卡，`homeguard_ui.c` 建控件 |
| Comm | `telemetry.c` 把同一份状态编码到两路串口 |
