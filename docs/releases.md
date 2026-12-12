# 固件发布规划

`v0.1.0` 是迁移后的源码基线。OTA 原型保存在 [实验归档](../experiments/ota/README.md)，当前演示使用 ST-LINK。

Android APK 单独通过 `app-v*` 标签或手动工作流发布，产物和签名配置见 [Android 发布说明](../app/README.md#应用内更新github-releases-自动打包签名)。以下内容记录 STM32 OTA 的恢复规划。

恢复 OTA 时，为已验证版本单独创建 GitHub Release。发布资产使用区分板型和用途的名称，并记录固件版本、协议版本、目标硬件、SHA-256 和认证清单。普通 ST-LINK 固件、STM32 OTA 包及 ESP32-S3 固件应能从文件名区分。

第一阶段由已登录 GitHub 的上位机下载私有 Release 附件，再通过 ESP32-S3 传送给 STM32。凭据留在授权端，ESP32 按升级协议认证并校验固件。将来需要设备自动更新时，再确定设备使用的下载服务和授权方式。 [GitHub Release 附件文档](https://docs.github.com/en/rest/releases/assets#get-a-release-asset)
