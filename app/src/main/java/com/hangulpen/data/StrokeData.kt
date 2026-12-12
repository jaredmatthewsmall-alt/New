package com.hangulpen.data

import kotlin.math.PI
import kotlin.math.cos
import kotlin.math.sin

/** A point in a unit box (0..1, 0..1). */
data class P(val x: Float, val y: Float)

/** One pen stroke, as a polyline in unit coordinates, in the order it is drawn. */
typealias Stroke = List<P>

/**
 * Stroke order data for each jamo, drawn in a unit square.
 * Korean stroke-order rules: top → bottom, left → right; horizontal before the vertical that crosses it.
 */
object StrokeData {

    private fun line(vararg c: Float): Stroke = c.toList().chunked(2).map { P(it[0], it[1]) }

    /** Circle starting at the top, drawn counter-clockwise (the way ㅇ is written). */
    private fun circle(cx: Float, cy: Float, r: Float, steps: Int = 36): Stroke =
        (0..steps).map { i ->
            val a = -PI / 2 - 2 * PI * i / steps
            P(cx + r * cos(a).toFloat(), cy + r * sin(a).toFloat())
        }

    /** Fit strokes into a sub-rectangle of the unit square. */
    private fun place(strokes: List<Stroke>, x0: Float, y0: Float, x1: Float, y1: Float): List<Stroke> =
        strokes.map { s -> s.map { P(x0 + it.x * (x1 - x0), y0 + it.y * (y1 - y0)) } }

