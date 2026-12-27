package com.icalchemy.rpdsp

import android.os.SystemClock
import org.junit.Assert.assertTrue
import org.junit.Test

class EngineTest {
    @Test fun sampleKeyboardReachesNativeGraph() {
        RpDspEngine().use { engine ->
            assertTrue(engine.start())
            assertTrue(engine.sendKeyboard(byteArrayOf(0x90.toByte(), 60, 24)))
            SystemClock.sleep(250)
            assertTrue(engine.getLevels()[0] > 0f)
            assertTrue(engine.sendKeyboard(byteArrayOf(0x80.toByte(), 60, 0)))
            SystemClock.sleep(250)
            assertTrue(engine.getLevels().all { it < 0.0001f })
            assertTrue(engine.getStats()[5] == 0L)
        }
    }

    @Test fun midiAndUmpDriveTheSameGraph() {
        RpDspEngine().use { engine ->
            assertTrue(engine.start())
            assertTrue(engine.sendMidi(byteArrayOf(0x90.toByte(), 60, 32)))
            SystemClock.sleep(250)
            assertTrue(engine.getLevels()[0] > 0f)
            assertTrue(engine.getStats()[5] == 1L)
            assertTrue(engine.sendUmp(intArrayOf(0x40803c00, 0)))
            SystemClock.sleep(250)
            assertTrue(engine.getLevels().all { it < 0.0001f })
            assertTrue(engine.getStats()[5] == 3L)
        }
    }

    @Test fun opensAtNativeRateAndRestarts() {
        RpDspEngine().use { engine ->
            repeat(2) {
                assertTrue(engine.start())
                assertTrue(engine.setParam(0, 1200f))
                SystemClock.sleep(500)
                val stats = engine.getStats()
                assertTrue(stats[0] > 0 && stats[1] > 0 && stats[3] > 0)
                assertTrue(engine.getLevels().all { it.isFinite() })
                engine.stop()
                assertTrue(engine.getLevels().all { it == 0f })
            }
        }
    }
}
