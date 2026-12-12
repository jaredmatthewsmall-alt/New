package com.hangulpen.ink

import com.hangulpen.data.Hangul
import com.hangulpen.data.StrokeData
import java.text.Normalizer
import kotlin.math.abs
import kotlin.math.hypot
import kotlin.math.max

enum class Strictness(val label: String, val description: String) {
    RELAXED("Relaxed", "Accepts close guesses; no stroke checks"),
    STANDARD("Standard", "Checks stroke count & order; one syllable per box"),
    STRICT("Strict", "Also checks stroke direction & placement; no overrides"),
}

/** A practice cell in view coordinates. */
data class Cell(val left: Float, val top: Float, val size: Float) {
    val right get() = left + size
    val bottom get() = top + size
}

/** [retry] = the attempt couldn't be graded fairly (layout problem / nothing recognized). */
data class CheckResult(val ok: Boolean, val message: String, val readAs: String? = null, val retry: Boolean = false)

/**
 * Grades handwriting by combining the recognizer's answer with structural checks
 * on the raw strokes (how many, in what order, which direction, which box).
 */
object WritingChecker {

    /** Letters with more than one accepted stroke count (handwriting vs. print conventions). */
    private val altCounts = mapOf(
        "ㅈ" to setOf(2, 3),
        "ㅊ" to setOf(3, 4),
        "ㅉ" to setOf(4, 5, 6),
    )

    fun evaluate(
        target: String,
        candidates: List<String>,
        strokes: List<List<Pair<Float, Float>>>,
        cells: List<Cell>,
        level: Strictness,
    ): CheckResult {
        if (strokes.isEmpty()) return CheckResult(false, "Write something first", retry = true)
        val top = candidates.firstOrNull()
        val isJamo = Hangul.find(target) != null

        // 1) Structure: does each box hold its own syllable?
        if (level != Strictness.RELAXED && cells.size > 1) {
            boxProblem(strokes, cells)?.let { return CheckResult(false, it, top, retry = true) }
        }

        // 2) Stroke count / order / direction for single letters
        if (level != Strictness.RELAXED && isJamo && cells.isNotEmpty()) {
            strokeProblem(target, strokes, level)?.let { return CheckResult(false, it, top) }
        }

        // 3) Recognition: how many of the recognizer's guesses we accept
        val topN = when {
            level == Strictness.RELAXED -> 5
            level == Strictness.STANDARD && isJamo -> 2   // shape already verified above
            else -> 1
        }
        if (candidates.isEmpty()) return CheckResult(false, "Couldn't read that — try again", retry = true)
        if (!matches(candidates, target, topN)) {
            return CheckResult(false, "I read “$top” — try again", top)
        }
        return CheckResult(true, "정답! Correct", top)
    }

    fun norm(s: String) = Normalizer.normalize(s, Normalizer.Form.NFKC)
        .filterNot { it.isWhitespace() || it == '.' || it == '?' || it == '!' || it == ',' }

    fun matches(candidates: List<String>, target: String, topN: Int): Boolean {
        val t = norm(target)
        return candidates.take(topN).any { norm(it) == t }
    }

    // ------------------------------------------------------------------ structure checks

    private fun boxProblem(strokes: List<List<Pair<Float, Float>>>, cells: List<Cell>): String? {
        val perCell = IntArray(cells.size)
        for (s in strokes) {
            val minX = s.minOf { it.first }; val maxX = s.maxOf { it.first }
            val cx = (minX + maxX) / 2f
            val idx = cells.indexOfFirst { cx >= it.left && cx < it.right }
                .let { if (it < 0) (if (cx < cells.first().left) 0 else cells.lastIndex) else it }
            // A single stroke stretching across most of two boxes means syllables are run together
            if (maxX - minX > cells[idx].size * 1.25f) return "Keep each syllable inside its own box"
            perCell[idx]++
        }
        val empty = perCell.indexOfFirst { it == 0 }
        if (empty >= 0) return "Box ${empty + 1} is empty — write one syllable per box"
        return null
    }

