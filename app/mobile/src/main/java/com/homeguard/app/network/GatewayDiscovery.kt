package com.homeguard.app.network

import java.io.BufferedReader
import java.io.InputStreamReader
import java.net.HttpURLConnection
import java.net.Inet4Address
import java.net.NetworkInterface
import java.net.URL
import java.util.concurrent.Callable
import java.util.concurrent.Executors
import java.util.concurrent.atomic.AtomicBoolean
import java.util.concurrent.atomic.AtomicInteger
import java.util.concurrent.atomic.AtomicLong
import java.util.concurrent.atomic.AtomicReference

data class DiscoveredGateway(
    val ip: String,
    val wifiMode: String,
    val stmConnected: Boolean,
    val rttMs: Long
)

data class ScanPlan(
    val priorityHosts: List<String>,
    val subnetHosts: List<String>,
    val subnetLabels: List<String>
)

object GatewayDiscovery {
    private const val SCAN_THREADS = 48
    private const val PROGRESS_THROTTLE_MS = 120L

    private val EXCLUDED_IFACE_PREFIXES = listOf(
        "lo", "tun", "tap", "ppp", "rmnet", "ccmni", "dummy", "v4-", "clat", "ipsec"
    )
    private val PREFERRED_WIFI_PREFIXES = listOf(
        "wlan", "ap", "swlan", "softap", "wifi"
    )

    fun isCandidateInterfaceName(name: String): Boolean {
        val lower = name.lowercase().trim()
        if (lower.isEmpty()) return false
        return EXCLUDED_IFACE_PREFIXES.none { lower.startsWith(it) }
    }

    fun isPrivateIpv4(ip: String): Boolean {
        val parts = ip.trim().split('.')
        if (parts.size != 4) return false
        val octets = parts.map { it.toIntOrNull() ?: return false }
        if (octets.any { it !in 0..255 }) return false
        val a = octets[0]
        val b = octets[1]
        return a == 10 ||
            (a == 192 && b == 168) ||
            (a == 172 && b in 16..31)
    }

    fun buildScanPlan(localIpv4s: List<String>, lastKnownHost: String?): ScanPlan {
        val selfSet = localIpv4s.map { it.trim() }.toSet()
        val seen = LinkedHashSet<String>()

        val priority = mutableListOf<String>()
        val cleanLast = lastKnownHost?.let { GatewayClient.normalizeHost(it) }
        if (cleanLast != null && isPrivateIpv4(cleanLast) && cleanLast !in selfSet && seen.add(cleanLast)) {
            priority.add(cleanLast)
        }
        if (GatewayClient.AP_HOST !in selfSet && seen.add(GatewayClient.AP_HOST)) {
            priority.add(GatewayClient.AP_HOST)
        }

        val prefixes = LinkedHashSet<String>()
        for (ip in localIpv4s) {
            if (!isPrivateIpv4(ip)) continue
            val prefix = ip.substringBeforeLast('.', "")
            if (prefix.isNotEmpty()) {
                prefixes.add(prefix)
            }
        }

        val subnetHosts = mutableListOf<String>()
        for (prefix in prefixes) {
            // Probe common gateway / low DHCP leases first (.1, .2..254)
            for (hostPart in 1..254) {
                val candidate = "$prefix.$hostPart"
                if (candidate !in selfSet && seen.add(candidate)) {
                    subnetHosts.add(candidate)
                }
            }
        }

        return ScanPlan(
            priorityHosts = priority,
            subnetHosts = subnetHosts,
            subnetLabels = prefixes.map { "$it.x" }
        )
    }

    fun isHomeGuardStateJson(body: String): Boolean {
        val root = runCatching { MiniJson.parse(body) as? JsonValue.Obj }.getOrNull() ?: return false
        val hasApi = root.int("apiVersion") != null
        val hasProto = root.int("protocolVersion") != null
        val hasWifi = root.obj("wifi") != null
        val hasDiag = root.obj("diagnostics") != null
        return hasApi && hasProto && hasWifi && hasDiag
    }

    fun collectLocalPrivateIpv4s(): List<String> {
        val result = mutableListOf<Pair<Int, String>>()
        runCatching {
            val ifaces = NetworkInterface.getNetworkInterfaces() ?: return@runCatching
            while (ifaces.hasMoreElements()) {
                val nif = ifaces.nextElement()
                val name = nif.name ?: continue
                if (!runCatching { nif.isUp && !nif.isLoopback }.getOrDefault(false)) continue
                if (!isCandidateInterfaceName(name)) continue
                val lower = name.lowercase()
                val prio = if (PREFERRED_WIFI_PREFIXES.any { lower.startsWith(it) }) 0 else 1

                val addrs = nif.inetAddresses
                while (addrs.hasMoreElements()) {
                    val addr = addrs.nextElement()
                    if (addr is Inet4Address && !addr.isLoopbackAddress) {
                        val ip = addr.hostAddress ?: continue
                        if (isPrivateIpv4(ip)) {
                            result.add(prio to ip)
                        }
                    }
                }
            }
        }
        return result.sortedBy { it.first }.map { it.second }.distinct()
    }

