# HomeGuard ESP32-S3 网关

RTOS 分支支持消息 06、07，`GET /api/state` 新增可空的 `security` 和 `lastCard`，见 [字段定义](../app/README.md#手机端与-esp32-s3-对接-api-规范)。自动回退热点在原网络恢复后延迟关闭。长按 BOOT 的手动入口保留到配网成功。试连失败后保存原配置，`phase=failed` 表示试连结果，`ip` 可显示原网络恢复后的地址。

网关通过 UART1 接收 F429 遥测，再通过 Wi-Fi 提供手机和电脑可读取的 JSON。STM32 负责本地采样、告警和界面。手机可通过 ESP32 自带的网页完成配网。遥测接口目前只读，ESP32 向 STM32 回传 Wi-Fi 状态和手机控制命令仍待实现。 [项目交接与真机验收](../docs/HANDOFF.md)

## 接线

| STM32F429I-Discovery | ESP32-S3 | 用途 |
| --- | --- | --- |
| `PC12 / UART5_TX`，`P1-43` | `GPIO18 / UART1_RX` | STM32 向网关发二进制帧 |
| `GND` | `GND` | 共地 |
| `PD2 / UART5_RX`，`P1-40` | 暂不接线 | 预留网关向 STM32 回传 |

双板可以各自用 USB 供电。串口为 3.3 V、115200、8N1。ESP32 RX 可通过 `menuconfig → HomeGuard gateway` 更换。 [STM32 开发板手册](https://www.st.com/resource/en/user_manual/um1670-.pdf)

请给 F429 烧录 `HomeGuard_LVGL` 或 `HomeGuard_LVGL_Binary`。两个目标的 `PC12` 都发送 v1 二进制帧。原来的 `PA9` 仍分别输出文本或二进制，因此电脑和 ESP32 可以同时接收。UART5 使用 256 字节静态环形缓冲和 TXE 中断。发送队列空间不足时丢弃整帧，网关可从序号差值统计缺帧。 [串口协议](../stm32/Projects/HomeGuard_F429/Comm/PROTOCOL.md)

## 手机网页配网

1. **首次烧录后**，ESP32 会开启名为 `HomeGuard-XXXX` 的 WPA2 热点。通过 USB 调试日志查一次热点名称和密码。每台设备首次使用时生成并保留一个 8 位数字密码，前导零也要输入。升级到数字密码后，已连接过的手机可先忽略原热点，再用新密码重新加入。
2. 手机连接热点后，系统通常会弹出配网页或提示「登录 Wi‑Fi 网络」。未弹出时，在浏览器打开 `http://192.168.4.1/`。若手机提示热点没有互联网，选择保持连接。页面自动搜索附近的 **2.4 GHz Wi-Fi**，按信号从强到弱显示最多 6 个。点选名称，输入密码后点「连接并保存」。
3. 网关试连并取得 IP 后才把新配置写入 NVS。页面会显示局域网地址，并提供 **在 HomeGuard App 中打开**。手机切回路由器 Wi-Fi 后，可使用 App 中的地址、发起局域网发现，或在浏览器打开该地址。配网热点约 1 分钟后关闭。
4. 如果试连失败，页面会提示重试，设备保留之前保存的配置。已配网的设备会在重启后自动联网。约 30 秒连不上已保存的网络时，配网热点会自动出现。也可在设备运行中长按 **BOOT（GPIO0）约 3 秒**手动打开热点，换网络时无需重新编译或烧录。

配网热点通过自己的 DNS 和 HTTP 跳转响应手机的联网检测。配网页和提交接口只在设备热点上提供。设备接入路由器后，手机和上位机仍通过 `GET /api/state` 读取数据。同名接入点仅显示信号最强的一条。可以点「重新搜索」，也可以手动输入隐藏网络名称。配网使用 8–63 位个人 Wi-Fi 密码。

## 构建和验证

在已加载 ESP-IDF 6.1 的终端中，从仓库根目录执行。将示例 `COM6` 替换为 ESP32 板的实际串口。

```powershell
Set-Location esp32
idf.py build
idf.py -p COM6 flash monitor
```

- **手机直连演示。** 配网热点开启时，也可直接打开 `http://192.168.4.1/api/state` 查看遥测。
- **联调。** 先看 `connection.connected`。只接 ESP32 时应为 `false`，接通 F429 后应变为 `true`。移动超声波目标，查看 `range.distanceMm`。拔掉串口信号线后，约 1.5 秒后进入离线，测距和 IMU 显示为空。

早期网关固件在实体 ESP32-S3 上验证过手机弹出配网页和联网。当前源码已通过构建及下方主机测试。最新版本的 App 唤起、发现和双板遥测仍需实机联调。

验证串口解析、快照、配网表单和热点 DNS 回复时，可在仓库根目录运行主机测试。

```powershell
cmake -S esp32/tests -B esp32/build/host-tests
cmake --build esp32/build/host-tests --config Debug
ctest --test-dir esp32/build/host-tests -C Debug --output-on-failure
```

手机端字段、单位及空值见 [App 对接说明](../app/README.md)。
