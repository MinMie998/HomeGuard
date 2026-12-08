# ESP32-S3 给 STM32F429 做 OTA

**归档于 2026-12-08。** 当前 HomeGuard 演示不安排 OTA。此目录保留实验源码和回归测试。STM32 和 ESP32 的历史构建产物仍保存在原工作区，新目录可以按以下说明重新构建。下方步骤供日后恢复实验时使用，Keil 工程可用 `python -B build_stm32.py --generate-only` 重新生成。

这是 HomeGuard 的独立升级工程。电脑或手机把固件包发给 ESP32-S3，ESP32-S3 验证后从 UART1 转发给 STM32F429 的 UART5。STM32 写入备用槽，重启并完成一轮 HomeGuard 主循环后确认。ESP32 自己的固件由 USB 烧录。

## 接线

| STM32F429 Discovery | ESP32-S3 默认 GPIO |
| --- | --- |
| PC12 / UART5 TX | GPIO18 / UART1 RX |
| PD2 / UART5 RX | GPIO17 / UART1 TX |
| GND | GND |

串口为 115200、8N1、3.3 V。两块板各自供电，默认引脚可在 ESP-IDF 的 HomeGuard 菜单修改。STM32 出厂的 ROM 下载程序不监听 UART5，本工程用 ST-LINK 首次安装自己的 Bootloader。

## 第一次烧录和之后更新

1. 在本目录运行 `python -B build_stm32.py`。脚本用 ARM Compiler 5 生成 Bootloader、A/B 两个地址的 LVGL 固件和 `build/HomeGuard_OTA_Factory.hex`。首次用 ST-LINK 烧录这一份组合 HEX，启动为 A 槽版本 1。OTA 工程仍可用 ST-LINK 恢复。
2. 在已加载 ESP-IDF 6.1 的 PowerShell 运行 `.\build_gateway.ps1 -Configure`。在 **HomeGuard STM32 OTA gateway** 配置 2.4 GHz Wi‑Fi、UART 引脚和专用的 32 字节密钥（输入 64 个十六进制字符）。可在本机运行 `python -c "import secrets;print(secrets.token_hex(32))"` 生成密钥。脚本在英文临时目录编译，以避开 Windows ESP-IDF 对当前中文工程路径的限制。
3. 确认 ESP32-S3 的 USB COM 号后运行 `.\build_gateway.ps1 -Port COM实际编号`，烧录并打开日志。ESP32-S3 联网后输出升级 IP。已配置的 ESP32 固件和本地配置含 Wi‑Fi 凭据与升级密钥。
4. 更新 HomeGuard 源码后重新执行 `python -B build_stm32.py`。用相同密钥设置本地环境变量 `HOMEGUARD_OTA_KEY`，打包一个更高版本，例如 `python -B package.py 2 build/homeguard-v2.hg4`。每个包同时带 A/B 两种链接地址的镜像。USB 首次安装用上一步的组合 HEX，OTA 上传用 `.hg4` 文件。
5. 同一局域网执行以下命令。请求在 STM32 重启并回报当前版本后结束，上传完文件后还需要等待串口烧写。

```powershell
curl.exe --max-time 240 --fail-with-body -H "Content-Type: application/octet-stream" --data-binary "@build/homeguard-v2.hg4" http://ESP32的IP:8080/stm32/ota
```

成功示例 `{"ok":true,"version":2,"slot":"B"}`。再次用版本 3 更新，应该回到 A。同版本和较低版本会被拒绝。

## Flash 和断电恢复

| 地址 | 内容 |
| --- | --- |
| `0x08000000–0x0800FFFF` | Bootloader 保留区 |
| `0x08010000–0x0801FFFF` | A 槽启动记录 |
| `0x08020000–0x080FFFFF` | 应用 A，896 KiB |
| `0x08110000–0x0811FFFF` | B 槽启动记录 |
| `0x08120000–0x081FFFFF` | 应用 B，896 KiB |

仅适用于工程当前的 **2 MiB STM32F429ZI**。新版 `.hg4` 的包头为 `HGF5`。ESP32 先认证清单 HMAC‑SHA256，并向 STM32 检查版本，然后才擦除暂存区。上传后根据已认证清单校验暂存 Flash 中每份镜像的 SHA‑256 和 CRC32。旧 `HGF4` 包需用新版 `package.py` 重新打包，ESP32 网关也需重新构建。

STM32 检查写入镜像的 CRC32 和向量表，校验成功才提交备用槽记录。新槽试启动时看门狗已开启，若新固件未确认就复位，下一次启动回到上一份已确认镜像。没有可启动的镜像时，Bootloader 停留在串口恢复模式。按住 B1 再复位也可以进入恢复模式。正常升级期间 STM32 暂停测距、告警和屏幕刷新，重启后恢复。密钥在 ESP32 校验，STM32 对接线上的串口流量做完整性检查。HTTP 上传用于同一局域网。

## 验证

`tests/boot_policy.c` 用主机 C 编译器验证 CRC、协议长度、镜像地址检查、试启动与回退选择。实板首次验证用 A1 → B2 → A3，再测试上传中断、烧写中断，以及新版本启动后不确认是否回到前一个版本。建立正常链路后，再接手机界面的版本显示和更新按钮。
