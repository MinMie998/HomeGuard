# Android · 手机监控端

**Kotlin / Jetpack Compose / Gradle Kotlin DSL**。最低 Android 9，开发环境为 JDK 21、Android SDK Platform 36。手机通过 HTTP 访问 ESP32，无需让电脑充当中继。

![App 数据路径示意图，不是手机实拍](./images/phone.svg)

## 编译、安装和第一次运行

从仓库根目录执行。SDK 路径使用本机 ANDROID_HOME 或 app/local.properties 设置。

```powershell
Set-Location app
.\gradlew.bat :mobile:testDebugUnitTest :mobile:assembleDebug
```

生成 `mobile/build/outputs/apk/debug/mobile-debug.apk`。可在 Android Studio 打开 app 目录，选 mobile 和测试设备运行，也可将调试包复制到自己的测试手机安装。未签名 Release 不能直接当安装包分发。

## 对照代码读一次数据

在 `app/mobile/src/main/java/com/homeguard/app` 下按文件名定位。

- `MainActivity.kt` 是界面入口。先用 Mock 核对显示，不依赖网关。
- `GatewayDiscovery.kt`、`GatewayDiscoveryController.kt` 发现网关，`GatewaySettingsRepository.kt` 管理地址。
- `GatewayPoller.kt` 调度请求，`GatewayClient.kt` 请求快照，`GatewayStateParser.kt` 将 JSON 转为 `GatewayModels.kt` 中的数据类型。
- `MonitorScreen.kt` 展示读数，`DiagScreen.kt` 查看通信情况。`CardsScreen.kt` 和 `HomeGuardHceService.kt` 属于 NFC 实验路径。

## 从模拟切换真机

手机和 ESP32 在同一网络时，先用浏览器验证网关 `/api/state`，再在 App 发起发现或输入网关地址。确认已离开 Mock，比较板上距离变化、手机状态和最近帧。重新配网后地址可能变化。当前裸机不读 RC522，手机显示卡片不意味着板端已授权。本次没有手机实拍或当前固件联调通过记录。
