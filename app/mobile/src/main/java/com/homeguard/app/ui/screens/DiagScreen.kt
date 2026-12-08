package com.homeguard.app.ui.screens

import androidx.compose.foundation.BorderStroke
import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.clickable
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.PaddingValues
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.foundation.verticalScroll
import androidx.compose.material3.Button
import androidx.compose.material3.ButtonDefaults
import androidx.compose.material3.HorizontalDivider
import androidx.compose.material3.LinearProgressIndicator
import androidx.compose.material3.OutlinedButton
import androidx.compose.material3.OutlinedTextField
import androidx.compose.material3.OutlinedTextFieldDefaults
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.rememberCoroutineScope
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.platform.LocalClipboardManager
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.text.AnnotatedString
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import com.homeguard.app.BuildConfig
import com.homeguard.app.network.GatewayClient
import com.homeguard.app.network.GatewaySettings
import com.homeguard.app.network.MonitorUiState
import com.homeguard.app.nfc.ApduLogEntry
import com.homeguard.app.ui.components.LabPanel
import com.homeguard.app.ui.components.StatusPill
import com.homeguard.app.ui.theme.LabColors
import com.homeguard.app.ui.theme.MonoStyle
import com.homeguard.app.update.AppUpdater
import com.homeguard.app.update.InstallLaunchResult
import com.homeguard.app.update.ReleaseInfo
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.launch
import kotlinx.coroutines.withContext
import java.io.File

private sealed class UpdateUiState {
    data object Idle : UpdateUiState()
    data object Checking : UpdateUiState()
    data class UpToDate(val latestTag: String) : UpdateUiState()
    data class Available(val release: ReleaseInfo) : UpdateUiState()
    data class Downloading(
        val release: ReleaseInfo,
        val progress: Float,
        val downloadedBytes: Long,
        val totalBytes: Long,
        val bytesPerSecond: Long = 0L,
        val threadsUsed: Int = 1
    ) : UpdateUiState()
    data class ReadyToInstall(val release: ReleaseInfo, val apkFile: File, val hint: String? = null) : UpdateUiState()
    data class Error(val message: String) : UpdateUiState()
}

