package com.hangulpen

import com.hangulpen.data.Hangul
import com.hangulpen.data.StrokeData
import com.hangulpen.ink.Cell
import com.hangulpen.ink.Strictness
import com.hangulpen.ink.Strictness.RELAXED
import com.hangulpen.ink.Strictness.STANDARD
import com.hangulpen.ink.Strictness.STRICT
import com.hangulpen.ink.WritingChecker
import org.junit.Assert.assertFalse
import org.junit.Assert.assertTrue
import org.junit.Test
import kotlin.random.Random

class WritingCheckerTest {

    private val cell = listOf(Cell(100f, 100f, 400f))

    /** A letter "handwritten" from the reference strokes: moved, resized, stretched and wobbly. */
    private fun write(
        jamo: String, scale: Float = 300f, dx: Float = 150f, dy: Float = 140f,
        stretchX: Float = 1f, seed: Int = 1,
    ): List<List<Pair<Float, Float>>> {
        val rnd = Random(seed)
        return StrokeData.strokesFor(jamo)!!.map { s ->
            s.map { p ->
                (dx + p.x * scale * stretchX + rnd.nextFloat() * 8 - 4) to (dy + p.y * scale + rnd.nextFloat() * 8 - 4)
            }
        }
    }

    private fun check(target: String, strokes: List<List<Pair<Float, Float>>>, level: Strictness, candidates: List<String> = listOf(target), cells: List<Cell> = cell) =
        WritingChecker.evaluate(target, candidates, strokes, cells, level)

    @Test fun everyCorrectlyWrittenLetterPassesStrict() {
        for (j in Hangul.all) for (seed in 1..5) {
            val stretch = listOf(0.8f, 1f, 1.25f)[seed % 3]
            val r = check(j.char, write(j.char, scale = 180f + seed * 40, stretchX = stretch, seed = seed), STRICT)
            assertTrue("${j.char} seed $seed: ${r.message}", r.ok)
        }
    }

    @Test fun wrongStrokeCountFails() {
        val r = check("ㅎ", write("ㅎ").drop(1), STANDARD)
        assertFalse(r.ok); assertTrue(r.message, "3 strokes" in r.message)
        assertTrue(check("ㅎ", write("ㅎ").drop(1), RELAXED).ok)
    }

    @Test fun alternateStrokeCountsAccepted() {
        // ㅈ is commonly written in 2 or 3 strokes
        val three = write("ㅈ").let { listOf(it[0].take(2), it[0].drop(1), it[1]) }
        assertTrue(check("ㅈ", three, STANDARD).ok)
    }

    @Test fun strokeOrderEnforced() {
        val swapped = write("ㅏ").reversed()           // short bar before the long vertical
        val r = check("ㅏ", swapped, STANDARD)
        assertFalse(r.ok); assertTrue(r.message, "order" in r.message.lowercase())
        val ㅂ = write("ㅂ").let { listOf(it[2], it[0], it[1], it[3]) }
        assertFalse(check("ㅂ", ㅂ, STANDARD).ok)
    }

    @Test fun backwardsStrokeFails() {
        val r = check("ㅡ", write("ㅡ").map { it.reversed() }, STANDARD)
        assertFalse(r.ok); assertTrue(r.message, "backwards" in r.message)
        val ㄴ = write("ㄴ").map { it.reversed() }
        assertFalse(check("ㄴ", ㄴ, STANDARD).ok)
    }

    @Test fun circleDirectionOnlyInStrict() {
        val clockwise = write("ㅇ").map { it.reversed() }
        assertTrue(check("ㅇ", clockwise, STANDARD).ok)
        assertFalse(check("ㅇ", clockwise, STRICT).ok)
    }

