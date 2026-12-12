package com.nihongopen.ink

import kotlin.math.ceil
import kotlin.math.hypot
import kotlin.math.max
import kotlin.math.min

/**
 * Eraser geometry, independent of Android so it can be unit tested.
 * Both functions return the SAME list instance when nothing was erased.
 */
object InkEraser {

    /** Remove every stroke that passes within [r] of (x, y) — including between its sample points. */
    fun <P> eraseStrokes(
        strokes: List<List<P>>, x: Float, y: Float, r: Float,
        px: (P) -> Float, py: (P) -> Float,
    ): List<List<P>> {
        val kept = strokes.filterNot { s -> touches(s, x, y, r, px, py) }
        return if (kept.size == strokes.size) strokes else kept
    }

    /**
     * Remove only the ink under a circular eraser of radius [r]: strokes crossing the circle are
     * split into the pieces that lie outside it. [lerp] makes an intermediate point between two
     * samples (fraction 0..1) so cuts land at the eraser's edge rather than at sparse samples.
     */
    fun <P> eraseArea(
        strokes: List<List<P>>, x: Float, y: Float, r: Float,
        px: (P) -> Float, py: (P) -> Float, lerp: (P, P, Float) -> P,
    ): List<List<P>> {
        var changed = false
        val out = ArrayList<List<P>>(strokes.size + 2)
        val step = max(r * 0.35f, 0.5f)
        for (s in strokes) {
            if (!touches(s, x, y, r, px, py)) { out += s; continue }
            changed = true
            // Densify only the segments near the eraser, then keep runs of points outside it.
            var run = ArrayList<P>()
            fun flush() { if (run.size >= 2) out += run; run = ArrayList() }
            fun visit(p: P) {
                if (hypot(px(p) - x, py(p) - y) < r) flush() else run += p
            }
            visit(s[0])
            for (i in 1 until s.size) {
                val a = s[i - 1]; val b = s[i]
                if (segDist(px(a), py(a), px(b), py(b), x, y) < r + step) {
                    val n = ceil(hypot(px(b) - px(a), py(b) - py(a)) / step).toInt().coerceAtLeast(1)
                    for (k in 1 until n) visit(lerp(a, b, k.toFloat() / n))
                }
                visit(b)
            }
            flush()
        }
        return if (changed) out else strokes
    }

    private fun <P> touches(s: List<P>, x: Float, y: Float, r: Float, px: (P) -> Float, py: (P) -> Float): Boolean {
        if (s.isEmpty()) return false
        if (s.size == 1) return hypot(px(s[0]) - x, py(s[0]) - y) < r
        for (i in 1 until s.size) {
            if (segDist(px(s[i - 1]), py(s[i - 1]), px(s[i]), py(s[i]), x, y) < r) return true
        }
        return false
    }

    /** Distance from point (x, y) to segment a–b. */
    fun segDist(ax: Float, ay: Float, bx: Float, by: Float, x: Float, y: Float): Float {
        val dx = bx - ax; val dy = by - ay
        val len2 = dx * dx + dy * dy
        val t = if (len2 == 0f) 0f else min(1f, max(0f, ((x - ax) * dx + (y - ay) * dy) / len2))
        return hypot(ax + t * dx - x, ay + t * dy - y)
    }
}
