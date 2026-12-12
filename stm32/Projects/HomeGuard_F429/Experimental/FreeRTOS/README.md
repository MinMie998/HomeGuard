# HomeGuard LVGL FreeRTOS 实验

在 Keil 打开 [HomeGuard_LVGL_FreeRTOS.uvprojx](../../MDK-ARM/HomeGuard_LVGL_FreeRTOS.uvprojx)，选择 `HomeGuard_LVGL_FreeRTOS`。串口为 USART1、115200 8N1 文本，构建后烧录文件位于 `MDK-ARM/Objects/FreeRTOS/HomeGuard_LVGL_FreeRTOS.hex`。板卡沿用已有的 LCD、触摸和传感器接线。

当前已通过编译，调度、节拍、栈余量和传感器联动待上板验证。HomeGuard 任务集中处理 LVGL、触摸、采样和安防逻辑，沿用触摸和 MPU6050 共用 I²C3 的顺序。低优先级心跳任务每 500 ms 翻转一次板载绿灯。SysTick 由 FreeRTOS 接管，1 ms 的 Tick Hook 更新原有应用时基。常规双板演示使用裸机 LVGL 目标。 [项目交接](../../../../../docs/HANDOFF.md)

## 上板观察

1. 烧录实验 HEX。检查 LCD 正常启动，串口继续上报，绿灯每 500 ms 切换一次。
2. 点按和切页，确认触摸、超声波、门角、声光告警和消警都能工作。记录串口中的 UI 性能与 IMU 采样统计。
3. 如需比较，烧录原 HomeGuard_LVGL HEX，使用相同的操作和测距场景。此版本的界面和采样仍在同一个任务，实验结果用于验证移植和建立基线。
4. 若出现断点停在 HomeGuardRtos_Fault，请在调试器中检查调用栈。实验启用了 FreeRTOS 断言和任务栈溢出检查。

## 内核来源

Kernel 目录保留 FreeRTOS-Kernel V11.1.0 的任务、链表、头文件及 RVDS ARM_CM4F 移植层。应用、心跳与空闲任务使用静态栈，分别预留 4 KiB、512 B 和 512 B。内核许可证见 [LICENSE.md](Kernel/LICENSE.md)。

[FreeRTOS-Kernel V11.1.0](https://github.com/FreeRTOS/FreeRTOS-Kernel/tree/V11.1.0)
