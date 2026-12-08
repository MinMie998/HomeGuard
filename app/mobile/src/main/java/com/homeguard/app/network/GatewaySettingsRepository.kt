package com.homeguard.app.network

import android.content.Context
import android.content.SharedPreferences
import com.homeguard.app.update.AppUpdater
import kotlinx.coroutines.flow.MutableStateFlow
import kotlinx.coroutines.flow.StateFlow
import kotlinx.coroutines.flow.asStateFlow

enum class DataSourceMode(val label: String) {
    AP_DIRECT("ESP32 热点"),
    LAN_IP("局域网 IP"),
    LOCAL_MOCK("本地演示")
}

data class GatewaySettings(
    val mode: DataSourceMode,
    val lanHost: String,
    val updateRepo: String,
    val updateMirrorPrefix: String,
    val keepAliveEnabled: Boolean = false,
    val updateRouteId: String = AppUpdater.ROUTE_ID_AUTO
) {
    val activeHost: String
        get() = when (mode) {
            DataSourceMode.AP_DIRECT -> GatewayClient.AP_HOST
            DataSourceMode.LAN_IP -> lanHost
            DataSourceMode.LOCAL_MOCK -> "mock://local"
        }
}

class GatewaySettingsRepository(context: Context, defaultRepo: String) {
    private val prefs: SharedPreferences =
        context.getSharedPreferences(PREFS_NAME, Context.MODE_PRIVATE)

    private val _settings = MutableStateFlow(load(defaultRepo))
    val settings: StateFlow<GatewaySettings> = _settings.asStateFlow()

    fun setMode(mode: DataSourceMode) {
        val updated = _settings.value.copy(mode = mode)
        _settings.value = updated
        prefs.edit().putString(KEY_MODE, mode.name).apply()
    }

    fun setLanHost(host: String, switchToLan: Boolean = true) {
        val clean = GatewayClient.normalizeHost(host)
        if (clean.isEmpty()) return
        val nextMode = if (switchToLan) DataSourceMode.LAN_IP else _settings.value.mode
        val updated = _settings.value.copy(mode = nextMode, lanHost = clean)
        _settings.value = updated
        prefs.edit()
            .putString(KEY_LAN_HOST, clean)
            .putString(KEY_MODE, nextMode.name)
            .apply()
    }

    fun setUpdateConfig(repo: String, mirrorPrefix: String) {
        val cleanRepo = repo.trim().removePrefix("https://github.com/").trim('/')
        val cleanMirror = mirrorPrefix.trim()
        val updated = _settings.value.copy(
            updateRepo = cleanRepo.ifEmpty { _settings.value.updateRepo },
            updateMirrorPrefix = cleanMirror
        )
        _settings.value = updated
        prefs.edit()
            .putString(KEY_UPDATE_REPO, updated.updateRepo)
            .putString(KEY_UPDATE_MIRROR, updated.updateMirrorPrefix)
            .apply()
    }

    fun setKeepAliveEnabled(enabled: Boolean) {
        val updated = _settings.value.copy(keepAliveEnabled = enabled)
        _settings.value = updated
        prefs.edit().putBoolean(KEY_KEEP_ALIVE, enabled).apply()
    }

    fun setUpdateRouteId(routeId: String) {
        val clean = routeId.trim().ifEmpty { AppUpdater.ROUTE_ID_AUTO }
        val updated = _settings.value.copy(updateRouteId = clean)
        _settings.value = updated
        prefs.edit().putString(KEY_UPDATE_ROUTE_ID, clean).apply()
    }

    private fun load(defaultRepo: String): GatewaySettings {
        val savedMode = prefs.getString(KEY_MODE, null)
            ?.let { runCatching { DataSourceMode.valueOf(it) }.getOrNull() }
            ?: DataSourceMode.LOCAL_MOCK
        val savedLan = prefs.getString(KEY_LAN_HOST, null)?.takeIf { it.isNotBlank() }
            ?: "192.168.1.100"
        val savedRepo = prefs.getString(KEY_UPDATE_REPO, null)?.takeIf { it.isNotBlank() }
            ?: defaultRepo
        val savedMirror = prefs.getString(KEY_UPDATE_MIRROR, "") ?: ""
        val keepAlive = prefs.getBoolean(KEY_KEEP_ALIVE, false)
        val savedRouteId = prefs.getString(KEY_UPDATE_ROUTE_ID, null)?.takeIf { it.isNotBlank() }
            ?: AppUpdater.ROUTE_ID_AUTO
        return GatewaySettings(
            mode = savedMode,
            lanHost = savedLan,
            updateRepo = savedRepo,
            updateMirrorPrefix = savedMirror,
            keepAliveEnabled = keepAlive,
            updateRouteId = savedRouteId
        )
    }

    companion object {
        private const val PREFS_NAME = "homeguard_gateway_settings"
        private const val KEY_MODE = "mode"
        private const val KEY_LAN_HOST = "lan_host"
        private const val KEY_UPDATE_REPO = "update_repo"
        private const val KEY_UPDATE_MIRROR = "update_mirror"
        private const val KEY_KEEP_ALIVE = "keep_alive_enabled"
        private const val KEY_UPDATE_ROUTE_ID = "update_route_id"
    }
}
