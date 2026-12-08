package com.homeguard.app.network

import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.Job
import kotlinx.coroutines.SupervisorJob
import kotlinx.coroutines.delay
import kotlinx.coroutines.flow.MutableStateFlow
import kotlinx.coroutines.flow.StateFlow
import kotlinx.coroutines.flow.asStateFlow
import kotlinx.coroutines.isActive
import kotlinx.coroutines.launch

data class MonitorUiState(
    val mode: DataSourceMode = DataSourceMode.LOCAL_MOCK,
    val targetHost: String = "mock://local",
    val snapshot: GatewaySnapshot? = null,
    val gatewayReachable: Boolean = false,
    val lastError: String? = null,
    val lastSuccessMs: Long? = null,
    val rttMs: Long? = null
)

class GatewayPoller(private val settingsRepo: GatewaySettingsRepository) {
    private val scope = CoroutineScope(SupervisorJob() + Dispatchers.IO)
    private val mock = MockGatewayGenerator()
    private val _state = MutableStateFlow(MonitorUiState())
    val state: StateFlow<MonitorUiState> = _state.asStateFlow()

    private var pollJob: Job? = null

    fun start() {
        if (pollJob?.isActive == true) return
        var pollDelayMs = POLL_INTERVAL_MS
        pollJob = scope.launch {
            while (isActive) {
                val cfg = settingsRepo.settings.value
                val startNs = System.nanoTime()
                when (cfg.mode) {
                    DataSourceMode.LOCAL_MOCK -> {
                        val snap = mock.nextSnapshot()
                        _state.value = MonitorUiState(
                            mode = cfg.mode,
                            targetHost = cfg.activeHost,
                            snapshot = snap,
                            gatewayReachable = true,
                            lastError = null,
                            lastSuccessMs = System.currentTimeMillis(),
                            rttMs = 1L
                        )
                        pollDelayMs = POLL_INTERVAL_MS
                    }
                    DataSourceMode.AP_DIRECT, DataSourceMode.LAN_IP -> {
                        val host = cfg.activeHost
                        val result = runCatching { GatewayClient.fetchState(host) }
                        val rtt = (System.nanoTime() - startNs) / 1_000_000L
                        result.onSuccess { snap ->
                            _state.value = MonitorUiState(
                                mode = cfg.mode,
                                targetHost = host,
                                snapshot = snap,
                                gatewayReachable = true,
                                lastError = null,
                                lastSuccessMs = System.currentTimeMillis(),
                                rttMs = rtt
                            )
                            pollDelayMs = POLL_INTERVAL_MS
                        }.onFailure { err ->
                            // Per app/README.md: clear stale readings when offline
                            _state.value = MonitorUiState(
                                mode = cfg.mode,
                                targetHost = host,
                                snapshot = null,
                                gatewayReachable = false,
                                lastError = err.message ?: err.javaClass.simpleName,
                                lastSuccessMs = _state.value.lastSuccessMs,
                                rttMs = null
                            )
                            pollDelayMs = OFFLINE_BACKOFF_MS
                        }
                    }
                }
                // Serial polling: wait 350ms when online, or 1200ms backoff when offline
                delay(pollDelayMs)
            }
        }
    }

    fun stop() {
        pollJob?.cancel()
        pollJob = null
    }

    companion object {
        private const val POLL_INTERVAL_MS = 350L
        private const val OFFLINE_BACKOFF_MS = 1200L
    }
}
