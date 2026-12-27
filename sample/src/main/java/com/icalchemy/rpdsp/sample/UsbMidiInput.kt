package com.icalchemy.rpdsp.sample

import android.content.Context
import android.media.midi.MidiDevice
import android.media.midi.MidiDeviceInfo
import android.media.midi.MidiManager
import android.media.midi.MidiOutputPort
import android.media.midi.MidiReceiver
import android.os.Build
import android.os.Handler
import android.os.Looper
import com.icalchemy.rpdsp.RpDspEngine
import com.icalchemy.rpdsp.UmpStream
import java.io.IOException

/** Follow the first USB controller with an output port for one audio session. */
@Suppress("DEPRECATION")
class UsbMidiInput(private val context: Context, private val engine: RpDspEngine) : AutoCloseable {
    private data class Endpoint(val info: MidiDeviceInfo, val ump: Boolean)

    private val manager = context.getSystemService(MidiManager::class.java)
    private val main = Handler(Looper.getMainLooper())
    private var active = false
    private var selected: Endpoint? = null
    private var device: MidiDevice? = null
    private var port: MidiOutputPort? = null
    @Volatile var status = "Waiting for USB MIDI"
        private set

    private fun deviceCallback() = object : MidiManager.DeviceCallback() {
        override fun onDeviceAdded(info: MidiDeviceInfo) {
            if (active && selected == null) connect()
        }

        override fun onDeviceRemoved(info: MidiDeviceInfo) {
            if (selected?.info?.id == info.id) {
                disconnect()
                engine.sendKeyboard(byteArrayOf(0xb0.toByte(), 123, 0))
                connect()
            }
        }
    }

    private val bytesCallback = deviceCallback()
    private val umpCallback = deviceCallback()

    fun start() {
        if (manager == null) {
            status = "MIDI service unavailable"
            return
        }
        active = true
        if (Build.VERSION.SDK_INT >= 33) {
            manager.registerDeviceCallback(
                MidiManager.TRANSPORT_UNIVERSAL_MIDI_PACKETS, context.mainExecutor, umpCallback
            )
            manager.registerDeviceCallback(
                MidiManager.TRANSPORT_MIDI_BYTE_STREAM, context.mainExecutor, bytesCallback
            )
        } else {
            manager.registerDeviceCallback(bytesCallback, main)
        }
        connect()
    }

    private fun connect(excluded: Set<Int> = emptySet()) {
        val control = manager ?: return
        val candidates = if (Build.VERSION.SDK_INT >= 33) {
            control.getDevicesForTransport(MidiManager.TRANSPORT_UNIVERSAL_MIDI_PACKETS)
                .map { Endpoint(it, true) } +
                control.getDevicesForTransport(MidiManager.TRANSPORT_MIDI_BYTE_STREAM)
                    .map { Endpoint(it, false) }
        } else {
            control.devices.map { Endpoint(it, false) }
        }
        val controllers = candidates.filter { it.info.type == MidiDeviceInfo.TYPE_USB }
        val endpoint = controllers.firstOrNull {
            it.info.id !in excluded && it.info.outputPortCount > 0
        }
        if (endpoint == null) {
            status = when {
                excluded.isNotEmpty() -> "Could not open USB MIDI port"
                controllers.isNotEmpty() -> "USB MIDI device has no output ports"
                else -> "Connect a controller or choose MIDI in the phone’s USB settings for a computer"
            }
            return
        }
        status = "Opening USB MIDI port"
        selected = endpoint
        control.openDevice(endpoint.info, { opened ->
            if (!active || selected !== endpoint) {
                opened?.close()
                return@openDevice
            }
            // Some controllers put notes on a secondary port. Take the first
            // available output if another app already has the primary one.
            val source = opened?.let { controller ->
                (0 until endpoint.info.outputPortCount).firstNotNullOfOrNull {
                    controller.openOutputPort(it)
                }
            }
            if (source == null) {
                opened?.close()
                selected = null
                status = "USB MIDI unavailable"
                connect(excluded + endpoint.info.id)
                return@openDevice
            }
            device = opened
            synchronized(this) { port = source }
            val transport = if (endpoint.ump) "USB UMP" else "USB MIDI 1"
            val label = endpoint.info.properties.getString(MidiDeviceInfo.PROPERTY_NAME)
                ?: endpoint.info.properties.getString(MidiDeviceInfo.PROPERTY_PRODUCT)
                ?: "Port ${source.portNumber + 1}"
            status = "$transport connected · $label"
            val packets = if (endpoint.ump) UmpStream(engine::sendUmp) else null
            source.connect(object : MidiReceiver() {
                override fun onSend(data: ByteArray, offset: Int, count: Int, timestamp: Long) {
                    // Drain an in-flight delivery before sending all-notes-off on unplug.
                    synchronized(this@UsbMidiInput) {
                        if (port !== source) return
                        val accepted = packets?.receive(data, offset, count)
                            ?: engine.sendMidi(data.copyOfRange(offset, offset + count))
                        status = if (accepted) "$transport received" else "$transport input dropped"
                    }
                }
            })
        }, main)
    }

    private fun disconnect() {
        selected = null
        val previous = synchronized(this) { port.also { port = null } }
        try {
            previous?.close()
        } catch (_: IOException) {
            // Android may already have removed the USB port.
        } finally {
            try {
                device?.close()
            } catch (_: IOException) {
                // A detached device can disappear while closing its port.
            }
            device = null
            status = "USB MIDI disconnected"
        }
    }

    override fun close() {
        if (active) {
            active = false
            manager?.unregisterDeviceCallback(bytesCallback)
            if (Build.VERSION.SDK_INT >= 33) manager?.unregisterDeviceCallback(umpCallback)
            disconnect()
        }
    }
}