    @Test fun recognitionRankDependsOnLevel() {
        val strokes = write("ㅎ")
        val secondGuess = listOf("흐", "ㅎ")
        assertTrue(check("ㅎ", strokes, STANDARD, secondGuess).ok)   // shape verified → top 2
        assertFalse(check("ㅎ", strokes, STRICT, secondGuess).ok)    // must be the top guess
        val word = listOf(listOf(150f to 150f, 300f to 300f))
        assertFalse(check("한", word, STANDARD, listOf("항", "한")).ok)
        assertTrue(check("한", word, RELAXED, listOf("항", "한")).ok)
        assertTrue(check("한", word, STANDARD, listOf("한", "항")).ok)
    }

    @Test fun oneSyllablePerBox() {
        val cells = listOf(Cell(0f, 0f, 200f), Cell(200f, 0f, 200f))
        val bothInFirst = listOf(listOf(20f to 50f, 90f to 50f), listOf(110f to 50f, 180f to 60f))
        val r = check("한국", bothInFirst, STANDARD, listOf("한국"), cells)
        assertFalse(r.ok); assertTrue(r.retry)
        val oneEach = listOf(listOf(20f to 50f, 150f to 50f), listOf(220f to 50f, 350f to 60f))
        assertTrue(check("한국", oneEach, STANDARD, listOf("한 국"), cells).ok)
        assertTrue(check("한국", bothInFirst, RELAXED, listOf("한국"), cells).ok)
    }

    @Test fun jamoFormsAreEquivalent() {
        assertTrue(WritingChecker.matches(listOf("ᄀ"), "ㄱ", 1))
    }

    // ---------------------------------------------------------------- shape checks

    /** Natural handwriting: each stroke shifted/resized a little, with a smooth wobble. */
    private fun natural(jamo: String, seed: Int, amount: Float = 1f): List<List<Pair<Float, Float>>> {
        val rnd = Random(seed)
        fun r(m: Float) = (rnd.nextFloat() * 2 - 1) * m * amount
        val size = 300f
        return StrokeData.strokesFor(jamo)!!.map { s ->
            val cx = s.map { it.x }.average().toFloat(); val cy = s.map { it.y }.average().toFloat()
            val sc = 1f + r(0.12f); val ox = r(0.05f); val oy = r(0.05f)
            val phase = rnd.nextFloat() * 6f; val wob = r(0.015f)
            // densify so the wobble applies along the stroke
            val dense = s.zipWithNext().flatMap { (a, b) -> (0 until 8).map { k -> val t = k / 8f; (a.x + (b.x - a.x) * t) to (a.y + (b.y - a.y) * t) } } +
                listOf(s.last().x to s.last().y)
            dense.mapIndexed { k, (x, y) ->
                val nx = cx + (x - cx) * sc + ox + wob * kotlin.math.sin(phase + k * 0.4f)
                val ny = cy + (y - cy) * sc + oy + wob * kotlin.math.cos(phase + k * 0.4f)
                (100 + nx * size) to (100 + ny * size)
            }
        }
    }

    @Test fun naturalHandwritingPassesStandard() {
        val worst = mutableListOf<String>()
        for (j in Hangul.all) for (seed in 1..40) {
            val r = check(j.char, natural(j.char, seed), STANDARD)
            if (!r.ok) worst += "${j.char}#$seed ${r.message}"
        }
        assertTrue("rejected ${worst.size}/1600: ${worst.take(10)}", worst.isEmpty())
    }

    @Test fun mostlyNaturalHandwritingPassesStrict() {
        var rejected = 0
        for (j in Hangul.all) for (seed in 1..40) if (!check(j.char, natural(j.char, seed, 0.6f), STRICT).ok) rejected++
        assertTrue("Strict rejected $rejected/1600 neat letters", rejected <= 16)
    }

    /** The ㄱ from the user's screenshot: correct shape plus an extra hook along the bottom. */
    @Test fun giyeokWithExtraTailFails() {
        val drawn = listOf(listOf(985f to 458f, 1200f to 457f, 1420f to 455f, 1410f to 600f, 1395f to 780f, 1380f to 940f, 1450f to 938f, 1548f to 930f))
        val r = check("ㄱ", drawn, STANDARD, cells = listOf(Cell(750f, 210f, 930f)))
        assertFalse(r.message, r.ok)
        assertFalse(check("ㄱ", drawn, STRICT, cells = listOf(Cell(750f, 210f, 930f))).ok)
        assertTrue(check("ㄱ", drawn, RELAXED, cells = listOf(Cell(750f, 210f, 930f))).ok)
    }

