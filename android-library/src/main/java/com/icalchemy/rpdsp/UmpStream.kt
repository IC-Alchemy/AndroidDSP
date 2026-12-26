package com.icalchemy.rpdsp

import java.nio.ByteBuffer
import java.nio.ByteOrder

/**
 * Reassemble Android MidiReceiver chunks for a single UMP port. Create a fresh
 * stream on reconnect so a partial packet cannot carry over between devices.
 * Only framing happens here. The native router interprets the packets.
 */
class UmpStream(private val send: (IntArray) -> Boolean) {
    private val packet = ByteBuffer.allocate(16).order(ByteOrder.BIG_ENDIAN)
    private val wordCounts = intArrayOf(1, 1, 1, 2, 2, 4, 1, 1, 2, 2, 2, 3, 3, 4, 4, 4)

    /** False if the engine rejected any complete packet. Incomplete packets wait for more input. */
    fun receive(data: ByteArray, offset: Int, count: Int): Boolean {
        require(offset >= 0 && count >= 0 && offset <= data.size - count)
        var accepted = true
        for (index in offset until offset + count) {
            if (packet.position() == 0) {
                val type = (data[index].toInt() and 0xff) ushr 4
                packet.limit(wordCounts[type] * Int.SIZE_BYTES)
            }
            packet.put(data[index])
            if (!packet.hasRemaining()) {
                packet.flip()
                val words = IntArray(packet.remaining() / Int.SIZE_BYTES)
                packet.asIntBuffer().get(words)
                packet.clear()
                if (!send(words)) accepted = false
            }
        }
        return accepted
    }
}
