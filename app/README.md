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

## 应用内更新（GitHub Releases 自动打包签名）

仓库已配置两条 GitHub Actions 工作流：
- `.github/workflows/android-ci.yml`：每次推送到 `main` 修改 `app/` 时自动跑单元测试并打包 Debug APK。
- `.github/workflows/android-release.yml`：云端自动跑单测、用你的固定签名密钥编译并签名 Release APK，然后自动发布到 GitHub Releases（附带 `HomeGuard-v<版本号>.apk` 和 `SHA256SUMS.txt`）。

App 的「联调 → 应用内更新」默认请求 `https://api.github.com/repos/MinMie998/HomeGuard/releases/latest`，无需电脑在手即可直接检测并更新。

### 第一步：一次性生成签名密钥并填入 GitHub Secrets

为了保证后续每版 APK 都能直接**应用内覆盖升级**，需要在本地生成一把固定签名密钥（`.jks` 文件千万不要提交到 Git 仓库），并在 GitHub 配置 4 个 Secrets：

1. 在 PowerShell 执行以下命令生成密钥并复制 Base64（把 `你的密钥库密码` 换成你自己记住的密码）：
```powershell
keytool -genkeypair -v `
  -keystore "$env:USERPROFILE\.android\homeguard-release.jks" `
  -alias homeguard `
  -keyalg RSA -keysize 2048 -validity 10000 `
  -storepass "你的密钥库密码" -keypass "你的密钥库密码" `
  -dname "CN=HomeGuard, OU=Embedded, O=CourseProject, L=China, ST=China, C=CN"

[Convert]::ToBase64String([IO.File]::ReadAllBytes("$env:USERPROFILE\.android\homeguard-release.jks")) | Set-Clipboard
Write-Host "Base64 已复制到剪贴板，请直接粘贴到 ANDROID_KEYSTORE_BASE64"
```

2. 打开 GitHub 仓库页面：**Settings → Secrets and variables → Actions → New repository secret**，添加以下 4 个 Secrets：

| Secret 名称 | 填写内容 |
| --- | --- |
| `ANDROID_KEYSTORE_BASE64` | 刚才剪贴板里的 Base64 字符串 |
| `ANDROID_KEYSTORE_PASSWORD` | 上面设置的 `storepass` 密码 |
| `ANDROID_KEY_ALIAS` | `homeguard` |
| `ANDROID_KEY_PASSWORD` | 上面设置的 `keypass` 密码 |

### 第二步：两种方式一键云端发版

* **方式 A（最省事 · GitHub 网页点一下）**：打开仓库 **Actions → Android Signed Release → Run workflow**，输入版本号（如 `1.0.1`）和可选更新说明即可，约 2 分钟后 Releases 页面就会自动多出带签名的 `HomeGuard-v1.0.1.apk`。
* **方式 B（本地打 Tag 推送）**：
  ```powershell
  git tag app-v1.0.1
  git push origin app-v1.0.1
  ```
  工作流会自动计算单调递增的 `versionCode`（`1.0.1` → `10001`）并完成签名与发布。

### 首次切换签名的说明

如果你手机里当前装的是第一次本地编出的 `mobile-debug.apk`（Debug 签名），在安装云端 **第一版 Release 签名 APK**（例如 `v1.0.1`）前，请先卸载手机上的旧 Debug 版一次；从第一版 Release 签名版开始，以后每一次发新版本都可以直接在手机 App 内「检查新版本 → 下载 → 一键覆盖升级」（如果国内下载慢，可在「可选下载加速前缀」中填写常用 GitHub 代理前缀）。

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