    @Test fun wrongShapesFail() {
        val base = 300f
        fun pts(vararg c: Float) = c.toList().chunked(2).map { (100 + it[0] * base) to (100 + it[1] * base) }
        // ㄴ written like ㄱ, ㄱ written like ㄴ, tails on ㄴ and ㅅ, a ㄷ whose second stroke is straight
        assertFalse(check("ㄴ", listOf(pts(0.2f, 0.2f, 0.8f, 0.2f, 0.75f, 0.85f)), STANDARD).ok)
        assertFalse(check("ㄱ", listOf(pts(0.2f, 0.15f, 0.2f, 0.8f, 0.85f, 0.8f)), STANDARD).ok)
        assertFalse(check("ㄴ", listOf(pts(0.22f, 0.15f, 0.22f, 0.8f, 0.85f, 0.8f, 0.85f, 0.55f)), STANDARD).ok)
        assertFalse(check("ㅅ", listOf(pts(0.5f, 0.15f, 0.15f, 0.85f, 0.35f, 0.9f), pts(0.48f, 0.45f, 0.85f, 0.85f)), STANDARD).ok)
        assertFalse(check("ㄷ", listOf(pts(0.22f, 0.2f, 0.8f, 0.2f), pts(0.22f, 0.2f, 0.85f, 0.8f)), STANDARD).ok)
    }

    @Test fun printDeviationForCalibration() {
        val tail = listOf(listOf(985f to 458f, 1420f to 455f, 1380f to 940f, 1450f to 938f, 1548f to 930f))
        val ref = StrokeData.strokesFor("ㄱ")!!.map { s -> s.map { it.x to it.y } }
        println("tail ㄱ deviation = ${WritingChecker.shapeDeviation(tail, ref)}")
        val means = mutableListOf<Float>(); val maxes = mutableListOf<Float>()
        for (j in Hangul.all) for (seed in 1..40) {
            val dev = WritingChecker.shapeDeviation(natural(j.char, seed), StrokeData.strokesFor(j.char)!!.map { s -> s.map { it.x to it.y } })
            dev.forEach { (m, x) -> means += m; maxes += x }
        }
        means.sort(); maxes.sort()
        fun pct(l: List<Float>, p: Double) = l[((l.size - 1) * p).toInt()]
        println("natural mean p50=${pct(means, .5)} p99=${pct(means, .99)} max=${means.last()} | max p50=${pct(maxes, .5)} p99=${pct(maxes, .99)} max=${maxes.last()}")
        val base = 300f
        fun pts(vararg c: Float) = c.toList().chunked(2).map { (100 + it[0] * base) to (100 + it[1] * base) }
        fun ref(j: String) = StrokeData.strokesFor(j)!!.map { s -> s.map { it.x to it.y } }
        println("ㄴ-as-ㄱ ${WritingChecker.shapeDeviation(listOf(pts(0.2f, 0.2f, 0.8f, 0.2f, 0.75f, 0.85f)), ref("ㄴ"))}")
        println("ㄴ+tail ${WritingChecker.shapeDeviation(listOf(pts(0.22f, 0.15f, 0.22f, 0.8f, 0.85f, 0.8f, 0.85f, 0.55f)), ref("ㄴ"))}")
        println("ㅅ+tail ${WritingChecker.shapeDeviation(listOf(pts(0.5f, 0.15f, 0.15f, 0.85f, 0.35f, 0.9f), pts(0.48f, 0.45f, 0.85f, 0.85f)), ref("ㅅ"))}")
        println("ㄷ straight ${WritingChecker.shapeDeviation(listOf(pts(0.22f, 0.2f, 0.8f, 0.2f), pts(0.22f, 0.2f, 0.85f, 0.8f)), ref("ㄷ"))}")
    }
}
