# ESP32-S3 · Wi-Fi 网关

**ESP-IDF 6.1 / C / HTML、CSS、JavaScript**。网关转发板端数据。距离和门角是否触发告警由 STM32 决定。当前两板间只有上行遥测。

![配网页运行画面，使用虚构的扫描结果](./images/setup.png)

上图来自实际 `setup.html`，扫描响应使用演示网络，未连接用户路由器。

## 接线和构建

STM32 PC12 / UART5_TX 接 ESP32-S3 GPIO18 / UART1_RX，另接 GND。两板可各自 USB 供电。115200 8N1，3.3 V 逻辑。反向引脚 PD2 暂不接。两种裸机 LVGL 目标均可用。

在已加载 ESP-IDF 的终端，从仓库根执行。先只运行前两行，核对目标芯片、设备端口和原固件备份再执行刷写。COM6 是示例。

```powershell
Set-Location esp32
idf.py build
idf.py -p COM6 flash monitor
```

首次连接板子生成的 HomeGuard 热点，从本机 USB 日志查看凭据。若未弹出页面，保持连接并访问 `http://192.168.4.1/`。选择 2.4 GHz 网络，连接后记下取得的局域网地址。不要把配网日志和密码发到公开仓库。

## 从 UART 跟到 HTTP

| 代码，位于 esp32/main | 职责 |
|---|---|
| main.c、telemetry.c | UART 收包、校验和状态更新 |
| state_json.c | 序列化网关状态及可空的 security、lastCard |
| wifi_setup.c、wifi_scan.c、wifi_credentials.c | 入网、扫描、配置存储 |
| portal_dns.c、captive_dns.c、setup_http.c、setup.html | 热点引导和配网网页 |

**分层验收**　先在手机上访问网关地址的 `/api/state`，确认 JSON 可读。再移动挡板检查数值随之变化。只有网页能打开时，仍不能证明 UART 已通。网关可读后再接 [Android App](./android.md)。
