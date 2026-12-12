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
import androidx.compose.material3.Switch
import androidx.compose.material3.SwitchDefaults
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.collectAsState
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.platform.LocalClipboardManager
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.text.AnnotatedString
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.style.TextOverflow
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import com.homeguard.app.BuildConfig
import com.homeguard.app.network.DiscoveryUiState
import com.homeguard.app.network.GatewayClient
import com.homeguard.app.network.GatewayDiscoveryController
import com.homeguard.app.network.GatewaySettings
import com.homeguard.app.network.MonitorUiState
import com.homeguard.app.nfc.ApduLogEntry
import com.homeguard.app.ui.components.LabPanel
import com.homeguard.app.ui.components.StatusPill
import com.homeguard.app.ui.theme.LabColors
import com.homeguard.app.ui.theme.MonoStyle
import com.homeguard.app.update.AppUpdater
import com.homeguard.app.update.RouteProbeResult
import com.homeguard.app.update.UpdateController
import com.homeguard.app.update.UpdateRoute
import com.homeguard.app.update.UpdateUiState
import kotlinx.coroutines.flow.StateFlow

@Composable
fun DiagScreen(
    settings: GatewaySettings,
    monitorFlow: StateFlow<MonitorUiState>,
    discoveryController: GatewayDiscoveryController,
    apduLogs: List<ApduLogEntry>,
    updateController: UpdateController,
    lastCrashLog: String?,
    systemExitReport: String?,
    isBatteryIgnored: Boolean,
    onRequestBatteryWhitelist: () -> Unit,
    onOpenAppSettings: () -> Unit,
    onToggleKeepAlive: (Boolean) -> Unit,
    onClearCrashLog: () -> Unit,
    onApplyLanHost: (String) -> Unit,
    onSaveUpdateConfig: (repo: String, mirror: String) -> Unit,
    onSelectUpdateRoute: (String) -> Unit,
    onOpenExternalUrl: (String) -> Unit,
    onOpenSetupPortal: () -> Unit,
    onClearLogs: () -> Unit,
    onExportLogs: () -> String
) {
    val monitor by monitorFlow.collectAsState()
    val discovery by discoveryController.state.collectAsState()
    val context = LocalContext.current
    val clipboard = LocalClipboardManager.current

    var ipInput by remember(settings.lanHost) { mutableStateOf(settings.lanHost) }
    var repoInput by remember(settings.updateRepo) { mutableStateOf(settings.updateRepo) }
    var mirrorInput by remember(settings.updateMirrorPrefix) { mutableStateOf(settings.updateMirrorPrefix) }
    val updateState by updateController.state.collectAsState()
    val cacheBytes by updateController.cacheBytes.collectAsState()
    val routeProbes by updateController.routeProbes.collectAsState()
    val isProbingRoutes by updateController.isProbingRoutes.collectAsState()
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

            Spacer(modifier = Modifier.height(8.dp))

            val isScanning = discovery is DiscoveryUiState.Scanning
            Button(
                onClick = {
                    if (isScanning) discoveryController.cancelScan()
                    else discoveryController.startScan()
                },
                modifier = Modifier.fillMaxWidth(),
                shape = RoundedCornerShape(10.dp),
                colors = ButtonDefaults.buttonColors(
                    containerColor = if (isScanning) LabColors.Cobalt else LabColors.Emerald
                )
            ) {
                Text(
                    text = if (isScanning) {
                        val s = discovery as DiscoveryUiState.Scanning
                        "正在扫描设备 (${s.scanned}/${s.total}) · 点此停止"
                    } else {
                        "自动搜索局域网 / 热点中的 ESP32 网关"
                    },
                    fontSize = 12.sp,
                    fontWeight = FontWeight.SemiBold
                )
            }

            when (val ds = discovery) {
                is DiscoveryUiState.Scanning -> {
                    Spacer(modifier = Modifier.height(6.dp))
                    LinearProgressIndicator(
                        progress = { (ds.scanned.toFloat() / ds.total.coerceAtLeast(1).toFloat()).coerceIn(0f, 1f) },
                        modifier = Modifier
                            .fillMaxWidth()
                            .height(5.dp)
                            .clip(RoundedCornerShape(4.dp)),
                        color = LabColors.Cobalt,
                        trackColor = LabColors.ChassisBg
                    )
                    Spacer(modifier = Modifier.height(3.dp))
                    Text(
                        text = "当前扫描网段：${ds.subnetHint}",
                        style = MonoStyle.copy(fontSize = 10.sp),
                        color = LabColors.InkMuted
                    )
                }
                is DiscoveryUiState.Found -> {
                    Spacer(modifier = Modifier.height(6.dp))
                    Text(
                        text = "已发现网关并自动切换至：${ds.gateway.ip} (${ds.gateway.rttMs}ms)",
                        style = MonoStyle.copy(fontSize = 11.sp),
                        color = LabColors.Emerald
                    )
                }
                is DiscoveryUiState.NotFound -> {
                    Spacer(modifier = Modifier.height(6.dp))
                    Text(
                        text = "未搜到 HomeGuard 网关（扫描网段：${ds.subnets}，共 ${ds.scannedCount} 个地址）",
                        fontSize = 11.sp,
                        color = LabColors.Amber
                    )
                }
                is DiscoveryUiState.Error -> {
                    Spacer(modifier = Modifier.height(6.dp))
                    Text(text = "搜索失败：${ds.message}", fontSize = 11.sp, color = LabColors.Vermilion)
                }
                DiscoveryUiState.Idle -> Unit
            }
        }

        // Card 1.5: Anti-Cleanup & Background Keep-Alive
        LabPanel(
            title = "防系统清理与后台保活",
            subtitle = "减少手机管家 single-cleaner 强杀进程",
            trailing = {
                StatusPill(
                    text = if (isBatteryIgnored) "电池白名单已放行" else "建议加入白名单",
                    accent = if (isBatteryIgnored) LabColors.Emerald else LabColors.Amber,
                    softBg = if (isBatteryIgnored) LabColors.EmeraldSoft else LabColors.AmberSoft
                )
            }
        ) {
            Row(
                modifier = Modifier.fillMaxWidth(),
                horizontalArrangement = Arrangement.spacedBy(8.dp)
            ) {
                Button(
                    onClick = onRequestBatteryWhitelist,
                    modifier = Modifier.weight(1f),
                    shape = RoundedCornerShape(10.dp),
                    colors = ButtonDefaults.buttonColors(
                        containerColor = if (isBatteryIgnored) LabColors.InkSecondary else LabColors.InkPrimary
                    )
                ) {
                    Text(
                        text = if (isBatteryIgnored) "重检电池白名单" else "一键放行白名单",
                        fontSize = 12.sp
                    )
                }
                OutlinedButton(
                    onClick = onOpenAppSettings,
                    modifier = Modifier.weight(1f),
                    shape = RoundedCornerShape(10.dp),
                    border = BorderStroke(1.dp, LabColors.Hairline)
                ) {
                    Text("应用详情设置", fontSize = 12.sp, color = LabColors.InkPrimary)
                }
            }

            HorizontalDivider(
                modifier = Modifier.padding(vertical = 10.dp),
                color = LabColors.HairlineSoft
            )

            Row(
                modifier = Modifier.fillMaxWidth(),
                verticalAlignment = Alignment.CenterVertically,
                horizontalArrangement = Arrangement.SpaceBetween
            ) {
                Column(modifier = Modifier.weight(1f)) {
                    Text(
                        text = "NFC 门禁常驻前台服务",
                        fontSize = 13.sp,
                        fontWeight = FontWeight.Medium,
                        color = LabColors.InkPrimary
                    )
                    Text(
                        text = "挂一条低优先级静音常驻通知，提升优先级防误杀，亮屏/息屏刷 RC522 更稳",
                        fontSize = 11.sp,
                        color = LabColors.InkMuted
                    )
                }
                Spacer(modifier = Modifier.width(10.dp))
                Switch(
                    checked = settings.keepAliveEnabled,
                    onCheckedChange = onToggleKeepAlive,
                    colors = SwitchDefaults.colors(
                        checkedThumbColor = LabColors.Surface,
                        checkedTrackColor = LabColors.Emerald
                    )
                )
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
            val candidateRoutes = remember(mirrorInput) { AppUpdater.buildCandidateRoutes(mirrorInput) }
            val effectiveRouteId = if (candidateRoutes.any { it.id == settings.updateRouteId }) {
                settings.updateRouteId
            } else {
                AppUpdater.ROUTE_ID_AUTO
            }
            val activeRouteLabel = if (effectiveRouteId == AppUpdater.ROUTE_ID_AUTO) {
                "自动择优"
            } else {
                candidateRoutes.firstOrNull { it.id == effectiveRouteId }?.label ?: "自动择优"
            }
            val bestProbed = AppUpdater.sortProbeResults(routeProbes.values.toList()).firstOrNull { it.reachable }

            Row(
                modifier = Modifier.fillMaxWidth(),
                horizontalArrangement = Arrangement.SpaceBetween,
                verticalAlignment = Alignment.CenterVertically
            ) {
                Text(
                    text = "下载线路 · $activeRouteLabel",
                    fontSize = 12.sp,
                    fontWeight = FontWeight.Medium,
                    color = LabColors.InkPrimary,
                    modifier = Modifier.weight(1f)
                )
                OutlinedButton(
                    onClick = {
                        onSaveUpdateConfig(repoInput, mirrorInput)
                        updateController.probeAllRoutes(repoInput, mirrorInput)
                    },
                    enabled = !isProbingRoutes,
                    shape = RoundedCornerShape(9.dp),
                    border = BorderStroke(1.dp, LabColors.Hairline),
                    contentPadding = PaddingValues(horizontal = 10.dp, vertical = 4.dp),
                    modifier = Modifier.height(32.dp)
                ) {
                    Text(
                        text = if (isProbingRoutes) "测速中…" else "测速全部线路",
                        fontSize = 11.sp,
                        color = if (isProbingRoutes) LabColors.Cobalt else LabColors.InkPrimary
                    )
                }
            }

            Spacer(modifier = Modifier.height(8.dp))

            val routeItems: List<UpdateRoute?> = remember(candidateRoutes) {
                listOf<UpdateRoute?>(null) + candidateRoutes
            }
            Column(verticalArrangement = Arrangement.spacedBy(6.dp)) {
                routeItems.chunked(2).forEach { pair ->
                    Row(
                        modifier = Modifier.fillMaxWidth(),
                        horizontalArrangement = Arrangement.spacedBy(6.dp)
                    ) {
                        pair.forEach { route ->
                            val itemId = route?.id ?: AppUpdater.ROUTE_ID_AUTO
                            val itemLabel = route?.label ?: "自动择优"
                            val selected = effectiveRouteId == itemId
                            val badgeText: String
                            val badgeColor = if (route == null) {
                                if (bestProbed != null) LabColors.Emerald else LabColors.InkMuted
                            } else {
                                val probe = routeProbes[route.id]
                                when {
                                    probe == null -> LabColors.InkMuted
                                    probe.reachable && probe.latencyMs < 1500L -> LabColors.Emerald
                                    probe.reachable -> LabColors.Amber
                                    else -> LabColors.Vermilion
                                }
                            }
                            badgeText = if (route == null) {
                                bestProbed?.let { "${it.route.label} ${it.latencyMs}ms" } ?: "自动选最快"
                            } else {
                                val probe = routeProbes[route.id]
                                when {
                                    probe == null -> if (isProbingRoutes) "测速中…" else "未测速"
                                    probe.reachable -> "${probe.latencyMs}ms"
                                    else -> probe.detail.ifBlank { "不可用" }
                                }
                            }

                            Column(
                                modifier = Modifier
                                    .weight(1f)
                                    .clip(RoundedCornerShape(9.dp))
                                    .background(if (selected) LabColors.ChassisBg else LabColors.Surface)
                                    .border(
                                        width = if (selected) 1.5.dp else 1.dp,
                                        color = if (selected) LabColors.InkPrimary else LabColors.Hairline,
                                        shape = RoundedCornerShape(9.dp)
                                    )
                                    .clickable {
                                        onSaveUpdateConfig(repoInput, mirrorInput)
                                        onSelectUpdateRoute(itemId)
                                        val downloading = updateState as? UpdateUiState.Downloading
                                        if (downloading != null) {
                                            updateController.startDownload(downloading.release, itemId, mirrorInput)
                                        }
                                    }
                                    .padding(horizontal = 9.dp, vertical = 7.dp)
                            ) {
                                Text(
                                    text = itemLabel,
                                    fontSize = 11.sp,
                                    fontWeight = if (selected) FontWeight.SemiBold else FontWeight.Medium,
                                    color = LabColors.InkPrimary,
                                    maxLines = 1,
                                    overflow = TextOverflow.Ellipsis
                                )
                                Text(
                                    text = badgeText,
                                    style = MonoStyle.copy(fontSize = 10.sp),
                                    color = badgeColor,
                                    maxLines = 1,
                                    overflow = TextOverflow.Ellipsis
                                )
                            }
                        }
                        if (pair.size == 1) {
                            Spacer(modifier = Modifier.weight(1f))
                        }
                    }
                }
            }

            Spacer(modifier = Modifier.height(10.dp))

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
                label = { Text("自定义镜像前缀（可选，填写后自动加入线路列表）") },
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
                        updateController.checkUpdate(repoInput, effectiveRouteId, mirrorInput)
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
                            onSaveUpdateConfig(repoInput, mirrorInput)
                            updateController.startDownload(release, effectiveRouteId, mirrorInput)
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
                    val via = st.routeLabel.takeIf { it.isNotBlank() }?.let { " · 经 $it" } ?: ""
                    Text(
                        text = "已是最新版本（远端最新：${st.latestTag}$via）",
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
                        val via = st.routeLabel.takeIf { it.isNotBlank() }?.let { " · $it" } ?: ""
                        Text(
                            text = "发现新版本：${st.release.title} (${st.release.tagName})$via",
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
                        val browserUrl = updateController.resolveBrowserDownloadUrl(
                            st.release,
                            effectiveRouteId,
                            mirrorInput
                        )
                        if (browserUrl != null) {
                            OutlinedButton(
                                onClick = { onOpenExternalUrl(browserUrl) },
                                shape = RoundedCornerShape(8.dp),
                                border = BorderStroke(1.dp, LabColors.Emerald.copy(alpha = 0.4f)),
                                contentPadding = PaddingValues(horizontal = 10.dp, vertical = 4.dp),
                                modifier = Modifier.height(30.dp)
                            ) {
                                Text("浏览器下载 ↗", fontSize = 11.sp, color = LabColors.Emerald)
                            }
                        }
                    }
                }
                is UpdateUiState.Downloading -> {
                    Spacer(modifier = Modifier.height(10.dp))
                    val stage = st.phaseText.ifBlank {
                        "正在通过 ${st.routeLabel.ifBlank { "默认线路" }} 下载"
                    }
                    Text(
                        text = stage,
                        fontSize = 11.sp,
                        fontWeight = FontWeight.Medium,
                        color = LabColors.Cobalt
                    )
                    Spacer(modifier = Modifier.height(4.dp))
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
                    Text(
                        text = "已下载：${"%.2f".format(doneMb)} MB$totalText$speedText",
                        style = MonoStyle.copy(fontSize = 11.sp),
                        color = LabColors.InkSecondary
                    )
                    Spacer(modifier = Modifier.height(6.dp))
                    Row(
                        modifier = Modifier.fillMaxWidth(),
                        horizontalArrangement = Arrangement.spacedBy(8.dp)
                    ) {
                        OutlinedButton(
                            onClick = { updateController.switchToNextRouteAndDownload(mirrorInput) },
                            modifier = Modifier.weight(1f),
                            shape = RoundedCornerShape(9.dp),
                            border = BorderStroke(1.dp, LabColors.Cobalt.copy(alpha = 0.5f))
                        ) {
                            Text("切下一线路", fontSize = 11.sp, color = LabColors.Cobalt)
                        }
                        OutlinedButton(
                            onClick = { updateController.cancelDownload() },
                            modifier = Modifier.weight(1f),
                            shape = RoundedCornerShape(9.dp),
                            border = BorderStroke(1.dp, LabColors.Hairline)
                        ) {
                            Text("取消下载", fontSize = 11.sp, color = LabColors.InkSecondary)
                        }
                    }
                }
                is UpdateUiState.ReadyToInstall -> {
                    Spacer(modifier = Modifier.height(8.dp))
                    if (st.routeLabel.isNotBlank()) {
                        Text(
                            text = "已完成下载（经 ${st.routeLabel}）",
                            fontSize = 11.sp,
                            color = LabColors.Emerald
                        )
                        Spacer(modifier = Modifier.height(4.dp))
                    }
                    Button(
                        onClick = { updateController.triggerInstall(context) },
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
                    val fallbackRelease = updateController.lastAvailableRelease
                    val browserUrl = fallbackRelease?.let {
                        updateController.resolveBrowserDownloadUrl(it, effectiveRouteId, mirrorInput)
                    }
                    if (browserUrl != null) {
                        Spacer(modifier = Modifier.height(6.dp))
                        OutlinedButton(
                            onClick = { onOpenExternalUrl(browserUrl) },
                            shape = RoundedCornerShape(9.dp),
                            border = BorderStroke(1.dp, LabColors.Cobalt.copy(alpha = 0.5f))
                        ) {
                            Text("改用浏览器下载 ${fallbackRelease.tagName} ↗", fontSize = 11.sp, color = LabColors.Cobalt)
                        }
                    }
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
                        modifier = Modifier.clickable { updateController.clearCache() }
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
                                runCatching {
                                    clipboard.setText(AnnotatedString(text))
                                    copiedNotice = true
                                }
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
            if (diag?.gatewayUptimeSec != null) {
                Spacer(modifier = Modifier.height(8.dp))
                val heap = diag.minFreeHeapBytes?.let { "${it / 1024} KiB" } ?: "--"
                Text(
                    text = "ESP32 已运行 ${diag.gatewayUptimeSec} 秒 · 最低可用堆 $heap",
                    style = MonoStyle.copy(fontSize = 11.sp),
                    color = LabColors.InkSecondary
                )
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

        if (!lastCrashLog.isNullOrBlank()) {
            LabPanel(
                title = "上次异常退出记录",
                subtitle = "便于定位机型兼容或闪退原因",
                trailing = {
                    Row(horizontalArrangement = Arrangement.spacedBy(10.dp)) {
                        Text(
                            text = "复制堆栈",
                            fontSize = 11.sp,
                            fontWeight = FontWeight.Medium,
                            color = LabColors.Cobalt,
                            modifier = Modifier.clickable {
                                runCatching { clipboard.setText(AnnotatedString(lastCrashLog)) }
                            }
                        )
                        Text(
                            text = "清除",
                            fontSize = 11.sp,
                            fontWeight = FontWeight.Medium,
                            color = LabColors.Vermilion,
                            modifier = Modifier.clickable(onClick = onClearCrashLog)
                        )
                    }
                }
            ) {
                Text(
                    text = lastCrashLog,
                    style = MonoStyle.copy(fontSize = 10.sp),
                    color = LabColors.Vermilion,
                    modifier = Modifier
                        .fillMaxWidth()
                        .clip(RoundedCornerShape(8.dp))
                        .background(LabColors.VermilionSoft)
                        .padding(8.dp)
                )
            }
        }

        if (!systemExitReport.isNullOrBlank()) {
            LabPanel(
                title = "系统进程退出诊断 (Android ExitInfo)",
                subtitle = "含 Native 崩溃 / OOM / 冻结等系统级退出原因",
                trailing = {
                    Text(
                        text = "复制诊断",
                        fontSize = 11.sp,
                        fontWeight = FontWeight.Medium,
                        color = LabColors.Cobalt,
                        modifier = Modifier.clickable {
                            runCatching { clipboard.setText(AnnotatedString(systemExitReport)) }
                        }
                    )
                }
            ) {
                Text(
                    text = systemExitReport,
                    style = MonoStyle.copy(fontSize = 10.sp),
                    color = LabColors.InkSecondary,
                    modifier = Modifier
                        .fillMaxWidth()
                        .clip(RoundedCornerShape(8.dp))
                        .background(LabColors.DraftingBg)
                        .padding(8.dp)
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
