package com.nihongopen.data

/** A point in a unit box (0..1, 0..1). */
data class P(val x: Float, val y: Float)

/** One pen stroke, as a polyline in unit coordinates, in the order it is drawn. */
typealias Stroke = List<P>

/**
 * Stroke-order paths for every kana and every JLPT kanji, from KanjiVG (CC BY-SA 3.0).
 *
 * The data lives in assets/strokes.dat (gzipped; see tools/gen/gen_strokes.py): one line per character,
 * `char TAB stroke;stroke;…`, each stroke "x,y x,y …" in 0..1000. The app sets [source] at start-up;
 * the first lookup parses it (on a background thread at launch, so the UI rarely waits).
 */
object StrokeData {

    /** Supplies the lines of strokes.dat. Set once by the app (or a test) before the first lookup. */
    @Volatile var source: (() -> Sequence<String>)? = null

    private val all: Map<String, List<Stroke>> by lazy {
        val lines = source?.invoke() ?: return@lazy emptyMap()
        lines.filter { '\t' in it }.associate { line ->
            val (ch, data) = line.split('\t', limit = 2)
            ch to data.split(';').map { s ->
                s.trim().split(' ').filter { it.isNotEmpty() }.map { pt ->
                    val c = pt.indexOf(',')
                    P(pt.substring(0, c).toInt() / 1000f, pt.substring(c + 1).toInt() / 1000f)
                }
            }
        }
    }

    fun strokesFor(char: String): List<Stroke>? = all[char]

    /** True if [text] is one character we have stroke order for. */
    fun has(text: String): Boolean = text.length == 1 && all.containsKey(text)

    val size: Int get() = all.size
}
