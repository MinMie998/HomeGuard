# 性能诊断与故障复盘

## 首页为什么显示 Unknown

![一次实机启动后的有效角度](./images/LCD-after-boot.png)

看图中 Closed 与 +0.0°。这个数依赖关门基准和连续采样。一次实机测试约 41 秒后记录到 3 次连续读取失败、1 次 I²C 恢复和 1 次离线，触摸累计超时 7 次，之后 ST-LINK 失联。记录不足以区分总线、供电、接线或其他原因。

先用 PA9 文本记录 `IMU_ERR`，对比静置、切页和转门三种情况。MPU6050 与触摸共享 I²C3，查看 `BSP/i2c_bus.c`、`BSP/mpu6050.c` 和 `App/imu_motion.c`。单次读失败不立即丢弃零点。连续 3 次读失败、读失败距有效样本超过 100 ms、有效采样间隔超过 150 ms 或连续两次间隔超过 100 ms，都会使参考失效。

通信恢复后把模型关好并静置，点 Closed? Zero 或 Sensors 页的 Confirm Closed & Zero。确认 Closed 后再清除旧告警。若故障重复，记录采样间隔和错误计数，不要用固定零值掩盖问题。

## FreeRTOS 实验工程

**C / FreeRTOS V11.1.0 / Keil**。先导入 [ST 库](./hardware.md)，打开 `MDK-ARM/HomeGuard_LVGL_FreeRTOS.uvprojx`。选 `HomeGuard_RTOS_Debug` 编译文本与 RTT 版，或 `HomeGuard_RTOS_Release` 编译二进制版。查看 `Experimental/FreeRTOS/homeguard_rtos.c` 的任务划分，`diag.c` 记录诊断。Sensor 处理采样和业务，LVGL 处理触摸和显示，Comm 发送，共享 I²C3 通过互斥锁协调。

和裸机分别记录静置、连续切页、通信繁忙时的最大采样间隔、超时、串口丢帧和任务栈余量。只有在相同接线和场景下比较才有意义。已有编译记录，未据此判定实板性能优劣。

## RTT 录制与回放

**Python 3.10+ / PowerShell 7 / OpenOCD**。RTT 通过 ST-LINK 的 SWD 读取内存缓冲，与 USART1 独立。运行 Debug 目标并退出 Keil 调试会话，保持探针连接。在 Windows 仓库根目录运行 `.\tools\rtt\start.cmd`。它启动本机 9090 服务和 `capture.py`，也可以使用 [终端](./terminal.md) 菜单 3，二选一。

收到数据后静置 5 秒，按 F8 标记，做一次切页，再等 5 秒按 Q。检查 sessions 下的 events.jsonl、events.md 和标记 CSV。标记使用电脑接收时间，缓冲积压会引入误差。没有硬件时用终端菜单 2 练习。

## 还有哪些拓展

`experiments/ota` 保存升级实验。常规演示通过 ST-LINK 烧录，不把旧实验当作现成的远程升级入口。优先确认共享总线稳定性，再根据实际耗时决定是否使用 DMA2D。
