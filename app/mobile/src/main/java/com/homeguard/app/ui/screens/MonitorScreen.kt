package com.homeguard.app.ui.screens

import androidx.compose.foundation.Canvas
import androidx.compose.foundation.background
import androidx.compose.foundation.border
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
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.geometry.CornerRadius
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.geometry.Size
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.PathEffect
import androidx.compose.ui.graphics.StrokeCap
import androidx.compose.ui.graphics.drawscope.Stroke
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import com.homeguard.app.network.DataSourceMode
import com.homeguard.app.network.GatewaySettings
import com.homeguard.app.network.MonitorUiState
import com.homeguard.app.ui.components.LabPanel
import com.homeguard.app.ui.components.SegmentedBar
import com.homeguard.app.ui.components.StatusPill
import com.homeguard.app.ui.theme.LabColors
import com.homeguard.app.ui.theme.MonoStyle
import kotlin.math.PI
import kotlin.math.abs
import kotlin.math.cos
import kotlin.math.sin

@Composable
fun MonitorScreen(
    settings: GatewaySettings,
    monitor: MonitorUiState,
    onSelectMode: (DataSourceMode) -> Unit
) {
    val snap = monitor.snapshot
    val stmConnected = snap?.connection?.connected == true
    val modes = DataSourceMode.entries
    val selectedModeIndex = modes.indexOf(settings.mode).coerceAtLeast(0)

    val range = snap?.range
    val distanceMm = if (stmConnected && range?.status == "valid") range.distanceMm else null
    val nearAlarm = distanceMm != null && distanceMm <= 300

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

        SegmentedBar(
            options = modes.map { it.label },
            selectedIndex = selectedModeIndex,
            onSelect = { idx -> onSelectMode(modes[idx]) }
        )

        // Compact Telemetry Link Strip
        if (monitor.lastError != null && settings.mode != DataSourceMode.LOCAL_MOCK) {
            Box(
                modifier = Modifier
                    .fillMaxWidth()
                    .clip(RoundedCornerShape(10.dp))
                    .background(LabColors.VermilionSoft)
                    .border(1.dp, LabColors.Vermilion.copy(alpha = 0.3f), RoundedCornerShape(10.dp))
                    .padding(horizontal = 12.dp, vertical = 9.dp)
            ) {
                Text(
                    text = "无法连接 ${monitor.targetHost}：${monitor.lastError}",
                    fontSize = 11.sp,
                    color = LabColors.Vermilion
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

        // Card 1: Top-down CAD Door Angle Blueprint
        LabPanel(
            title = "门体姿态俯视图 (MPU6050)",
            subtitle = "±8° 关门区 · ±15° 开门阈值",
            trailing = {
                val (badgeText, badgeColor, badgeBg) = when {
                    !stmConnected || snap == null -> Triple("离线", LabColors.InkMuted, LabColors.ChassisBg)
                    snap.imuStatus == "unavailable" -> Triple("IMU 不可用", LabColors.Vermilion, LabColors.VermilionSoft)
                    snap.imuStatus == "calibrating" -> Triple("校准中 ${imu?.calibrationPercent ?: 0}%", LabColors.Amber, LabColors.AmberSoft)
                    doorOpenAlert -> Triple("已开启 ≥15°", LabColors.Vermilion, LabColors.VermilionSoft)
                    turnDeg != null -> Triple("关门/微动", LabColors.Emerald, LabColors.EmeraldSoft)
                    else -> Triple("等待参考零点", LabColors.Amber, LabColors.AmberSoft)
                }
                StatusPill(text = badgeText, accent = badgeColor, softBg = badgeBg)
            }
        ) {
            DoorBlueprintCanvas(
                turnDeg = turnDeg,
                isDoorOpen = doorOpenAlert,
                modifier = Modifier
                    .fillMaxWidth()
                    .height(172.dp)
                    .clip(RoundedCornerShape(10.dp))
                    .background(LabColors.DraftingBg)
                    .border(1.dp, LabColors.HairlineSoft, RoundedCornerShape(10.dp))
            )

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
            subtitle = "≤ 300 mm 触发近距警戒",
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
                    text = "警戒线 300 mm",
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
            subtitle = "由 STM32 串口遥测同步（安全控制待固件接入）"
        ) {
            KeyValueRow(
                key = "IMU 状态",
                value = when (snap?.imuStatus) {
                    "ready" -> "就绪 (${if (imu?.stationary == true) "静止" else if (imu?.stationary == false) "运动中" else "--"})"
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
private fun DoorBlueprintCanvas(
    turnDeg: Double?,
    isDoorOpen: Boolean,
    modifier: Modifier = Modifier
) {
    Canvas(modifier = modifier) {
        val w = size.width
        val h = size.height

        // Drafting dot grid
        val step = 16.dp.toPx()
        var y = step
        while (y < h) {
            var x = step
            while (x < w) {
                drawCircle(Color(0xFFD6DAD1), radius = 1.dp.toPx(), center = Offset(x, y))
                x += step
            }
            y += step
        }

        val hinge = Offset(w * 0.24f, h * 0.50f)
        val doorLen = (w * 0.50f).coerceAtMost(h * 0.72f)

        // Door frame walls (left and right jambs)
        val wallThick = 7.dp.toPx()
        drawRoundRect(
            color = LabColors.InkPrimary,
            topLeft = Offset(hinge.x - 28.dp.toPx(), hinge.y - wallThick / 2),
            size = Size(28.dp.toPx(), wallThick),
            cornerRadius = CornerRadius(2.dp.toPx(), 2.dp.toPx())
        )
        drawRoundRect(
            color = LabColors.InkPrimary,
            topLeft = Offset(hinge.x + doorLen, hinge.y - wallThick / 2),
            size = Size(28.dp.toPx(), wallThick),
            cornerRadius = CornerRadius(2.dp.toPx(), 2.dp.toPx())
        )

        // Dashed closed reference line
        drawLine(
            color = LabColors.InkMuted.copy(alpha = 0.5f),
            start = hinge,
            end = Offset(hinge.x + doorLen, hinge.y),
            strokeWidth = 1.2.dp.toPx(),
            pathEffect = PathEffect.dashPathEffect(floatArrayOf(8f, 6f))
        )

        // ±15° vermilion threshold rays & arc
        val thresholdRadius = doorLen * 0.96f
        val dashEffect = PathEffect.dashPathEffect(floatArrayOf(10f, 8f))
        listOf(-15.0, 15.0).forEach { deg ->
            val rad = deg * PI / 180.0
            val tip = Offset(
                hinge.x + (doorLen * cos(rad)).toFloat(),
                hinge.y - (doorLen * sin(rad)).toFloat()
            )
            drawLine(
                color = LabColors.Vermilion.copy(alpha = 0.65f),
                start = hinge,
                end = tip,
                strokeWidth = 1.2.dp.toPx(),
                pathEffect = dashEffect
            )
        }

        // Sweep arc for ±15° closed/open boundary
        drawArc(
            color = LabColors.Vermilion.copy(alpha = 0.25f),
            startAngle = -15f,
            sweepAngle = 30f,
            useCenter = false,
            topLeft = Offset(hinge.x - thresholdRadius, hinge.y - thresholdRadius),
            size = Size(thresholdRadius * 2, thresholdRadius * 2),
            style = Stroke(width = 1.2.dp.toPx(), pathEffect = dashEffect)
        )

        // Active door leaf
        val clampedDeg = (turnDeg ?: 0.0).coerceIn(-80.0, 80.0)
        val rad = clampedDeg * PI / 180.0
        val doorTip = Offset(
            hinge.x + (doorLen * cos(rad)).toFloat(),
            hinge.y - (doorLen * sin(rad)).toFloat()
        )

        if (turnDeg != null) {
            // Shaded sweep wedge
            drawArc(
                color = (if (isDoorOpen) LabColors.Vermilion else LabColors.Emerald).copy(alpha = 0.14f),
                startAngle = 0f,
                sweepAngle = (-clampedDeg).toFloat(),
                useCenter = true,
                topLeft = Offset(hinge.x - doorLen, hinge.y - doorLen),
                size = Size(doorLen * 2, doorLen * 2)
            )
        }

        val doorColor = when {
            turnDeg == null -> LabColors.InkMuted
            isDoorOpen -> LabColors.Vermilion
            else -> LabColors.Emerald
        }

        drawLine(
            color = doorColor,
            start = hinge,
            end = doorTip,
            strokeWidth = 5.5.dp.toPx(),
            cap = StrokeCap.Round
        )

        // Hinge pivot
        drawCircle(color = LabColors.Surface, radius = 5.5.dp.toPx(), center = hinge)
        drawCircle(
            color = LabColors.InkPrimary,
            radius = 5.5.dp.toPx(),
            center = hinge,
            style = Stroke(width = 2.dp.toPx())
        )
    }
}

@Composable
private fun UltrasonicRulerCanvas(
    distanceMm: Int?,
    nearAlarm: Boolean,
    modifier: Modifier = Modifier
) {
    Canvas(modifier = modifier) {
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
            pathEffect = PathEffect.dashPathEffect(floatArrayOf(6f, 5f))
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
