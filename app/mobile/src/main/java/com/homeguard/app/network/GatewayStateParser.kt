package com.homeguard.app.network

object GatewayStateParser {
    fun parse(jsonText: String): GatewaySnapshot {
        val root = MiniJson.parse(jsonText) as? JsonValue.Obj
            ?: throw IllegalArgumentException("Expected JSON object at root")

        val wifiObj = root.obj("wifi")
        val wifi = WifiInfo(
            mode = wifiObj?.str("mode") ?: "unknown",
            ip = wifiObj?.str("ip"),
            rssiDbm = wifiObj?.int("rssiDbm")
        )

        val connObj = root.obj("connection")
        val connection = ConnectionInfo(
            connected = connObj?.bool("connected") ?: false
        )

        val lastFrameObj = root.obj("lastFrame")
        val lastFrame = if (lastFrameObj != null) {
            LastFrameInfo(
                sequence = lastFrameObj.int("sequence") ?: 0,
                uptimeMs = lastFrameObj.long("uptimeMs") ?: 0L,
                ageMs = lastFrameObj.long("ageMs") ?: 0L
            )
        } else {
            null
        }

        val rangeObj = root.obj("range")
        val range = if (rangeObj != null) {
            RangeInfo(
                status = rangeObj.str("status") ?: "unknown",
                distanceMm = rangeObj.int("distanceMm")
            )
        } else {
            null
        }

        val imuObj = root.obj("imu")
        val imu = if (imuObj != null) {
            val anglesObj = imuObj.obj("anglesDeg")
            val angles = if (anglesObj != null) {
                val roll = anglesObj.double("roll")
                val pitch = anglesObj.double("pitch")
                val turn = anglesObj.double("turn")
                if (roll != null && pitch != null && turn != null) {
                    AnglesDeg(roll = roll, pitch = pitch, turn = turn)
                } else {
                    null
                }
            } else {
                null
            }
            ImuInfo(
                calibrated = imuObj.bool("calibrated") ?: false,
                calibrationPercent = imuObj.int("calibrationPercent") ?: 0,
                stationary = imuObj.bool("stationary"),
                accelRaw = parseIntList(imuObj.arr("accelRaw")),
                gyroRaw = parseIntList(imuObj.arr("gyroRaw")),
                anglesDeg = angles
            )
        } else {
            null
        }

        val biasArr = root.arr("imuBiasMdps")
        val imuBiasMdps = if (biasArr != null) parseIntList(biasArr) else null

        val touchObj = root.obj("touchCalibration")
        val touchCalibration = if (touchObj != null) {
            TouchCalibrationInfo(
                applied = touchObj.bool("applied") ?: false,
                left = touchObj.int("left") ?: 0,
                right = touchObj.int("right") ?: 0
            )
        } else {
            null
        }

        val eventObj = root.obj("lastEvent")
        val lastEvent = if (eventObj != null) {
            LastEventInfo(
                code = eventObj.int("code") ?: 0,
                sequence = eventObj.int("sequence") ?: 0,
                uptimeMs = eventObj.long("uptimeMs") ?: 0L
            )
        } else {
            null
        }

        val diagObj = root.obj("diagnostics")
        val diagnostics = DiagnosticsInfo(
            frames = diagObj?.long("frames") ?: 0L,
            badFrames = diagObj?.long("badFrames") ?: 0L,
            missingFrames = diagObj?.long("missingFrames") ?: 0L,
            unknownFrames = diagObj?.long("unknownFrames") ?: 0L,
            gatewayUptimeSec = diagObj?.long("gatewayUptimeSec"),
            minFreeHeapBytes = diagObj?.long("minFreeHeapBytes")
        )

        return GatewaySnapshot(
            apiVersion = root.int("apiVersion") ?: 1,
            protocolVersion = root.int("protocolVersion") ?: 1,
            wifi = wifi,
            connection = connection,
            lastFrame = lastFrame,
            range = range,
            imuStatus = root.str("imuStatus") ?: "unknown",
            imu = imu,
            imuBiasMdps = imuBiasMdps,
            touchCalibration = touchCalibration,
            lastEvent = lastEvent,
            diagnostics = diagnostics,
            security = root.obj("security")?.let {
                SecurityInfo(
                    it.str("doorState")?.takeIf { v -> v in listOf("unknown", "closed", "authorized", "forced") } ?: return@let null,
                    it.bool("nearAlarm") ?: return@let null,
                    it.bool("doorAlarm") ?: return@let null,
                    it.bool("buzzerActive") ?: return@let null,
                    it.bool("needsReference") ?: return@let null,
                    it.bool("rfidOnline") ?: return@let null,
                    it.int("authorizationSeconds")?.takeIf { v -> v in 0..4 } ?: return@let null
                )
            },
            lastCard = root.obj("lastCard")?.let {
                val allowed = it.bool("allowed") ?: return@let null
                val result = it.str("result") ?: if (allowed) "unknown" else "denied"
                if (result !in setOf("denied", "unknown", "granted", "no_reference", "not_closed", "alarm") ||
                    allowed != (result != "denied")) return@let null
                CardInfo(
                    it.str("source")?.takeIf { v -> v == "physical" || v == "hce" } ?: return@let null,
                    allowed,
                    it.int("sequence") ?: return@let null,
                    it.long("uptimeMs") ?: return@let null,
                    result
                )
            }
        )
    }

    private fun parseIntList(arr: JsonValue.Arr?): List<Int> {
        if (arr == null) return emptyList()
        return arr.items.mapNotNull { (it as? JsonValue.Num)?.value?.toInt() }
    }
}
