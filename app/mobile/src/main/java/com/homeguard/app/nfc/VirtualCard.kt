package com.homeguard.app.nfc

import java.security.SecureRandom
import java.util.UUID

enum class VirtualCardType(
    val protocolCode: Byte,
    val label: String,
    val tagEn: String,
    val isAuthorizedHint: Boolean
) {
    OWNER(0x01, "业主主卡", "AUTHORIZED", true),
    BACKUP(0x02, "备用授权卡", "AUTHORIZED", true),
    GUEST(0x03, "临时访客卡", "GUEST", false),
    UNREGISTERED(0x00, "未注册测试卡", "UNREGISTERED", false);

    companion object {
        fun fromCode(code: Int): VirtualCardType =
            entries.firstOrNull { (it.protocolCode.toInt() and 0xFF) == (code and 0xFF) }
                ?: UNREGISTERED
    }
}

data class VirtualCard(
    val id: String,
    val name: String,
    val uidHex: String,
    val cardType: VirtualCardType,
    val isPreset: Boolean = false
) {
    val formattedUid: String
        get() = uidHex.chunked(2).joinToString(" ")

    val uidBytes: ByteArray
        get() = ApduProtocol.hexToBytes(uidHex)

    companion object {
        private val random = SecureRandom()
        private val hexRegex = Regex("^[0-9A-F]{8}$")

        fun normalizeUidHex(input: String): String =
            input.uppercase().filter { it in '0'..'9' || it in 'A'..'F' }

        fun isValidUidHex(input: String): Boolean = hexRegex.matches(normalizeUidHex(input))

        fun randomUidHex(): String {
            val bytes = ByteArray(4)
            random.nextBytes(bytes)
            // Avoid 0x08 prefix which ISO 14443-3 reserves for random UIDs on hardware cards
            if (bytes[0] == 0x08.toByte()) {
                bytes[0] = 0xA8.toByte()
            }
            return bytes.joinToString("") { "%02X".format(it.toInt() and 0xFF) }
        }

        fun newId(): String = UUID.randomUUID().toString().take(8)

        fun defaultPresets(): List<VirtualCard> = listOf(
            VirtualCard(
                id = "preset-owner",
                name = "业主主卡",
                uidHex = "A1B2C301",
                cardType = VirtualCardType.OWNER,
                isPreset = true
            ),
            VirtualCard(
                id = "preset-backup",
                name = "备用门卡",
                uidHex = "A1B2C302",
                cardType = VirtualCardType.BACKUP,
                isPreset = true
            ),
            VirtualCard(
                id = "preset-unregistered",
                name = "访客测试卡",
                uidHex = "DEADBE01",
                cardType = VirtualCardType.UNREGISTERED,
                isPreset = true
            )
        )
    }
}