@Composable
fun DiagScreen(
    settings: GatewaySettings,
    monitor: MonitorUiState,
    apduLogs: List<ApduLogEntry>,
    onApplyLanHost: (String) -> Unit,
    onSaveUpdateConfig: (repo: String, mirror: String) -> Unit,
    onOpenSetupPortal: () -> Unit,
    onClearLogs: () -> Unit,
    onExportLogs: () -> String
) {
    val context = LocalContext.current
    val clipboard = LocalClipboardManager.current
    val scope = rememberCoroutineScope()

    var ipInput by remember(settings.lanHost) { mutableStateOf(settings.lanHost) }
    var repoInput by remember(settings.updateRepo) { mutableStateOf(settings.updateRepo) }
    var mirrorInput by remember(settings.updateMirrorPrefix) { mutableStateOf(settings.updateMirrorPrefix) }
    var updateState by remember { mutableStateOf<UpdateUiState>(UpdateUiState.Idle) }
    var cacheBytes by remember { mutableStateOf(AppUpdater.getUpdateCacheSizeBytes(context)) }
    var copiedNotice by remember { mutableStateOf(false) }

    Column(
        modifier = Modifier
            .fillMaxSize()
            .verticalScroll(rememberScrollState())
            .padding(16.dp),
        verticalArrangement = Arrangement.spacedBy(12.dp)
    ) {
        Column {
            Text(
                text = "联调工具箱 & 更新",
                fontSize = 18.sp,
                fontWeight = FontWeight.SemiBold,
                color = LabColors.InkPrimary
            )
            Text(
                text = "网关配置 · NFC APDU 抓包 · GitHub Releases 应用内升级",
                fontSize = 11.sp,
                color = LabColors.InkMuted
            )
        }

        // Card 1: Gateway Network & Provisioning
        LabPanel(
            title = "ESP32 网关连接与配网",
            subtitle = "支持配网页 homeguard://connect?ip=... 一键回填"
        ) {
            Row(
                modifier = Modifier.fillMaxWidth(),
                verticalAlignment = Alignment.CenterVertically,
                horizontalArrangement = Arrangement.spacedBy(8.dp)
            ) {
                OutlinedTextField(
                    value = ipInput,
                    onValueChange = { ipInput = it },
                    label = { Text("局域网 IP / 主机") },
                    placeholder = { Text("192.168.1.100") },
                    textStyle = MonoStyle.copy(fontSize = 13.sp),
                    singleLine = true,
                    modifier = Modifier.weight(1f),
                    colors = OutlinedTextFieldDefaults.colors(
                        focusedBorderColor = LabColors.InkPrimary,
                        unfocusedBorderColor = LabColors.Hairline
                    )
                )
                Button(
                    onClick = { onApplyLanHost(ipInput) },
                    shape = RoundedCornerShape(10.dp),
                    colors = ButtonDefaults.buttonColors(containerColor = LabColors.InkPrimary),
                    contentPadding = PaddingValues(horizontal = 14.dp, vertical = 14.dp)
                ) {
                    Text("连接", fontSize = 12.sp)
                }
            }

            Spacer(modifier = Modifier.height(8.dp))

            Row(
                modifier = Modifier.fillMaxWidth(),
                horizontalArrangement = Arrangement.spacedBy(8.dp)
            ) {
                OutlinedButton(
                    onClick = {
                        ipInput = GatewayClient.AP_HOST
                        onApplyLanHost(GatewayClient.AP_HOST)
                    },
                    modifier = Modifier.weight(1f),
                    shape = RoundedCornerShape(9.dp),
                    border = BorderStroke(1.dp, LabColors.Hairline)
                ) {
                    Text("热点 192.168.4.1", style = MonoStyle.copy(fontSize = 11.sp), color = LabColors.InkPrimary)
                }
                OutlinedButton(
                    onClick = onOpenSetupPortal,
                    modifier = Modifier.weight(1f),
                    shape = RoundedCornerShape(9.dp),
                    border = BorderStroke(1.dp, LabColors.Hairline)
                ) {
                    Text("打开配网页 ↗", fontSize = 11.sp, color = LabColors.Emerald)
                }
            }
        }

        // Card 2: In-App Self Updater (GitHub Releases)
        LabPanel(
            title = "应用内更新 (GitHub Releases)",
            subtitle = "当前版本 v${BuildConfig.VERSION_NAME} (code ${BuildConfig.VERSION_CODE})",
            trailing = {
                StatusPill(
                    text = "v${BuildConfig.VERSION_NAME}",
                    accent = LabColors.Cobalt,
                    softBg = LabColors.CobaltSoft,
                    showDot = false
                )
            }
        ) {
            OutlinedTextField(
                value = repoInput,
                onValueChange = { repoInput = it },
                label = { Text("GitHub 仓库 (owner/repo)") },
                textStyle = MonoStyle.copy(fontSize = 12.sp),
                singleLine = true,
                modifier = Modifier.fillMaxWidth(),
                colors = OutlinedTextFieldDefaults.colors(
                    focusedBorderColor = LabColors.InkPrimary,
                    unfocusedBorderColor = LabColors.Hairline
                )
            )

            Spacer(modifier = Modifier.height(8.dp))

            OutlinedTextField(
                value = mirrorInput,
                onValueChange = { mirrorInput = it },
                label = { Text("可选下载加速前缀（留空直连 GitHub）") },
                placeholder = { Text("例如：https://gh-proxy.com/") },
                textStyle = MonoStyle.copy(fontSize = 12.sp),
                singleLine = true,
                modifier = Modifier.fillMaxWidth(),
                colors = OutlinedTextFieldDefaults.colors(
                    focusedBorderColor = LabColors.InkPrimary,
                    unfocusedBorderColor = LabColors.Hairline
                )
            )

            Spacer(modifier = Modifier.height(10.dp))

            Row(
                modifier = Modifier.fillMaxWidth(),
                horizontalArrangement = Arrangement.spacedBy(8.dp)
            ) {
                Button(
                    onClick = {
                        onSaveUpdateConfig(repoInput, mirrorInput)
                        updateState = UpdateUiState.Checking
                        scope.launch {
                            val res = withContext(Dispatchers.IO) {
                                runCatching { AppUpdater.fetchLatestRelease(repoInput, mirrorInput) }
                            }
                            updateState = res.fold(
                                onSuccess = { release ->
                                    if (AppUpdater.isNewerVersion(release.tagName, BuildConfig.VERSION_NAME)) {
                                        UpdateUiState.Available(release)
                                    } else {
                                        UpdateUiState.UpToDate(release.tagName)
                                    }
                                },
                                onFailure = { err ->
                                    UpdateUiState.Error(err.message ?: "网络请求失败")
                                }
                            )
                        }
                    },
                    enabled = updateState !is UpdateUiState.Checking && updateState !is UpdateUiState.Downloading,
                    modifier = Modifier.weight(1f),
                    shape = RoundedCornerShape(10.dp),
                    colors = ButtonDefaults.buttonColors(containerColor = LabColors.InkPrimary)
                ) {
                    Text(
                        text = if (updateState is UpdateUiState.Checking) "检查中…" else "检查新版本",
                        fontSize = 12.sp
                    )
                }

                if (updateState is UpdateUiState.Available) {
                    val release = (updateState as UpdateUiState.Available).release
                    Button(
                        onClick = {
                            val url = release.apkDownloadUrl
                            if (url.isNullOrBlank()) {
                                updateState = UpdateUiState.Error("最新 Release (${release.tagName}) 未附带 .apk 安装包")
                                return@Button
                            }
                            onSaveUpdateConfig(repoInput, mirrorInput)
                            updateState = UpdateUiState.Downloading(release, 0f, 0L, release.apkSizeBytes)
                            scope.launch {
                                val dest = AppUpdater.getUpdateApkFile(
                                    context,
                                    release.apkName ?: "HomeGuard-${release.versionClean}.apk"
                                )
                                val dl = withContext(Dispatchers.IO) {
                                    runCatching {
                                        AppUpdater.downloadApk(url, mirrorInput, dest) { p ->
                                            scope.launch(Dispatchers.Main) {
                                                if (updateState is UpdateUiState.Downloading) {
                                                    updateState = UpdateUiState.Downloading(
                                                        release = release,
                                                        progress = p.progress,
                                                        downloadedBytes = p.downloadedBytes,
                                                        totalBytes = p.totalBytes,
                                                        bytesPerSecond = p.bytesPerSecond,
                                                        threadsUsed = p.threadsUsed
                                                    )
                                                }
                                            }
                                        }
                                    }
                                }
                                updateState = dl.fold(
                                    onSuccess = { file -> UpdateUiState.ReadyToInstall(release, file) },
                                    onFailure = { err -> UpdateUiState.Error(err.message ?: "下载失败") }
                                )
                                cacheBytes = AppUpdater.getUpdateCacheSizeBytes(context)
                            }
                        },
                        modifier = Modifier.weight(1f),
                        shape = RoundedCornerShape(10.dp),
                        colors = ButtonDefaults.buttonColors(containerColor = LabColors.Emerald)
                    ) {
                        Text("下载 ${release.tagName}", fontSize = 12.sp)
                    }
                }
            }

            // Update status details
            when (val st = updateState) {
                is UpdateUiState.UpToDate -> {
                    Spacer(modifier = Modifier.height(8.dp))
                    Text(
                        text = "已是最新版本（远端最新：${st.latestTag}）",
                        fontSize = 12.sp,
                        color = LabColors.Emerald
                    )
                }
                is UpdateUiState.Available -> {
                    Spacer(modifier = Modifier.height(8.dp))
                    Column(
                        modifier = Modifier
                            .fillMaxWidth()
                            .clip(RoundedCornerShape(9.dp))
                            .background(LabColors.EmeraldSoft)
                            .border(1.dp, LabColors.Emerald.copy(alpha = 0.3f), RoundedCornerShape(9.dp))
                            .padding(10.dp),
                        verticalArrangement = Arrangement.spacedBy(4.dp)
                    ) {
                        Text(
                            text = "发现新版本：${st.release.title} (${st.release.tagName})",
                            fontSize = 12.sp,
                            fontWeight = FontWeight.SemiBold,
                            color = LabColors.Emerald
                        )
                        if (st.release.apkName != null) {
                            val mb = st.release.apkSizeBytes / (1024.0 * 1024.0)
                            Text(
                                text = "安装包：${st.release.apkName} (${"%.2f".format(mb)} MB)",
                                style = MonoStyle.copy(fontSize = 11.sp),
                                color = LabColors.InkSecondary
                            )
                        }
                        if (st.release.notes.isNotBlank()) {
                            Text(
                                text = st.release.notes.take(220),
                                fontSize = 11.sp,
                                color = LabColors.InkPrimary
                            )
                        }
                    }
                }
                is UpdateUiState.Downloading -> {
                    Spacer(modifier = Modifier.height(10.dp))
                    if (st.progress >= 0f) {
                        LinearProgressIndicator(
                            progress = { st.progress },
                            modifier = Modifier
                                .fillMaxWidth()
                                .height(6.dp)
                                .clip(RoundedCornerShape(4.dp)),
                            color = LabColors.Emerald,
                            trackColor = LabColors.ChassisBg
                        )
                    } else {
                        LinearProgressIndicator(
                            modifier = Modifier
                                .fillMaxWidth()
                                .height(6.dp)
                                .clip(RoundedCornerShape(4.dp)),
                            color = LabColors.Emerald,
                            trackColor = LabColors.ChassisBg
                        )
                    }
                    Spacer(modifier = Modifier.height(4.dp))
                    val doneMb = st.downloadedBytes / (1024.0 * 1024.0)
                    val totalText = if (st.totalBytes > 0) " / ${"%.2f".format(st.totalBytes / (1024.0 * 1024.0))} MB" else ""
                    val speedText = if (st.bytesPerSecond > 0L) " · ${AppUpdater.formatSpeed(st.bytesPerSecond)}" else ""
                    val threadLabel = if (st.threadsUsed > 1) " (${st.threadsUsed} 线程)" else ""
                    Text(
                        text = "正在下载 APK$threadLabel：${"%.2f".format(doneMb)} MB$totalText$speedText",
                        style = MonoStyle.copy(fontSize = 11.sp),
                        color = LabColors.InkSecondary
                    )
                }
                is UpdateUiState.ReadyToInstall -> {
                    Spacer(modifier = Modifier.height(8.dp))
                    Button(
                        onClick = {
                            when (AppUpdater.installApk(context, st.apkFile)) {
                                InstallLaunchResult.LAUNCHED_INSTALLER -> {
                                    updateState = st.copy(hint = "已唤起系统安装器，请按提示完成升级。")
                                }
                                InstallLaunchResult.NEED_UNKNOWN_SOURCES_PERMISSION -> {
                                    updateState = st.copy(hint = "已跳转授权页：请允许 HomeGuard 安装未知应用后，返回再点「立即安装」。")
                                }
                                InstallLaunchResult.FILE_MISSING -> {
                                    updateState = UpdateUiState.Error("安装包文件不存在，请重新下载。")
                                }
                            }
                        },
                        modifier = Modifier.fillMaxWidth(),
                        shape = RoundedCornerShape(10.dp),
                        colors = ButtonDefaults.buttonColors(containerColor = LabColors.Emerald)
                    ) {
                        Text("立即安装 ${st.release.tagName}", fontSize = 12.sp, fontWeight = FontWeight.SemiBold)
                    }
                    if (st.hint != null) {
                        Spacer(modifier = Modifier.height(4.dp))
                        Text(text = st.hint, fontSize = 11.sp, color = LabColors.Amber)
                    }
                }
                is UpdateUiState.Error -> {
                    Spacer(modifier = Modifier.height(8.dp))
                    Text(text = st.message, fontSize = 11.sp, color = LabColors.Vermilion)
                }
                else -> Unit
            }

            HorizontalDivider(
                modifier = Modifier.padding(top = 10.dp, bottom = 8.dp),
                color = LabColors.HairlineSoft
            )
            Row(
                modifier = Modifier.fillMaxWidth(),
                horizontalArrangement = Arrangement.SpaceBetween,
                verticalAlignment = Alignment.CenterVertically
            ) {
                val cacheText = if (cacheBytes > 0L) {
                    "安装包缓存：${"%.2f".format(cacheBytes / (1024.0 * 1024.0))} MB（下载新包或升级启动时自动清理）"
                } else {
                    "安装包缓存：0 MB · 已自动清理"
                }
                Text(
                    text = cacheText,
                    style = MonoStyle.copy(fontSize = 10.sp),
                    color = LabColors.InkMuted,
                    modifier = Modifier.weight(1f)
                )
                if (cacheBytes > 0L && updateState !is UpdateUiState.Downloading) {
                    Spacer(modifier = Modifier.width(8.dp))
                    Text(
                        text = "清理缓存",
                        fontSize = 11.sp,
                        fontWeight = FontWeight.Medium,
                        color = LabColors.Vermilion,
                        modifier = Modifier.clickable {
                            AppUpdater.cleanupAllCachedApks(context)
                            cacheBytes = AppUpdater.getUpdateCacheSizeBytes(context)
                            if (updateState is UpdateUiState.ReadyToInstall) {
                                updateState = UpdateUiState.Idle
                            }
                        }
                    )
                }
            }
        }

        // Card 3: NFC APDU Live Hex Monitor
        LabPanel(
            title = "NFC APDU 原始字节监视器",
            subtitle = "实时查看 RC522 ↔ 手机 HCE 十六进制帧",
            trailing = {
                Row(horizontalArrangement = Arrangement.spacedBy(10.dp)) {
                    Text(
                        text = if (copiedNotice) "已复制" else "复制",
                        fontSize = 11.sp,
                        fontWeight = FontWeight.Medium,
                        color = LabColors.Cobalt,
                        modifier = Modifier.clickable {
                            val text = onExportLogs()
                            if (text.isNotEmpty()) {
                                clipboard.setText(AnnotatedString(text))
                                copiedNotice = true
                            }
                        }
                    )
                    Text(
                        text = "清空",
                        fontSize = 11.sp,
                        fontWeight = FontWeight.Medium,
                        color = LabColors.Vermilion,
                        modifier = Modifier.clickable {
                            copiedNotice = false
                            onClearLogs()
                        }
                    )
                }
            }
        ) {
            if (apduLogs.isEmpty()) {
                Text(
                    text = "尚无 APDU 抓包数据。贴近 RC522 读卡器或在门卡页点击「模拟感应」即可看到完整 RX / TX 十六进制字节。",
                    fontSize = 12.sp,
                    color = LabColors.InkMuted
                )
            } else {
                Column(
                    modifier = Modifier
                        .fillMaxWidth()
                        .clip(RoundedCornerShape(10.dp))
                        .background(LabColors.DraftingBg)
                        .border(1.dp, LabColors.HairlineSoft, RoundedCornerShape(10.dp))
                        .padding(10.dp),
                    verticalArrangement = Arrangement.spacedBy(8.dp)
                ) {
                    apduLogs.take(20).forEachIndexed { idx, log ->
                        if (idx > 0) {
                            HorizontalDivider(color = LabColors.HairlineSoft)
                        }
                        Column(verticalArrangement = Arrangement.spacedBy(2.dp)) {
                            Row(
                                modifier = Modifier.fillMaxWidth(),
                                horizontalArrangement = Arrangement.SpaceBetween
                            ) {
                                Text(
                                    text = "${log.commandName}${log.cardName?.let { " · $it" } ?: ""}",
                                    style = MonoStyle.copy(fontSize = 11.sp, fontWeight = FontWeight.SemiBold),
                                    color = if (log.success) LabColors.InkPrimary else LabColors.Vermilion
                                )
                                Text(
                                    text = log.timeLabel,
                                    style = MonoStyle.copy(fontSize = 10.sp),
                                    color = LabColors.InkMuted
                                )
                            }
                            if (log.rxHex != null) {
                                Text(
                                    text = "RX  ${log.rxHex}",
                                    style = MonoStyle.copy(fontSize = 11.sp),
                                    color = LabColors.Cobalt
                                )
                            }
                            if (log.txHex != null) {
                                Text(
                                    text = "TX  ${log.txHex}",
                                    style = MonoStyle.copy(fontSize = 11.sp),
                                    color = if (log.success) LabColors.Emerald else LabColors.Vermilion
                                )
                            }
                        }
                    }
                }
            }
        }

        // Card 4: Gateway Frame Diagnostics
        LabPanel(
            title = "网关遥测帧诊断",
            subtitle = "协议 v${monitor.snapshot?.protocolVersion ?: 1} · HTTP RTT ${monitor.rttMs?.let { "${it}ms" } ?: "--"}"
        ) {
            val diag = monitor.snapshot?.diagnostics
            Row(
                modifier = Modifier.fillMaxWidth(),
                horizontalArrangement = Arrangement.spacedBy(8.dp)
            ) {
                DiagCountCell("有效帧", diag?.frames?.toString() ?: "--", false, Modifier.weight(1f))
                DiagCountCell("错帧", diag?.badFrames?.toString() ?: "--", (diag?.badFrames ?: 0L) > 0, Modifier.weight(1f))
                DiagCountCell("缺帧", diag?.missingFrames?.toString() ?: "--", (diag?.missingFrames ?: 0L) > 0, Modifier.weight(1f))
                DiagCountCell("未知帧", diag?.unknownFrames?.toString() ?: "--", false, Modifier.weight(1f))
            }
            val lf = monitor.snapshot?.lastFrame
            if (lf != null) {
                Spacer(modifier = Modifier.height(8.dp))
                Text(
                    text = "最新帧 seq #${lf.sequence} · STM32 uptime ${lf.uptimeMs} ms · age ${lf.ageMs} ms",
                    style = MonoStyle.copy(fontSize = 11.sp),
                    color = LabColors.InkSecondary
                )
            }
        }
    }
}

@Composable
private fun DiagCountCell(
    label: String,
    value: String,
    warn: Boolean,
    modifier: Modifier = Modifier
) {
    Column(
        modifier = modifier
            .clip(RoundedCornerShape(9.dp))
            .background(if (warn) LabColors.VermilionSoft else LabColors.SurfaceAlt)
            .border(1.dp, if (warn) LabColors.Vermilion.copy(alpha = 0.35f) else LabColors.HairlineSoft, RoundedCornerShape(9.dp))
            .padding(vertical = 8.dp, horizontal = 8.dp),
        horizontalAlignment = Alignment.CenterHorizontally
    ) {
        Text(text = label, fontSize = 10.sp, color = LabColors.InkMuted)
        Spacer(modifier = Modifier.height(2.dp))
        Text(
            text = value,
            style = MonoStyle.copy(fontSize = 14.sp, fontWeight = FontWeight.SemiBold),
            color = if (warn) LabColors.Vermilion else LabColors.InkPrimary
        )
    }
}
