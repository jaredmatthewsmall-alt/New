package com.nihongopen.data

data class BibleVerse(val book: Int, val chapter: Int, val verse: Int, val japanese: String, val english: String) {
    val bookInfo: Book get() = BibleBooks.byNum(book)
    val refJa: String get() = "${bookInfo.ja} $chapter:$verse"
    val refEn: String get() = "${bookInfo.enRef} $chapter:$verse"
}

data class SearchResult(val verses: List<BibleVerse>, val total: Int, val ref: Ref? = null)

/** The whole Bible (口語訳 1955 + KJV), in canonical order. Pure Kotlin so it can be unit-tested. */
class BibleText(val verses: List<BibleVerse>) {

    private val chapterIndex: Map<Pair<Int, Int>, List<BibleVerse>> = verses.groupBy { it.book to it.chapter }
    private val chapterCounts: Map<Int, Int> = verses.groupBy { it.book }.mapValues { (_, v) -> v.maxOf { it.chapter } }
    private val englishLower: List<String> by lazy { verses.map { it.english.lowercase() } }

    fun chapterCount(book: Int) = chapterCounts[book] ?: 0
    fun chapter(book: Int, chapter: Int): List<BibleVerse> = chapterIndex[book to chapter].orEmpty()

    fun verse(book: Int, chapter: Int, verse: Int) = chapter(book, chapter).firstOrNull { it.verse == verse }

    /**
     * A reference ("ヨハネ 3:16", "Psalm 23", "使徒行伝2:38-40") returns those verses;
     * anything else is a word search in Japanese or English.
     */
    fun search(query: String, limit: Int = 300): SearchResult {
        val q = query.trim()
        if (q.isEmpty()) return SearchResult(emptyList(), 0)
        BibleBooks.parseRef(q)?.let { ref ->
            val ch = chapter(ref.book.num, ref.chapter)
            if (ch.isNotEmpty()) {
                val list = if (ref.verseStart == null) ch
                else ch.filter { it.verse in ref.verseStart..(ref.verseEnd ?: ref.verseStart) }
                return SearchResult(list, list.size, ref)
            }
        }
        val japanese = q.any { Kana.isKana(it) || Kana.isKanji(it) }
        val matches = if (japanese) {
            verses.filter { it.japanese.contains(q) }
        } else {
            val lower = q.lowercase()
            verses.indices.filter { englishLower[it].contains(lower) }.map { verses[it] }
        }
        return SearchResult(matches.take(limit), matches.size)
    }

    companion object {
        /** Parse lines of `book \t chapter \t verse \t japanese \t english`. */
        fun parse(lines: Sequence<String>): BibleText = BibleText(
            lines.filter { it.isNotBlank() }.map { line ->
                val p = line.split('\t')
                BibleVerse(p[0].toInt(), p[1].toInt(), p[2].toInt(), p.getOrElse(3) { "" }, p.getOrElse(4) { "" })
            }.toList(),
        )
    }
}
