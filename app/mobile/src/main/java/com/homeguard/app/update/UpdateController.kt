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

sealed class UpdateUiState {
    data object Idle : UpdateUiState()
    data object Checking : UpdateUiState()
    data class UpToDate(val latestTag: String) : UpdateUiState()
    data class Available(val release: ReleaseInfo) : UpdateUiState()
    data class Downloading(
        val release: ReleaseInfo,
        val progress: Float,
        val downloadedBytes: Long,
        val totalBytes: Long,
        val bytesPerSecond: Long = 0L,
        val threadsUsed: Int = 1
    ) : UpdateUiState()
    data class ReadyToInstall(val release: ReleaseInfo, val apkFile: File, val hint: String? = null) : UpdateUiState()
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

    private var activeJob: Job? = null

    fun refreshCacheSize() {
        _cacheBytes.value = runCatching { AppUpdater.getUpdateCacheSizeBytes(appContext) }.getOrDefault(0L)
    }

    fun checkUpdate(repo: String, mirrorPrefix: String) {
        if (_state.value is UpdateUiState.Checking || _state.value is UpdateUiState.Downloading) return
        _state.value = UpdateUiState.Checking
        activeJob = scope.launch {
            val res = runCatching { AppUpdater.fetchLatestRelease(repo, mirrorPrefix) }
            _state.value = res.fold(
                onSuccess = { release ->
                    if (AppUpdater.isNewerVersion(release.tagName, BuildConfig.VERSION_NAME)) {
                        UpdateUiState.Available(release)
                    } else {
                        UpdateUiState.UpToDate(release.tagName)
                    }
                },
                onFailure = { err ->
                    UpdateUiState.Error(err.message ?: "网络请求失败")
                }
            )
        }
    }

    fun startDownload(release: ReleaseInfo, mirrorPrefix: String) {
        if (_state.value is UpdateUiState.Downloading) return
        val url = release.apkDownloadUrl
        if (url.isNullOrBlank()) {
            _state.value = UpdateUiState.Error("最新 Release (${release.tagName}) 未附带 .apk 安装包")
            return
        }
        _state.value = UpdateUiState.Downloading(release, 0f, 0L, release.apkSizeBytes)
        activeJob = scope.launch {
            val dl = runCatching {
                val dest = AppUpdater.getUpdateApkFile(
                    appContext,
                    release.apkName ?: "HomeGuard-${release.versionClean}.apk"
                )
                AppUpdater.downloadApk(url, mirrorPrefix, dest) { p ->
                    if (_state.value is UpdateUiState.Downloading) {
                        _state.value = UpdateUiState.Downloading(
                            release = release,
                            progress = p.progress,
                            downloadedBytes = p.downloadedBytes,
                            totalBytes = p.totalBytes,
                            bytesPerSecond = p.bytesPerSecond,
                            threadsUsed = p.threadsUsed
                        )
                    }
                }
            }
            refreshCacheSize()
            _state.value = dl.fold(
                onSuccess = { file -> UpdateUiState.ReadyToInstall(release, file) },
                onFailure = { err -> UpdateUiState.Error(err.message ?: "下载失败") }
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
