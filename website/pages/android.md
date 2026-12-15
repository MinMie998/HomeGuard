# Android · 手机监控端与 NFC 门禁卡

[GitHub 目录](https://github.com/MinMie998/HomeGuard/tree/main/app) · [Releases 下载](https://github.com/MinMie998/HomeGuard/releases/latest) · [ESP32 网关](./wireless.md)

**Kotlin 2.2 / Jetpack Compose / Gradle Kotlin DSL**（最低 Android 9，编译环境 JDK 21 + Android SDK 36）。手机端通过局域网 HTTP 直连 ESP32-S3 网关，无需电脑中继；支持零 Root NFC HCE 模拟门禁卡、48 线程自动寻网关以及内置 6 线路测速的应用内自更新。

## 一、界面实拍

### 1. 监控页：实景玄关门双视图与 HC-SR04 测距标尺
支持 **2.5D 暖色玄关门** 与 **3D 交互门** 一键切换，实时反馈门角破门告警（`≥15°` 红光告警）与超声波近距警戒（`≤300 mm`）：

<div style="display:grid;grid-template-columns:repeat(auto-fit,minmax(220px,1fr));gap:12px;margin:12px 0">
  <figure style="margin:0"><img src="./images/app-monitor-alert.jpg" alt="Android 监控页 - 破门告警与安全距离" style="border-radius:10px;border:1px solid var(--vp-c-divider)"><figcaption style="font-size:12px;color:var(--vp-c-text-2);margin-top:6px">监控页：破门告警（-17.6°）与安全距离（539 mm）</figcaption></figure>
  <figure style="margin:0"><img src="./images/app-monitor-near.jpg" alt="Android 监控页 - 门已闭合与近距警戒" style="border-radius:10px;border:1px solid var(--vp-c-divider)"><figcaption style="font-size:12px;color:var(--vp-c-text-2);margin-top:6px">监控页：门已闭合（-6.8°）与近距警戒（228 mm）</figcaption></figure>
</div>

### 2. 门卡页、局域网自动寻网关与多线路自更新

<div style="display:grid;grid-template-columns:repeat(auto-fit,minmax(200px,1fr));gap:12px;margin:12px 0">
  <figure style="margin:0"><img src="./images/app-cards.jpg" alt="Android 门卡页 - NFC HCE 虚拟门禁卡册" style="border-radius:10px;border:1px solid var(--vp-c-divider)"><figcaption style="font-size:12px;color:var(--vp-c-text-2);margin-top:6px">门卡页：ISO 14443-4 虚拟门禁卡册（HCE）</figcaption></figure>
  <figure style="margin:0"><img src="./images/app-discovery.jpg" alt="Android 局域网自动搜索 ESP32 网关" style="border-radius:10px;border:1px solid var(--vp-c-divider)"><figcaption style="font-size:12px;color:var(--vp-c-text-2);margin-top:6px">局域网 48 线程自动寻网关（实时进度扫描）</figcaption></figure>
  <figure style="margin:0"><img src="./images/app-updater.jpg" alt="Android 联调页 - 6 线路测速与更新" style="border-radius:10px;border:1px solid var(--vp-c-divider)"><figcaption style="font-size:12px;color:var(--vp-c-text-2);margin-top:6px">联调页：6 条内置镜像/直连测速与 APDU 抓包</figcaption></figure>
</div>

## 二、工程目录与核心模块

```text
app/
├── settings.gradle.kts / build.gradle.kts / gradle.properties
└── mobile/
    ├── build.gradle.kts              R8 代码与资源裁剪（Release APK 约 2.2 MB）
    └── src/main/java/com/homeguard/app/
        ├── MainActivity.kt           三 Tab 主界面（门卡 / 监控 / 联调）与深链回填
        ├── HomeGuardApplication.kt   应用初始化与过期安装包自动清理
        ├── nfc/                      HomeGuardHceService · ApduProtocol · CardRepository · NfcKeepAliveService
        ├── network/                  GatewayClient · GatewayPoller · GatewayDiscovery(48 线程寻址) · GatewaySettingsRepository
        ├── update/                   AppUpdater（6 线路并发测速 + 低速自动切源）· UpdateController
        └── ui/                       EntrywayDoorCanvas · Door3DCanvas · CardsScreen · MonitorScreen · DiagScreen
```

## 三、编译与安装

### 直接安装正式签名版（推荐）
从 [GitHub Releases](https://github.com/MinMie998/HomeGuard/releases/latest) 下载最新的 `HomeGuard-v*.apk`（约 `2.2 MB`，由 GitHub Actions 自动签名发布）。

### 本机从源码编译

```powershell
Set-Location app
.\gradlew.bat :mobile:testDebugUnitTest :mobile:assembleDebug
```

调试包输出至 `app/mobile/build/outputs/apk/debug/mobile-debug.apk`。

## 四、联调说明

- **无硬件预览**：安装后默认可切换到「本地演示」查看门扇动画、超声波标尺与告警联动。
- **连接实机**：手机与 ESP32 连入同一局域网或手机热点后，点击「搜设备」即可自动扫描 `/api/state` 指纹并切换 IP，无需手动查路由器。
- **NFC 门卡说明**：App 已完整实现 ISO 14443-4 HCE 响应与 APDU 抓包（`AID = F04847444F4F52`），当前裸机演示固件未启用 RC522 刷卡联动，后续对接协议见 [RFID_HCE_HANDOFF.md](https://github.com/MinMie998/HomeGuard/blob/main/docs/RFID_HCE_HANDOFF.md)。
