package com.homeguard.app.update

import android.content.Context
import android.content.Intent
import android.net.Uri
import android.os.Environment
import android.provider.Settings
import androidx.core.content.FileProvider
import com.homeguard.app.network.JsonValue
import com.homeguard.app.network.MiniJson
import java.io.BufferedOutputStream
import java.io.BufferedReader
import java.io.File
import java.io.FileOutputStream
import java.io.InputStreamReader
import java.io.RandomAccessFile
import java.net.HttpURLConnection
import java.net.SocketTimeoutException
import java.net.URL
import java.util.concurrent.Callable
import java.util.concurrent.CancellationException
import java.util.concurrent.ExecutorCompletionService
import java.util.concurrent.Executors
import java.util.concurrent.TimeUnit
import java.util.concurrent.atomic.AtomicLong

data class ReleaseInfo(
    val tagName: String,
    val versionClean: String,
    val title: String,
    val notes: String,
    val apkName: String?,
    val apkDownloadUrl: String?,
    val apkSizeBytes: Long,
    val htmlUrl: String
)

enum class InstallLaunchResult {
    LAUNCHED_INSTALLER,
    NEED_UNKNOWN_SOURCES_PERMISSION,
    FILE_MISSING
}

data class CleanupStats(
    val deletedFiles: Int,
    val freedBytes: Long
)

data class ByteRange(
    val start: Long,
    val end: Long
) {
    val length: Long
        get() = end - start + 1L
}

data class DownloadProgress(
    val progress: Float,
    val downloadedBytes: Long,
    val totalBytes: Long,
    val bytesPerSecond: Long,
    val threadsUsed: Int,
    val routeId: String = "",
    val routeLabel: String = "",
    val phaseText: String = ""
)

data class UpdateRoute(
    val id: String,
    val label: String,
    val prefix: String,
    val isCustom: Boolean = false
)

data class RouteProbeResult(
    val route: UpdateRoute,
    val reachable: Boolean,
    val latencyMs: Long,
    val latestTag: String? = null,
    val detail: String = ""
)

data class ReleaseCheckResult(
    val release: ReleaseInfo,
    val route: UpdateRoute,
    val latencyMs: Long
)

data class DownloadResult(
    val file: File,
    val route: UpdateRoute
)

object AppUpdater {
    const val ROUTE_ID_AUTO = "auto"
    const val ROUTE_ID_CUSTOM = "custom"

    val BUILTIN_ROUTES: List<UpdateRoute> = listOf(
        UpdateRoute("direct", "GitHub 直连", ""),
        UpdateRoute("ghproxy_com", "gh-proxy 主线", "https://gh-proxy.com/"),
        UpdateRoute("ghfast", "ghfast 镜像", "https://ghfast.top/"),
        UpdateRoute("ghproxy_hk", "gh-proxy 香港", "https://hk.gh-proxy.com/"),
        UpdateRoute("ghproxy_org", "gh-proxy.org", "https://gh-proxy.org/"),
        UpdateRoute("gitmirror", "GitMirror", "https://hub.gitmirror.com/")
    )

    private const val MAX_REDIRECTS = 6
    private const val ORPHAN_APK_MAX_AGE_MS = 24L * 3600_000L
    private const val DOWNLOAD_BUFFER_BYTES = 128 * 1024
    private const val STREAM_BUFFER_BYTES = 64 * 1024
    private const val PROGRESS_THROTTLE_MS = 150L
    private const val PARALLEL_THREADS = 4
    private const val MIN_PARALLEL_BYTES = 512L * 1024L
    private const val LOW_SPEED_GRACE_MS = 5000L
    private const val LOW_SPEED_MIN_BYTES_PER_SEC = 25L * 1024L
    private val SEMVER_REGEX = Regex("\\d+(?:\\.\\d+)+")

    fun normalizeVersion(raw: String): String {
        val trimmed = raw.trim()
        val match = Regex("(\\d+(?:\\.\\d+)*)").find(trimmed)
        return match?.groupValues?.get(1) ?: trimmed
    }

    fun compareVersions(a: String, b: String): Int {
        val partsA = normalizeVersion(a).split('.').map { it.toIntOrNull() ?: 0 }
        val partsB = normalizeVersion(b).split('.').map { it.toIntOrNull() ?: 0 }
        val maxLen = maxOf(partsA.size, partsB.size)
        for (i in 0 until maxLen) {
            val va = partsA.getOrElse(i) { 0 }
            val vb = partsB.getOrElse(i) { 0 }
            if (va != vb) return va.compareTo(vb)
        }
        return 0
    }

    fun isNewerVersion(remoteTag: String, currentVersion: String): Boolean =
        compareVersions(remoteTag, currentVersion) > 0

    fun normalizeMirrorPrefix(raw: String): String {
        val prefix = raw.trim()
        if (prefix.isEmpty()) return ""
        return if (prefix.endsWith("/")) prefix else "$prefix/"
    }

    fun applyMirrorPrefix(rawUrl: String, mirrorPrefix: String): String {
        val normalized = normalizeMirrorPrefix(mirrorPrefix)
        if (normalized.isEmpty()) return rawUrl
        return normalized + rawUrl
    }

    fun buildCandidateRoutes(customPrefix: String = ""): List<UpdateRoute> {
        val normCustom = normalizeMirrorPrefix(customPrefix)
        if (normCustom.isEmpty()) return BUILTIN_ROUTES
        val out = ArrayList<UpdateRoute>(BUILTIN_ROUTES.size + 1)
        out.add(UpdateRoute(ROUTE_ID_CUSTOM, "自定义前缀", normCustom, isCustom = true))
        for (route in BUILTIN_ROUTES) {
            if (normalizeMirrorPrefix(route.prefix) != normCustom) {
                out.add(route)
            }
        }
        return out
    }

