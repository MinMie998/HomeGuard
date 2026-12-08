package com.homeguard.app.nfc

import android.nfc.cardemulation.HostApduService
import android.os.Bundle
import com.homeguard.app.HomeGuardApplication

class HomeGuardHceService : HostApduService() {
    override fun processCommandApdu(commandApdu: ByteArray?, extras: Bundle?): ByteArray {
        val app = application as? HomeGuardApplication
        val rx = commandApdu ?: ByteArray(0)
        val activeCard = app?.cardRepository?.getActiveCardSnapshot()
        val result = ApduProtocol.handleCommand(rx, activeCard)
        app?.apduLogBus?.recordExchange(
            commandName = result.commandName,
            card = activeCard,
            rx = rx,
            tx = result.response,
            matchedCard = result.matchedCard
        )
        return result.response
    }

    override fun onDeactivated(reason: Int) {
        val app = application as? HomeGuardApplication
        app?.apduLogBus?.recordDeactivated(reason)
    }
}