    fun probeGateway(
        ip: String,
        connectTimeoutMs: Int = 400,
        readTimeoutMs: Int = 650
    ): DiscoveredGateway? {
        val startNs = System.nanoTime()
        val url = URL("http://$ip/api/state")
        val conn = (url.openConnection() as HttpURLConnection).apply {
            requestMethod = "GET"
            connectTimeout = connectTimeoutMs
            readTimeout = readTimeoutMs
            useCaches = false
            setRequestProperty("Accept", "application/json")
            setRequestProperty("Connection", "close")
        }
        return try {
            val code = conn.responseCode
            if (code !in 200..299) return null
            val body = BufferedReader(InputStreamReader(conn.inputStream, Charsets.UTF_8)).use {
                it.readText()
            }
            if (!isHomeGuardStateJson(body)) return null
            val snap = GatewayStateParser.parse(body)
            val rtt = (System.nanoTime() - startNs) / 1_000_000L
            DiscoveredGateway(
                ip = ip,
                wifiMode = snap.wifi.mode,
                stmConnected = snap.connection.connected,
                rttMs = rtt
            )
        } catch (_: Exception) {
            null
        } finally {
            runCatching { conn.disconnect() }
        }
    }

    data class ScanOutcome(
        val gateway: DiscoveredGateway?,
        val scannedCount: Int,
        val subnetSummary: String
    )

    fun scanForGateway(
        lastKnownHost: String?,
        onProgress: (scanned: Int, total: Int, subnetHint: String) -> Unit,
        isCancelled: () -> Boolean
    ): ScanOutcome {
        val localIps = collectLocalPrivateIpv4s()
        val plan = buildScanPlan(localIps, lastKnownHost)
        val allHosts = plan.priorityHosts + plan.subnetHosts
        val subnetSummary = plan.subnetLabels.joinToString(", ").ifEmpty { "无可用局域网段" }
        val total = allHosts.size
        if (total == 0) {
            return ScanOutcome(null, 0, subnetSummary)
        }

        val scanned = AtomicInteger(0)
        val found = AtomicBoolean(false)
        val winner = AtomicReference<DiscoveredGateway?>(null)
        val lastEmitMs = AtomicLong(0L)

        fun reportProgress(force: Boolean = false) {
            val now = System.currentTimeMillis()
            val prev = lastEmitMs.get()
            if (force || (now - prev) >= PROGRESS_THROTTLE_MS) {
                lastEmitMs.set(now)
                onProgress(scanned.get().coerceAtMost(total), total, subnetSummary)
            }
        }

        reportProgress(force = true)

        // Phase 1: Quick parallel probe of priority hosts (lastKnownHost & 192.168.4.1)
        if (plan.priorityHosts.isNotEmpty() && !isCancelled()) {
            val prioPool = Executors.newFixedThreadPool(plan.priorityHosts.size)
            try {
                val prioTasks = plan.priorityHosts.map { ip ->
                    Callable {
                        if (found.get() || isCancelled()) return@Callable
                        val gw = probeGateway(ip, connectTimeoutMs = 550, readTimeoutMs = 800)
                        scanned.incrementAndGet()
                        if (gw != null && found.compareAndSet(false, true)) {
                            winner.set(gw)
                        }
                        reportProgress()
                    }
                }
                prioPool.invokeAll(prioTasks)
            } finally {
                prioPool.shutdownNow()
            }
        }

        winner.get()?.let {
            reportProgress(force = true)
            return ScanOutcome(it, scanned.get(), subnetSummary)
        }

        // Phase 2: 48-thread fanout across active Wi-Fi & phone hotspot /24 subnets
        if (plan.subnetHosts.isNotEmpty() && !isCancelled()) {
            val pool = Executors.newFixedThreadPool(minOf(SCAN_THREADS, plan.subnetHosts.size))
            try {
                val tasks = plan.subnetHosts.map { ip ->
                    Callable {
                        if (found.get() || isCancelled()) return@Callable
                        val gw = probeGateway(ip)
                        scanned.incrementAndGet()
                        if (gw != null && found.compareAndSet(false, true)) {
                            winner.set(gw)
                        }
                        reportProgress()
                    }
                }
                pool.invokeAll(tasks)
            } finally {
                pool.shutdownNow()
            }
        }

        reportProgress(force = true)
        return ScanOutcome(winner.get(), scanned.get(), subnetSummary)
    }
}