    fun sortProbeResults(results: List<RouteProbeResult>): List<RouteProbeResult> {
        return results.sortedWith { a, b ->
            when {
                a.reachable && !b.reachable -> -1
                !a.reachable && b.reachable -> 1
                a.reachable && b.reachable -> {
                    val verCmp = compareVersions(b.latestTag.orEmpty(), a.latestTag.orEmpty())
                    if (verCmp != 0) verCmp else a.latencyMs.compareTo(b.latencyMs)
                }
                else -> a.latencyMs.compareTo(b.latencyMs)
            }
        }
    }

    fun resolveOrderedRoutes(
        selectedRouteId: String,
        customPrefix: String = "",
        probeResults: Map<String, RouteProbeResult> = emptyMap()
    ): List<UpdateRoute> {
        val candidates = buildCandidateRoutes(customPrefix)
        val sortedByProbe = if (probeResults.isEmpty()) {
            candidates
        } else {
            val probedReachable = sortProbeResults(
                candidates.mapNotNull { c -> probeResults[c.id]?.takeIf { it.reachable } }
            ).map { res -> candidates.first { it.id == res.route.id } }
            val untested = candidates.filter { it.id !in probeResults }
            val probedUnreachable = sortProbeResults(
                candidates.mapNotNull { c -> probeResults[c.id]?.takeIf { !it.reachable } }
            ).map { res -> candidates.first { it.id == res.route.id } }
            probedReachable + untested + probedUnreachable
        }
        if (selectedRouteId == ROUTE_ID_AUTO) {
            return sortedByProbe
        }
        val selected = sortedByProbe.firstOrNull { it.id == selectedRouteId } ?: return sortedByProbe
        return listOf(selected) + sortedByProbe.filter { it.id != selectedRouteId }
    }

    fun shouldAbortForLowSpeed(
        elapsedMs: Long,
        downloadedBytes: Long,
        totalBytes: Long,
        hasFallbackRoute: Boolean
    ): Boolean {
        if (!hasFallbackRoute || elapsedMs < LOW_SPEED_GRACE_MS) return false
        val belowProgressThreshold = totalBytes <= 0L || (downloadedBytes * 100L < totalBytes * 80L)
        if (!belowProgressThreshold) return false
        val avgBytesPerSec = (downloadedBytes * 1000L) / elapsedMs.coerceAtLeast(1L)
        return avgBytesPerSec < LOW_SPEED_MIN_BYTES_PER_SEC
    }

    fun parseContentRangeTotal(contentRange: String?): Long? {
        val raw = contentRange?.trim()?.takeIf { it.isNotEmpty() } ?: return null
        val totalPart = raw.substringAfterLast('/', "").trim()
        if (totalPart.isEmpty() || totalPart == "*") return null
        return totalPart.toLongOrNull()?.takeIf { it > 0L }
    }

    fun splitByteRanges(
        totalBytes: Long,
        maxChunks: Int = PARALLEL_THREADS,
        minChunkBytes: Long = 256L * 1024L
    ): List<ByteRange> {
        require(totalBytes > 0L) { "totalBytes must be positive" }
        val chunkCount = minOf(maxChunks.coerceAtLeast(1), ((totalBytes + minChunkBytes - 1L) / minChunkBytes).toInt().coerceAtLeast(1))
        val baseSize = totalBytes / chunkCount
        val remainder = totalBytes % chunkCount
        val ranges = ArrayList<ByteRange>(chunkCount)
        var cursor = 0L
        for (i in 0 until chunkCount) {
            val size = baseSize + if (i < remainder) 1L else 0L
            val end = cursor + size - 1L
            ranges.add(ByteRange(start = cursor, end = end))
            cursor = end + 1L
        }
        return ranges
    }

    fun formatSpeed(bytesPerSecond: Long): String = when {
        bytesPerSecond >= 1024L * 1024L -> "%.2f MB/s".format(bytesPerSecond / (1024.0 * 1024.0))
        bytesPerSecond >= 1024L -> "%.0f KB/s".format(bytesPerSecond / 1024.0)
        else -> "$bytesPerSecond B/s"
    }

    fun parseGithubRelease(jsonText: String): ReleaseInfo? {
        val root = MiniJson.parse(jsonText) as? JsonValue.Obj ?: return null
        val tagName = root.str("tag_name") ?: return null
        val title = root.str("name")?.takeIf { it.isNotBlank() } ?: tagName
        val notes = root.str("body") ?: ""
        val htmlUrl = root.str("html_url") ?: ""

        var apkName: String? = null
        var apkUrl: String? = null
        var apkSize = 0L

        val assets = root.arr("assets")?.items.orEmpty()
        for (item in assets) {
            val obj = item as? JsonValue.Obj ?: continue
            val name = obj.str("name") ?: continue
            val url = obj.str("browser_download_url") ?: continue
            if (name.endsWith(".apk", ignoreCase = true)) {
                apkName = name
                apkUrl = url
                apkSize = obj.long("size") ?: 0L
                break
            }
        }

        return ReleaseInfo(
            tagName = tagName,
            versionClean = normalizeVersion(tagName),
            title = title,
            notes = notes,
            apkName = apkName,
            apkDownloadUrl = apkUrl,
            apkSizeBytes = apkSize,
            htmlUrl = htmlUrl
        )
    }

