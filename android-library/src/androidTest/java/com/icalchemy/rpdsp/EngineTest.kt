package com.icalchemy.rpdsp

import android.os.SystemClock
import org.junit.Assert.assertTrue
import org.junit.Test

class EngineTest {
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
