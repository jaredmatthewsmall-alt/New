package com.nihongopen.ink

import kotlin.math.abs

/**
 * Splits a handwritten page into lines of text. Strokes are grouped by their vertical centre,
 * so it works whether the writer stays between the ruled lines or writes on top of them.
 */
object LineGrouper {

    /**
     * @param spans each stroke's (top, bottom) in pixels
     * @param lineSpacing distance between ruled lines in pixels
     * @return stroke indices per line, lines top-to-bottom, strokes in their original (writing) order
     */
    fun group(spans: List<Pair<Float, Float>>, lineSpacing: Float): List<List<Int>> {
        data class Line(val members: MutableList<Int>, var sum: Float) {
            val mean get() = sum / members.size
        }
        val lines = mutableListOf<Line>()
        val centers = spans.map { (t, b) -> (t + b) / 2f }
        // Tall strokes (e.g. a long vertical) are placed last so short strokes define each line first.
        val order = spans.indices.sortedWith(compareBy({ spans[it].second - spans[it].first > lineSpacing * 0.9f }, { centers[it] }))
        for (i in order) {
            val c = centers[i]
            val best = lines.minByOrNull { abs(it.mean - c) }
            if (best != null && abs(best.mean - c) < lineSpacing * 0.6f) {
                best.members += i; best.sum += c
            } else {
                lines += Line(mutableListOf(i), c)
            }
        }
        return lines.sortedBy { it.mean }.map { it.members.sorted() }
    }
}