    fun parseLatestManifestJson(jsonText: String): ReleaseInfo? {
        val root = MiniJson.parse(jsonText) as? JsonValue.Obj ?: return null
        val tagName = root.str("tag_name") ?: return null
        val verClean = root.str("version")?.takeIf { it.isNotBlank() } ?: normalizeVersion(tagName)
        val title = root.str("title")?.takeIf { it.isNotBlank() } ?: tagName
        val notes = root.str("notes") ?: ""
        val apkName = root.str("apk_name")
        val apkUrl = root.str("apk_url")
        val apkSize = root.long("apk_size") ?: 0L
        val htmlUrl = root.str("html_url") ?: ""

        return ReleaseInfo(
            tagName = tagName,
            versionClean = verClean,
            title = title,
            notes = notes,
            apkName = apkName,
            apkDownloadUrl = apkUrl,
            apkSizeBytes = apkSize,
            htmlUrl = htmlUrl
        )
    }

    fun parseRedirectTag(locationHeader: String?): String? {
        val raw = locationHeader?.trim()?.takeIf { it.isNotEmpty() } ?: return null
        val clean = raw.substringBefore('?').substringBefore('#').trimEnd('/')
        val marker = "/releases/tag/"
        val idx = clean.indexOf(marker)
        if (idx < 0) return null
        return clean.substring(idx + marker.length).takeIf { it.isNotEmpty() && !it.contains('/') }
    }

    fun probeRoutes(
        repo: String,
        customPrefix: String = "",
        onEachResult: (RouteProbeResult) -> Unit = {}
    ): List<RouteProbeResult> {
        val cleanRepo = repo.trim().removePrefix("https://github.com/").trim('/')
        require(cleanRepo.contains('/')) { "GitHub 仓库格式应为 owner/repo" }
        val candidates = buildCandidateRoutes(customPrefix)
        val pool = Executors.newFixedThreadPool(candidates.size.coerceIn(1, 8))
        val ecs = ExecutorCompletionService<RouteProbeResult>(pool)
        val results = ArrayList<RouteProbeResult>(candidates.size)
        try {
            candidates.forEach { route ->
                ecs.submit { probeSingleRoute(cleanRepo, route) }
            }
            repeat(candidates.size) {
                val res = ecs.take().get()
                results.add(res)
                onEachResult(res)
            }
            return sortProbeResults(results)
        } finally {
            pool.shutdownNow()
        }
    }

    private fun probeSingleRoute(cleanRepo: String, route: UpdateRoute): RouteProbeResult {
        val manifestRawUrl = buildManifestUrl(cleanRepo, route)
        val startMs = System.currentTimeMillis()
        return try {
            val conn = openFollowingRedirects(
                urlString = manifestRawUrl,
                headers = mapOf(
                    "Accept" to "application/json",
                    "User-Agent" to "HomeGuard-Android",
                    "Cache-Control" to "no-cache",
                    "Pragma" to "no-cache"
                ),
                connectTimeoutMs = 5000,
                readTimeoutMs = 6000
            )
            try {
                val code = conn.responseCode
                val elapsed = (System.currentTimeMillis() - startMs).coerceAtLeast(1L)
                if (code !in 200..299) {
                    return RouteProbeResult(
                        route = route,
                        reachable = false,
                        latencyMs = elapsed,
                        detail = "HTTP $code"
                    )
                }
                val body = BufferedReader(InputStreamReader(conn.inputStream, Charsets.UTF_8)).use {
                    it.readText()
                }
                val parsed = parseLatestManifestJson(body)
                if (parsed != null) {
                    RouteProbeResult(
                        route = route,
                        reachable = true,
                        latencyMs = elapsed,
                        latestTag = parsed.tagName,
                        detail = parsed.tagName
                    )
                } else {
                    RouteProbeResult(
                        route = route,
                        reachable = false,
                        latencyMs = elapsed,
                        detail = "格式异常"
                    )
                }
            } finally {
                conn.disconnect()
            }
        } catch (e: SocketTimeoutException) {
            val elapsed = (System.currentTimeMillis() - startMs).coerceAtLeast(1L)
            RouteProbeResult(route = route, reachable = false, latencyMs = elapsed, detail = "超时")
        } catch (_: Exception) {
            val elapsed = (System.currentTimeMillis() - startMs).coerceAtLeast(1L)
            RouteProbeResult(route = route, reachable = false, latencyMs = elapsed, detail = "不可用")
        }
    }

    private fun buildManifestUrl(cleanRepo: String, route: UpdateRoute): String {
        val base = "https://github.com/$cleanRepo/releases/latest/download/latest.json"
        val raw = if (route.prefix.isEmpty()) "$base?_ts=${System.currentTimeMillis()}" else base
        return applyMirrorPrefix(raw, route.prefix)
    }

    fun fetchLatestReleaseMultiRoute(
        repo: String,
        selectedRouteId: String = ROUTE_ID_AUTO,
        customPrefix: String = "",
        probeResults: Map<String, RouteProbeResult> = emptyMap()
    ): ReleaseCheckResult {
        val cleanRepo = repo.trim().removePrefix("https://github.com/").trim('/')
        require(cleanRepo.contains('/')) { "GitHub 仓库格式应为 owner/repo" }
        val orderedRoutes = resolveOrderedRoutes(selectedRouteId, customPrefix, probeResults)
        val hasCachedReachable = orderedRoutes.any { probeResults[it.id]?.reachable == true }

        if (selectedRouteId == ROUTE_ID_AUTO && !hasCachedReachable && orderedRoutes.size > 1) {
            raceManifestRoutes(cleanRepo, orderedRoutes)?.let { return it }
        }

        for (route in orderedRoutes) {
            val startMs = System.currentTimeMillis()
            val manifest = fetchManifestViaRoute(cleanRepo, route, connectTimeoutMs = 5500, readTimeoutMs = 7000)
            if (manifest != null) {
                return ReleaseCheckResult(
                    release = manifest,
                    route = route,
                    latencyMs = (System.currentTimeMillis() - startMs).coerceAtLeast(1L)
                )
            }
        }

        val directRoute = BUILTIN_ROUTES.firstOrNull { it.id == "direct" }
            ?: UpdateRoute("direct", "GitHub 直连", "")
        val tStart = System.currentTimeMillis()
        fetchLatestFromRedirect(cleanRepo)?.let { info ->
            return ReleaseCheckResult(info, directRoute, (System.currentTimeMillis() - tStart).coerceAtLeast(1L))
        }
        val apiInfo = fetchLatestFromGithubApi(cleanRepo)
        return ReleaseCheckResult(apiInfo, directRoute, (System.currentTimeMillis() - tStart).coerceAtLeast(1L))
    }

