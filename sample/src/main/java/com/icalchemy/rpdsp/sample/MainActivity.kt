package com.icalchemy.rpdsp.sample

import android.app.Activity
import android.os.Bundle
import android.view.Gravity
import android.view.ViewGroup.LayoutParams.MATCH_PARENT
import android.view.ViewGroup.LayoutParams.WRAP_CONTENT
import android.widget.Button
import android.widget.LinearLayout
import android.widget.ProgressBar
import android.widget.ScrollView
import android.widget.SeekBar
import android.widget.TextView
import com.icalchemy.rpdsp.RpDspEngine
import kotlin.math.roundToInt

class MainActivity : Activity() {
    private val engine = RpDspEngine()
    private var playing = false
    private lateinit var toggle: Button
    private lateinit var knob: CutoffKnob
    private lateinit var meter: ProgressBar
    private lateinit var status: TextView
    private lateinit var midiStatus: TextView
    private var usb: UsbMidiInput? = null
    private var checkStarted = 0L
    private var initialXruns = 0L
    private var lastUpdate = 0L

    private val refresh = object : Runnable {
        override fun run() {
            val levels = engine.getLevels()
            val now = android.os.SystemClock.elapsedRealtime()
            if (now - lastUpdate >= 1000) {
                lastUpdate = now
                val stats = engine.getStats()
                val elapsed = (now - checkStarted) / 1000
                val checking = checkStarted != 0L
                if (checking && elapsed >= 300) {
                    engine.sendKeyboard(byteArrayOf(0x80.toByte(), 60, 0))
                    checkStarted = 0L
                    android.util.Log.i("rpDSPCheck", "Completed 300 s: ${stats.contentToString()}")
                }
                val xruns = if (stats[2] < 0) "n/a" else (stats[2] - initialXruns).toString()
                val latency = if (stats[4] < 0) "n/a" else "${stats[4] / 1000f} ms"
                val check = if (checking) "   ${elapsed.coerceAtMost(300)}/300 s" else ""
                status.text = "${stats[0]} Hz   ·   ${stats[1]} frames   ·   $latency\n" +
                    "Xruns  $xruns   ·   Restarts  ${stats[6]}$check"
            }
            meter.progress = (1000 * maxOf(levels[0], levels[2])).roundToInt()
            if (midiStatus.text != usb?.status) midiStatus.text = usb?.status
            meter.postDelayed(this, 40)
        }
    }

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        val panel = LinearLayout(this).apply {
            orientation = LinearLayout.VERTICAL
            gravity = Gravity.CENTER
            setPadding(dp(24), dp(24), dp(24), dp(24))
        }
        setContentView(ScrollView(this).apply {
            isFillViewport = true
            setOnApplyWindowInsetsListener { view, insets ->
                val bars = insets.systemWindowInsets
                view.setPadding(bars.left, bars.top, bars.right, bars.bottom)
                insets
            }
            addView(panel)
        })

        toggle = Button(this).apply {
            text = "Start"
            setOnClickListener { if (playing) stopAudio() else startAudio() }
            // Long press starts the five-minute listening check at low velocity.
            setOnLongClickListener {
                if (!playing) {
                    startAudio()
                    if (playing && engine.sendKeyboard(byteArrayOf(0x90.toByte(), 60, 24))) {
                        checkStarted = android.os.SystemClock.elapsedRealtime()
                    }
                }
                true
            }
        }
        panel.addView(toggle, MATCH_PARENT, WRAP_CONTENT)
        status = TextView(this).apply { gravity = Gravity.CENTER }
        panel.addView(status)
        meter = ProgressBar(this, null, android.R.attr.progressBarStyleHorizontal).apply {
            max = 1000
            contentDescription = "Output peak"
        }
        panel.addView(meter, MATCH_PARENT, dp(36))

        val label = TextView(this).apply { textSize = 18f }
        knob = CutoffKnob(this)
        panel.addView(knob, dp(128), dp(128))
        panel.addView(label)
        fun updateCutoff() {
            label.text = "Cutoff  ${knob.cutoffHz} Hz"
            if (playing) engine.setParam(0, knob.cutoffHz.toFloat())
        }
        updateCutoff()
        knob.setOnSeekBarChangeListener(object : SeekBar.OnSeekBarChangeListener {
            override fun onProgressChanged(bar: SeekBar, value: Int, fromUser: Boolean) = updateCutoff()
            override fun onStartTrackingTouch(bar: SeekBar) {}
            override fun onStopTrackingTouch(bar: SeekBar) {}
        })

        midiStatus = TextView(this).apply {
            text = "Audio stopped"
            gravity = Gravity.CENTER
            minLines = 2
        }
        panel.addView(midiStatus)
        panel.addView(Piano(this) { if (playing) engine.sendKeyboard(it) }, MATCH_PARENT, dp(160))
    }

    private fun startAudio() {
        if (!engine.start()) {
            status.text = "Audio stream failed to open"
            return
        }
        playing = true
        toggle.keepScreenOn = true
        toggle.text = "Stop"
        engine.setParam(0, knob.cutoffHz.toFloat())
        val stats = engine.getStats()
        initialXruns = stats[2]
        lastUpdate = 0L
        usb = UsbMidiInput(this, engine).apply { start() }
        meter.post(refresh)
    }

    private fun stopAudio() {
        if (!playing) return
        playing = false
        toggle.keepScreenOn = false
        checkStarted = 0L
        meter.removeCallbacks(refresh)
        usb?.close()
        usb = null
        midiStatus.text = "Audio stopped"
        engine.stop()
        toggle.text = "Start"
        meter.progress = 0
        status.text = ""
    }

    override fun onStop() {
        stopAudio()
        super.onStop()
    }

    override fun onDestroy() {
        engine.close()
        super.onDestroy()
    }

    private fun dp(value: Int) = (value * resources.displayMetrics.density).roundToInt()
}
