package com.icalchemy.rpdsp.sample

import android.annotation.SuppressLint
import android.content.Context
import android.graphics.Canvas
import android.graphics.Paint
import android.view.MotionEvent
import android.widget.SeekBar
import kotlin.math.pow
import kotlin.math.roundToInt

/** Expose a standard adjustable control to accessibility services and keyboards. */
class CutoffKnob(context: Context) : SeekBar(context) {
    private val stroke = Paint(Paint.ANTI_ALIAS_FLAG).apply {
        strokeWidth = 6 * resources.displayMetrics.density
        strokeCap = Paint.Cap.ROUND
        style = Paint.Style.STROKE
    }
    private var touchY = 0f
    private var initialProgress = 0

    val cutoffHz: Int
        get() = (80.0 * 175.0.pow(progress.toDouble() / max)).roundToInt()

    init {
        contentDescription = "Filter cutoff"
        max = 1000
        progress = 623
        keyProgressIncrement = 20
    }

    override fun onDraw(canvas: Canvas) {
        val inset = stroke.strokeWidth
        val radius = width / 2f - inset
        val angle = 270f * progress / max
        stroke.color = 0xff404655.toInt()
        canvas.drawArc(inset, inset, width - inset, height - inset, 135f, 270f, false, stroke)
        stroke.color = 0xff72e6bd.toInt()
        canvas.drawArc(inset, inset, width - inset, height - inset, 135f, angle, false, stroke)
        canvas.save()
        canvas.rotate(135f + angle, width / 2f, height / 2f)
        canvas.drawLine(width / 2f + radius / 2, height / 2f, width - 2 * inset, height / 2f, stroke)
        canvas.restore()
    }

    @SuppressLint("ClickableViewAccessibility")
    override fun onTouchEvent(event: MotionEvent): Boolean {
        when (event.actionMasked) {
            MotionEvent.ACTION_DOWN -> {
                parent.requestDisallowInterceptTouchEvent(true)
                touchY = event.y
                initialProgress = progress
            }
            MotionEvent.ACTION_MOVE -> {
                progress = initialProgress + ((touchY - event.y) * max / height).roundToInt()
            }
            MotionEvent.ACTION_UP, MotionEvent.ACTION_CANCEL -> {
                parent.requestDisallowInterceptTouchEvent(false)
                if (event.actionMasked == MotionEvent.ACTION_UP) performClick()
            }
        }
        return true
    }
}
