package com.nihongopen

import com.nihongopen.data.Kana
import com.nihongopen.data.KanjiDict
import com.nihongopen.data.StrokeData
import com.nihongopen.ink.Cell
import com.nihongopen.ink.Strictness
import com.nihongopen.ink.Strictness.RELAXED
import com.nihongopen.ink.Strictness.STANDARD
import com.nihongopen.ink.Strictness.STRICT
import com.nihongopen.ink.WritingChecker
import org.junit.Assert.assertFalse
import org.junit.Assert.assertTrue
import org.junit.BeforeClass
import org.junit.Test
import kotlin.random.Random

class WritingCheckerTest {

    companion object {
        @BeforeClass @JvmStatic fun load() = TestAssets.init()
    }

    private val cell = listOf(Cell(100f, 100f, 400f))

    private val kana get() = Kana.singles.map { it.char }
    private val n5 get() = KanjiDict.level(5).map { it.char }

    /** A character "handwritten" from the reference strokes: moved, resized, stretched and wobbly. */
    private fun write(
        ch: String, scale: Float = 300f, dx: Float = 150f, dy: Float = 140f,
        stretchX: Float = 1f, seed: Int = 1,
    ): List<List<Pair<Float, Float>>> {
        val rnd = Random(seed)
        return StrokeData.strokesFor(ch)!!.map { s ->
            s.map { p ->
                (dx + p.x * scale * stretchX + rnd.nextFloat() * 3 - 1.5f) to (dy + p.y * scale + rnd.nextFloat() * 3 - 1.5f)
            }
        }
    }

    private fun check(target: String, strokes: List<List<Pair<Float, Float>>>, level: Strictness, candidates: List<String> = listOf(target), cells: List<Cell> = cell) =
        WritingChecker.evaluate(target, candidates, strokes, cells, level)

    @Test fun everyKanaAndN5KanjiWrittenCorrectlyPassesStrict() {
        val failed = mutableListOf<String>()
        for (c in kana + n5) for (seed in 1..4) {
            val stretch = listOf(0.85f, 1f, 1.2f)[seed % 3]
            val r = check(c, write(c, scale = 200f + seed * 40, stretchX = stretch, seed = seed), STRICT)
            if (!r.ok) failed += "$c#$seed ${r.message}"
        }
        assertTrue("${failed.size} failed: ${failed.take(10)}", failed.isEmpty())
    }

    @Test fun wrongStrokeCountFails() {
        val r = check("日", write("日").drop(1), STANDARD)
        assertFalse(r.ok); assertTrue(r.message, "4 strokes" in r.message)
        assertTrue(check("日", write("日").drop(1), RELAXED).ok)
    }

    @Test fun alternateStrokeCountsAccepted() {
        // き is often handwritten with its last two strokes joined (3 strokes), そ with a separate top (2)
        val three = write("き").let { listOf(it[0], it[1], it[2] + it[3]) }
        assertTrue(check("き", three, STANDARD).ok)
        assertFalse(check("あ", write("あ").drop(1), STANDARD).ok)
    }

    @Test fun strokeOrderEnforced() {
        // 十: the horizontal comes before the vertical
        val r = check("十", write("十").reversed(), STANDARD)
        assertFalse(r.ok); assertTrue(r.message, "order" in r.message.lowercase())
        // 口: the bottom line is written last
        val mouth = write("口").let { listOf(it[2], it[0], it[1]) }
        assertFalse(check("口", mouth, STANDARD).ok)
        // ナ: horizontal first
        assertFalse(check("ナ", write("ナ").reversed(), STANDARD).ok)
    }

    @Test fun backwardsStrokeFails() {
        val r = check("一", write("一").map { it.reversed() }, STANDARD)
        assertFalse(r.ok); assertTrue(r.message, "backwards" in r.message)
        assertFalse(check("ノ", write("ノ").map { it.reversed() }, STANDARD).ok)
        assertFalse(check("し", write("し").map { it.reversed() }, STANDARD).ok)
    }

    @Test fun shiAndTsuAreDifferent() {
        // シ's last stroke sweeps up from the bottom-left; ツ's falls from the top-right. Writing one as the other fails.
        val tsuAsShi = write("ツ")
        assertFalse(check("シ", tsuAsShi, STANDARD, listOf("シ")).ok)
        val soAsN = write("ソ")
        assertFalse(check("ン", soAsN, STANDARD, listOf("ン")).ok)
    }

    @Test fun recognitionRankDependsOnLevel() {
        val strokes = write("あ")
        val thirdGuess = listOf("お", "め", "あ")
        assertTrue(check("あ", strokes, STANDARD, thirdGuess).ok)   // shape verified → top 3
        assertFalse(check("あ", strokes, STRICT, thirdGuess).ok)    // must be the top guess
        val word = listOf(listOf(150f to 150f, 300f to 300f))
        assertFalse(check("日本", word, STANDARD, listOf("日木", "日本")).ok)
        assertTrue(check("日本", word, RELAXED, listOf("日木", "日本")).ok)
        assertTrue(check("日本", word, STANDARD, listOf("日本", "日木")).ok)
    }

