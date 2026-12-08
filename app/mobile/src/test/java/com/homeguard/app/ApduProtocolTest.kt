package com.homeguard.app

import com.homeguard.app.nfc.ApduProtocol
import com.homeguard.app.nfc.VirtualCard
import com.homeguard.app.nfc.VirtualCardType
import org.junit.Assert.assertArrayEquals
import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertTrue
import org.junit.Test

class ApduProtocolTest {
    private val ownerCard = VirtualCard(
        id = "owner",
        name = "业主主卡",
        uidHex = "A1B2C301",
        cardType = VirtualCardType.OWNER
    )

    @Test
    fun selectAidWithLeReturns8ByteCardPayload() {
        val cmd = ApduProtocol.buildSelectAidCommand(includeLe = true)
        assertEquals("00 A4 04 00 07 F0 48 47 44 4F 4F 52 00", ApduProtocol.toHexSpaced(cmd))

        val res = ApduProtocol.handleCommand(cmd, ownerCard)
        assertTrue(res.matchedCard)
        assertEquals("SELECT_AID", res.commandName)
        assertEquals("01 01 A1 B2 C3 01 90 00", ApduProtocol.toHexSpaced(res.response))
    }

    @Test
    fun selectAidWithoutLeAlsoSucceeds() {
        val cmd = ApduProtocol.buildSelectAidCommand(includeLe = false)
        assertEquals(12, cmd.size)
        val res = ApduProtocol.handleCommand(cmd, ownerCard)
        assertTrue(res.matchedCard)
        assertEquals("01 01 A1 B2 C3 01 90 00", ApduProtocol.toHexSpaced(res.response))
    }

    @Test
    fun getCardSecondaryCommandWorks() {
        val cmd = ApduProtocol.hexToBytes("80 CA 00 00 00")
        val res = ApduProtocol.handleCommand(cmd, ownerCard)
        assertTrue(res.matchedCard)
        assertEquals("GET_CARD", res.commandName)
        assertEquals("01 01 A1 B2 C3 01 90 00", ApduProtocol.toHexSpaced(res.response))
    }

    @Test
    fun unknownAidReturnsFileNotFound() {
        val cmd = ApduProtocol.hexToBytes("00 A4 04 00 05 F0 01 02 03 04 00")
        val res = ApduProtocol.handleCommand(cmd, ownerCard)
        assertFalse(res.matchedCard)
        assertArrayEquals(ApduProtocol.SW_FILE_NOT_FOUND, res.response)
    }

    @Test
    fun unknownInsReturnsInsNotSupported() {
        val cmd = ApduProtocol.hexToBytes("00 B0 00 00 04")
        val res = ApduProtocol.handleCommand(cmd, ownerCard)
        assertFalse(res.matchedCard)
        assertArrayEquals(ApduProtocol.SW_INS_NOT_SUPPORTED, res.response)
    }
}