    private fun raceManifestRoutes(cleanRepo: String, routes: List<UpdateRoute>): ReleaseCheckResult? {
        val pool = Executors.newFixedThreadPool(routes.size.coerceIn(1, 8))
        val ecs = ExecutorCompletionService<ReleaseCheckResult?>(pool)
        val futures = routes.map { route ->
            ecs.submit(Callable {
                val startMs = System.currentTimeMillis()
                val info = fetchManifestViaRoute(cleanRepo, route, connectTimeoutMs = 5500, readTimeoutMs = 7000)
                info?.let {
                    ReleaseCheckResult(it, route, (System.currentTimeMillis() - startMs).coerceAtLeast(1L))
                }
            })
        }
        val winners = ArrayList<ReleaseCheckResult>(2)
        try {
            var remaining = futures.size
            while (remaining > 0) {
                val first = ecs.take()
                remaining--
                val res = runCatching { first.get() }.getOrNull()
                if (res != null) {
                    winners.add(res)
                    break
                }
            }
            if (winners.isEmpty()) return null
            if (remaining > 0) {
                val deadline = System.currentTimeMillis() + 900L
                while (remaining > 0 && winners.size < 2) {
                    val waitMs = deadline - System.currentTimeMillis()
                    if (waitMs <= 0L) break
                    val next = ecs.poll(waitMs, TimeUnit.MILLISECONDS) ?: break
                    remaining--
                    val res = runCatching { next.get() }.getOrNull()
                    if (res != null) {
                        winners.add(res)
                    }
                }
            }
            return winners.maxWithOrNull { a, b ->
                val verCmp = compareVersions(a.release.tagName, b.release.tagName)
                if (verCmp != 0) verCmp else b.latencyMs.compareTo(a.latencyMs)
            }
        } finally {
            futures.forEach { it.cancel(true) }
            pool.shutdownNow()
        }
    }

    private fun fetchManifestViaRoute(
        cleanRepo: String,
        route: UpdateRoute,
        connectTimeoutMs: Int,
        readTimeoutMs: Int
    ): ReleaseInfo? {
        return runCatching {
            val conn = openFollowingRedirects(
                urlString = buildManifestUrl(cleanRepo, route),
                headers = mapOf(
                    "Accept" to "application/json",
                    "User-Agent" to "HomeGuard-Android",
                    "Cache-Control" to "no-cache",
                    "Pragma" to "no-cache"
                ),
                connectTimeoutMs = connectTimeoutMs,
                readTimeoutMs = readTimeoutMs
            )
            try {
                if (conn.responseCode in 200..299) {
                    val body = BufferedReader(InputStreamReader(conn.inputStream, Charsets.UTF_8)).use {
                        it.readText()
                    }
                    parseLatestManifestJson(body)
                } else {
                    null
                }
            } finally {
                conn.disconnect()
            }
        }.getOrNull()
    }

    private fun fetchLatestFromRedirect(cleanRepo: String): ReleaseInfo? {
        return runCatching {
            val latestWebUrl = "https://github.com/$cleanRepo/releases/latest"
            val conn = (URL(latestWebUrl).openConnection() as HttpURLConnection).apply {
                requestMethod = "GET"
                instanceFollowRedirects = false
                connectTimeout = 8000
                readTimeout = 15000
                useCaches = false
                setRequestProperty("User-Agent", "HomeGuard-Android")
            }
            try {
                val code = conn.responseCode
                if (code in listOf(301, 302, 303, 307, 308)) {
                    val location = conn.getHeaderField("Location")
                    val tag = parseRedirectTag(location)
                    if (tag != null) {
                        val ver = normalizeVersion(tag)
                        val apkName = "HomeGuard-v$ver.apk"
                        return@runCatching ReleaseInfo(
                            tagName = tag,
                            versionClean = ver,
                            title = "HomeGuard Mobile v$ver",
                            notes = "",
                            apkName = apkName,
                            apkDownloadUrl = "https://github.com/$cleanRepo/releases/download/$tag/$apkName",
                            apkSizeBytes = 0L,
                            htmlUrl = "https://github.com/$cleanRepo/releases/tag/$tag"
                        )
                    }
                }
                null
            } finally {
                conn.disconnect()
            }
        }.getOrNull()
    }