    private fun strokeProblem(target: String, strokes: List<List<Pair<Float, Float>>>, level: Strictness): String? {
        val expected = StrokeData.strokesFor(target) ?: return null
        val n = strokes.size
        val allowed = altCounts[target] ?: setOf(expected.size)
        if (n !in allowed) {
            val want = allowed.sorted().joinToString(" or ")
            return "$target is written with $want stroke${if (allowed.max() > 1) "s" else ""} — you used $n"
        }
        if (n != expected.size) return null   // accepted alternate form: count only

        // Normalize both drawings to their own bounding boxes so size/position don't matter.
        val user = normalize(strokes)
        val exp = normalize(expected.map { s -> s.map { it.x to it.y } })
        val thr = if (level == Strictness.STRICT) 0.32f else 0.45f

        for (i in 0 until n) {
            val us = user[i].first(); val ue = user[i].last()
            val es = exp[i].first(); val ee = exp[i].last()
            val forward = d(us, es) + d(ue, ee)
            val backward = d(us, ee) + d(ue, es)
            val closed = d(es, ee) < 0.1f

            // Out of order: this stroke matches a different expected stroke much better.
            val best = exp.indices.minBy { j -> d(us, exp[j].first()) + d(ue, exp[j].last()) }
            val bestCost = d(us, exp[best].first()) + d(ue, exp[best].last())
            if (best != i && bestCost + 0.25f < forward) {
                return "Stroke order: your stroke ${i + 1} should be stroke ${best + 1} — follow the numbers"
            }
            if (!closed && backward + 0.15f < forward && forward > thr) {
                return "Stroke ${i + 1} is drawn backwards — start at the numbered dot"
            }
            if (level == Strictness.STRICT) {
                if (!closed && forward > thr * 1.6f) return "Stroke ${i + 1} is in the wrong place or shape"
                if (closed && user[i].size > 6) {
                    val su = signedArea(user[i]); val se = signedArea(exp[i])
                    if (abs(su) > 0.01f && su * se < 0) return "Draw the circle counter-clockwise, starting at the top"
                }
            }
        }

        // Whole-path shape: catches extra hooks, tails and wrong bends that endpoints alone miss.
        val maxAllowed = if (level == Strictness.STRICT) SHAPE_MAX_STRICT else SHAPE_MAX_STANDARD
        val meanAllowed = if (level == Strictness.STRICT) SHAPE_MEAN_STRICT else SHAPE_MEAN_STANDARD
        shapeDeviation(strokes, expected.map { s -> s.map { it.x to it.y } }).forEachIndexed { i, (mean, worst) ->
            if (worst > maxAllowed || mean > meanAllowed) {
                return if (n == 1) "The shape of $target isn't quite right — compare it with the guide"
                else "Stroke ${i + 1} has the wrong shape — compare it with the guide"
            }
        }
        return null
    }

    /** For each stroke: (mean, max) distance between user and reference paths, in letter-size units. */
    fun shapeDeviation(
        user: List<List<Pair<Float, Float>>>,
        reference: List<List<Pair<Float, Float>>>,
    ): List<Pair<Float, Float>> {
        // Each stroke in its own frame: placement is checked elsewhere, this is purely shape.
        val u = user.map { resample(normalizeStroke(it)) }
        val r = reference.map { resample(normalizeStroke(it)) }
        val letterSize = extent(user.flatten())
        return u.indices.map { i ->
            // Short ticks (top of ㅊ/ㅎ) have no shape to speak of; their placement is checked elsewhere.
            if (extent(user[i]) < letterSize * 0.22f) return@map 0f to 0f
            val closed = d(reference[i].first(), reference[i].last()) < 1e-3f
            val options = if (closed) {
                // A circle may start anywhere and go either way (direction is checked separately in Strict).
                (0 until RESAMPLE step 2).flatMap { k ->
                    val shifted = r[i].drop(k) + r[i].take(k)
                    listOf(shifted, shifted.reversed())
                }
            } else listOf(r[i])
            options.map { ref ->
                val ds = u[i].indices.map { j -> d(u[i][j], ref[j]) }
                ds.average().toFloat() to ds.max()
            }.minBy { it.first }
        }
    }

