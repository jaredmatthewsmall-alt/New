package com.nihongopen.data

data class KanjiExample(val word: String, val reading: String, val meaning: String)

data class Kanji(
    val char: String,
    /** JLPT level, 5 (easiest) .. 1. */
    val jlpt: Int,
    /** Japanese school grade it's taught in (1..6), 0 = secondary school or later. */
    val grade: Int,
    val strokes: Int,
    val meanings: List<String>,
    /** On'yomi (Chinese-derived readings), in hiragana as KANJIDIC lists them. */
    val on: List<String>,
    /** Kun'yomi (native readings); okurigana in brackets, e.g. い(きる). */
    val kun: List<String>,
    val examples: List<KanjiExample>,
) {
    val meaning: String get() = meanings.joinToString(", ").lowercase()
    /** On'yomi are traditionally shown in katakana. */
    val onKatakana: List<String> get() = on.map { Kana.convert(it, KanaScript.KATAKANA) }
    /** Readings without okurigana markers, for speaking. */
    val kunPlain: List<String> get() = kun.map { it.replace("(", "").replace(")", "") }
}

/**
 * Every JLPT kanji (N5..N1, 2,211 characters) with meanings, readings and example words.
 * Data: KANJIDIC2 and JMdict (EDRDG, CC BY-SA 4.0), built by tools/gen/gen_kanji.py into assets/kanji.dat.
 */
object KanjiDict {

    /** Supplies the lines of kanji.dat. Set once by the app (or a test) before the first lookup. */
    @Volatile var source: (() -> Sequence<String>)? = null

    val all: List<Kanji> by lazy { source?.invoke()?.let(::parse).orEmpty() }

    private val byChar: Map<String, Kanji> by lazy { all.associateBy { it.char } }

    fun find(char: String): Kanji? = byChar[char]

    fun level(n: Int): List<Kanji> = all.filter { it.jlpt == n }

    val levels = listOf(5, 4, 3, 2, 1)

    fun parse(lines: Sequence<String>): List<Kanji> = lines.filter { it.isNotBlank() }.map { line ->
        val p = line.split('\t')
        fun list(i: Int, sep: Char) = p.getOrElse(i) { "" }.split(sep).filter { it.isNotBlank() }
        Kanji(
            char = p[0], jlpt = p[1].toInt(), grade = p[2].toInt(), strokes = p[3].toInt(),
            meanings = list(4, ';'), on = list(5, '、'), kun = list(6, '、'),
            examples = list(7, ';').mapNotNull { e ->
                val f = e.split('|')
                if (f.size == 3) KanjiExample(f[0], f[1], f[2]) else null
            },
        )
    }.toList()
}
