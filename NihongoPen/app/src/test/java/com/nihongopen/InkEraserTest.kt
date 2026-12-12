package com.nihongopen

import com.nihongopen.ink.InkEraser
import org.junit.Assert.assertEquals
import org.junit.Assert.assertSame
import org.junit.Assert.assertTrue
import org.junit.Test
import kotlin.math.hypot

class InkEraserTest {
    private data class P(val x: Float, val y: Float)
    private val px: (P) -> Float = { it.x }
    private val py: (P) -> Float = { it.y }
    private val lerp: (P, P, Float) -> P = { a, b, f -> P(a.x + (b.x - a.x) * f, a.y + (b.y - a.y) * f) }

    /** A horizontal line from x=0 to x=100 at y=0 with only two samples (sparse, like a fast stroke). */
    private val line = listOf(P(0f, 0f), P(100f, 0f))
    private val other = listOf(P(0f, 50f), P(100f, 50f))

    @Test fun strokeEraserHitsBetweenSamples() {
        val out = InkEraser.eraseStrokes(listOf(line, other), 50f, 3f, 5f, px, py)
        assertEquals(listOf(other), out)
    }

    @Test fun nothingErasedReturnsSameList() {
        val strokes = listOf(line, other)
        assertSame(strokes, InkEraser.eraseStrokes(strokes, 50f, 25f, 5f, px, py))
        assertSame(strokes, InkEraser.eraseArea(strokes, 50f, 25f, 5f, px, py, lerp))
    }

    @Test fun preciseEraserSplitsStrokeInTwo() {
        val out = InkEraser.eraseArea(listOf(line, other), 50f, 0f, 10f, px, py, lerp)
        assertEquals(3, out.size)
        assertSame(other, out[2])
        val (left, right) = out
        // Pieces end near the eraser edge, and nothing remains inside the circle
        assertTrue(left.last().x in 35f..40f)
        assertTrue(right.first().x in 60f..65f)
        assertEquals(0f, left.first().x); assertEquals(100f, right.last().x)
        out.flatten().forEach { assertTrue(hypot(it.x - 50f, it.y) >= 10f) }
    }

    @Test fun preciseEraserAtEndTrimsOnly() {
        val out = InkEraser.eraseArea(listOf(line), 0f, 0f, 10f, px, py, lerp)
        assertEquals(1, out.size)
        assertTrue(out[0].first().x >= 10f)
    }

    @Test fun preciseEraserRemovesSmallStrokeEntirely() {
        val dot = listOf(P(50f, 50f), P(51f, 50f))
        assertEquals(emptyList<List<P>>(), InkEraser.eraseArea(listOf(dot), 50f, 50f, 10f, px, py, lerp))
    }

    @Test fun segDist() {
        assertEquals(5f, InkEraser.segDist(0f, 0f, 10f, 0f, 5f, 5f), 1e-4f)
        assertEquals(5f, InkEraser.segDist(0f, 0f, 10f, 0f, 15f, 0f), 1e-4f)
    }
}