    private fun fetchLatestFromGithubApi(cleanRepo: String): ReleaseInfo {
        val apiUrl = "https://api.github.com/repos/$cleanRepo/releases/latest"
        val conn = openFollowingRedirects(
            urlString = apiUrl,
            headers = mapOf(
                "Accept" to "application/vnd.github+json",
                "User-Agent" to "HomeGuard-Android"
            ),
            connectTimeoutMs = 8000,
            readTimeoutMs = 15000
        )
        try {
            val code = conn.responseCode
            if (code == 403) {
                throw IllegalStateException("所有加速线路及 GitHub 直连均不可用，且 API 限流（HTTP 403），请先「测速全部线路」或填写加速前缀")
            }
            if (code == 404) {
                throw IllegalStateException("仓库尚无已发布的 Release（HTTP 404）")
            }
            if (code !in 200..299) {
                throw IllegalStateException("检查更新失败（HTTP $code）")
            }
            val body = BufferedReader(InputStreamReader(conn.inputStream, Charsets.UTF_8)).use {
                it.readText()
            }
            return parseGithubRelease(body)
                ?: throw IllegalStateException("Release JSON 缺少 tag_name 字段")
        } finally {
            conn.disconnect()
        }
    }

    fun fetchLatestRelease(repo: String, mirrorPrefix: String = ""): ReleaseInfo {
        val cleanRepo = repo.trim().removePrefix("https://github.com/").trim('/')
        require(cleanRepo.contains('/')) { "GitHub 仓库格式应为 owner/repo" }

        // Tier 1: Direct release asset manifest latest.json (zero API quota, works via mirror)
        val manifestRawUrl = "https://github.com/$cleanRepo/releases/latest/download/latest.json"
        val manifestUrl = applyMirrorPrefix(manifestRawUrl, mirrorPrefix)
        runCatching {
            val conn = openFollowingRedirects(
                urlString = manifestUrl,
                headers = mapOf(
                    "Accept" to "application/json",
                    "User-Agent" to "HomeGuard-Android"
                ),
                connectTimeoutMs = 8000,
                readTimeoutMs = 15000
            )
            try {
                if (conn.responseCode in 200..299) {
                    val body = BufferedReader(InputStreamReader(conn.inputStream, Charsets.UTF_8)).use {
                        it.readText()
                    }
                    parseLatestManifestJson(body)?.let { return it }
                }
            } finally {
                conn.disconnect()
            }
        }

        // Tier 2: Web 302 redirect from /releases/latest (also zero API rate-limit)
        fetchLatestFromRedirect(cleanRepo)?.let { return it }

        // Tier 3: Legacy GitHub REST API fallback
        return fetchLatestFromGithubApi(cleanRepo)
    }

    fun getUpdateDirs(context: Context): List<File> {
        val dirs = mutableListOf<File>()
        context.getExternalFilesDir(Environment.DIRECTORY_DOWNLOADS)?.let { dirs.add(it) }
        dirs.add(File(context.cacheDir, "updates"))
        return dirs.distinctBy { it.absolutePath }
    }

    fun getUpdateApkFile(context: Context, fileName: String = "HomeGuard-update.apk"): File {
        val dir = context.getExternalFilesDir(Environment.DIRECTORY_DOWNLOADS)
            ?: File(context.cacheDir, "updates").apply { mkdirs() }
        if (!dir.exists()) dir.mkdirs()
        return File(dir, fileName)
    }

    fun cleanupUpdateDirectory(dir: File, keepFileName: String? = null): CleanupStats {
        if (!dir.exists() || !dir.isDirectory) return CleanupStats(0, 0L)
        var deleted = 0
        var freed = 0L
        dir.listFiles()?.forEach { file ->
            if (!file.isFile) return@forEach
            val lower = file.name.lowercase()
            val isUpdateArtifact = lower.endsWith(".apk") || lower.endsWith(".part")
            if (isUpdateArtifact && file.name != keepFileName) {
                val len = file.length()
                if (file.delete()) {
                    deleted++
                    freed += len
                }
            }
        }
        return CleanupStats(deleted, freed)
    }

    fun cleanupObsoleteApksInDir(
        dir: File,
        currentVersion: String,
        nowMs: Long = System.currentTimeMillis()
    ): CleanupStats {
        if (!dir.exists() || !dir.isDirectory) return CleanupStats(0, 0L)
        var deleted = 0
        var freed = 0L
        dir.listFiles()?.forEach { file ->
            if (!file.isFile) return@forEach
            val lower = file.name.lowercase()
            val shouldDelete = when {
                lower.endsWith(".part") -> true
                lower.endsWith(".apk") -> {
                    val verMatch = SEMVER_REGEX.find(file.name)?.value
                    if (verMatch != null) {
                        compareVersions(verMatch, currentVersion) <= 0
                    } else {
                        (nowMs - file.lastModified()) > ORPHAN_APK_MAX_AGE_MS
                    }
                }
                else -> false
            }
            if (shouldDelete) {
                val len = file.length()
                if (file.delete()) {
                    deleted++
                    freed += len
                }
            }
        }
        return CleanupStats(deleted, freed)
    }

    fun cleanupObsoleteApks(context: Context, currentVersion: String): CleanupStats {
        var deleted = 0
        var freed = 0L
        for (dir in getUpdateDirs(context)) {
            val stats = cleanupObsoleteApksInDir(dir, currentVersion)
            deleted += stats.deletedFiles
            freed += stats.freedBytes
        }
        return CleanupStats(deleted, freed)
    }

    fun cleanupAllCachedApks(context: Context): CleanupStats {
        var deleted = 0
        var freed = 0L
        for (dir in getUpdateDirs(context)) {
            val stats = cleanupUpdateDirectory(dir)
            deleted += stats.deletedFiles
            freed += stats.freedBytes
        }
        return CleanupStats(deleted, freed)
    }

    fun getUpdateCacheSizeBytes(context: Context): Long {
        var total = 0L
        for (dir in getUpdateDirs(context)) {
            if (!dir.exists() || !dir.isDirectory) continue
            dir.listFiles()?.forEach { file ->
                if (!file.isFile) return@forEach
                val lower = file.name.lowercase()
                if (lower.endsWith(".apk") || lower.endsWith(".part")) {
                    total += file.length()
                }
            }
        }
        return total
    }

