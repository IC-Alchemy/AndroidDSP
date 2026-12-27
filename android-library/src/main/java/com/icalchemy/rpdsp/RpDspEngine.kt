package com.icalchemy.rpdsp

data class EngineConfig(val channels: Int = 2) {
    init {
        require(channels in 1..2) { "Select mono or stereo output" }
    }
}

/**
 * Owns one native graph. Close it when the app is done with audio.
 * Control and input calls serialize here so callbacks from different Android
 * threads can safely share the native queues. Audio never enters this class.
 */
class RpDspEngine @JvmOverloads constructor(config: EngineConfig = EngineConfig()) : AutoCloseable {
    companion object {
        const val API_VERSION = 1
    }

    private var handle = NativeBridge.createEngine(config.channels).also {
        check(it != 0L) { "Could not create audio engine" }
    }

    @Synchronized
    fun start(): Boolean = NativeBridge.start(liveHandle())

    @Synchronized
    fun stop() {
        if (handle != 0L) NativeBridge.stop(handle)
    }

    /** The graph defines parameter IDs and units. */
    @Synchronized
    fun setParam(paramId: Int, value: Float): Boolean =
        NativeBridge.setParam(liveHandle(), paramId, value)

    /** Forward one MIDI 1.0 byte stream, including partial messages and running status. */
    @Synchronized
    fun sendMidi(bytes: ByteArray): Boolean = NativeBridge.sendMidi(liveHandle(), bytes)

    /** Send local key events independently of a connected device's running status. */
    @Synchronized
    fun sendKeyboard(bytes: ByteArray): Boolean = NativeBridge.sendKeyboard(liveHandle(), bytes)

    /** Complete UMP packets in host-order words. Use [UmpStream] for Android MIDI bytes. */
    @Synchronized
    fun sendUmp(words: IntArray): Boolean = NativeBridge.sendUmp(liveHandle(), words)

    /** Interleaved peak and RMS for each channel, left first. */
    @Synchronized
    fun getLevels(): FloatArray = NativeBridge.getLevels(liveHandle())

    /**
     * Sample rate (Hz), burst (frames), xrun count, processed block count,
     * latency (microseconds), input transport flags and recovery count.
     * Unavailable xrun and latency measurements read -1. Bit 0 marks a MIDI 1
     * byte stream and bit 1 marks UMP. UMP can contain MIDI 1 or MIDI 2 events.
     */
    @Synchronized
    fun getStats(): LongArray = NativeBridge.getStats(liveHandle())

    @Synchronized
    override fun close() {
        if (handle != 0L) {
            NativeBridge.destroyEngine(handle)
            handle = 0L
        }
    }

    private fun liveHandle(): Long {
        check(handle != 0L) { "Audio engine is closed" }
        return handle
    }
}

internal object NativeBridge {
    init {
        System.loadLibrary("rpdsp_android")
    }

    external fun createEngine(channels: Int): Long
    external fun destroyEngine(handle: Long)
    external fun start(handle: Long): Boolean
    external fun stop(handle: Long)
    external fun setParam(handle: Long, paramId: Int, value: Float): Boolean
    external fun sendMidi(handle: Long, bytes: ByteArray): Boolean
    external fun sendKeyboard(handle: Long, bytes: ByteArray): Boolean
    external fun sendUmp(handle: Long, words: IntArray): Boolean
    external fun getLevels(handle: Long): FloatArray
    external fun getStats(handle: Long): LongArray
}
