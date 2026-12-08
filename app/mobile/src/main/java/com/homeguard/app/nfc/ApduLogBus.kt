package com.homeguard.app.nfc

import kotlinx.coroutines.flow.MutableStateFlow
import kotlinx.coroutines.flow.StateFlow
import kotlinx.coroutines.flow.asStateFlow
import java.text.SimpleDateFormat
import java.util.Date
import java.util.Locale
import java.util.concurrent.atomic.AtomicLong

data class ApduLogEntry(
    val id: Long,
    val timestampMs: Long,
    val timeLabel: String,
    val direction: String, // "EXCHANGE" | "DEACTIVATED" | "SELF_TEST"
    val commandName: String,
    val cardName: String?,
    val cardUid: String?,
    val rxHex: String?,
    val txHex: String?,
    val success: Boolean
)

data class TapFeedbackEvent(
    val eventId: Long,
    val timestampMs: Long,
    val cardName: String,
    val cardUid: String,
    val responseBytes: Int,
    val isSelfTest: Boolean
)

class ApduLogBus {
    private val seq = AtomicLong(0L)
    private val lock = Any()
    private val _entries = MutableStateFlow<List<ApduLogEntry>>(emptyList())
    val entries: StateFlow<List<ApduLogEntry>> = _entries.asStateFlow()

    private val _lastTapEvent = MutableStateFlow<TapFeedbackEvent?>(null)
    val lastTapEvent: StateFlow<TapFeedbackEvent?> = _lastTapEvent.asStateFlow()

    fun recordExchange(
        commandName: String,
        card: VirtualCard?,
        rx: ByteArray,
        tx: ByteArray,
        matchedCard: Boolean,
        isSelfTest: Boolean = false
    ) {
        val now = System.currentTimeMillis()
        val id = seq.incrementAndGet()
        val entry = ApduLogEntry(
            id = id,
            timestampMs = now,
            timeLabel = formatTime(now),
            direction = if (isSelfTest) "SELF_TEST" else "EXCHANGE",
            commandName = commandName,
            cardName = card?.name,
            cardUid = card?.formattedUid,
            rxHex = ApduProtocol.toHexSpaced(rx),
            txHex = ApduProtocol.toHexSpaced(tx),
            success = matchedCard
        )
        append(entry)
        if (matchedCard && card != null) {
            _lastTapEvent.value = TapFeedbackEvent(
                eventId = id,
                timestampMs = now,
                cardName = card.name,
                cardUid = card.formattedUid,
                responseBytes = tx.size,
                isSelfTest = isSelfTest
            )
        }
    }

    fun recordDeactivated(reason: Int) {
        val now = System.currentTimeMillis()
        val reasonText = when (reason) {
            0 -> "LINK_LOSS (移开读卡器)"
            1 -> "DESELECTED (切换到其他 AID)"
            else -> "REASON_$reason"
        }
        append(
            ApduLogEntry(
                id = seq.incrementAndGet(),
                timestampMs = now,
                timeLabel = formatTime(now),
                direction = "DEACTIVATED",
                commandName = reasonText,
                cardName = null,
                cardUid = null,
                rxHex = null,
                txHex = null,
                success = true
            )
        )
    }

    fun clear() {
        synchronized(lock) {
            _entries.value = emptyList()
        }
    }

    fun exportText(): String = _entries.value.joinToString("\n") { e ->
        buildString {
            append("[${e.timeLabel}] ${e.direction} ${e.commandName}")
            if (e.cardName != null && e.cardUid != null) {
                append(" (${e.cardName} / ${e.cardUid})")
            }
            if (e.rxHex != null) append("\n  RX: ${e.rxHex}")
            if (e.txHex != null) append("\n  TX: ${e.txHex}")
        }
    }

    private fun append(entry: ApduLogEntry) {
        synchronized(lock) {
            val next = (listOf(entry) + _entries.value).take(MAX_ENTRIES)
            _entries.value = next
        }
    }

    private fun formatTime(ms: Long): String =
        SimpleDateFormat("HH:mm:ss.SSS", Locale.US).format(Date(ms))

    companion object {
        private const val MAX_ENTRIES = 60
    }
}