    fun downloadApkWithRoutes(
        downloadUrl: String,
        routes: List<UpdateRoute>,
        destFile: File,
        expectedSizeBytes: Long = 0L,
        isCancelled: () -> Boolean = { false },
        onProgress: (DownloadProgress) -> Unit
    ): DownloadResult {
        destFile.parentFile?.let { cleanupUpdateDirectory(it) }
        val activeRoutes = if (routes.isNotEmpty()) routes else BUILTIN_ROUTES
        val tmpFile = File(destFile.parentFile, "${destFile.name}.part")
        val attempted = ArrayList<String>(activeRoutes.size)
        var lastError: String? = null

        for ((idx, route) in activeRoutes.withIndex()) {
            if (isCancelled()) {
                throw CancellationException("下载已取消")
            }
            val hasFallback = idx < activeRoutes.lastIndex
            attempted.add(route.label)
            onProgress(
                DownloadProgress(
                    progress = -1f,
                    downloadedBytes = 0L,
                    totalBytes = expectedSizeBytes,
                    bytesPerSecond = 0L,
                    threadsUsed = 1,
                    routeId = route.id,
                    routeLabel = route.label,
                    phaseText = "正在连接 ${route.label}…"
                )
            )
            if (tmpFile.exists()) tmpFile.delete()

            val effectiveUrl = applyMirrorPrefix(downloadUrl, route.prefix)
            val startedAtMs = System.currentTimeMillis()
            var conn: HttpURLConnection? = null
            try {
                conn = openFollowingRedirects(
                    urlString = effectiveUrl,
                    headers = mapOf(
                        "User-Agent" to "HomeGuard-Android",
                        "Accept-Encoding" to "identity"
                    ),
                    connectTimeoutMs = 6000,
                    readTimeoutMs = 8000
                )
                val code = conn.responseCode
                if (code !in 200..299) {
                    lastError = "${route.label}: HTTP $code"
                    continue
                }
                val contentTotal = conn.contentLengthLong
                val finalTotal = if (contentTotal > 0L) contentTotal else expectedSizeBytes
                var downloaded = 0L
                var lastEmitMs = startedAtMs
                var lastEmitBytes = 0L
                var switchedForSlowSpeed = false

                conn.inputStream.use { input ->
                    BufferedOutputStream(FileOutputStream(tmpFile), STREAM_BUFFER_BYTES).use { output ->
                        val buffer = ByteArray(STREAM_BUFFER_BYTES)
                        while (true) {
                            if (isCancelled()) {
                                throw CancellationException("下载已取消")
                            }
                            val read = input.read(buffer)
                            if (read < 0) break
                            output.write(buffer, 0, read)
                            downloaded += read
                            val now = System.currentTimeMillis()
                            val elapsed = now - startedAtMs
                            if (shouldAbortForLowSpeed(elapsed, downloaded, finalTotal, hasFallback)) {
                                switchedForSlowSpeed = true
                                lastError = "${route.label}: 速度过慢"
                                onProgress(
                                    DownloadProgress(
                                        progress = if (finalTotal > 0L) (downloaded.toFloat() / finalTotal.toFloat()).coerceIn(0f, 1f) else -1f,
                                        downloadedBytes = downloaded,
                                        totalBytes = finalTotal,
                                        bytesPerSecond = (downloaded * 1000L) / elapsed.coerceAtLeast(1L),
                                        threadsUsed = 1,
                                        routeId = route.id,
                                        routeLabel = route.label,
                                        phaseText = "${route.label} 速度过慢，正在切换下一线路…"
                                    )
                                )
                                break
                            }
                            if ((now - lastEmitMs) >= PROGRESS_THROTTLE_MS) {
                                val dt = (now - lastEmitMs).coerceAtLeast(1L)
                                val speed = ((downloaded - lastEmitBytes) * 1000L) / dt
                                lastEmitMs = now
                                lastEmitBytes = downloaded
                                val pct = if (finalTotal > 0L) (downloaded.toFloat() / finalTotal.toFloat()).coerceIn(0f, 1f) else -1f
                                onProgress(
                                    DownloadProgress(
                                        progress = pct,
                                        downloadedBytes = downloaded,
                                        totalBytes = finalTotal,
                                        bytesPerSecond = speed,
                                        threadsUsed = 1,
                                        routeId = route.id,
                                        routeLabel = route.label,
                                        phaseText = "正在通过 ${route.label} 下载"
                                    )
                                )
                            }
                        }
                        output.flush()
                    }
                }
                if (switchedForSlowSpeed) {
                    if (tmpFile.exists()) tmpFile.delete()
                    continue
                }
                if (contentTotal > 0L && downloaded != contentTotal) {
                    lastError = "${route.label}: 文件不完整 ($downloaded/$contentTotal)"
                    if (tmpFile.exists()) tmpFile.delete()
                    continue
                }
                val totalDt = (System.currentTimeMillis() - startedAtMs).coerceAtLeast(1L)
                val avgSpeed = (downloaded * 1000L) / totalDt
                val reportedTotal = if (finalTotal > 0L) finalTotal else downloaded
                onProgress(
                    DownloadProgress(
                        progress = 1f,
                        downloadedBytes = downloaded,
                        totalBytes = reportedTotal,
                        bytesPerSecond = avgSpeed,
                        threadsUsed = 1,
                        routeId = route.id,
                        routeLabel = route.label,
                        phaseText = "下载完成（${route.label}）"
                    )
                )
                if (destFile.exists()) destFile.delete()
                if (!tmpFile.renameTo(destFile)) {
                    tmpFile.copyTo(destFile, overwrite = true)
                    tmpFile.delete()
                }
                return DownloadResult(destFile, route)
            } catch (ce: CancellationException) {
                if (tmpFile.exists()) tmpFile.delete()
                throw ce
            } catch (e: Exception) {
                if (tmpFile.exists()) tmpFile.delete()
                lastError = "${route.label}: ${e.message ?: e.javaClass.simpleName}"
            } finally {
                conn?.disconnect()
            }
        }
        throw IllegalStateException("所有线路下载失败（已尝试：${attempted.joinToString(" → ")}；最后错误：${lastError ?: "网络异常"}）")
    }

