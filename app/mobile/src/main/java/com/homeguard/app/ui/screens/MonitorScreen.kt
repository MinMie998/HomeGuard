package com.homeguard.app.ui.screens

import androidx.compose.foundation.Canvas
import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.clickable
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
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
import androidx.compose.material3.HorizontalDivider
import androidx.compose.material3.LinearProgressIndicator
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
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.geometry.Size
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.PathEffect
import androidx.compose.ui.graphics.StrokeCap
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import com.homeguard.app.network.DataSourceMode
import com.homeguard.app.network.DiscoveryUiState
import com.homeguard.app.network.GatewayDiscoveryController
import com.homeguard.app.network.GatewaySettings
import com.homeguard.app.network.MonitorUiState
import com.homeguard.app.ui.components.Door3DViewport
import com.homeguard.app.ui.components.EntrywayDoorViewport
import com.homeguard.app.ui.components.LabPanel
import com.homeguard.app.ui.components.SegmentedBar
import com.homeguard.app.ui.components.StatusPill
import com.homeguard.app.ui.theme.LabColors
import com.homeguard.app.ui.theme.MonoStyle
import kotlinx.coroutines.flow.StateFlow
import kotlin.math.abs

@Composable
fun MonitorScreen(
    settings: GatewaySettings,
    monitorFlow: StateFlow<MonitorUiState>,
    discoveryController: GatewayDiscoveryController,
    onSelectMode: (DataSourceMode) -> Unit
) {
    val monitor by monitorFlow.collectAsState()
    val discovery by discoveryController.state.collectAsState()
    var useEntrywayView by remember { mutableStateOf(true) }
    val snap = monitor.snapshot
    val stmConnected = snap?.connection?.connected == true
    val modes = DataSourceMode.entries
    val selectedModeIndex = modes.indexOf(settings.mode).coerceAtLeast(0)

    val range = snap?.range
    val distanceMm = if (stmConnected && range?.status == "valid") range.distanceMm else null
    val security = if (stmConnected) snap?.security else null
    val nearAlarm = security?.nearAlarm ?: (distanceMm != null && distanceMm <= 300)

    val imu = if (stmConnected) snap?.imu else null
    val angles = imu?.anglesDeg
    val turnDeg = angles?.turn
    val doorOpenAlert = turnDeg != null && abs(turnDeg) >= 15.0

    Column(
        modifier = Modifier
            .fillMaxSize()
            .verticalScroll(rememberScrollState())
            .padding(16.dp),
        verticalArrangement = Arrangement.spacedBy(12.dp)
    ) {
        // Mode switcher & live heartbeat
        Row(
            modifier = Modifier.fillMaxWidth(),
            verticalAlignment = Alignment.CenterVertically,
            horizontalArrangement = Arrangement.SpaceBetween
        ) {
            Column {
                Text(
                    text = "ESP32 实时监控",
                    fontSize = 18.sp,
                    fontWeight = FontWeight.SemiBold,
                    color = LabColors.InkPrimary
                )
                Text(
                    text = monitor.targetHost,
                    style = MonoStyle.copy(fontSize = 11.sp),
                    color = LabColors.InkMuted
                )
            }

            Row(
                horizontalArrangement = Arrangement.spacedBy(6.dp),
                verticalAlignment = Alignment.CenterVertically
            ) {
                val isScanning = discovery is DiscoveryUiState.Scanning
                StatusPill(
                    text = if (isScanning) "扫描中…" else "搜设备",
                    accent = if (isScanning) LabColors.Cobalt else LabColors.InkPrimary,
                    softBg = if (isScanning) LabColors.CobaltSoft else LabColors.Surface,
                    showDot = false,
                    onClick = {
                        if (isScanning) discoveryController.cancelScan()
                        else discoveryController.startScan()
                    }
                )
                when {
                    settings.mode == DataSourceMode.LOCAL_MOCK -> StatusPill(
                        text = "演示数据",
                        accent = LabColors.Cobalt,
                        softBg = LabColors.CobaltSoft
                    )
                    !monitor.gatewayReachable -> StatusPill(
                        text = "网关离线",
                        accent = LabColors.Vermilion,
                        softBg = LabColors.VermilionSoft
                    )
                    !stmConnected -> StatusPill(
                        text = "STM32 断线",
                        accent = LabColors.Amber,
                        softBg = LabColors.AmberSoft
                    )
                    else -> StatusPill(
                        text = "在线 · ${snap?.lastFrame?.ageMs ?: 0}ms",
                        accent = LabColors.Emerald,
                        softBg = LabColors.EmeraldSoft
                    )
                }
            }
        }

        SegmentedBar(
            options = modes.map { it.label },
            selectedIndex = selectedModeIndex,
            onSelect = { idx -> onSelectMode(modes[idx]) }
        )

        when (val ds = discovery) {
            is DiscoveryUiState.Scanning -> {
                Column(
                    modifier = Modifier
                        .fillMaxWidth()
                        .clip(RoundedCornerShape(10.dp))
                        .background(LabColors.CobaltSoft)
                        .border(1.dp, LabColors.Cobalt.copy(alpha = 0.25f), RoundedCornerShape(10.dp))
                        .padding(horizontal = 12.dp, vertical = 9.dp),
                    verticalArrangement = Arrangement.spacedBy(6.dp)
                ) {
                    Row(
                        modifier = Modifier.fillMaxWidth(),
                        horizontalArrangement = Arrangement.SpaceBetween,
                        verticalAlignment = Alignment.CenterVertically
                    ) {
                        Text(
                            text = "正在搜寻 HomeGuard (${ds.subnetHint})",
                            style = MonoStyle.copy(fontSize = 11.sp),
                            color = LabColors.Cobalt
                        )
                        Text(
                            text = "${ds.scanned}/${ds.total}",
                            style = MonoStyle.copy(fontSize = 11.sp, fontWeight = FontWeight.SemiBold),
                            color = LabColors.Cobalt
                        )
                    }
                    LinearProgressIndicator(
                        progress = { (ds.scanned.toFloat() / ds.total.coerceAtLeast(1).toFloat()).coerceIn(0f, 1f) },
                        modifier = Modifier
                            .fillMaxWidth()
                            .height(4.dp)
                            .clip(RoundedCornerShape(4.dp)),
                        color = LabColors.Cobalt,
                        trackColor = LabColors.Surface
                    )
                }
            }
            is DiscoveryUiState.Found -> {
                Row(
                    modifier = Modifier
                        .fillMaxWidth()
                        .clip(RoundedCornerShape(10.dp))
                        .background(LabColors.EmeraldSoft)
                        .border(1.dp, LabColors.Emerald.copy(alpha = 0.3f), RoundedCornerShape(10.dp))
                        .padding(horizontal = 12.dp, vertical = 8.dp),
                    horizontalArrangement = Arrangement.SpaceBetween,
                    verticalAlignment = Alignment.CenterVertically
                ) {
                    Text(
                        text = "已自动发现并连接：${ds.gateway.ip} (${ds.gateway.rttMs}ms)",
                        style = MonoStyle.copy(fontSize = 11.sp, fontWeight = FontWeight.Medium),
                        color = LabColors.Emerald
                    )
                    Text(
                        text = "关闭",
                        fontSize = 11.sp,
                        color = LabColors.Emerald,
                        modifier = Modifier.clickable { discoveryController.clearStatus() }
                    )
                }
            }
            is DiscoveryUiState.NotFound -> {
                Row(
                    modifier = Modifier
                        .fillMaxWidth()
                        .clip(RoundedCornerShape(10.dp))
                        .background(LabColors.AmberSoft)
                        .border(1.dp, LabColors.Amber.copy(alpha = 0.3f), RoundedCornerShape(10.dp))
                        .padding(horizontal = 12.dp, vertical = 8.dp),
                    horizontalArrangement = Arrangement.SpaceBetween,
                    verticalAlignment = Alignment.CenterVertically
                ) {
                    Text(
                        text = "未搜到网关（已扫 ${ds.scannedCount} 个地址：${ds.subnets}），请确认在同一 Wi-Fi 或热点下",
                        fontSize = 11.sp,
                        color = LabColors.Amber,
                        modifier = Modifier.weight(1f)
                    )
                    Spacer(modifier = Modifier.width(8.dp))
                    Text(
                        text = "关闭",
                        fontSize = 11.sp,
                        color = LabColors.Amber,
                        modifier = Modifier.clickable { discoveryController.clearStatus() }
                    )
                }
            }
            is DiscoveryUiState.Error -> {
                Text(text = "搜索出错：${ds.message}", fontSize = 11.sp, color = LabColors.Vermilion)
            }
            DiscoveryUiState.Idle -> Unit
        }

        // Compact Telemetry Link Strip
        if (monitor.lastError != null && settings.mode != DataSourceMode.LOCAL_MOCK) {
            Row(
                modifier = Modifier
                    .fillMaxWidth()
                    .clip(RoundedCornerShape(10.dp))
                    .background(LabColors.VermilionSoft)
                    .border(1.dp, LabColors.Vermilion.copy(alpha = 0.3f), RoundedCornerShape(10.dp))
                    .padding(horizontal = 12.dp, vertical = 9.dp),
                horizontalArrangement = Arrangement.SpaceBetween,
                verticalAlignment = Alignment.CenterVertically
            ) {
                Text(
                    text = "无法连接 ${monitor.targetHost}：${monitor.lastError}",
                    fontSize = 11.sp,
                    color = LabColors.Vermilion,
                    modifier = Modifier.weight(1f)
                )
                Spacer(modifier = Modifier.width(8.dp))
                Text(
                    text = "自动搜新 IP",
                    fontSize = 11.sp,
                    fontWeight = FontWeight.SemiBold,
                    color = LabColors.Cobalt,
                    modifier = Modifier.clickable { discoveryController.startScan() }
                )
            }
        } else if (snap != null) {
            Row(
                modifier = Modifier
                    .fillMaxWidth()
                    .clip(RoundedCornerShape(10.dp))
                    .background(LabColors.Surface)
                    .border(1.dp, LabColors.Hairline, RoundedCornerShape(10.dp))
                    .padding(horizontal = 12.dp, vertical = 8.dp),
                horizontalArrangement = Arrangement.SpaceBetween,
                verticalAlignment = Alignment.CenterVertically
            ) {
                val wifiLabel = when (snap.wifi.mode) {
                    "ap" -> "AP 热点"
                    "station" -> "路由器"
                    else -> snap.wifi.mode
                }
                Text(
                    text = "Wi-Fi $wifiLabel · ${snap.wifi.ip ?: "--"}",
                    style = MonoStyle.copy(fontSize = 11.sp),
                    color = LabColors.InkSecondary
                )
                Text(
                    text = if (snap.wifi.rssiDbm != null) "${snap.wifi.rssiDbm} dBm" else "无 RSSI",
                    style = MonoStyle.copy(fontSize = 11.sp, fontWeight = FontWeight.Medium),
                    color = LabColors.InkPrimary
                )
            }
        }

        // Card 1: 2.5D Warm Entryway / Interactive 3D Door Viewport
        LabPanel(
            title = if (useEntrywayView) "实景玄关门状态 (MPU6050)" else "3D 门体姿态视窗 (MPU6050)",
            subtitle = if (useEntrywayView) "±8° 关门 · ≥15° 红光告警" else "单指拖曳换视角 · 真铰链开合",
            trailing = {
                val (badgeText, badgeColor, badgeBg) = when {
                    !stmConnected -> Triple("离线", LabColors.InkMuted, LabColors.ChassisBg)
                    snap.imuStatus == "unavailable" -> Triple("IMU 不可用", LabColors.Vermilion, LabColors.VermilionSoft)
                    snap.imuStatus == "needs_reference" -> Triple("请关门归零", LabColors.Amber, LabColors.AmberSoft)
                    snap.imuStatus == "calibrating" -> Triple("校准中 ${imu?.calibrationPercent ?: 0}%", LabColors.Amber, LabColors.AmberSoft)
                    doorOpenAlert -> Triple("已开启 ≥15°", LabColors.Vermilion, LabColors.VermilionSoft)
                    turnDeg != null -> Triple("关门/微动", LabColors.Emerald, LabColors.EmeraldSoft)
                    else -> Triple("等待参考零点", LabColors.Amber, LabColors.AmberSoft)
                }
                Row(
                    horizontalArrangement = Arrangement.spacedBy(6.dp),
                    verticalAlignment = Alignment.CenterVertically
                ) {
                    StatusPill(text = badgeText, accent = badgeColor, softBg = badgeBg)
                    StatusPill(
                        text = if (useEntrywayView) "切3D" else "切实景",
                        accent = LabColors.Cobalt,
                        softBg = LabColors.CobaltSoft,
                        showDot = false,
                        onClick = { useEntrywayView = !useEntrywayView }
                    )
                }
            }
        ) {
            if (useEntrywayView) {
                EntrywayDoorViewport(
                    turnDeg = turnDeg,
                    imuStatus = if (stmConnected) (snap?.imuStatus ?: "unknown") else "offline",
                    calibrationPercent = imu?.calibrationPercent ?: 0,
                    isDoorOpen = doorOpenAlert,
                    stmConnected = stmConnected,
                    modifier = Modifier
                        .fillMaxWidth()
                        .height(256.dp)
                        .clip(RoundedCornerShape(10.dp))
                        .border(1.dp, LabColors.HairlineSoft, RoundedCornerShape(10.dp))
                )
            } else {
                Door3DViewport(
                    turnDeg = turnDeg,
                    rollDeg = angles?.roll,
                    pitchDeg = angles?.pitch,
                    imuStatus = if (stmConnected) (snap?.imuStatus ?: "unknown") else "offline",
                    calibrationPercent = imu?.calibrationPercent ?: 0,
                    isDoorOpen = doorOpenAlert,
                    modifier = Modifier
                        .fillMaxWidth()
                        .height(256.dp)
                        .clip(RoundedCornerShape(10.dp))
                        .background(LabColors.DraftingBg)
                        .border(1.dp, LabColors.HairlineSoft, RoundedCornerShape(10.dp))
                )
            }

            Spacer(modifier = Modifier.height(10.dp))

            Row(
                modifier = Modifier.fillMaxWidth(),
                horizontalArrangement = Arrangement.spacedBy(8.dp)
            ) {
                AngleMetricCell(
                    label = "门角 TURN",
                    value = turnDeg?.let { "%+.1f°".format(it) } ?: "--",
                    highlight = doorOpenAlert,
                    modifier = Modifier.weight(1f)
                )
                AngleMetricCell(
                    label = "横滚 ROLL",
                    value = angles?.let { "%+.1f°".format(it.roll) } ?: "--",
                    highlight = false,
                    modifier = Modifier.weight(1f)
                )
                AngleMetricCell(
                    label = "俯仰 PITCH",
                    value = angles?.let { "%+.1f°".format(it.pitch) } ?: "--",
                    highlight = false,
                    modifier = Modifier.weight(1f)
                )
            }

            if (imu != null && (!imu.calibrated || imu.calibrationPercent < 100)) {
                Spacer(modifier = Modifier.height(8.dp))
                LinearProgressIndicator(
                    progress = { (imu.calibrationPercent / 100f).coerceIn(0f, 1f) },
                    modifier = Modifier
                        .fillMaxWidth()
                        .height(5.dp)
                        .clip(RoundedCornerShape(4.dp)),
                    color = LabColors.Amber,
                    trackColor = LabColors.ChassisBg
                )
            }
        }

        // Card 2: Ultrasonic Vernier Ruler
        LabPanel(
            title = "超声波测距标尺 (HC-SR04)",
            subtitle = if (security != null) "警戒状态由 STM32 上报" else "本地预览 · ≤ 300 mm",
            trailing = {
                val (label, accent, soft) = when {
                    !stmConnected || range == null -> Triple("无数据", LabColors.InkMuted, LabColors.ChassisBg)
                    range.status == "no_echo" -> Triple("无回波", LabColors.Amber, LabColors.AmberSoft)
                    range.status == "out_of_range" -> Triple("超量程", LabColors.InkSecondary, LabColors.ChassisBg)
                    nearAlarm -> Triple("近距警戒", LabColors.Vermilion, LabColors.VermilionSoft)
                    else -> Triple("安全距离", LabColors.Emerald, LabColors.EmeraldSoft)
                }
                StatusPill(text = label, accent = accent, softBg = soft)
            }
        ) {
            Row(
                modifier = Modifier.fillMaxWidth(),
                verticalAlignment = Alignment.Bottom,
                horizontalArrangement = Arrangement.SpaceBetween
            ) {
                Row(verticalAlignment = Alignment.Bottom) {
                    Text(
                        text = distanceMm?.toString() ?: "--",
                        style = MonoStyle.copy(fontSize = 30.sp, fontWeight = FontWeight.Bold),
                        color = if (nearAlarm) LabColors.Vermilion else LabColors.InkPrimary
                    )
                    Spacer(modifier = Modifier.width(6.dp))
                    Text(
                        text = if (distanceMm != null) {
                            "mm  (${"%.1f".format(distanceMm / 10.0)} cm)"
                        } else {
                            "mm"
                        },
                        style = MonoStyle.copy(fontSize = 12.sp),
                        color = LabColors.InkSecondary,
                        modifier = Modifier.padding(bottom = 5.dp)
                    )
                }
                Text(
                    text = "参考线 300 mm",
                    style = MonoStyle.copy(fontSize = 10.sp),
                    color = LabColors.Vermilion
                )
            }

            Spacer(modifier = Modifier.height(10.dp))

            UltrasonicRulerCanvas(
                distanceMm = distanceMm,
                nearAlarm = nearAlarm,
                modifier = Modifier
                    .fillMaxWidth()
                    .height(64.dp)
                    .clip(RoundedCornerShape(10.dp))
                    .background(LabColors.DraftingBg)
                    .border(1.dp, LabColors.HairlineSoft, RoundedCornerShape(10.dp))
            )
        }

        // Card 3: Hardware & Last Event Summary
        LabPanel(
            title = "硬件状态与最新事件",
            subtitle = if (security == null) "安防状态暂无数据" else "由 STM32 串口遥测同步"
        ) {
            security?.let { sec ->
                val door = when (sec.doorState) {
                    "closed" -> "已关门"
                    "authorized" -> "授权开门"
                    "forced" -> "未授权开门"
                    else -> "未知"
                }
                KeyValueRow(key = "门状态", value = if (sec.doorAlarm) "$door · 门警报" else door)
                KeyValueRow(key = "读卡器", value = if (sec.rfidOnline) "在线" else "离线")
                KeyValueRow(key = "授权剩余", value = "${sec.authorizationSeconds} 秒")
                KeyValueRow(key = "蜂鸣器", value = if (sec.doorAlarm) "间歇响铃" else if (sec.buzzerActive) "响铃中" else "静音")
                snap?.lastCard?.let { card ->
                    val source = if (card.source == "hce") "手机" else "实体卡"
                    val description = when (card.result) {
                        "granted" -> "本次已授权"
                        "denied" -> "卡片不在名单"
                        "alarm" -> "告警未解除，未授权"
                        "not_closed" -> "门未关，未授权"
                        "no_reference" -> "门状态未知，未授权"
                        else -> "卡片在名单，授权结果未知"
                    }
                    KeyValueRow(key = "最近刷卡", value = "$source · $description")
                }
            }
            KeyValueRow(
                key = "IMU 状态",
                value = when (snap?.imuStatus) {
                    "ready" -> "就绪 (${if (imu?.stationary == true) "静止" else if (imu?.stationary == false) "运动中" else "--"})"
                    "needs_reference" -> "请关门后在开发板归零"
                    "calibrating" -> "零偏校准中 (${imu?.calibrationPercent ?: 0}%)"
                    "unavailable" -> "不可用"
                    else -> "--"
                }
            )
            HorizontalDivider(modifier = Modifier.padding(vertical = 7.dp), color = LabColors.HairlineSoft)
            KeyValueRow(
                key = "陀螺仪零偏 (mdps)",
                value = snap?.imuBiasMdps?.takeIf { it.size == 3 }?.let {
                    "${it[0]}, ${it[1]}, ${it[2]}"
                } ?: "--",
                mono = true
            )
            HorizontalDivider(modifier = Modifier.padding(vertical = 7.dp), color = LabColors.HairlineSoft)
            KeyValueRow(
                key = "触摸横坐标校准",
                value = snap?.touchCalibration?.let {
                    "${if (it.applied) "已校准" else "默认"} (L:${it.left}, R:${it.right})"
                } ?: "--",
                mono = true
            )
            HorizontalDivider(modifier = Modifier.padding(vertical = 7.dp), color = LabColors.HairlineSoft)
            KeyValueRow(
                key = "最近设备事件",
                value = snap?.lastEvent?.let {
                    "${it.label} · seq #${it.sequence}"
                } ?: "--"
            )
        }
    }
}

