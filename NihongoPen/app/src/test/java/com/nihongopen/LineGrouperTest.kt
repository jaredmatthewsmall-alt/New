package com.nihongopen

import com.nihongopen.ink.LineGrouper
import org.junit.Assert.assertEquals
import org.junit.Test
import kotlin.random.Random

class LineGrouperTest {
    private val sp = 128f   // 64dp at density 2

    /** Simulate syllables written along a line whose centre is at [center]: short and tall strokes, some jitter. */
    private fun line(center: Float, syllables: Int, rnd: Random): List<Pair<Float, Float>> = (0 until syllables).flatMap {
        val size = sp * (0.55f + rnd.nextFloat() * 0.2f)
        val top = center - size / 2 + (rnd.nextFloat() - 0.5f) * sp * 0.15f
        listOf(
            top to top + size * 0.15f,                 // a tick at the top (like the dot of ネ)
            top + size * 0.2f to top + size * 0.3f,    // a horizontal bar
            top to top + size,                         // a full-height vertical (like 丨)
            top + size * 0.7f to top + size,           // something at the bottom (like a final consonant)
        )
    }

    @Test fun betweenTheRules() {
        val rnd = Random(1)
        val spans = line(sp * 1.5f, 6, rnd) + line(sp * 2.5f, 4, rnd) + line(sp * 3.5f, 5, rnd)
        val g = LineGrouper.group(spans, sp)
        assertEquals(listOf(24, 16, 20), g.map { it.size })
    }

    @Test fun onTopOfTheRules() {
        val rnd = Random(2)
        val spans = line(sp * 1f, 5, rnd) + line(sp * 2f, 5, rnd)
        assertEquals(listOf(20, 20), LineGrouper.group(spans, sp).map { it.size })
    }

    @Test fun skippedLineAndWritingOrderKept() {
        val rnd = Random(3)
        // Second line written first, then the top line: output is top-to-bottom, indices sorted
        val spans = line(sp * 4.5f, 3, rnd) + line(sp * 1.5f, 3, rnd)
        val g = LineGrouper.group(spans, sp)
        assertEquals((12 until 24).toList(), g[0])
        assertEquals((0 until 12).toList(), g[1])
    }

    @Test fun manyRandomPages() {
        for (seed in 1..200) {
            val rnd = Random(seed)
            val offset = rnd.nextFloat()          // anywhere between "between rules" and "on the rules"
            val counts = List(1 + rnd.nextInt(6)) { 1 + rnd.nextInt(8) }
            val spans = counts.flatMapIndexed { i, n -> line(sp * (1 + i + offset), n, rnd) }
            assertEquals("seed $seed", counts.map { it * 4 }, LineGrouper.group(spans, sp).map { it.size })
        }
    }
}
