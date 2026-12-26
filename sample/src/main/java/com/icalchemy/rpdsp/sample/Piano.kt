package com.icalchemy.rpdsp.sample

import android.content.Context
import android.content.res.ColorStateList
import android.graphics.Color
import android.view.MotionEvent
import android.widget.Button
import android.widget.FrameLayout

/** A single octave. Release notes on pointer cancellation as well as finger lift. */
class Piano(context: Context, private val send: (ByteArray) -> Unit) : FrameLayout(context) {
    private val notes = listOf(0, 2, 4, 5, 7, 9, 11, 1, 3, 6, 8, 10)

    init {
        for ((index, note) in notes.withIndex()) {
            val black = index >= 7
            addView(object : Button(context) {
                // ScrollView normally delays the pressed state to detect scrolling.
                // Deliver note-on at touch-down and let other keys take other fingers.
                override fun onTouchEvent(event: MotionEvent): Boolean {
                    when (event.actionMasked) {
                        MotionEvent.ACTION_DOWN -> {
                            parent.requestDisallowInterceptTouchEvent(true)
                            isPressed = true
                        }
                        MotionEvent.ACTION_UP -> {
                            isPressed = false
                            performClick()
                        }
                        MotionEvent.ACTION_CANCEL -> isPressed = false
                    }
                    return true
                }

                override fun setPressed(pressed: Boolean) {
                    if (pressed != isPressed) {
                        val status = if (pressed) 0x90 else 0x80
                        send(byteArrayOf(status.toByte(), (60 + note).toByte(), 96))
                    }
                    super.setPressed(pressed)
                }
            }.apply {
                contentDescription = "MIDI note ${60 + note}"
                backgroundTintList = ColorStateList(
                    arrayOf(intArrayOf(android.R.attr.state_pressed), intArrayOf()),
                    intArrayOf(0xff72e6bd.toInt(), if (black) Color.BLACK else Color.WHITE)
                )
                stateListAnimator = null
            })
        }
    }

    override fun onLayout(changed: Boolean, left: Int, top: Int, right: Int, bottom: Int) {
        for (i in 0 until 7) {
            getChildAt(i).layout(i * width / 7, 0, (i + 1) * width / 7, height)
        }
        val half = width / 21
        for ((i, gap) in listOf(1, 2, 4, 5, 6).withIndex()) {
            val x = gap * width / 7
            getChildAt(7 + i).layout(x - half, 0, x + half, height * 3 / 5)
        }
    }
}
