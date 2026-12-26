package com.icalchemy.rpdsp.sample

import android.content.Context
import android.media.midi.MidiDevice
import android.media.midi.MidiDeviceInfo
import android.media.midi.MidiManager
import android.media.midi.MidiOutputPort
import android.media.midi.MidiReceiver
import android.os.Handler
import android.os.Looper
import com.icalchemy.rpdsp.RpDspEngine
import java.io.IOException

/** Follow the first USB controller with an output port for one audio session. */
@Suppress("DEPRECATION")
class UsbMidiInput(context: Context, private val engine: RpDspEngine) : AutoCloseable {
    private val manager = context.getSystemService(MidiManager::class.java)
    private val main = Handler(Looper.getMainLooper())
    private var active = false
    private var selected: MidiDeviceInfo? = null
    private var device: MidiDevice? = null
    private var port: MidiOutputPort? = null
    @Volatile var status = "USB MIDI disconnected"
        private set

    private val callback = object : MidiManager.DeviceCallback() {
        override fun onDeviceAdded(info: MidiDeviceInfo) {
            if (active && selected == null) connect()
        }

        override fun onDeviceRemoved(info: MidiDeviceInfo) {
            if (selected?.id == info.id) {
                disconnect()
                engine.sendMidi(byteArrayOf(0xb0.toByte(), 123, 0))
                connect()
            }
        }
    }

    fun start() {
        if (manager == null) {
            status = "MIDI service unavailable"
            return
        }
        active = true
        manager.registerDeviceCallback(callback, main)
        connect()
    }

    private fun connect() {
        val control = manager ?: return
        val info = control.devices.firstOrNull {
            it.type == MidiDeviceInfo.TYPE_USB && it.outputPortCount > 0
        } ?: return
        selected = info
        control.openDevice(info, { opened ->
            if (!active || selected != info) {
                opened?.close()
                return@openDevice
            }
            val source = opened?.openOutputPort(0)
            if (source == null) {
                opened?.close()
                selected = null
                status = "USB MIDI unavailable"
                return@openDevice
            }
            device = opened
            synchronized(this) { port = source }
            status = "USB MIDI 1 connected"
            source.connect(object : MidiReceiver() {
                override fun onSend(data: ByteArray, offset: Int, count: Int, timestamp: Long) {
                    // Drain an in-flight delivery before sending all-notes-off on unplug.
                    synchronized(this@UsbMidiInput) {
                        if (port !== source) return
                        val bytes = data.copyOfRange(offset, offset + count)
                        status = if (engine.sendMidi(bytes)) "USB MIDI 1 received" else "USB MIDI input dropped"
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
            device?.close()
            device = null
            status = "USB MIDI disconnected"
        }
    }

    override fun close() {
        if (active) {
            active = false
            manager?.unregisterDeviceCallback(callback)
            disconnect()
        }
    }
}