    @Test fun oneCharacterPerBox() {
        val cells = listOf(Cell(0f, 0f, 200f), Cell(200f, 0f, 200f))
        val bothInFirst = listOf(listOf(20f to 50f, 90f to 50f), listOf(110f to 50f, 180f to 60f))
        val r = check("日本", bothInFirst, STANDARD, listOf("日本"), cells)
        assertFalse(r.ok); assertTrue(r.retry)
        val oneEach = listOf(listOf(20f to 50f, 150f to 50f), listOf(220f to 50f, 350f to 60f))
        assertTrue(check("日本", oneEach, STANDARD, listOf("日 本"), cells).ok)
        assertTrue(check("日本", bothInFirst, RELAXED, listOf("日本"), cells).ok)
    }

    @Test fun lookalikesAndSmallKanaWrittenAlone() {
        assertTrue(WritingChecker.matches(listOf("力"), "カ", 1))
        assertTrue(WritingChecker.matches(listOf("ヘ"), "へ", 1))
        assertTrue(WritingChecker.matches(listOf("つ"), "っ", 1))
        assertTrue(WritingChecker.matches(listOf("一"), "ー", 1))
        // ...but inside a word the small kana matters
        assertFalse(WritingChecker.matches(listOf("きつて"), "きって", 1))
        assertFalse(WritingChecker.matches(listOf("ね"), "れ", 1))
    }

    // ---------------------------------------------------------------- shape checks

    /** Natural handwriting: each stroke shifted/resized a little, with a smooth wobble. */
    private fun natural(ch: String, seed: Int, amount: Float = 1f): List<List<Pair<Float, Float>>> {
        val rnd = Random(seed)
        fun r(m: Float) = (rnd.nextFloat() * 2 - 1) * m * amount
        val size = 300f
        return StrokeData.strokesFor(ch)!!.map { s ->
            val cx = s.map { it.x }.average().toFloat(); val cy = s.map { it.y }.average().toFloat()
            val sc = 1f + r(0.12f); val ox = r(0.03f); val oy = r(0.03f)
            val phase = rnd.nextFloat() * 6f; val wob = r(0.012f)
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
        val chars = kana + n5
        for (c in chars) for (seed in 1..20) {
            val r = check(c, natural(c, seed), STANDARD)
            if (!r.ok) worst += "$c#$seed ${r.message}"
        }
        assertTrue("rejected ${worst.size}/${chars.size * 20}: ${worst.take(10)}", worst.size <= chars.size * 20 / 200)
    }

    @Test fun naturalHandwritingOfEveryKanjiPassesStandard() {
        val worst = mutableListOf<String>()
        val chars = KanjiDict.all.map { it.char }
        for (c in chars) for (seed in 1..2) {
            val r = check(c, natural(c, seed), STANDARD)
            if (!r.ok) worst += "$c#$seed ${r.message}"
        }
        // Dense kanji have many short, close strokes; allow a small margin.
        assertTrue("rejected ${worst.size}/${chars.size * 2}: ${worst.take(10)}", worst.size <= chars.size * 2 / 50)
    }

    @Test fun mostlyNaturalHandwritingPassesStrict() {
        var rejected = 0
        val chars = kana + n5
        for (c in chars) for (seed in 1..20) if (!check(c, natural(c, seed, 0.6f), STRICT).ok) rejected++
        assertTrue("Strict rejected $rejected/${chars.size * 20} neat characters", rejected <= chars.size * 20 / 50)
    }

    @Test fun wrongShapesFail() {
        val base = 300f
        fun pts(vararg c: Float) = c.toList().chunked(2).map { (100 + it[0] * base) to (100 + it[1] * base) }
        // し as a plain straight line (no curve), く written like へ, つ curving the wrong way
        assertFalse(check("し", listOf(pts(0.35f, 0.15f, 0.35f, 0.85f)), STANDARD).ok)
        assertFalse(check("く", listOf(pts(0.2f, 0.7f, 0.45f, 0.3f, 0.8f, 0.75f)), STANDARD).ok)
        assertFalse(check("つ", listOf(pts(0.85f, 0.35f, 0.5f, 0.3f, 0.2f, 0.5f, 0.5f, 0.75f)), STANDARD).ok)
    }

    @Test fun printDeviationForCalibration() {
        val means = mutableListOf<Float>(); val maxes = mutableListOf<Float>()
        for (c in kana + n5) for (seed in 1..20) {
            val dev = WritingChecker.shapeDeviation(natural(c, seed), StrokeData.strokesFor(c)!!.map { s -> s.map { it.x to it.y } })
            dev.forEach { (m, x) -> means += m; maxes += x }
        }
        means.sort(); maxes.sort()
        fun pct(l: List<Float>, p: Double) = l[((l.size - 1) * p).toInt()]
        println("natural mean p50=${pct(means, .5)} p99=${pct(means, .99)} max=${means.last()} | max p50=${pct(maxes, .5)} p99=${pct(maxes, .99)} max=${maxes.last()}")
    }
}
