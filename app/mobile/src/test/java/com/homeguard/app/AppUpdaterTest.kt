package com.homeguard.app

import com.homeguard.app.update.AppUpdater
import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertNotNull
import org.junit.Assert.assertNull
import org.junit.Assert.assertTrue
import org.junit.Test
import java.io.File
import java.nio.file.Files

class AppUpdaterTest {
    @Test
    fun comparesSemVerWithPrefixesProperly() {
        assertTrue(AppUpdater.isNewerVersion("app-v1.0.1", "1.0.0"))
        assertTrue(AppUpdater.isNewerVersion("v1.10.0", "1.2.0"))
        assertFalse(AppUpdater.isNewerVersion("v1.0.0", "1.0.0"))
        assertFalse(AppUpdater.isNewerVersion("app-v0.9.9", "1.0.0"))
    }

    @Test
    fun parsesGithubReleaseAndFindsApkAsset() {
        val json = """
            {
              "tag_name": "app-v1.1.0",
              "name": "HomeGuard Mobile 1.1.0",
              "body": "修复 NFC HCE 响应日志\n优化监控图",
              "html_url": "https://github.com/MinMie998/HomeGuard/releases/tag/app-v1.1.0",
              "assets": [
                {
                  "name": "checksums.txt",
                  "size": 128,
                  "browser_download_url": "https://github.com/MinMie998/HomeGuard/releases/download/app-v1.1.0/checksums.txt"
                },
                {
                  "name": "HomeGuard-v1.1.0.apk",
                  "size": 5242880,
                  "browser_download_url": "https://github.com/MinMie998/HomeGuard/releases/download/app-v1.1.0/HomeGuard-v1.1.0.apk"
                }
              ]
            }
        """.trimIndent()

        val release = AppUpdater.parseGithubRelease(json)
        assertNotNull(release)
        assertEquals("app-v1.1.0", release!!.tagName)
        assertEquals("1.1.0", release.versionClean)
        assertEquals("HomeGuard-v1.1.0.apk", release.apkName)
        assertEquals(5242880L, release.apkSizeBytes)
        assertTrue(release.apkDownloadUrl!!.endsWith("HomeGuard-v1.1.0.apk"))
    }

    @Test
    fun parsesLatestManifestJsonWithoutGithubApi() {
        val manifest = """
            {
              "tag_name": "app-v1.0.3",
              "version": "1.0.3",
              "version_code": 10003,
              "title": "HomeGuard Mobile v1.0.3",
              "notes": "免 API 限流检查更新",
              "apk_name": "HomeGuard-v1.0.3.apk",
              "apk_url": "https://github.com/MinMie998/HomeGuard/releases/download/app-v1.0.3/HomeGuard-v1.0.3.apk",
              "apk_size": 19450000,
              "html_url": "https://github.com/MinMie998/HomeGuard/releases/tag/app-v1.0.3"
            }
        """.trimIndent()

        val release = AppUpdater.parseLatestManifestJson(manifest)
        assertNotNull(release)
        assertEquals("app-v1.0.3", release!!.tagName)
        assertEquals("1.0.3", release.versionClean)
        assertEquals("HomeGuard-v1.0.3.apk", release.apkName)
        assertEquals(19450000L, release.apkSizeBytes)
        assertEquals("免 API 限流检查更新", release.notes)
        assertTrue(release.apkDownloadUrl!!.endsWith("HomeGuard-v1.0.3.apk"))
    }

    @Test
    fun parsesRedirectTagFromReleasesLatestLocation() {
        assertEquals(
            "app-v1.0.3",
            AppUpdater.parseRedirectTag("https://github.com/MinMie998/HomeGuard/releases/tag/app-v1.0.3")
        )
        assertEquals(
            "app-v1.0.3",
            AppUpdater.parseRedirectTag("https://github.com/MinMie998/HomeGuard/releases/tag/app-v1.0.3/")
        )
        assertNull(AppUpdater.parseRedirectTag("https://github.com/MinMie998/HomeGuard/releases"))
        assertNull(AppUpdater.parseRedirectTag(null))
    }

