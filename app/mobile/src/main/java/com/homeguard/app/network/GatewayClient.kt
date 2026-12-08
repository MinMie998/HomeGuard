package com.homeguard.app.network

import java.io.BufferedReader
import java.io.InputStreamReader
import java.net.HttpURLConnection
import java.net.URL
import kotlin.math.roundToInt
import kotlin.math.sin

object GatewayClient {
    const val AP_HOST = "192.168.4.1"

    fun normalizeHost(raw: String): String {
        val trimmed = raw.trim()
            .removePrefix("http://")
            .removePrefix("https://")
            .substringBefore('/')
            .trim()
        return trimmed
    }

    fun buildStateUrl(host: String): String = "http://${normalizeHost(host)}/api/state"

    fun buildSetupUrl(host: String = AP_HOST): String = "http://${normalizeHost(host)}/"

    fun fetchState(host: String): GatewaySnapshot {
        val cleanHost = normalizeHost(host)
        require(cleanHost.isNotEmpty()) { "网关地址不能为空" }

        val url = URL("http://$cleanHost/api/state")
        val conn = (url.openConnection() as HttpURLConnection).apply {
            requestMethod = "GET"
            connectTimeout = 1500
            readTimeout = 2000
            useCaches = false
            setRequestProperty("Accept", "application/json")
            setRequestProperty("Cache-Control", "no-cache")
        }
        try {
            val code = conn.responseCode
            if (code !in 200..299) {
                throw IllegalStateException("HTTP $code")
            }
            val body = BufferedReader(InputStreamReader(conn.inputStream, Charsets.UTF_8)).use {
                it.readText()
            }
            return GatewayStateParser.parse(body)
        } finally {
            conn.disconnect()
        }
    }
}

class MockGatewayGenerator {
    private var tick = 0
    private val startMs = System.currentTimeMillis()

    fun nextSnapshot(): GatewaySnapshot {
        tick++
        val elapsedMs = System.currentTimeMillis() - startMs
        val phase = tick * 0.16
        val distMm = (440.0 + 220.0 * sin(phase)).roundToInt().coerceIn(140, 880)
        val turnDeg = (18.0 * sin(phase * 0.55)).let { (it * 10.0).roundToInt() / 10.0 }
        val rollDeg = (1.2 * sin(phase * 0.3)).let { (it * 10.0).roundToInt() / 10.0 }
        val pitchDeg = (0.8 * sin(phase * 0.4)).let { (it * 10.0).roundToInt() / 10.0 }
        val stationary = kotlin.math.abs(turnDeg) < 2.0

        return GatewaySnapshot(
            apiVersion = 1,
            protocolVersion = 1,
            wifi = WifiInfo(
                mode = "station",
                ip = "192.168.1.88",
                rssiDbm = -54 + (tick % 3)
            ),
            connection = ConnectionInfo(connected = true),
            lastFrame = LastFrameInfo(
                sequence = (tick * 3) and 0xFFFF,
                uptimeMs = elapsedMs,
                ageMs = 42L + (tick % 30)
            ),
            range = RangeInfo(
                status = "valid",
                distanceMm = distMm
            ),
            imuStatus = "ready",
            imu = ImuInfo(
                calibrated = true,
                calibrationPercent = 100,
                stationary = stationary,
                accelRaw = listOf(124, -82, 16340),
                gyroRaw = listOf(4, -3, if (stationary) 0 else 48),
                anglesDeg = AnglesDeg(roll = rollDeg, pitch = pitchDeg, turn = turnDeg)
            ),
            imuBiasMdps = listOf(-120, 85, -40),
            touchCalibration = TouchCalibrationInfo(applied = true, left = 79, right = 160),
            lastEvent = LastEventInfo(code = 7, sequence = 12, uptimeMs = 1480L),
            diagnostics = DiagnosticsInfo(
                frames = (tick * 3).toLong(),
                badFrames = 0L,
                missingFrames = 0L,
                unknownFrames = 0L
            )
        )
    }
}