@Composable
private fun AngleMetricCell(
    label: String,
    value: String,
    highlight: Boolean,
    modifier: Modifier = Modifier
) {
    Column(
        modifier = modifier
            .clip(RoundedCornerShape(9.dp))
            .background(if (highlight) LabColors.VermilionSoft else LabColors.SurfaceAlt)
            .border(
                1.dp,
                if (highlight) LabColors.Vermilion.copy(alpha = 0.4f) else LabColors.HairlineSoft,
                RoundedCornerShape(9.dp)
            )
            .padding(horizontal = 10.dp, vertical = 8.dp)
    ) {
        Text(
            text = label,
            style = MonoStyle.copy(fontSize = 9.sp, letterSpacing = 0.5.sp),
            color = LabColors.InkMuted
        )
        Spacer(modifier = Modifier.height(2.dp))
        Text(
            text = value,
            style = MonoStyle.copy(fontSize = 15.sp, fontWeight = FontWeight.SemiBold),
            color = if (highlight) LabColors.Vermilion else LabColors.InkPrimary
        )
    }
}

@Composable
private fun KeyValueRow(key: String, value: String, mono: Boolean = false) {
    Row(
        modifier = Modifier.fillMaxWidth(),
        horizontalArrangement = Arrangement.SpaceBetween,
        verticalAlignment = Alignment.CenterVertically
    ) {
        Text(text = key, fontSize = 12.sp, color = LabColors.InkSecondary)
        Spacer(modifier = Modifier.width(12.dp))
        Text(
            text = value,
            style = if (mono) MonoStyle.copy(fontSize = 12.sp) else androidx.compose.ui.text.TextStyle(fontSize = 12.sp),
            fontWeight = FontWeight.Medium,
            color = LabColors.InkPrimary
        )
    }
}

