package com.homeguard.app.network

import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.Job
import kotlinx.coroutines.SupervisorJob
import kotlinx.coroutines.flow.MutableStateFlow
import kotlinx.coroutines.flow.StateFlow
import kotlinx.coroutines.flow.asStateFlow
import kotlinx.coroutines.launch

sealed class DiscoveryUiState {
    data object Idle : DiscoveryUiState()
    data class Scanning(val scanned: Int, val total: Int, val subnetHint: String) : DiscoveryUiState()
    data class Found(val gateway: DiscoveredGateway) : DiscoveryUiState()
    data class NotFound(val scannedCount: Int, val subnets: String) : DiscoveryUiState()
    data class Error(val message: String) : DiscoveryUiState()
}

class GatewayDiscoveryController(
    private val settingsRepo: GatewaySettingsRepository
) {
    private val scope = CoroutineScope(SupervisorJob() + Dispatchers.IO)
    private val _state = MutableStateFlow<DiscoveryUiState>(DiscoveryUiState.Idle)
    val state: StateFlow<DiscoveryUiState> = _state.asStateFlow()

    @Volatile
    private var scanJob: Job? = null

    fun startScan() {
        if (scanJob?.isActive == true) return
        val cfg = settingsRepo.settings.value
        val lastKnown = if (cfg.mode == DataSourceMode.LAN_IP) cfg.lanHost else null
        _state.value = DiscoveryUiState.Scanning(0, 1, "识别当前网段…")

        scanJob = scope.launch {
            val res = runCatching {
                GatewayDiscovery.scanForGateway(
                    lastKnownHost = lastKnown,
                    onProgress = { scanned, total, hint ->
                        if (_state.value is DiscoveryUiState.Scanning) {
                            _state.value = DiscoveryUiState.Scanning(scanned, total, hint)
                        }
                    },
                    isCancelled = { scanJob?.isCancelled == true }
                )
            }

            _state.value = res.fold(
                onSuccess = { outcome ->
                    val gw = outcome.gateway
                    if (gw != null) {
                        if (gw.ip == GatewayClient.AP_HOST) {
                            settingsRepo.setMode(DataSourceMode.AP_DIRECT)
                        } else {
                            settingsRepo.setLanHost(gw.ip, switchToLan = true)
                        }
                        DiscoveryUiState.Found(gw)
                    } else {
                        DiscoveryUiState.NotFound(outcome.scannedCount, outcome.subnetSummary)
                    }
                },
                onFailure = { err ->
                    DiscoveryUiState.Error(err.message ?: "局域网扫描失败")
                }
            )
        }
    }

    fun cancelScan() {
        scanJob?.cancel()
        scanJob = null
        if (_state.value is DiscoveryUiState.Scanning) {
            _state.value = DiscoveryUiState.Idle
        }
    }

    fun clearStatus() {
        if (_state.value !is DiscoveryUiState.Scanning) {
            _state.value = DiscoveryUiState.Idle
        }
    }
}