    fun downloadApk(
        downloadUrl: String,
        mirrorPrefix: String,
        destFile: File,
        onProgress: (DownloadProgress) -> Unit
    ): File {
        destFile.parentFile?.let { cleanupUpdateDirectory(it) }
        val effectiveUrl = applyMirrorPrefix(downloadUrl, mirrorPrefix)
        val tmpFile = File(destFile.parentFile, "${destFile.name}.part")
        val startedAtMs = System.currentTimeMillis()

        val probe = runCatching { probeRangeSupport(effectiveUrl) }.getOrNull()
        val parallelSuccess = if (probe != null && probe.supportsRange && probe.totalBytes >= MIN_PARALLEL_BYTES) {
            runCatching {
                downloadParallel(probe.resolvedUrl, probe.totalBytes, tmpFile, startedAtMs, onProgress)
                true
            }.getOrElse {
                if (tmpFile.exists()) tmpFile.delete()
                false
            }
        } else {
            false
        }

        if (!parallelSuccess) {
            downloadSingleStream(probe?.resolvedUrl ?: effectiveUrl, tmpFile, startedAtMs, onProgress)
        }

        if (destFile.exists()) destFile.delete()
        if (!tmpFile.renameTo(destFile)) {
            tmpFile.copyTo(destFile, overwrite = true)
            tmpFile.delete()
        }
        return destFile
    }

    private data class RangeProbeResult(
        val resolvedUrl: String,
        val totalBytes: Long,
        val supportsRange: Boolean
    )

    private fun probeRangeSupport(urlString: String): RangeProbeResult {
        val conn = openFollowingRedirects(
            urlString = urlString,
            headers = mapOf(
                "User-Agent" to "HomeGuard-Android",
                "Range" to "bytes=0-0",
                "Accept-Encoding" to "identity"
            ),
            connectTimeoutMs = 8000,
            readTimeoutMs = 15000
        )
        try {
            val code = conn.responseCode
            val resolved = conn.url.toString()
            if (code == 206) {
                val total = parseContentRangeTotal(conn.getHeaderField("Content-Range"))
                if (total != null && total > 0L) {
                    return RangeProbeResult(resolvedUrl = resolved, totalBytes = total, supportsRange = true)
                }
            }
            val len = conn.contentLengthLong
            return RangeProbeResult(resolvedUrl = resolved, totalBytes = len, supportsRange = false)
        } finally {
            conn.disconnect()
        }
    }

    private fun downloadParallel(
        resolvedUrl: String,
        totalBytes: Long,
        tmpFile: File,
        startedAtMs: Long,
        onProgress: (DownloadProgress) -> Unit
    ) {
        val ranges = splitByteRanges(totalBytes, maxChunks = PARALLEL_THREADS)
        val threadsUsed = ranges.size
        RandomAccessFile(tmpFile, "rw").use { raf ->
            raf.setLength(totalBytes)
        }

        val downloadedTotal = AtomicLong(0L)
        val lastEmitMs = AtomicLong(startedAtMs)
        val lastEmitBytes = AtomicLong(0L)
        val emitLock = Any()

        fun maybeEmit(force: Boolean = false) {
            val now = System.currentTimeMillis()
            val prevMs = lastEmitMs.get()
            if (!force && (now - prevMs) < PROGRESS_THROTTLE_MS) return
            synchronized(emitLock) {
                val curMs = System.currentTimeMillis()
                val baseMs = lastEmitMs.get()
                if (!force && (curMs - baseMs) < PROGRESS_THROTTLE_MS) return
                val bytesNow = downloadedTotal.get()
                val prevBytes = lastEmitBytes.get()
                val dt = (curMs - baseMs).coerceAtLeast(1L)
                val speed = if (force) {
                    val totalDt = (curMs - startedAtMs).coerceAtLeast(1L)
                    (bytesNow * 1000L) / totalDt
                } else {
                    ((bytesNow - prevBytes).coerceAtLeast(0L) * 1000L) / dt
                }
                lastEmitMs.set(curMs)
                lastEmitBytes.set(bytesNow)
                val pct = (bytesNow.toFloat() / totalBytes.toFloat()).coerceIn(0f, 1f)
                onProgress(DownloadProgress(pct, bytesNow, totalBytes, speed, threadsUsed))
            }
        }

        val pool = Executors.newFixedThreadPool(threadsUsed)
        try {
            val tasks = ranges.map { range ->
                Callable<Long> {
                    val conn = openFollowingRedirects(
                        urlString = resolvedUrl,
                        headers = mapOf(
                            "User-Agent" to "HomeGuard-Android",
                            "Range" to "bytes=${range.start}-${range.end}",
                            "Accept-Encoding" to "identity"
                        ),
                        connectTimeoutMs = 10000,
                        readTimeoutMs = 25000
                    )
                    try {
                        val code = conn.responseCode
                        if (code != 206) {
                            throw IllegalStateException("分片请求未返回 206（HTTP $code）")
                        }
                        var written = 0L
                        val buf = ByteArray(DOWNLOAD_BUFFER_BYTES)
                        RandomAccessFile(tmpFile, "rw").use { raf ->
                            raf.seek(range.start)
                            conn.inputStream.use { input ->
                                while (written < range.length) {
                                    val maxRead = minOf(buf.size.toLong(), range.length - written).toInt()
                                    val read = input.read(buf, 0, maxRead)
                                    if (read < 0) break
                                    raf.write(buf, 0, read)
                                    written += read
                                    downloadedTotal.addAndGet(read.toLong())
                                    maybeEmit(false)
                                }
                            }
                        }
                        if (written != range.length) {
                            throw IllegalStateException("分片字节数不完整：$written/${range.length}")
                        }
                        written
                    } finally {
                        conn.disconnect()
                    }
                }
            }
            val futures = pool.invokeAll(tasks)
            var sum = 0L
            for (f in futures) {
                sum += f.get()
            }
            if (sum != totalBytes || tmpFile.length() != totalBytes) {
                throw IllegalStateException("安装包总大小校验失败：$sum/$totalBytes")
            }
            maybeEmit(force = true)
        } finally {
            pool.shutdownNow()
        }
    }

