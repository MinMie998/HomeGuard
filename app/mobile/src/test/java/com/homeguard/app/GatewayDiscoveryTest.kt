package com.homeguard.app

import com.homeguard.app.network.GatewayDiscovery
import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertTrue
import org.junit.Test

class GatewayDiscoveryTest {
    @Test
    fun filtersPrivateIpv4AndInterfacesProperly() {
        assertTrue(GatewayDiscovery.isPrivateIpv4("192.168.1.42"))
        assertTrue(GatewayDiscovery.isPrivateIpv4("10.0.0.5"))
        assertTrue(GatewayDiscovery.isPrivateIpv4("172.16.8.10"))
        assertTrue(GatewayDiscovery.isPrivateIpv4("172.31.255.1"))

        assertFalse(GatewayDiscovery.isPrivateIpv4("172.32.0.1"))
        assertFalse(GatewayDiscovery.isPrivateIpv4("8.8.8.8"))
        assertFalse(GatewayDiscovery.isPrivateIpv4("127.0.0.1"))

        assertTrue(GatewayDiscovery.isCandidateInterfaceName("wlan0"))
        assertTrue(GatewayDiscovery.isCandidateInterfaceName("ap0"))
        assertFalse(GatewayDiscovery.isCandidateInterfaceName("tun0"))
        assertFalse(GatewayDiscovery.isCandidateInterfaceName("rmnet_data0"))
        assertFalse(GatewayDiscovery.isCandidateInterfaceName("lo"))
    }

    @Test
    fun buildScanPlanOrdersPriorityAndExcludesSelfIp() {
        val plan = GatewayDiscovery.buildScanPlan(
            localIpv4s = listOf("192.168.137.1", "192.168.1.50"),
            lastKnownHost = "192.168.1.88"
        )
        assertEquals(listOf("192.168.1.88", "192.168.4.1"), plan.priorityHosts)
        assertEquals(listOf("192.168.137.x", "192.168.1.x"), plan.subnetLabels)
        assertFalse(plan.subnetHosts.contains("192.168.137.1"))
        assertFalse(plan.subnetHosts.contains("192.168.1.50"))
        assertFalse(plan.subnetHosts.contains("192.168.1.88"))
        assertTrue(plan.subnetHosts.contains("192.168.137.42"))
        assertTrue(plan.subnetHosts.contains("192.168.1.1"))
        assertEquals(253 * 2 - 1, plan.subnetHosts.size)
    }

    @Test
    fun identifiesHomeGuardStateJsonStrictly() {
        val valid = """
            {
              "apiVersion": 1,
              "protocolVersion": 1,
              "wifi": { "mode": "station", "ip": "192.168.1.77", "rssiDbm": -50 },
              "connection": { "connected": false },
              "diagnostics": { "frames": 0, "badFrames": 0, "missingFrames": 0, "unknownFrames": 0 }
            }
        """.trimIndent()
        assertTrue(GatewayDiscovery.isHomeGuardStateJson(valid))
        assertFalse(GatewayDiscovery.isHomeGuardStateJson("<html>Router Admin</html>"))
        assertFalse(GatewayDiscovery.isHomeGuardStateJson("{\"hello\":\"world\"}"))
    }
}
