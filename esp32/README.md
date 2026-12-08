# ESP32-S3 网关

正式网关用于连接 Wi-Fi、对接手机端，并经 UART 与 STM32 交换状态和控制请求。接线规划为 STM32 UART5 的 PC12 TX 接 ESP32 RX，PD2 RX 接 ESP32 TX，两块板共地，使用 3.3 V 串口电平。ESP32 侧引脚待正式工程确定。

本目录目前是对接入口。已有 OTA 网关原型见 [OTA 归档](../experiments/ota/README.md)。
