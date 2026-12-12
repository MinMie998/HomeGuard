package com.homeguard.app

import com.homeguard.app.network.GatewayStateParser
import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertNotNull
import org.junit.Assert.assertNull
import org.junit.Assert.assertTrue
import org.junit.Test

class GatewayStateParserTest {
    @Test
    fun readsGatewayHealth() {
        val diag = GatewayStateParser.parse("""{"diagnostics":{"gatewayUptimeSec":3601,"minFreeHeapBytes":24576}}""").diagnostics
        assertEquals(3601L, diag.gatewayUptimeSec)
        assertEquals(24576L, diag.minFreeHeapBytes)
        assertNull(GatewayStateParser.parse("{}").diagnostics.gatewayUptimeSec)
    }

    @Test
    fun distinguishesCardAndGrant() {
        fun parseCard(extra: String) = GatewayStateParser.parse(
            """{"lastCard":{"source":"physical","allowed":true,"sequence":5,"uptimeMs":10$extra}}"""
        ).lastCard
        assertEquals("unknown", parseCard("")?.result)
        for (code in listOf("granted", "alarm", "not_closed", "no_reference")) {
            assertEquals(code, parseCard(""","result":"$code"""")?.result)
        }
        assertNull(parseCard(""","result":"denied""""))
    }

    @Test
    fun readsSecurityAndCard() {
        val snap = GatewayStateParser.parse("""{"imuStatus":"needs_reference",
            "security":{"doorState":"forced","nearAlarm":false,"doorAlarm":true,
            "buzzerActive":true,"needsReference":true,"rfidOnline":true,"authorizationSeconds":0},
            "lastCard":{"source":"hce","allowed":false,"sequence":65535,"uptimeMs":4294967295}}""")
        assertEquals("forced", snap.security?.doorState)
        assertEquals(false, snap.lastCard?.allowed)
        assertEquals(4294967295L, snap.lastCard?.uptimeMs)
        assertNull(GatewayStateParser.parse("{}").security)
    }

    @Test
    fun parsesFullOnlineSnapshot() {
        val json = """
            {
              "apiVersion": 1,
              "protocolVersion": 1,
              "wifi": { "mode": "station", "ip": "192.168.1.42", "rssiDbm": -58 },
              "connection": { "connected": true },
              "lastFrame": { "sequence": 120, "uptimeMs": 45678, "ageMs": 65 },
              "range": { "status": "valid", "distanceMm": 286 },
              "imuStatus": "ready",
              "imu": {
                "calibrated": true,
                "calibrationPercent": 100,
                "stationary": false,
                "accelRaw": [10, -20, 16384],
                "gyroRaw": [1, 2, -3],
                "anglesDeg": { "roll": 1.2, "pitch": -0.5, "turn": 17.8 }
              },
              "imuBiasMdps": [-100, 50, -25],
              "touchCalibration": { "applied": true, "left": 79, "right": 160 },
              "lastEvent": { "code": 7, "sequence": 12, "uptimeMs": 1400 },
              "diagnostics": { "frames": 500, "badFrames": 1, "missingFrames": 2, "unknownFrames": 0 }
            }
        """.trimIndent()

        val snap = GatewayStateParser.parse(json)
        assertEquals(1, snap.apiVersion)
        assertTrue(snap.connection.connected)
        assertEquals("192.168.1.42", snap.wifi.ip)
        assertEquals(-58, snap.wifi.rssiDbm)
        assertEquals(286, snap.range?.distanceMm)
        assertNotNull(snap.imu?.anglesDeg)
        assertEquals(17.8, snap.imu!!.anglesDeg!!.turn, 0.001)
        assertEquals(listOf(-100, 50, -25), snap.imuBiasMdps)
        assertEquals(500L, snap.diagnostics.frames)
        assertEquals(2L, snap.diagnostics.missingFrames)
        assertEquals("检测到 IMU (imu_found)", snap.lastEvent?.label)
    }

    @Test
    fun preservesNullsWhenOfflineOrUncalibrated() {
        val json = """
            {
              "apiVersion": 1,
              "protocolVersion": 1,
              "wifi": { "mode": "ap", "ip": "192.168.4.1", "rssiDbm": null },
              "connection": { "connected": false },
              "lastFrame": null,
              "range": { "status": "no_echo", "distanceMm": null },
              "imuStatus": "calibrating",
              "imu": {
                "calibrated": false,
                "calibrationPercent": 45,
                "stationary": null,
                "accelRaw": [0, 0, 0],
                "gyroRaw": [0, 0, 0],
                "anglesDeg": null
              },
              "imuBiasMdps": null,
              "touchCalibration": null,
              "lastEvent": null,
              "diagnostics": { "frames": 0, "badFrames": 0, "missingFrames": 0, "unknownFrames": 0 }
            }
        """.trimIndent()

        val snap = GatewayStateParser.parse(json)
        assertFalse(snap.connection.connected)
        assertNull(snap.wifi.rssiDbm)
        assertNull(snap.lastFrame)
        assertEquals("no_echo", snap.range?.status)
        assertNull(snap.range?.distanceMm)
        assertNull(snap.imu?.stationary)
        assertNull(snap.imu?.anglesDeg)
        assertNull(snap.imuBiasMdps)
        assertNull(snap.touchCalibration)
    }
}
