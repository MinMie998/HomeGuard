# HC-SR501 与 RFID 独立模块测试

在 Keil 打开 `MDK-ARM/HomeGuard_ModuleTests.uvprojx`，每次选择一个目标。两个目标都通过 USART1（`PA9 TX`、`115200 8N1`）打印文本，用串口助手和板载绿灯 LD3 观察结果。单测结束后，重新烧录 `HomeGuard_LVGL` 或 `HomeGuard_LVGL_Binary` 回到安防主线。

| 目标 | 固件输出 | 观测内容 |
| --- | --- | --- |
| `HomeGuard_PIR_Test` | `MDK-ARM/Objects/ModuleTests/PIR/HomeGuard_PIR_Test.hex` | PD7 原始电平 |
| `HomeGuard_RFID_Test` | `MDK-ARM/Objects/ModuleTests/RFID/HomeGuard_RFID_Test.hex` | SPI4 上的 MFRC522 版本寄存器 |

## 任务二 HC-SR501

PIR 已退出当前演示，以下步骤保留给独立模块排查。

1. 断电接线。模块 **OUT 接 PD7（P1-35）**，GND 与开发板共地，VCC 按模块标注接入。
2. 烧录 PIR 测试目标。等待预热期间的输出变化稳定，保持正前方无人移动，记录 `PIR PD7: OUT=0` 时的表现。
3. 在传感器前横向移动，观察 `OUT=1` 和绿灯点亮。停止移动后记录回到低电平所需时间。程序在电平变化时立即输出，并每秒补报一次。

原任务二曾要求以 PIR 活动过滤近距告警。当前主线只按有效距离 ≤30 cm 判定近距红灯。

## 任务三 RFID

先确认模块丝印与接口。下面的引脚表和测试目标适用于 **MFRC522 SPI 模块**。

| RC522 模块端 | 开发板端 | 用途 |
| --- | --- | --- |
| 3.3V | 3 V（P2-1） | 模块供电 |
| RST | PE3（P1-16） | 复位，低有效 |
| GND | GND（P2-63） | 共地 |
| IRQ | PF6（P2-3，预留） | 驱动将 PF6 配置为上拉输入，预留给 EXTI6。轮询单测可悬空 |
| MISO | PE5（P1-14） | SPI4 主机输入 |
| MOSI | PE6（P1-11） | SPI4 主机输出 |
| SCK | PE2（P1-15） | SPI4 时钟 |
| SDA | PE4（P1-13） | SPI 片选 CS/NSS，由 GPIO 控制，低有效 |

模块 3.3V 接板上标为 **3V** 的电源脚。排针编号见 [ST 板卡手册 UM1670 表 7](https://www.st.com/resource/en/user_manual/um1670-discovery-kit-with-stm32f429zi-mcu-stmicroelectronics.pdf#page=27)及 [MB1075 板卡原理图 P1/P2](https://www.st.com/resource/en/schematic_pack/mb1075-f429i-b01_schematic.pdf#page=1)。

MFRC522 测试每秒读取一次 `VersionReg`。NXP 定义的 `0x91`、`0x92` 会打印版本并点亮绿灯。稳定返回 `0x00`、`0xFF` 或其他值时，保留原始串口输出供核对芯片、供电和接线。若 SPI 控制器等待超时，串口输出 `transfer timeout`。当前测试目标已编译，实板版本号待确认。 [NXP MFRC522 数据手册](https://www.nxp.com/docs/en/data-sheet/MFRC522.pdf)

刷卡 UID、有效卡判定和手机 APDU 仍待 STM32 实现。联动验收需覆盖有效卡清警和授权窗口内外开门。现有 **Test Auth** 用于测试 4 秒 IMU 开门授权。 [RFID 与 Android HCE 对接](../../../../docs/RFID_HCE_HANDOFF.md)
