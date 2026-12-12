package com.hangulpen.data

data class BibleVerse(val book: Int, val chapter: Int, val verse: Int, val korean: String, val english: String) {
    val bookInfo: Book get() = BibleBooks.byNum(book)
    val refKo: String get() = "${bookInfo.ko} $chapter:$verse"
    val refEn: String get() = "${bookInfo.enRef} $chapter:$verse"
}

data class SearchResult(val verses: List<BibleVerse>, val total: Int, val ref: Ref? = null)

/** The whole Bible (개역한글 + KJV), in canonical order. Pure Kotlin so it can be unit-tested. */
class BibleText(val verses: List<BibleVerse>) {

    private val chapterIndex: Map<Pair<Int, Int>, List<BibleVerse>> = verses.groupBy { it.book to it.chapter }
    private val chapterCounts: Map<Int, Int> = verses.groupBy { it.book }.mapValues { (_, v) -> v.maxOf { it.chapter } }
    private val englishLower: List<String> by lazy { verses.map { it.english.lowercase() } }

    fun chapterCount(book: Int) = chapterCounts[book] ?: 0
    fun chapter(book: Int, chapter: Int): List<BibleVerse> = chapterIndex[book to chapter].orEmpty()

    fun verse(book: Int, chapter: Int, verse: Int) = chapter(book, chapter).firstOrNull { it.verse == verse }

    /**
     * A reference ("요 3:16", "Psalm 23", "Acts 2:38-40") returns those verses;
     * anything else is a word search in Korean or English.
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
        val hangul = q.any { it.code in 0xAC00..0xD7A3 || it.code in 0x3131..0x318E }
        val matches = if (hangul) {
            verses.filter { it.korean.contains(q) }
        } else {
            val lower = q.lowercase()
            verses.indices.filter { englishLower[it].contains(lower) }.map { verses[it] }
        }
        return SearchResult(matches.take(limit), matches.size)
    }

    companion object {
        /** Parse lines of `book \t chapter \t verse \t korean \t english`. */
        fun parse(lines: Sequence<String>): BibleText = BibleText(
            lines.filter { it.isNotBlank() }.map { line ->
                val p = line.split('\t')
                BibleVerse(p[0].toInt(), p[1].toInt(), p[2].toInt(), p.getOrElse(3) { "" }, p.getOrElse(4) { "" })
            }.toList(),
        )
    }
}
