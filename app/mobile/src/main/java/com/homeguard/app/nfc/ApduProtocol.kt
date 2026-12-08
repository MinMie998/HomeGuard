package com.homeguard.app.nfc

data class ApduHandleResult(
    val response: ByteArray,
    val commandName: String,
    val matchedCard: Boolean
)

object ApduProtocol {
    const val PROTOCOL_VERSION: Byte = 0x01
    const val AID_HEX: String = "F04847444F4F52" // F0 + ASCII "HGDOOR"
    val AID_BYTES: ByteArray = hexToBytes(AID_HEX)

    val SW_OK: ByteArray = byteArrayOf(0x90.toByte(), 0x00)
    val SW_FILE_NOT_FOUND: ByteArray = byteArrayOf(0x6A, 0x82.toByte())
    val SW_INS_NOT_SUPPORTED: ByteArray = byteArrayOf(0x6D, 0x00)
    val SW_CONDITIONS_NOT_SATISFIED: ByteArray = byteArrayOf(0x69, 0x85.toByte())
    val SW_WRONG_LENGTH: ByteArray = byteArrayOf(0x67, 0x00)

    fun buildSelectAidCommand(includeLe: Boolean = true): ByteArray {
        val base = ByteArray(5 + AID_BYTES.size + if (includeLe) 1 else 0)
        base[0] = 0x00
        base[1] = 0xA4.toByte()
        base[2] = 0x04
        base[3] = 0x00
        base[4] = AID_BYTES.size.toByte()
        AID_BYTES.copyInto(base, destinationOffset = 5)
        if (includeLe) {
            base[base.lastIndex] = 0x00
        }
        return base
    }

    fun handleCommand(commandApdu: ByteArray, activeCard: VirtualCard?): ApduHandleResult {
        if (commandApdu.size < 4) {
            return ApduHandleResult(SW_WRONG_LENGTH, "INVALID_SHORT", false)
        }

        val cla = commandApdu[0].toInt() and 0xFF
        val ins = commandApdu[1].toInt() and 0xFF
        val p1 = commandApdu[2].toInt() and 0xFF
        val p2 = commandApdu[3].toInt() and 0xFF

        // ISO 7816-4 SELECT by DF Name: 00 A4 04 00 <Lc> <AID> [Le]
        if (cla == 0x00 && ins == 0xA4 && p1 == 0x04 && p2 == 0x00) {
            if (commandApdu.size < 5) {
                return ApduHandleResult(SW_WRONG_LENGTH, "SELECT_AID (BAD_LEN)", false)
            }
            val lc = commandApdu[4].toInt() and 0xFF
            val hasValidSize = commandApdu.size == 5 + lc || commandApdu.size == 6 + lc
            if (!hasValidSize) {
                return ApduHandleResult(SW_WRONG_LENGTH, "SELECT_AID (LC_MISMATCH)", false)
            }
            val aid = commandApdu.copyOfRange(5, 5 + lc)
            if (!aid.contentEquals(AID_BYTES)) {
                return ApduHandleResult(SW_FILE_NOT_FOUND, "SELECT_UNKNOWN_AID", false)
            }
            return buildCardPayload(activeCard, "SELECT_AID")
        }

        // Optional secondary read command: 80 CA 00 00 [Le]
        if (cla == 0x80 && ins == 0xCA && p1 == 0x00 && p2 == 0x00 && commandApdu.size in 4..5) {
            return buildCardPayload(activeCard, "GET_CARD")
        }

        return ApduHandleResult(
            SW_INS_NOT_SUPPORTED,
            "UNKNOWN_${"%02X%02X".format(cla, ins)}",
            false
        )
    }

    private fun buildCardPayload(activeCard: VirtualCard?, commandName: String): ApduHandleResult {
        if (activeCard == null) {
            return ApduHandleResult(SW_CONDITIONS_NOT_SATISFIED, "$commandName (NO_CARD)", false)
        }
        val uid = activeCard.uidBytes
        if (uid.size != 4) {
            return ApduHandleResult(SW_CONDITIONS_NOT_SATISFIED, "$commandName (BAD_UID)", false)
        }
        val payload = byteArrayOf(
            PROTOCOL_VERSION,
            activeCard.cardType.protocolCode,
            uid[0],
            uid[1],
            uid[2],
            uid[3],
            SW_OK[0],
            SW_OK[1]
        )
        return ApduHandleResult(payload, commandName, true)
    }

    fun toHexSpaced(bytes: ByteArray): String =
        bytes.joinToString(" ") { "%02X".format(it.toInt() and 0xFF) }

    fun hexToBytes(hex: String): ByteArray {
        val clean = VirtualCard.normalizeUidHex(hex).ifEmpty {
            hex.uppercase().filter { it in '0'..'9' || it in 'A'..'F' }
        }
        require(clean.length % 2 == 0) { "Hex string length must be even: $hex" }
        return ByteArray(clean.length / 2) { i ->
            clean.substring(i * 2, i * 2 + 2).toInt(16).toByte()
        }
    }
}