@Composable
private fun UltrasonicRulerCanvas(
    distanceMm: Int?,
    nearAlarm: Boolean,
    modifier: Modifier = Modifier
) {
    val thresholdDash = remember { PathEffect.dashPathEffect(floatArrayOf(6f, 5f)) }
    Canvas(modifier = modifier) {
        if (size.width <= 1f || size.height <= 1f) return@Canvas
        val pad = 14.dp.toPx()
        val usableW = (size.width - pad * 2).coerceAtLeast(1f)
        val maxMm = 1000f
        val baseY = size.height * 0.64f

        // Alarm zone shading 0..300mm
        val alarmX = pad + (300f / maxMm) * usableW
        drawRect(
            color = LabColors.VermilionSoft,
            topLeft = Offset(pad, 8.dp.toPx()),
            size = Size(alarmX - pad, baseY - 8.dp.toPx())
        )

        // Ruler baseline
        drawLine(
            color = LabColors.Hairline,
            start = Offset(pad, baseY),
            end = Offset(pad + usableW, baseY),
            strokeWidth = 1.4.dp.toPx()
        )

        // Vernier ticks every 50mm, major every 100mm
        for (mm in 0..1000 step 50) {
            val x = pad + (mm / maxMm) * usableW
            val isMajor = mm % 100 == 0
            val tickH = if (isMajor) 14.dp.toPx() else 7.dp.toPx()
            drawLine(
                color = if (mm <= 300) LabColors.Vermilion.copy(alpha = 0.7f) else LabColors.InkMuted,
                start = Offset(x, baseY - tickH),
                end = Offset(x, baseY),
                strokeWidth = if (isMajor) 1.5.dp.toPx() else 1.dp.toPx()
            )
        }

        // 300mm threshold dashed line
        drawLine(
            color = LabColors.Vermilion,
            start = Offset(alarmX, 6.dp.toPx()),
            end = Offset(alarmX, size.height - 6.dp.toPx()),
            strokeWidth = 1.6.dp.toPx(),
            pathEffect = thresholdDash
        )

        // Live target needle
        if (distanceMm != null) {
            val clamped = distanceMm.coerceIn(0, 1000).toFloat()
            val nx = pad + (clamped / maxMm) * usableW
            val needleColor = if (nearAlarm) LabColors.Vermilion else LabColors.Emerald
            drawLine(
                color = needleColor,
                start = Offset(nx, 8.dp.toPx()),
                end = Offset(nx, baseY + 6.dp.toPx()),
                strokeWidth = 2.6.dp.toPx(),
                cap = StrokeCap.Round
            )
            drawCircle(
                color = needleColor,
                radius = 4.5.dp.toPx(),
                center = Offset(nx, baseY)
            )
        }
    }
}
