package com.homeguard.app.nfc

import android.content.Context
import android.content.SharedPreferences
import kotlinx.coroutines.flow.MutableStateFlow
import kotlinx.coroutines.flow.StateFlow
import kotlinx.coroutines.flow.asStateFlow

class CardRepository(context: Context) {
    private val prefs: SharedPreferences =
        context.getSharedPreferences(PREFS_NAME, Context.MODE_PRIVATE)

    private val lock = Any()
    private val _cards = MutableStateFlow(loadCards())
    val cards: StateFlow<List<VirtualCard>> = _cards.asStateFlow()

    private val _activeCardId = MutableStateFlow(loadActiveCardId(_cards.value))
    val activeCardId: StateFlow<String> = _activeCardId.asStateFlow()

    fun getActiveCardSnapshot(): VirtualCard? = synchronized(lock) {
        val currentList = _cards.value
        val activeId = _activeCardId.value
        currentList.firstOrNull { it.id == activeId } ?: currentList.firstOrNull()
    }

    fun selectCard(cardId: String) {
        synchronized(lock) {
            if (_cards.value.any { it.id == cardId }) {
                _activeCardId.value = cardId
                prefs.edit().putString(KEY_ACTIVE_ID, cardId).apply()
            }
        }
    }

    fun addCard(name: String, uidHex: String, cardType: VirtualCardType): VirtualCard {
        val normalized = VirtualCard.normalizeUidHex(uidHex)
        require(VirtualCard.isValidUidHex(normalized)) { "UID 必须为 8 位十六进制字符（4 字节）" }
        val card = VirtualCard(
            id = VirtualCard.newId(),
            name = name.trim().ifEmpty { "自定义门卡" },
            uidHex = normalized,
            cardType = cardType,
            isPreset = false
        )
        synchronized(lock) {
            val updated = _cards.value + card
            _cards.value = updated
            _activeCardId.value = card.id
            saveCards(updated, card.id)
        }
        return card
    }

    fun updateCard(cardId: String, name: String, uidHex: String, cardType: VirtualCardType) {
        val normalized = VirtualCard.normalizeUidHex(uidHex)
        require(VirtualCard.isValidUidHex(normalized)) { "UID 必须为 8 位十六进制字符（4 字节）" }
        synchronized(lock) {
            val updated = _cards.value.map { card ->
                if (card.id == cardId) {
                    card.copy(
                        name = name.trim().ifEmpty { card.name },
                        uidHex = normalized,
                        cardType = cardType
                    )
                } else {
                    card
                }
            }
            _cards.value = updated
            saveCards(updated, _activeCardId.value)
        }
    }

    fun deleteCard(cardId: String): Boolean {
        synchronized(lock) {
            if (_cards.value.size <= 1) return false
            val updated = _cards.value.filterNot { it.id == cardId }
            if (updated.size == _cards.value.size) return false
            val nextActive = if (_activeCardId.value == cardId) updated.first().id else _activeCardId.value
            _cards.value = updated
            _activeCardId.value = nextActive
            saveCards(updated, nextActive)
            return true
        }
    }

    fun resetDefaults() {
        synchronized(lock) {
            val defaults = VirtualCard.defaultPresets()
            val active = defaults.first().id
            _cards.value = defaults
            _activeCardId.value = active
            saveCards(defaults, active)
        }
    }

    private fun loadCards(): List<VirtualCard> {
        val raw = prefs.getString(KEY_CARDS, null)
        if (raw.isNullOrBlank()) {
            val defaults = VirtualCard.defaultPresets()
            saveCards(defaults, defaults.first().id)
            return defaults
        }
        val parsed = raw.lines()
            .filter { it.isNotBlank() }
            .mapNotNull { line ->
                val parts = line.split('|')
                if (parts.size < 5) return@mapNotNull null
                val uid = VirtualCard.normalizeUidHex(parts[2])
                if (!VirtualCard.isValidUidHex(uid)) return@mapNotNull null
                VirtualCard(
                    id = parts[0],
                    name = parts[1].replace("\\p", "|"),
                    uidHex = uid,
                    cardType = VirtualCardType.fromCode(parts[3].toIntOrNull() ?: 0),
                    isPreset = parts[4] == "1"
                )
            }
        return parsed.ifEmpty { VirtualCard.defaultPresets() }
    }

    private fun loadActiveCardId(cards: List<VirtualCard>): String {
        val saved = prefs.getString(KEY_ACTIVE_ID, null)
        return if (saved != null && cards.any { it.id == saved }) saved else cards.first().id
    }

    private fun saveCards(cards: List<VirtualCard>, activeId: String) {
        val serialized = cards.joinToString("\n") { card ->
            val safeName = card.name.replace("|", "\\p").replace("\n", " ")
            "${card.id}|$safeName|${card.uidHex}|${card.cardType.protocolCode.toInt() and 0xFF}|${if (card.isPreset) "1" else "0"}"
        }
        prefs.edit()
            .putString(KEY_CARDS, serialized)
            .putString(KEY_ACTIVE_ID, activeId)
            .apply()
    }

    companion object {
        private const val PREFS_NAME = "homeguard_virtual_cards"
        private const val KEY_CARDS = "cards_v1"
        private const val KEY_ACTIVE_ID = "active_card_id"
    }
}
