package com.homeguard.app.network

data class WifiInfo(
    val mode: String,
    val ip: String?,
    val rssiDbm: Int?
)

data class ConnectionInfo(
    val connected: Boolean
)

data class LastFrameInfo(
    val sequence: Int,
    val uptimeMs: Long,
    val ageMs: Long
)

data class RangeInfo(
    val status: String, // "valid" | "no_echo" | "out_of_range"
    val distanceMm: Int?
)

data class AnglesDeg(
    val roll: Double,
    val pitch: Double,
    val turn: Double
)

data class ImuInfo(
    val calibrated: Boolean,
    val calibrationPercent: Int,
    val stationary: Boolean?,
    val accelRaw: List<Int>,
    val gyroRaw: List<Int>,
    val anglesDeg: AnglesDeg?
)

data class TouchCalibrationInfo(
    val applied: Boolean,
    val left: Int,
    val right: Int
)

data class LastEventInfo(
    val code: Int,
    val sequence: Int,
    val uptimeMs: Long
) {
    val label: String
        get() = eventCodeLabel(code)
}

data class DiagnosticsInfo(
    val frames: Long,
    val badFrames: Long,
    val missingFrames: Long,
    val unknownFrames: Long,
    val gatewayUptimeSec: Long? = null,
    val minFreeHeapBytes: Long? = null
)

data class GatewaySnapshot(
    val apiVersion: Int,
    val protocolVersion: Int,
    val wifi: WifiInfo,
    val connection: ConnectionInfo,
    val lastFrame: LastFrameInfo?,
    val range: RangeInfo?,
    val imuStatus: String,
    val imu: ImuInfo?,
    val imuBiasMdps: List<Int>?,
    val touchCalibration: TouchCalibrationInfo?,
    val lastEvent: LastEventInfo?,
    val diagnostics: DiagnosticsInfo,
    val security: SecurityInfo? = null,
    val lastCard: CardInfo? = null
)

data class SecurityInfo(
    val doorState: String, val nearAlarm: Boolean, val doorAlarm: Boolean,
    val buzzerActive: Boolean, val needsReference: Boolean, val rfidOnline: Boolean,
    val authorizationSeconds: Int
)

data class CardInfo(
    val source: String, val allowed: Boolean, val sequence: Int, val uptimeMs: Long,
    val result: String = if (allowed) "unknown" else "denied"
)

fun eventCodeLabel(code: Int): String = when (code) {
    1 -> "固件启动 (boot)"
    2 -> "板级就绪 (board_ready)"
    3 -> "节拍异常 (tick_failed)"
    4 -> "LCD 就绪 (lcd_ready)"
    5 -> "触摸就绪 (touch_ready)"
    6 -> "触摸异常 (touch_failed)"
    7 -> "检测到 IMU (imu_found)"
    8 -> "请求 IMU 归零 (imu_zero_requested)"
    9 -> "IMU 不可用 (imu_unavailable)"
    10 -> "IMU 读取失败 (imu_read_failed)"
    11 -> "主时钟异常 (clock_failed)"
    else -> "事件码 #$code"
}
