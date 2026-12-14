package com.nihongopen.data

/**
 * Japanese is written without spaces, so verses are split into short phrases for tap-to-hear,
 * copy-writing and memorizing: a run of kanji/katakana plus the hiragana that follows it
 * (okurigana and particles), e.g. 神は / そのひとり / 子を / 賜わったほどに.
 * Long phrases are cut, preferably after a particle, so each one fits on a writing pad.
 */
object JaText {

    /** One phrase: [display] keeps the punctuation after it, [word] is what gets written. */
    data class Segment(val display: String, val word: String)

    private enum class Kind { HEAVY, HIRA, PUNCT }

    private fun kind(c: Char) = when {
        Kana.isHiragana(c) -> Kind.HIRA
        Kana.isKanji(c) || Kana.isKatakana(c) || c.isLetterOrDigit() -> Kind.HEAVY
        else -> Kind.PUNCT
    }

    /** Characters that can be written in a practice box. */
    fun writable(c: Char) = kind(c) != Kind.PUNCT

    private const val PARTICLES = "はがをにでともへのて"

    fun segments(text: String, maxLen: Int = 6): List<Segment> {
        val raw = mutableListOf<StringBuilder>()
        var cur = StringBuilder()
        var sawHira = false
        for (c in text) {
            val k = kind(c)
            if (c.isWhitespace()) { if (cur.isNotEmpty()) { raw += cur; cur = StringBuilder(); sawHira = false }; continue }
            when (k) {
                Kind.PUNCT -> {
                    // Opening brackets start the next phrase; everything else closes this one.
                    if (c in "「『（(〔【") {
                        if (cur.isNotEmpty()) raw += cur
                        cur = StringBuilder().append(c); sawHira = false
                    } else {
                        cur.append(c)
                        raw += cur; cur = StringBuilder(); sawHira = false
                    }
                }
                Kind.HEAVY -> {
                    if (sawHira && cur.any { writable(it) }) { raw += cur; cur = StringBuilder(); sawHira = false }
                    cur.append(c)
                }
                Kind.HIRA -> { cur.append(c); sawHira = true }
            }
        }
        if (cur.isNotEmpty()) raw += cur

        // Merge stray punctuation-only pieces into the previous phrase, then split long ones.
        val out = mutableListOf<Segment>()
        for (sb in raw) {
            val s = sb.toString()
            val word = s.filter(::writable)
            if (word.isEmpty()) {
                if (out.isNotEmpty()) out[out.lastIndex] = out.last().let { it.copy(display = it.display + s) }
                continue
            }
            out += split(s, maxLen)
        }
        return out
    }

    /** The writable phrases of [text], punctuation removed. */
    fun phrases(text: String, maxLen: Int = 6): List<String> = segments(text, maxLen).map { it.word }

    private fun split(display: String, maxLen: Int): List<Segment> {
        val word = display.filter(::writable)
        if (word.length <= maxLen) return listOf(Segment(display, word))
        // Choose a cut in the word: after a particle near the middle if possible.
        val mid = word.length / 2
        val cuts = (2..word.length - 2)
        val cut = cuts.filter { word[it - 1] in PARTICLES && Kana.isHiragana(word[it - 1]) }
            .minByOrNull { kotlin.math.abs(it - mid) }
            ?: cuts.minBy { kotlin.math.abs(it - mid) }
        // Map the cut back to the display string (which may hold an opening bracket).
        var seen = 0
        var dCut = display.length
        for ((i, c) in display.withIndex()) {
            if (writable(c)) { seen++; if (seen == cut) { dCut = i + 1; break } }
        }
        return split(display.substring(0, dCut), maxLen) + split(display.substring(dCut), maxLen)
    }

    // ---- speech ------------------------------------------------------------------------------

    private val LORD = Regex("(?<![いちり])主(?![\\u4E00-\\u9FFF々])")
    private val HONORIFIC = listOf(
        "御言葉" to "みことば", "御心" to "みこころ", "御声" to "みこえ", "御霊" to "みたま",
        "御子" to "みこ", "御名" to "みな", "御手" to "みて", "御国" to "みくに",
    )

    /**
     * Text as it should be read aloud. Speech engines often read 主 (the Lord, しゅ) as ぬし and the
     * honorific 御 as お/ご; Bible and hymn Japanese uses しゅ and み. 主人, 救い主 and 持ち主 are left alone.
     */
    fun forSpeech(text: String): String {
        var t = text
        for ((w, r) in HONORIFIC) t = t.replace(w, r)
        return LORD.replace(t, "しゅ")
    }
}
