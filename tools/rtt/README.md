# HomeGuard RTT 诊断

1. 烧录 [HomeGuard_RTOS_Debug 实验目标](https://github.com/MinMie998/HomeGuard/tree/feature/rtos-integration/stm32/Projects/HomeGuard_F429/Experimental/FreeRTOS)。退出 Keil 调试会话，让板子正常运行，保持 ST-LINK 连接。
2. Windows 安装 PowerShell 7、Python 3.10+ 和带 ST-LINK、RTT 支持的 OpenOCD。将 openocd.exe 加到 PATH，脚本也会查找本机 D 盘 Espressif 工具目录。双击 `start.cmd`。脚本仅在本机启动 9090 端口，不烧录或复位目标。已自行启动 RTT 服务时直接运行 `python capture.py`。
3. 看到“正在接收”后先录制 5 秒。在采集窗口有焦点时按 F8 标记，继续操作至少 5 秒后按 Q 结束。程序只关闭自己启动的 OpenOCD。日志在 `sessions/日期时间/`，不提交 Git。
4. `events.jsonl` 保存原始记录，`events.md` 汇总全程和标记窗口，`mark-001.csv` 等文件按电脑接收时间截取。串流积压会影响 F8 对齐。用 `python capture.py --replay sessions/目录名/events.jsonl` 重建报告。

也可使用 [Node 开发终端](../../desktop/backend/TUI.md) 菜单 3 启动同一套 OpenOCD 配置。两套采集器选一个运行。

## 字段

通道 0，每条 20 字节，小端 `<2sBBIIII`，依次为 HG、类型、版本 1、序号、板上毫秒、a、b。开机后 32 位计数可能回绕。序号缺口可能来自 4096 字节环形缓冲满，不能直接当作传感器漏采。

| 类型 | a | b |
| --- | --- | --- |
| 1 | IMU 采样时刻 ms | 0 |
| 2 / 3 | 等待 I²C 的毫秒数 / 等待超时阈值 ms | 0 / 超时累计 |
| 4 | 持锁时长 ms，至少 2 ms | 1 为 Sensor，0 为 UI |
| 5 | 调度迟到 tick，1 tick 为 1 ms | 0 |
| 6 | PC 串口累计丢弃 | 网关串口累计丢弃 |
| 7 | 通信队列累计丢弃 | PC 发送峰值 |
| 8 | Sensor 栈历史最小余量 B | LVGL 栈历史最小余量 B |
| 9 | Comm 栈历史最小余量 B | 总线超时累计 |
| 10 | Screen_Update 调用耗时 ≥10 ms | 0 |
| 11 | 未入队操作码 | 是否请求归零 |
| 12 | 页面切换 μs | 提交字节数 |
| 13 | 渲染峰值 μs | 复制峰值 μs |
| 14 | 采集与计算阶段峰值 ms | 读卡与授权阶段峰值 ms |
| 15 | Sensor 整轮工作峰值 ms | 非周期消息累计丢弃次数（已计入类型 7） |

14 和 15 每秒汇总。计时包含抢占与等待，不含周期末主动休眠。小于 1 ms 的操作可能记录为 0。不同峰值可能来自不同轮次，不能相加估算 CPU 占用。

## 在仓库根目录复测

```powershell
python tests/test_rtt.py
$s = 'stm32/Projects/HomeGuard_F429'
gcc "-I$s/BSP" tests/reader.c -o "$env:TEMP/hg_reader.exe"
& "$env:TEMP/hg_reader.exe"
gcc "-I$s/App" "-I$s/BSP" tests/imu_gap.c "$s/App/imu_motion.c" -o "$env:TEMP/hg_gap.exe"
& "$env:TEMP/hg_gap.exe"
gcc -Itests/stubs "-I$s/App" "-I$s/BSP" tests/security.c "$s/App/security.c" -o "$env:TEMP/hg_security.exe"
& "$env:TEMP/hg_security.exe"
```

这些用例不访问硬件。真实探针连接、触摸时延和板上资源余量需另测。
