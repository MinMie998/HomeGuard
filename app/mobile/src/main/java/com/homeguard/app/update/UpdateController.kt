package com.homeguard.app.update

import android.content.Context
import com.homeguard.app.BuildConfig
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.Job
import kotlinx.coroutines.SupervisorJob
import kotlinx.coroutines.flow.MutableStateFlow
import kotlinx.coroutines.flow.StateFlow
import kotlinx.coroutines.flow.asStateFlow
import kotlinx.coroutines.launch
import java.io.File
import java.util.concurrent.CancellationException
import java.util.concurrent.atomic.AtomicBoolean
import java.util.concurrent.atomic.AtomicLong

sealed class UpdateUiState {
    data object Idle : UpdateUiState()
    data object Checking : UpdateUiState()
    data class UpToDate(val latestTag: String, val routeLabel: String = "") : UpdateUiState()
    data class Available(val release: ReleaseInfo, val routeLabel: String = "") : UpdateUiState()
    data class Downloading(
        val release: ReleaseInfo,
        val progress: Float,
        val downloadedBytes: Long,
        val totalBytes: Long,
        val bytesPerSecond: Long = 0L,
        val threadsUsed: Int = 1,
        val routeId: String = "",
        val routeLabel: String = "",
        val phaseText: String = ""
    ) : UpdateUiState()
    data class ReadyToInstall(
        val release: ReleaseInfo,
        val apkFile: File,
        val hint: String? = null,
        val routeLabel: String = ""
    ) : UpdateUiState()
    data class Error(val message: String) : UpdateUiState()
}

class UpdateController(context: Context) {
    private val appContext = context.applicationContext
    private val scope = CoroutineScope(SupervisorJob() + Dispatchers.IO)

    private val _state = MutableStateFlow<UpdateUiState>(UpdateUiState.Idle)
    val state: StateFlow<UpdateUiState> = _state.asStateFlow()

    private val _cacheBytes = MutableStateFlow(
        runCatching { AppUpdater.getUpdateCacheSizeBytes(appContext) }.getOrDefault(0L)
    )
    val cacheBytes: StateFlow<Long> = _cacheBytes.asStateFlow()

    private val _routeProbes = MutableStateFlow<Map<String, RouteProbeResult>>(emptyMap())
    val routeProbes: StateFlow<Map<String, RouteProbeResult>> = _routeProbes.asStateFlow()

    private val _isProbingRoutes = MutableStateFlow(false)
    val isProbingRoutes: StateFlow<Boolean> = _isProbingRoutes.asStateFlow()

    var lastAvailableRelease: ReleaseInfo? = null
        private set

    private var activeJob: Job? = null
    private var probeJob: Job? = null
    private var activeDownloadCancel: AtomicBoolean? = null
    private val downloadGeneration = AtomicLong(0L)

    fun refreshCacheSize() {
        _cacheBytes.value = runCatching { AppUpdater.getUpdateCacheSizeBytes(appContext) }.getOrDefault(0L)
    }

    fun probeAllRoutes(repo: String, customPrefix: String) {
        if (_isProbingRoutes.value) return
        _isProbingRoutes.value = true
        _routeProbes.value = emptyMap()
        probeJob = scope.launch {
            try {
                AppUpdater.probeRoutes(repo, customPrefix) { res ->
                    _routeProbes.value = _routeProbes.value + (res.route.id to res)
                }
            } catch (_: Exception) {
                // Ignore invalid repo formatting etc.
            } finally {
                _isProbingRoutes.value = false
            }
        }
    }

    fun checkUpdate(repo: String, mirrorPrefix: String) {
        checkUpdate(repo, AppUpdater.ROUTE_ID_AUTO, mirrorPrefix)
    }

    fun checkUpdate(repo: String, selectedRouteId: String, customPrefix: String) {
        if (_state.value is UpdateUiState.Checking || _state.value is UpdateUiState.Downloading) return
        _state.value = UpdateUiState.Checking
        activeJob = scope.launch {
            val res = runCatching {
                AppUpdater.fetchLatestReleaseMultiRoute(
                    repo = repo,
                    selectedRouteId = selectedRouteId,
                    customPrefix = customPrefix,
                    probeResults = _routeProbes.value
                )
            }
            _state.value = res.fold(
                onSuccess = { checked ->
                    val release = checked.release
                    if (AppUpdater.isNewerVersion(release.tagName, BuildConfig.VERSION_NAME)) {
                        lastAvailableRelease = release
                        UpdateUiState.Available(release, routeLabel = checked.route.label)
                    } else {
                        UpdateUiState.UpToDate(release.tagName, routeLabel = checked.route.label)
                    }
                },
                onFailure = { err ->
                    UpdateUiState.Error(err.message ?: "网络请求失败")
                }
            )
        }
    }

    fun startDownload(release: ReleaseInfo, mirrorPrefix: String) {
        startDownload(release, AppUpdater.ROUTE_ID_AUTO, mirrorPrefix)
    }

    fun startDownload(release: ReleaseInfo, selectedRouteId: String, customPrefix: String) {
        val orderedRoutes = AppUpdater.resolveOrderedRoutes(
            selectedRouteId = selectedRouteId,
            customPrefix = customPrefix,
            probeResults = _routeProbes.value
        )
        startDownloadWithRouteList(release, orderedRoutes)
    }

