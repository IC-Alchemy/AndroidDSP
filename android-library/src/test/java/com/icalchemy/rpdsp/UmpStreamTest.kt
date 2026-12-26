package com.icalchemy.rpdsp

import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertTrue
import org.junit.Test

class UmpStreamTest {
    @Test
    fun networkOrderSurvivesEverySplitAcrossPackets() {
        val data = byteArrayOf(
            0, 0x40, 0x90.toByte(), 60, 0, 0xfc.toByte(), 0, 0, 0,
            0x20, 0x80.toByte(), 60, 0, 0
        )
        for (split in 0..12) {
            val received = mutableListOf<List<Int>>()
            val stream = UmpStream {
                received.add(it.toList())
            }
            assertTrue(stream.receive(data, 1, split))
            assertTrue(stream.receive(data, 1 + split, 12 - split))
            assertEquals(
                listOf(listOf(0x40903c00, 0xfc000000.toInt()), listOf(0x20803c00)),
                received
            )
        }
    }

    @Test
    fun failedDeliveryPreservesFollowingPacketBoundary() {
        val received = mutableListOf<Int>()
        val stream = UmpStream {
            received.add(it.size)
            it.size == 1
        }
        val data = ByteArray(32)
        data[0] = 0xf0.toByte()
        data[16] = 0xb0.toByte()
        data[28] = 0x20
        assertFalse(stream.receive(data, 0, data.size))
        assertEquals(listOf(4, 3, 1), received)
    }
}