    private val base: Map<String, List<Stroke>> = mapOf(
        // --- consonants ---
        "ㄱ" to listOf(line(0.2f, 0.2f, 0.78f, 0.2f, 0.72f, 0.85f)),
        "ㄴ" to listOf(line(0.22f, 0.15f, 0.22f, 0.8f, 0.85f, 0.8f)),
        "ㄷ" to listOf(line(0.22f, 0.2f, 0.8f, 0.2f), line(0.22f, 0.2f, 0.22f, 0.8f, 0.85f, 0.8f)),
        "ㄹ" to listOf(
            line(0.2f, 0.15f, 0.78f, 0.15f, 0.78f, 0.47f),
            line(0.2f, 0.47f, 0.78f, 0.47f),
            line(0.2f, 0.47f, 0.2f, 0.85f, 0.85f, 0.85f),
        ),
        "ㅁ" to listOf(
            line(0.2f, 0.2f, 0.2f, 0.82f),
            line(0.2f, 0.2f, 0.8f, 0.2f, 0.8f, 0.82f),
            line(0.2f, 0.82f, 0.8f, 0.82f),
        ),
        "ㅂ" to listOf(
            line(0.25f, 0.15f, 0.25f, 0.85f),
            line(0.75f, 0.15f, 0.75f, 0.85f),
            line(0.25f, 0.48f, 0.75f, 0.48f),
            line(0.25f, 0.85f, 0.75f, 0.85f),
        ),
        "ㅅ" to listOf(line(0.5f, 0.15f, 0.15f, 0.85f), line(0.48f, 0.45f, 0.85f, 0.85f)),
        "ㅇ" to listOf(circle(0.5f, 0.5f, 0.32f)),
        "ㅈ" to listOf(line(0.2f, 0.2f, 0.78f, 0.2f, 0.18f, 0.85f), line(0.5f, 0.5f, 0.85f, 0.85f)),
        "ㅊ" to listOf(
            line(0.5f, 0.06f, 0.5f, 0.2f),
            line(0.2f, 0.3f, 0.78f, 0.3f, 0.18f, 0.88f),
            line(0.5f, 0.57f, 0.85f, 0.88f),
        ),
        "ㅋ" to listOf(line(0.2f, 0.2f, 0.78f, 0.2f, 0.72f, 0.85f), line(0.2f, 0.5f, 0.76f, 0.5f)),
        "ㅌ" to listOf(
            line(0.22f, 0.15f, 0.8f, 0.15f),
            line(0.22f, 0.48f, 0.78f, 0.48f),
            line(0.22f, 0.15f, 0.22f, 0.85f, 0.85f, 0.85f),
        ),
        "ㅍ" to listOf(
            line(0.15f, 0.2f, 0.85f, 0.2f),
            line(0.36f, 0.2f, 0.36f, 0.8f),
            line(0.64f, 0.2f, 0.64f, 0.8f),
            line(0.1f, 0.8f, 0.9f, 0.8f),
        ),
        "ㅎ" to listOf(
            line(0.5f, 0.06f, 0.5f, 0.18f),
            line(0.2f, 0.28f, 0.8f, 0.28f),
            circle(0.5f, 0.64f, 0.22f),
        ),
        // --- vowels ---
        "ㅏ" to listOf(line(0.42f, 0.1f, 0.42f, 0.9f), line(0.42f, 0.5f, 0.72f, 0.5f)),
        "ㅑ" to listOf(line(0.42f, 0.1f, 0.42f, 0.9f), line(0.42f, 0.38f, 0.72f, 0.38f), line(0.42f, 0.62f, 0.72f, 0.62f)),
        "ㅓ" to listOf(line(0.28f, 0.5f, 0.58f, 0.5f), line(0.58f, 0.1f, 0.58f, 0.9f)),
        "ㅕ" to listOf(line(0.28f, 0.38f, 0.58f, 0.38f), line(0.28f, 0.62f, 0.58f, 0.62f), line(0.58f, 0.1f, 0.58f, 0.9f)),
        "ㅗ" to listOf(line(0.5f, 0.38f, 0.5f, 0.64f), line(0.1f, 0.64f, 0.9f, 0.64f)),
        "ㅛ" to listOf(line(0.37f, 0.38f, 0.37f, 0.64f), line(0.63f, 0.38f, 0.63f, 0.64f), line(0.1f, 0.64f, 0.9f, 0.64f)),
        "ㅜ" to listOf(line(0.1f, 0.38f, 0.9f, 0.38f), line(0.5f, 0.38f, 0.5f, 0.68f)),
        "ㅠ" to listOf(line(0.1f, 0.38f, 0.9f, 0.38f), line(0.37f, 0.38f, 0.37f, 0.68f), line(0.63f, 0.38f, 0.63f, 0.68f)),
        "ㅡ" to listOf(line(0.1f, 0.5f, 0.9f, 0.5f)),
        "ㅣ" to listOf(line(0.5f, 0.1f, 0.5f, 0.9f)),
        "ㅐ" to listOf(line(0.3f, 0.1f, 0.3f, 0.9f), line(0.3f, 0.5f, 0.55f, 0.5f), line(0.7f, 0.08f, 0.7f, 0.92f)),
        "ㅒ" to listOf(
            line(0.3f, 0.1f, 0.3f, 0.9f), line(0.3f, 0.38f, 0.55f, 0.38f),
            line(0.3f, 0.62f, 0.55f, 0.62f), line(0.7f, 0.08f, 0.7f, 0.92f),
        ),
        "ㅔ" to listOf(line(0.15f, 0.5f, 0.45f, 0.5f), line(0.45f, 0.1f, 0.45f, 0.9f), line(0.7f, 0.08f, 0.7f, 0.92f)),
        "ㅖ" to listOf(
            line(0.15f, 0.38f, 0.45f, 0.38f), line(0.15f, 0.62f, 0.45f, 0.62f),
            line(0.45f, 0.1f, 0.45f, 0.9f), line(0.7f, 0.08f, 0.7f, 0.92f),
        ),
    )

    private val all: Map<String, List<Stroke>> = buildMap {
        putAll(base)
        // Double consonants: two copies side by side
        for ((d, s) in listOf("ㄲ" to "ㄱ", "ㄸ" to "ㄷ", "ㅃ" to "ㅂ", "ㅆ" to "ㅅ", "ㅉ" to "ㅈ")) {
            put(d, place(base.getValue(s), 0f, 0.1f, 0.52f, 0.9f) + place(base.getValue(s), 0.48f, 0.1f, 1f, 0.9f))
        }
        // Compound vowels built from a horizontal vowel (bottom-left) + vertical vowel (right)
        fun combo(h: String, v: String) =
            place(base.getValue(h), 0f, 0.05f, 0.7f, 0.95f) + place(base.getValue(v), 0.42f, 0f, 1f, 1f)
        put("ㅘ", combo("ㅗ", "ㅏ"))
        put("ㅙ", combo("ㅗ", "ㅐ"))
        put("ㅚ", combo("ㅗ", "ㅣ"))
        put("ㅝ", combo("ㅜ", "ㅓ"))
        put("ㅞ", combo("ㅜ", "ㅔ"))
        put("ㅟ", combo("ㅜ", "ㅣ"))
        put("ㅢ", combo("ㅡ", "ㅣ"))
    }

    fun strokesFor(jamo: String): List<Stroke>? = all[jamo]
}