    fun switchToNextRouteAndDownload(customPrefix: String) {
        val current = _state.value as? UpdateUiState.Downloading ?: return
        val baseOrdered = AppUpdater.resolveOrderedRoutes(
            selectedRouteId = AppUpdater.ROUTE_ID_AUTO,
            customPrefix = customPrefix,
            probeResults = _routeProbes.value
        )
        val curIdx = baseOrdered.indexOfFirst { it.id == current.routeId }
        val rotated = if (curIdx >= 0 && baseOrdered.size > 1) {
            baseOrdered.drop(curIdx + 1) + baseOrdered.take(curIdx + 1)
        } else {
            baseOrdered
        }
        startDownloadWithRouteList(current.release, rotated)
    }

    fun cancelDownload() {
        downloadGeneration.incrementAndGet()
        activeDownloadCancel?.set(true)
        activeDownloadCancel = null
        activeJob?.cancel()
        activeJob = null
        runCatching {
            AppUpdater.getUpdateDirs(appContext).forEach { dir ->
                dir.listFiles()?.forEach { f ->
                    if (f.isFile && f.name.endsWith(".part", ignoreCase = true)) {
                        f.delete()
                    }
                }
            }
        }
        refreshCacheSize()
        _state.value = lastAvailableRelease?.let { UpdateUiState.Available(it) } ?: UpdateUiState.Idle
    }

    fun resolveBrowserDownloadUrl(
        release: ReleaseInfo,
        selectedRouteId: String,
        customPrefix: String
    ): String? {
        val rawUrl = release.apkDownloadUrl?.takeIf { it.isNotBlank() } ?: return null
        val bestRoute = AppUpdater.resolveOrderedRoutes(
            selectedRouteId = selectedRouteId,
            customPrefix = customPrefix,
            probeResults = _routeProbes.value
        ).firstOrNull()
        return AppUpdater.applyMirrorPrefix(rawUrl, bestRoute?.prefix.orEmpty())
    }

    private fun startDownloadWithRouteList(release: ReleaseInfo, orderedRoutes: List<UpdateRoute>) {
        val url = release.apkDownloadUrl
        if (url.isNullOrBlank()) {
            _state.value = UpdateUiState.Error("最新 Release (${release.tagName}) 未附带 .apk 安装包")
            return
        }
        lastAvailableRelease = release
        activeDownloadCancel?.set(true)
        activeJob?.cancel()

        val gen = downloadGeneration.incrementAndGet()
        val localCancel = AtomicBoolean(false)
        activeDownloadCancel = localCancel

        val firstRoute = orderedRoutes.firstOrNull()
        _state.value = UpdateUiState.Downloading(
            release = release,
            progress = -1f,
            downloadedBytes = 0L,
            totalBytes = release.apkSizeBytes,
            routeId = firstRoute?.id.orEmpty(),
            routeLabel = firstRoute?.label.orEmpty(),
            phaseText = firstRoute?.let { "正在连接 ${it.label}…" } ?: "准备下载…"
        )

        activeJob = scope.launch {
            val dest = AppUpdater.getUpdateApkFile(
                appContext,
                release.apkName ?: "HomeGuard-${release.versionClean}.apk"
            )
            val dl = try {
                val result = AppUpdater.downloadApkWithRoutes(
                    downloadUrl = url,
                    routes = orderedRoutes,
                    destFile = dest,
                    expectedSizeBytes = release.apkSizeBytes,
                    isCancelled = { localCancel.get() || downloadGeneration.get() != gen }
                ) { p ->
                    if (downloadGeneration.get() == gen && !localCancel.get()) {
                        _state.value = UpdateUiState.Downloading(
                            release = release,
                            progress = p.progress,
                            downloadedBytes = p.downloadedBytes,
                            totalBytes = p.totalBytes,
                            bytesPerSecond = p.bytesPerSecond,
                            threadsUsed = p.threadsUsed,
                            routeId = p.routeId,
                            routeLabel = p.routeLabel,
                            phaseText = p.phaseText
                        )
                    }
                }
                Result.success(result)
            } catch (ce: CancellationException) {
                Result.failure(ce)
            } catch (err: Throwable) {
                Result.failure(err)
            }

            if (downloadGeneration.get() != gen || localCancel.get()) {
                return@launch
            }
            refreshCacheSize()
            _state.value = dl.fold(
                onSuccess = { res ->
                    UpdateUiState.ReadyToInstall(release, res.file, routeLabel = res.route.label)
                },
                onFailure = { err ->
                    if (err is CancellationException) {
                        UpdateUiState.Available(release)
                    } else {
                        UpdateUiState.Error(err.message ?: "下载失败")
                    }
                }
            )
        }
    }

    fun triggerInstall(activityContext: Context) {
        val current = _state.value as? UpdateUiState.ReadyToInstall ?: return
        val res = runCatching { AppUpdater.installApk(activityContext, current.apkFile) }
        res.onSuccess { result ->
            _state.value = when (result) {
                InstallLaunchResult.LAUNCHED_INSTALLER ->
                    current.copy(hint = "已唤起系统安装器，请按提示完成升级。")
                InstallLaunchResult.NEED_UNKNOWN_SOURCES_PERMISSION ->
                    current.copy(hint = "已跳转授权页：请允许 HomeGuard 安装未知应用后，返回再点「立即安装」。")
                InstallLaunchResult.FILE_MISSING ->
                    UpdateUiState.Error("安装包文件不存在，请重新下载。")
            }
        }.onFailure { err ->
            _state.value = UpdateUiState.Error("无法唤起安装器：${err.message ?: err.javaClass.simpleName}")
        }
    }

    fun clearCache() {
        if (_state.value is UpdateUiState.Downloading) return
        runCatching { AppUpdater.cleanupAllCachedApks(appContext) }
        refreshCacheSize()
        if (_state.value is UpdateUiState.ReadyToInstall) {
            _state.value = UpdateUiState.Idle
        }
    }
}
