package com.homeguard.app.update

import android.content.Context
import android.content.Intent
import android.net.Uri
import android.os.Environment
import android.provider.Settings
import androidx.core.content.FileProvider
import com.homeguard.app.network.JsonValue
import com.homeguard.app.network.MiniJson
import java.io.BufferedReader
import java.io.File
import java.io.FileOutputStream
import java.io.InputStreamReader
import java.net.HttpURLConnection
import java.net.URL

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

object AppUpdater {
    private const val MAX_REDIRECTS = 6
    private const val ORPHAN_APK_MAX_AGE_MS = 24L * 3600_000L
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

    fun applyMirrorPrefix(rawUrl: String, mirrorPrefix: String): String {
        val prefix = mirrorPrefix.trim()
        if (prefix.isEmpty()) return rawUrl
        val normalized = if (prefix.endsWith("/")) prefix else "$prefix/"
        return normalized + rawUrl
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
        runCatching {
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
                        return ReleaseInfo(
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
            } finally {
                conn.disconnect()
            }
        }

        // Tier 3: Legacy GitHub REST API fallback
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
                throw IllegalStateException("GitHub API 限流（当前 VPN 共享 IP 配额耗尽，HTTP 403），请切换 VPN 节点或填写加速前缀")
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

    fun downloadApk(
        downloadUrl: String,
        mirrorPrefix: String,
        destFile: File,
        onProgress: (progress: Float, downloaded: Long, total: Long) -> Unit
    ): File {
        destFile.parentFile?.let { cleanupUpdateDirectory(it) }
        val effectiveUrl = applyMirrorPrefix(downloadUrl, mirrorPrefix)
        val tmpFile = File(destFile.parentFile, "${destFile.name}.part")
        val conn = openFollowingRedirects(
            urlString = effectiveUrl,
            headers = mapOf("User-Agent" to "HomeGuard-Android"),
            connectTimeoutMs = 8000,
            readTimeoutMs = 20000
        )
        try {
            val code = conn.responseCode
            if (code !in 200..299) {
                throw IllegalStateException("APK 下载失败（HTTP $code）")
            }
            val total = conn.contentLengthLong
            var downloaded = 0L
            conn.inputStream.use { input ->
                FileOutputStream(tmpFile).use { output ->
                    val buffer = ByteArray(16 * 1024)
                    while (true) {
                        val read = input.read(buffer)
                        if (read < 0) break
                        output.write(buffer, 0, read)
                        downloaded += read
                        val pct = if (total > 0L) (downloaded.toFloat() / total.toFloat()).coerceIn(0f, 1f) else -1f
                        onProgress(pct, downloaded, total)
                    }
                    output.flush()
                }
            }
            if (destFile.exists()) destFile.delete()
            if (!tmpFile.renameTo(destFile)) {
                tmpFile.copyTo(destFile, overwrite = true)
                tmpFile.delete()
            }
            onProgress(1f, downloaded, if (total > 0L) total else downloaded)
            return destFile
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