    /**
     * Fit a stroke into a unit frame. Axes scale independently (so a slightly wider or taller
     * stroke is fine), but a thin axis is never blown up past ~3x, so straight lines stay straight.
     */
    private fun normalizeStroke(s: List<Pair<Float, Float>>): List<Pair<Float, Float>> {
        val minX = s.minOf { it.first }; val maxX = s.maxOf { it.first }
        val minY = s.minOf { it.second }; val maxY = s.maxOf { it.second }
        val big = max(maxX - minX, maxY - minY).coerceAtLeast(1e-3f)
        val w = max(maxX - minX, big * 0.35f)
        val h = max(maxY - minY, big * 0.35f)
        val cx = (minX + maxX) / 2f; val cy = (minY + maxY) / 2f
        return s.map { ((it.first - cx) / w) to ((it.second - cy) / h) }
    }

    private fun extent(p: List<Pair<Float, Float>>) =
        max(p.maxOf { it.first } - p.minOf { it.first }, p.maxOf { it.second } - p.minOf { it.second })

    /** Resample a polyline to [RESAMPLE] points evenly spaced by arc length. */
    private fun resample(s: List<Pair<Float, Float>>): List<Pair<Float, Float>> {
        if (s.size < 2) return List(RESAMPLE) { s.first() }
        val cum = FloatArray(s.size)
        for (i in 1 until s.size) cum[i] = cum[i - 1] + d(s[i - 1], s[i])
        val total = cum.last().coerceAtLeast(1e-6f)
        var seg = 1
        return (0 until RESAMPLE).map { k ->
            val t = total * k / (RESAMPLE - 1)
            while (seg < s.lastIndex && cum[seg] < t) seg++
            val a = s[seg - 1]; val b = s[seg]
            val len = (cum[seg] - cum[seg - 1]).coerceAtLeast(1e-6f)
            val f = ((t - cum[seg - 1]) / len).coerceIn(0f, 1f)
            (a.first + (b.first - a.first) * f) to (a.second + (b.second - a.second) * f)
        }
    }

    private const val RESAMPLE = 32
    // Calibrated in WritingCheckerTest: natural variation passes, extra hooks/tails fail.
    private const val SHAPE_MAX_STANDARD = 0.30f
    private const val SHAPE_MEAN_STANDARD = 0.14f
    private const val SHAPE_MAX_STRICT = 0.24f
    private const val SHAPE_MEAN_STRICT = 0.11f

    private fun normalize(strokes: List<List<Pair<Float, Float>>>): List<List<Pair<Float, Float>>> {
        val pts = strokes.flatten()
        val minX = pts.minOf { it.first }; val maxX = pts.maxOf { it.first }
        val minY = pts.minOf { it.second }; val maxY = pts.maxOf { it.second }
        val scale = max(max(maxX - minX, maxY - minY), 1e-3f)
        val cx = (minX + maxX) / 2f; val cy = (minY + maxY) / 2f
        return strokes.map { s -> s.map { ((it.first - cx) / scale) to ((it.second - cy) / scale) } }
    }

    private fun d(a: Pair<Float, Float>, b: Pair<Float, Float>) = hypot(a.first - b.first, a.second - b.second)

    private fun signedArea(s: List<Pair<Float, Float>>): Float {
        var a = 0f
        for (i in s.indices) {
            val p = s[i]; val q = s[(i + 1) % s.size]
            a += p.first * q.second - q.first * p.second
        }
        return a / 2f
    }
}
