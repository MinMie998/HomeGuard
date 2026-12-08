# HomeGuard 手机端（Android）与 ESP32-S3 对接

本目录包含完整的 **HomeGuard Android 原生应用**（Kotlin + Jetpack Compose，浅色精密铝风格），集成了三项核心能力：

1. **NFC 虚拟门禁卡（Android HCE）**：免 Root 模拟多张门禁卡（默认内置业主主卡 `A1 B2 C3 01`、备用门卡 `A1 B2 C3 02`、未授权访客卡 `DE AD BE 01`），支持自定义 4 字节 Hex UID、前台防系统钱包抢占、感应震动反馈与最近流水。STM32 端 RC522 协议规范见 [RFID_HCE_HANDOFF.md](../docs/RFID_HCE_HANDOFF.md)。
2. **ESP32-S3 实时安防监控**：支持 `ESP32 热点 (192.168.4.1)`、`局域网自定义 IP` 与 `本地演示 Mock` 一键切换，支持配网页通过 `homeguard://connect?ip=<网关IP>` 一键唤起并自动填入 IP。
3. **联调工具箱 & 应用内更新**：内置 NFC APDU 实时十六进制抓包监视器、网关帧统计诊断，以及基于 **GitHub Releases**（默认 `MinMie998/HomeGuard`）的应用内检测、进度条下载与一键安装升级。

---

## 本地构建 APK

环境要求：JDK 21、Android SDK（API 36，配置于 `app/local.properties`）。

```powershell
cd D:\.workspace\HomeGuard\app
.\gradlew.bat :mobile:testDebugUnitTest :mobile:assembleDebug
```

构建产物位于：
`app/mobile/build/outputs/apk/debug/mobile-debug.apk`

---

## 应用内更新（GitHub Releases）发布步骤

App 的「联调 → 应用内更新」默认请求：
`GET https://api.github.com/repos/MinMie998/HomeGuard/releases/latest`

发布新版本供手机端一键升级：
1. 在 `app/mobile/build.gradle.kts` 中递增 `versionCode` 和 `versionName`（例如改为 `2` 和 `"1.0.1"`）。
2. 使用**与上一版相同的签名密钥**构建 APK（同一台电脑本地构建 Debug 包默认复用 `~/.android/debug.keystore`，签名一致可直接覆盖升级；若正式发布建议使用固定 Release Keystore）。
3. 在 GitHub 仓库创建新 Release（Tag 例如 `app-v1.0.1`），把生成的 `.apk` 文件作为 Release Asset 上传并发布。
4. 手机端在「联调」页点击 **检查新版本 → 下载 → 立即安装**（国内网络如直连慢，可在「可选下载加速前缀」中填写常用 GitHub 代理前缀）。

---

## 手机端与 ESP32-S3 对接 API 规范

第一版读取 `GET http://<网关IP>/api/state`，返回 HTTP 200 和 `application/json`。用 ESP32 热点时地址为 `192.168.4.1`，也可访问其根路径配网。路由器模式的地址在配网页和 ESP32 USB 日志中显示。前端可每 300–500 ms 请求一次，上一条请求完成后再发下一条。当前接口为局域网只读 HTTP，无鉴权头和跨域响应头。 [网关连线与启动](../esp32/README.md)

| 字段 | 类型与含义 |
| --- | --- |
| `apiVersion`、`protocolVersion` | 整数，当前均为 `1` |
| `wifi.mode`、`wifi.ip`、`wifi.rssiDbm` | `"ap" \| "station"`、IPv4 字符串或 `null`、整数 dBm 或 `null`，直连热点无 RSSI |
| `connection.connected` | 布尔值，过去 1.5 秒内收到过有效 STM32 帧 |
| `lastFrame` | `null` 或对象，`sequence` 为 uint16，`uptimeMs` 为 STM32 uint32 毫秒计数，`ageMs` 为网关收到帧后经过的毫秒数 |
| `range` | `null` 或对象，`status` 为 `"valid"`、`"no_echo"`、`"out_of_range"`，`distanceMm` 为整数毫米或 `null` |
| `imuStatus` | `"unknown"`、`"calibrating"`、`"ready"`、`"unavailable"` |
| `imu` | `null` 或对象，含布尔值 `calibrated`、整数 `calibrationPercent`（0–100）、布尔值或 `null` 的 `stationary` |
| `imu.accelRaw`、`imu.gyroRaw` | 各为 `[x,y,z]`，有符号 int16 原始值。加速度约 16384 LSB/g，陀螺仪约 131 LSB/(°/s) |
| `imu.anglesDeg` | `null` 或 `{roll,pitch,turn}`，数字单位度，分辨率 0.1°。未校准时为空 |
| `imuBiasMdps` | `null` 或 `[x,y,z]`，有符号整数，单位毫度每秒 |
| `touchCalibration` | `null` 或 `{applied,left,right}`，`applied` 为布尔值，`left`、`right` 为 uint16 面板横坐标参考读数 |
| `lastEvent` | `null` 或 `{code,sequence,uptimeMs}`，`code` 为 uint8，枚举见串口协议。断线期间可保留最近一条历史事件 |
| `diagnostics` | `frames`、`badFrames`、`missingFrames`、`unknownFrames` 均为 uint32 累计计数。缺帧根据连续有效帧的序号估算 |

STM32 UART 离线、MPU6050 读取失败或单项测量超时时，前端用 `null` 撤下对应读数。超声波无回波时仍有 `range.status = "no_echo"`。门、告警、授权、LED 和蜂鸣器状态由 STM32 管理，待它提供对应状态帧后再接入手机端。 [事件枚举和帧格式](../stm32/Projects/HomeGuard_F429/Comm/PROTOCOL.md)
