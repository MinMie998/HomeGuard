# HomeGuard 代码审查与修复报告

日期 2026-12-08。

此页保留当时的审查和复测记录。后续构建、实板进度与待办见 [当前项目交接](HANDOFF.md)。

## 范围与方法

沿正常入口追踪 STM32 的启动、采样、门禁告警、LVGL 和 FreeRTOS 调度，复查 ESP32‑S3 收包、STM32 UART5 Bootloader 与 A/B 回退，并检查上位机的二进制解码、SSE、Web Serial、页面状态和 SDL2 验证工程。第三方 LVGL、FreeRTOS、ESP‑IDF 与 ST 外设库按调用边界核对。审查发生于迁移前，依据当时的源码、编译产物和复测。

使用两份 GitHub 清单核对失败路径、调用影响和回归证据。时钟和寄存器行为用 ST 手册对照。 [Trail of Bits differential-review](https://github.com/trailofbits/skills/blob/main/plugins/differential-review/skills/differential-review/SKILL.md) · [embedded-review](https://github.com/ylongw/embedded-review/blob/main/SKILL.md) · [外设接口清单](https://github.com/ylongw/embedded-review/blob/main/references/hardware-interface.md) · [中断并发清单](https://github.com/ylongw/embedded-review/blob/main/references/interrupt-safety.md) · [STM32F429 RM0090 时钟章节](https://www.st.com/resource/en/reference_manual/rm0090-stm32f405415-stm32f407415-stm32f417-stm32f427437-and-stm32f429439-advanced-armbased-32bit-mcus-stmicroelectronics.pdf#page=157)

## 已修复的问题

| 优先级 | 触发条件和影响 | 修复与验证 |
| --- | --- | --- |
| P1 | F429 外部时钟没就绪时，原启动代码仍进入 PLL 锁定等待。PLL、过驱动和时钟切换的无限等待也会造成上电无显示、无串口诊断。OTA Bootloader 原来走同一套 PLL 初始化。 | 应用启动的硬件等待加上限。失败时通过 USART1 上报 `clock_failed`，停止启动依赖高速时钟的 LCD/SDRAM。Bootloader 独立保持复位默认内部 HSI，交给应用前清理 UART5 和 SysTick 的状态。时钟事件解码和状态已通过测试，真实时钟异常与 UART 波特率待板测。 |
| P1 | ESP32 网关原先收到结构有效的包头就擦除暂存 Flash，直到收完整包才做认证。无效包会造成不必要的擦写。 | `HGF5` 先验证清单 HMAC 并查询 STM32 版本，再擦暂存区。写入后从 Flash 读回，核对双槽镜像 SHA‑256 和 CRC32，然后才开始 STM32 更新。主机回归覆盖修改清单和镜像后验证失败，ESP-IDF 配置版构建通过。 |
| P1 | 试启动失败的槽仍可能有正确的 CRC。只有这类槽时，旧的恢复模式会每 15 秒重启。串口数据偏移也容易让帧头一直错位。 | 恢复等待看是否存在可启动的槽；无可启动镜像时持续等串口。有可启动槽且升级停止推进时才超时重启。收到状态查询不会延长擦写会话。固件在字节流中重新匹配帧头，ESP32 在新版本重启后留足看门狗回退观察窗口。主机测试覆盖失败槽选择和噪声后的帧头恢复。 |
| P2 | MPU6050 在首次校准时，只要两次采样相差超过 100 ms，就会锁住校准，必须手动归零。 | 启动校准中断时重新采集静止样本；姿态已经建立后仍撤下不可靠的基准。裸机在屏幕初始化之前建立实际时基。主机测试覆盖首次校准停顿、正常归零、运行中缺样与时基回绕。 |
| P2 | 串口或 SSE 断开后，旧测距、门角和设备就绪状态仍可能显示。并行请求初始快照时，较慢的旧 HTTP 响应会覆盖新 SSE 数据。 | 串口断开即撤下当前读数，保留事件记录和累计统计。SSE 首帧负责初始化，后续沿同一连接更新。前端断开时立即清除实时姿态，显示 `ATTITUDE · --`。后端和上位机测试覆盖断线数据与 SSE 顺序。 |
| P2 | 串口选择框尚未关闭时切换数据源，较迟打开的串口可能抢回界面。事件列表有上限，但去重集合原先持续增长。 | 上位机只接受当前连接请求和当前数据源；迟到的旧端口会被关闭。TypeScript 串口适配器限制同一 store 的并发打开。前端限制事件去重集合大小。主机测试覆盖这三种情况。 |

## 验证结果

- ARM Compiler 5 重新构建标准 LCD 文本版、标准 LCD 二进制版、LVGL 文本版、LVGL 二进制版、FreeRTOS 实验版、OTA Bootloader 与 A/B 镜像。ESP-IDF 6.1 使用测试配置构建 ESP32‑S3 网关。
- 后端 `npm test` 8 项。上位机 `node --test tests/host_ui.test.mjs` 3 项。Windows SDL2 界面验证 52 项。另运行 IMU 校准、OTA 启动选择、固件包认证和组合 HEX 布局的主机回归。
- 审查期间 Windows 未识别到 ST‑LINK，烧录、真实 I²C 故障注入和板上 OTA 当时均未验证。

## 当时记录的上板检查

1. 对照串口启动事件、时钟状态、FreeRTOS 绿灯和触摸启动。用工程专用的故障注入构建验证时钟异常的串口提示。
2. 同时运行触摸、MPU6050 和测距，再模拟 IMU 掉线与恢复。记录 I²C 超时及恢复、IMU 采样间隔、触摸延迟和 RTOS 栈余量。
3. 当时计划核对真实 RFID UID 与 4 秒授权联动、ESP32 日常遥测和 Wi-Fi 图标。现行联调顺序见 [项目交接](HANDOFF.md#建议实机验收顺序)。

**OTA 历史记录**　升级实验已归档，相关审查结果和上板验收方法保留在归档说明中。 [OTA 实验归档](../experiments/ota/README.md)

**后续性能验证**　当前 FreeRTOS 实验把 LVGL、触摸和采样放在同一任务，USART1 文本发送仍可能占用处理时间。先用板载监控记录切页、串口连续输出、I²C 超时三种场景，再按测量结果决定发送缓冲或 DMA2D 的改动。动画素材的体积和机器端刷新耗时分别测量。
