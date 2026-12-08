package com.homeguard.app

import android.app.Application
import com.homeguard.app.network.GatewayDiscoveryController
import com.homeguard.app.network.GatewayPoller
import com.homeguard.app.network.GatewaySettingsRepository
import com.homeguard.app.nfc.ApduLogBus
import com.homeguard.app.nfc.CardRepository
import com.homeguard.app.update.AppUpdater
import com.homeguard.app.update.UpdateController

class HomeGuardApplication : Application() {
    lateinit var cardRepository: CardRepository
        private set
    lateinit var apduLogBus: ApduLogBus
        private set
    lateinit var gatewaySettings: GatewaySettingsRepository
        private set
    lateinit var gatewayPoller: GatewayPoller
        private set
    lateinit var gatewayDiscovery: GatewayDiscoveryController
        private set
    lateinit var updateController: UpdateController
        private set

    override fun onCreate() {
        super.onCreate()
        CrashRecorder.install(this)
        cardRepository = CardRepository(this)
        apduLogBus = ApduLogBus()
        gatewaySettings = GatewaySettingsRepository(this, BuildConfig.GITHUB_REPO)
        gatewayPoller = GatewayPoller(gatewaySettings)
        gatewayDiscovery = GatewayDiscoveryController(gatewaySettings)
        updateController = UpdateController(this)
        Thread {
            runCatching {
                AppUpdater.cleanupObsoleteApks(this, BuildConfig.VERSION_NAME)
                updateController.refreshCacheSize()
            }
        }.start()
    }
}