    private fun downloadSingleStream(
        urlString: String,
        tmpFile: File,
        startedAtMs: Long,
        onProgress: (DownloadProgress) -> Unit
    ) {
        val conn = openFollowingRedirects(
            urlString = urlString,
            headers = mapOf(
                "User-Agent" to "HomeGuard-Android",
                "Accept-Encoding" to "identity"
            ),
            connectTimeoutMs = 10000,
            readTimeoutMs = 25000
        )
        try {
            val code = conn.responseCode
            if (code !in 200..299) {
                throw IllegalStateException("APK 下载失败（HTTP $code）")
            }
            val total = conn.contentLengthLong
            var downloaded = 0L
            var lastEmitMs = startedAtMs
            var lastEmitBytes = 0L

            conn.inputStream.use { input ->
                BufferedOutputStream(FileOutputStream(tmpFile), DOWNLOAD_BUFFER_BYTES).use { output ->
                    val buffer = ByteArray(DOWNLOAD_BUFFER_BYTES)
                    while (true) {
                        val read = input.read(buffer)
                        if (read < 0) break
                        output.write(buffer, 0, read)
                        downloaded += read
                        val now = System.currentTimeMillis()
                        if ((now - lastEmitMs) >= PROGRESS_THROTTLE_MS) {
                            val dt = (now - lastEmitMs).coerceAtLeast(1L)
                            val speed = ((downloaded - lastEmitBytes) * 1000L) / dt
                            lastEmitMs = now
                            lastEmitBytes = downloaded
                            val pct = if (total > 0L) (downloaded.toFloat() / total.toFloat()).coerceIn(0f, 1f) else -1f
                            onProgress(DownloadProgress(pct, downloaded, total, speed, 1))
                        }
                    }
                    output.flush()
                }
            }
            val totalDt = (System.currentTimeMillis() - startedAtMs).coerceAtLeast(1L)
            val avgSpeed = (downloaded * 1000L) / totalDt
            val finalTotal = if (total > 0L) total else downloaded
            onProgress(DownloadProgress(1f, downloaded, finalTotal, avgSpeed, 1))
        } catch (e: Exception) {
            if (tmpFile.exists()) tmpFile.delete()
            throw e
        } finally {
            conn.disconnect()
        }
    }

    fun installApk(context: Context, apkFile: File): InstallLaunchResult {
        if (!apkFile.exists() || apkFile.length() == 0L) {
            return InstallLaunchResult.FILE_MISSING
        }
        if (!context.packageManager.canRequestPackageInstalls()) {
            val settingsIntent = Intent(
                Settings.ACTION_MANAGE_UNKNOWN_APP_SOURCES,
                Uri.parse("package:${context.packageName}")
            ).addFlags(Intent.FLAG_ACTIVITY_NEW_TASK)
            context.startActivity(settingsIntent)
            return InstallLaunchResult.NEED_UNKNOWN_SOURCES_PERMISSION
        }

        val uri = FileProvider.getUriForFile(
            context,
            "${context.packageName}.fileprovider",
            apkFile
        )
        val installIntent = Intent(Intent.ACTION_VIEW).apply {
            setDataAndType(uri, "application/vnd.android.package-archive")
            addFlags(Intent.FLAG_ACTIVITY_NEW_TASK)
            addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION)
        }
        context.startActivity(installIntent)
        return InstallLaunchResult.LAUNCHED_INSTALLER
    }

    private fun openFollowingRedirects(
        urlString: String,
        headers: Map<String, String>,
        connectTimeoutMs: Int,
        readTimeoutMs: Int
    ): HttpURLConnection {
        var currentUrl = urlString
        repeat(MAX_REDIRECTS) {
            val conn = (URL(currentUrl).openConnection() as HttpURLConnection).apply {
                requestMethod = "GET"
                instanceFollowRedirects = false
                connectTimeout = connectTimeoutMs
                readTimeout = readTimeoutMs
                useCaches = false
                headers.forEach { (k, v) -> setRequestProperty(k, v) }
            }
            val code = conn.responseCode
            if (code in listOf(301, 302, 303, 307, 308)) {
                val location = conn.getHeaderField("Location")
                conn.disconnect()
                if (location.isNullOrBlank()) {
                    throw IllegalStateException("重定向缺少 Location 头（HTTP $code）")
                }
                currentUrl = URL(URL(currentUrl), location).toString()
            } else {
                return conn
            }
        }
        throw IllegalStateException("HTTP 重定向次数过多")
    }
}