    @Test
    fun parsesContentRangeAndSplitsByteRangesContiguously() {
        assertEquals(19444214L, AppUpdater.parseContentRangeTotal("bytes 0-0/19444214"))
        assertNull(AppUpdater.parseContentRangeTotal("bytes 0-1023/*"))
        assertNull(AppUpdater.parseContentRangeTotal(null))

        val ranges = AppUpdater.splitByteRanges(totalBytes = 4_194_307L, maxChunks = 4)
        assertEquals(4, ranges.size)
        assertEquals(0L, ranges.first().start)
        assertEquals(4_194_306L, ranges.last().end)
        for (i in 1 until ranges.size) {
            assertEquals(ranges[i - 1].end + 1L, ranges[i].start)
        }
        assertEquals(4_194_307L, ranges.sumOf { it.length })

        val small = AppUpdater.splitByteRanges(totalBytes = 100_000L, maxChunks = 4)
        assertEquals(1, small.size)
        assertEquals(0L, small[0].start)
        assertEquals(99_999L, small[0].end)
    }

    @Test
    fun formatsSpeedHumanReadably() {
        assertEquals("512 B/s", AppUpdater.formatSpeed(512L))
        assertEquals("640 KB/s", AppUpdater.formatSpeed(640L * 1024L))
        assertEquals("2.50 MB/s", AppUpdater.formatSpeed((2.5 * 1024 * 1024).toLong()))
    }

    @Test
    fun appliesOptionalMirrorPrefixCleanly() {
        val raw = "https://github.com/MinMie998/HomeGuard/releases/download/v1.0.1/app.apk"
        assertEquals(raw, AppUpdater.applyMirrorPrefix(raw, ""))
        assertEquals(
            "https://gh-proxy.com/$raw",
            AppUpdater.applyMirrorPrefix(raw, "https://gh-proxy.com")
        )
        assertEquals(
            "https://gh-proxy.com/$raw",
            AppUpdater.applyMirrorPrefix(raw, "https://gh-proxy.com/")
        )
    }

    @Test
    fun cleanupObsoleteApksRemovesInstalledOlderAndPartFilesButKeepsPendingNewer() {
        val dir = Files.createTempDirectory("hg-update-test").toFile()
        try {
            val oldApk = File(dir, "HomeGuard-v1.0.0.apk").apply { writeBytes(ByteArray(100)) }
            val installedApk = File(dir, "HomeGuard-v1.0.1.apk").apply { writeBytes(ByteArray(200)) }
            val newerApk = File(dir, "HomeGuard-v1.0.2.apk").apply { writeBytes(ByteArray(300)) }
            val partFile = File(dir, "HomeGuard-v1.0.2.apk.part").apply { writeBytes(ByteArray(50)) }
            val unrelated = File(dir, "keep.txt").apply { writeText("hello") }

            val stats = AppUpdater.cleanupObsoleteApksInDir(dir, currentVersion = "1.0.1")
            assertEquals(3, stats.deletedFiles)
            assertEquals(350L, stats.freedBytes)
            assertFalse(oldApk.exists())
            assertFalse(installedApk.exists())
            assertFalse(partFile.exists())
            assertTrue(newerApk.exists())
            assertTrue(unrelated.exists())
        } finally {
            dir.deleteRecursively()
        }
    }

    @Test
    fun cleanupUpdateDirectoryDeletesAllApksAndPartsOnly() {
        val dir = Files.createTempDirectory("hg-update-all-test").toFile()
        try {
            val apk1 = File(dir, "HomeGuard-v1.0.1.apk").apply { writeBytes(ByteArray(120)) }
            val apk2 = File(dir, "HomeGuard-v1.0.2.apk").apply { writeBytes(ByteArray(180)) }
            val part = File(dir, "HomeGuard-v1.0.2.apk.part").apply { writeBytes(ByteArray(40)) }
            val keep = File(dir, "keep.txt").apply { writeText("keep") }

            val stats = AppUpdater.cleanupUpdateDirectory(dir)
            assertEquals(3, stats.deletedFiles)
            assertEquals(340L, stats.freedBytes)
            assertFalse(apk1.exists())
            assertFalse(apk2.exists())
            assertFalse(part.exists())
            assertTrue(keep.exists())
        } finally {
            dir.deleteRecursively()
        }
    }
}
