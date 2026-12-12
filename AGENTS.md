# HomeGuard 工程协作说明

- 默认用简单直接的中文说明，用户要求时再深入讲解。
- 先读 [总交接](docs/HANDOFF.md) 确认当前主线、运行方式、已验证结果和待测事项。各模块入口见 [README](README.md)，依赖安装见 [构建依赖](docs/dependencies.md)。
- 本分支优先使用 `HomeGuard_LVGL_FreeRTOS.uvprojx` 的 `HomeGuard_RTOS_Debug` 和 `HomeGuard_RTOS_Release`，实测说明见 `tools/rtt/README.md`。对照组使用裸机 `HomeGuard_LVGL.uvprojx`。`HomeGuard_LVGL` 的 PA9 输出文本，`HomeGuard_LVGL_Binary` 的 PA9 输出二进制，两个目标的 PC12 均向 ESP32 发二进制。OTA 和暖色 SDL2 原型各有独立的实验或演示入口。
- 涉及遥测时，先对照 [MCU v1 帧格式](stm32/Projects/HomeGuard_F429/Comm/PROTOCOL.md)、[上位机接口](docs/BACKEND_HANDOFF.md) 和 [网关 JSON 字段](app/README.md#手机端与-esp32-s3-对接-api-规范)。修改协议时同步核对发送端、接收端和对应测试。
- 记录验证时区分编译、自动测试、模拟器和真机。每次真机验收记录提交、实际烧录目标、接线、操作及现象。旧报告以其记录日期为准。
- 使用仓库相对路径。ST 固件包、SDL2 开发包、编译输出和本地配置按各模块说明在本机准备。Wi-Fi 密码、签名密钥和 GitHub 凭据留在本机或发布环境的 Secrets。
