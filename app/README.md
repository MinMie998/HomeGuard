# HomeGuard 手机端（Android）与 ESP32-S3 对接

本目录包含完整的 **HomeGuard Android 原生应用**（Kotlin + Jetpack Compose，浅色精密铝风格），集成了三项核心能力：

1. **NFC 虚拟门禁卡（Android HCE）**支持业主主卡 `A1 B2 C3 01`、备用门卡 `A1 B2 C3 02`、访客测试卡 `DE AD BE 01` 和自定义 4 字节虚拟卡号。App 已实现应用层 APDU 响应，STM32 RTOS 已接入单卡读卡和授权逻辑，真机待测。 [RFID 对接](../docs/RFID_HCE_HANDOFF.md)
2. **ESP32-S3 实时监控**支持 ESP32 热点、局域网 IP 和本地演示 Mock。可在监控或联调页发起网关发现，找到设备后自动切换。配网页的 **在 HomeGuard App 中打开** 按钮用 `homeguard://connect?ip=<网关IP>` 将地址交给 App。
3. **联调与应用内更新**包含 APDU 字节监视器、网关帧统计、APK 检查、下载线路测速与切换，以及系统安装入口。

---

## 本地构建 APK

使用 JDK 21 和 Android SDK Platform 36。从仓库根目录执行下方命令。SDK 路径可由 `ANDROID_HOME` 或 `app/local.properties` 的 `sdk.dir` 指定。

```powershell
Set-Location app
.\gradlew.bat :mobile:testDebugUnitTest :mobile:assembleDebug
```

构建产物位于 `app/mobile/build/outputs/apk/debug/mobile-debug.apk`，最低运行版本为 Android 9（API 28）。实机刷卡还需要支持 HCE 的 NFC 手机。 [验证状态](../docs/HANDOFF.md#当前功能与验证记录)

---

## 应用内更新（GitHub Releases 自动打包签名）

仓库已配置两条 GitHub Actions 工作流：
- `.github/workflows/android-ci.yml`：每次推送到 `main` 修改 `app/` 时自动跑单元测试并打包 Debug APK。
- `.github/workflows/android-release.yml`：运行单测，用配置的固定签名密钥编译 Release APK，发布 `HomeGuard-v<版本号>.apk`、`SHA256SUMS.txt` 和 `latest.json`。

App 在 **联调 → 应用内更新** 先查 GitHub Release 的 `latest.json`，默认仓库为 `MinMie998/HomeGuard`，必要时回退到发布页重定向或 GitHub API。可测速并自动择优、手动选线或填写自定义镜像前缀，下载失败会尝试换线。实机升级前需确认手机能访问该仓库的发布资产，以及新旧 APK 使用相同签名。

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

从 Debug 签名切换到 Release 签名时，Android 要求先卸载旧 Debug 版。后续同签名、较高 `versionCode` 的 Release APK 可在 App 内检查、下载，再通过系统安装器覆盖安装。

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
| `imuStatus` | `"unknown"`、`"calibrating"`、`"ready"`、`"unavailable"`、`"needs_reference"`（关门后手动归零） |
| `security` | `null` 或对象。`doorState` 取 unknown、closed、authorized、forced。`nearAlarm`、`doorAlarm`、`buzzerActive`、`needsReference`、`rfidOnline` 为布尔值。`authorizationSeconds` 为 0–4 整数秒 |
| `lastCard` | `null` 或最近一次结果。`source` 为 physical 或 hce，`allowed` 为名单布尔值，`result` 为字符串，枚举和固件码为 0 denied 卡片不在名单、1 unknown 旧固件仅确认命中名单、2 granted 本次已授权、3 no_reference 门状态未知、4 not_closed 门未关、5 alarm 告警未解除，`sequence` 为 u16，`uptimeMs` 为 u32 毫秒 |
| `imu` | `null` 或对象，含布尔值 `calibrated`、整数 `calibrationPercent`（0–100）、布尔值或 `null` 的 `stationary` |
| `imu.accelRaw`、`imu.gyroRaw` | 各为 `[x,y,z]`，有符号 int16 原始值。加速度约 16384 LSB/g，陀螺仪约 131 LSB/(°/s) |
| `imu.anglesDeg` | `null` 或 `{roll,pitch,turn}`，数字单位度，分辨率 0.1°。未校准时为空 |
| `imuBiasMdps` | `null` 或 `[x,y,z]`，有符号整数，单位毫度每秒 |
| `touchCalibration` | `null` 或 `{applied,left,right}`，`applied` 为布尔值，`left`、`right` 为 uint16 面板横坐标参考读数 |
| `lastEvent` | `null` 或 `{code,sequence,uptimeMs}`，`code` 为 uint8，枚举见串口协议。断线期间可保留最近一条历史事件 |
| `diagnostics` | `frames`、`badFrames`、`missingFrames`、`unknownFrames` 均为 uint32 累计计数。缺帧根据连续有效帧的序号估算。`gatewayUptimeSec` 为网关运行秒数，`minFreeHeapBytes` 为启动以来最少可用堆字节数，均为 uint32，旧网关缺省 |

STM32 UART 离线、MPU6050 读取失败或单项测量超时时，前端用 `null` 撤下对应读数。超声波无回波时仍有 `range.status = "no_echo"`。安防快照来自 RTOS 扩展，1500 ms 未更新即过期。旧网关未提供 `result` 时，命中名单显示授权结果未知。仅 `granted` 表示本次授权成功，当前有效期看剩余秒数。蜂鸣器短响可能落在两次轮询之间，按 `doorAlarm` 展示间歇响铃模式。 [事件枚举和帧格式](../stm32/Projects/HomeGuard_F429/Comm/PROTOCOL.md)
