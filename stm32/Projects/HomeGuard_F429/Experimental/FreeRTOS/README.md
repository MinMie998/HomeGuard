# HomeGuard FreeRTOS 联调版

在 Keil 打开 [HomeGuard_LVGL_FreeRTOS.uvprojx](../../MDK-ARM/HomeGuard_LVGL_FreeRTOS.uvprojx)。两个目标共用原有 LCD、触摸和传感器接线，PC12 向 ESP32 发送二进制，PA9 为 115200 8N1。

| 目标 | PA9 | 测试授权 | HEX 相对 MDK-ARM 的路径 |
| --- | --- | --- | --- |
| HomeGuard_RTOS_Debug | 文本，另启用 RTT 诊断 | 开启 | Objects/RTOS_Debug/HomeGuard_RTOS_Debug.hex |
| HomeGuard_RTOS_Release | 二进制 | 关闭 | Objects/RTOS_Release/HomeGuard_RTOS_Release.hex |

2026-12-12 两个目标通过编译，尚未上板。裸机 LVGL 保留作对照。新增帧 6 为安防状态，帧 7 为刷卡结果，网关、Android、Node 和 Web Serial 已适配。见 [诊断工具](../../../../../tools/rtt/README.md)。

## 运行和验证

- Sensor 负责采样、读卡和安防逻辑，LVGL 负责触摸与显示，Comm 负责发送。触摸与 MPU6050 共用 I²C3，通过互斥锁协调。静态栈分别为 Sensor 3 KiB、LVGL 6 KiB、Comm 2 KiB、Idle 512 B。
- 先烧录 Debug，记录静止和连续切页时的 IMU 采样间隔、总线超时、串口丢包和各任务栈余量。断开 IMU 再接回，检查触摸响应与重新归零。若停在 HomeGuardRtos_Fault，检查调用栈。
- 测试实体卡、手机 HCE、重复贴卡、授权过期和消警。再切换 Release 确认测试授权不可用，并核对网关与电脑端数据。保留提交号、接线和实际现象。

## 参数与故障定位

- [应用参数](../../App/app_config.h) 集中管理距离、门角阈值、授权时长、蜂鸣器节奏、采样周期与超时。默认值保持不变。
- [I²C3](../../BSP/i2c_bus.c) 在启动任务中初始化。触摸和 IMU 在锁内访问和恢复控制器。触摸重连仍会在锁内调用原厂 IOE_Config。控制器复位无法保证恢复被硬件持续拉低的总线。
- 16 个发送槽中最后 4 个留给非周期消息。IMU 和测距先让位，刷卡、状态、设备事件等仍按入队顺序发送。状态入队失败会重试，刷卡无重传保证，检查 RTT 6、7、15。
- LCD 初始化仍早于任务启动。首次实测先检查能否进入 UI 和开启 RTT，测完再决定是否调整启动顺序、拆分 I²C 或加入看门狗。

## 内核来源

Kernel 包含任务、队列、链表、头文件与 RVDS ARM_CM4F 移植层，见 [许可证](Kernel/LICENSE.md)。

[FreeRTOS-Kernel V11.1.0](https://github.com/FreeRTOS/FreeRTOS-Kernel/tree/V11.1.0)
