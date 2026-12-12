package com.hangulpen.data

/** One book of the Bible. [num] follows the standard Protestant order (1 = Genesis … 66 = Revelation). */
data class Book(val num: Int, val ko: String, val koAbbr: String, val en: String, val enAbbr: List<String>) {
    val oldTestament get() = num <= 39
    /** English name used in a single reference ("Psalm 23:1", not "Psalms 23:1"). */
    val enRef get() = if (num == 19) "Psalm" else en
}

/** A parsed reference such as "요 3:16", "John 3", "Psalm 23:1-3" or "행 2:38". */
data class Ref(val book: Book, val chapter: Int, val verseStart: Int? = null, val verseEnd: Int? = null)

object BibleBooks {

    val books: List<Book> = listOf(
        Book(1, "창세기", "창", "Genesis", listOf("gen", "ge", "gn")),
        Book(2, "출애굽기", "출", "Exodus", listOf("exo", "ex", "exod")),
        Book(3, "레위기", "레", "Leviticus", listOf("lev", "le", "lv")),
        Book(4, "민수기", "민", "Numbers", listOf("num", "nu", "nm")),
        Book(5, "신명기", "신", "Deuteronomy", listOf("deut", "deu", "dt", "de")),
        Book(6, "여호수아", "수", "Joshua", listOf("josh", "jos", "jsh")),
        Book(7, "사사기", "삿", "Judges", listOf("judg", "jdg", "jg")),
        Book(8, "룻기", "룻", "Ruth", listOf("ru", "rth")),
        Book(9, "사무엘상", "삼상", "1 Samuel", listOf("1sam", "1sa", "1s")),
        Book(10, "사무엘하", "삼하", "2 Samuel", listOf("2sam", "2sa", "2s")),
        Book(11, "열왕기상", "왕상", "1 Kings", listOf("1kgs", "1ki", "1k")),
        Book(12, "열왕기하", "왕하", "2 Kings", listOf("2kgs", "2ki", "2k")),
        Book(13, "역대상", "대상", "1 Chronicles", listOf("1chr", "1ch")),
        Book(14, "역대하", "대하", "2 Chronicles", listOf("2chr", "2ch")),
        Book(15, "에스라", "스", "Ezra", listOf("ezr")),
        Book(16, "느헤미야", "느", "Nehemiah", listOf("neh", "ne")),
        Book(17, "에스더", "에", "Esther", listOf("esth", "est", "es")),
        Book(18, "욥기", "욥", "Job", listOf("jb")),
        Book(19, "시편", "시", "Psalms", listOf("psalm", "ps", "psa", "pss")),
        Book(20, "잠언", "잠", "Proverbs", listOf("prov", "pro", "prv", "pr")),
        Book(21, "전도서", "전", "Ecclesiastes", listOf("eccl", "ecc", "ec", "qoh")),
        Book(22, "아가", "아", "Song of Solomon", listOf("song", "sos", "so", "songofsongs", "canticles")),
        Book(23, "이사야", "사", "Isaiah", listOf("isa", "is")),
        Book(24, "예레미야", "렘", "Jeremiah", listOf("jer", "je", "jr")),
        Book(25, "예레미야애가", "애", "Lamentations", listOf("lam", "la")),
        Book(26, "에스겔", "겔", "Ezekiel", listOf("ezek", "eze", "ezk")),
        Book(27, "다니엘", "단", "Daniel", listOf("dan", "da", "dn")),
        Book(28, "호세아", "호", "Hosea", listOf("hos", "ho")),
        Book(29, "요엘", "욜", "Joel", listOf("jl")),
        Book(30, "아모스", "암", "Amos", listOf("am")),
        Book(31, "오바댜", "옵", "Obadiah", listOf("obad", "ob")),
        Book(32, "요나", "욘", "Jonah", listOf("jon", "jnh")),
        Book(33, "미가", "미", "Micah", listOf("mic", "mc")),
        Book(34, "나훔", "나", "Nahum", listOf("nah", "na")),
        Book(35, "하박국", "합", "Habakkuk", listOf("hab", "hb")),
        Book(36, "스바냐", "습", "Zephaniah", listOf("zeph", "zep", "zp")),
        Book(37, "학개", "학", "Haggai", listOf("hag", "hg")),
        Book(38, "스가랴", "슥", "Zechariah", listOf("zech", "zec", "zc")),
        Book(39, "말라기", "말", "Malachi", listOf("mal", "ml")),
        Book(40, "마태복음", "마", "Matthew", listOf("matt", "mat", "mt")),
        Book(41, "마가복음", "막", "Mark", listOf("mrk", "mar", "mk", "mr")),
        Book(42, "누가복음", "눅", "Luke", listOf("luk", "lk")),
        Book(43, "요한복음", "요", "John", listOf("jhn", "jn", "joh")),
        Book(44, "사도행전", "행", "Acts", listOf("act", "ac")),
        Book(45, "로마서", "롬", "Romans", listOf("rom", "ro", "rm")),
        Book(46, "고린도전서", "고전", "1 Corinthians", listOf("1cor", "1co")),
        Book(47, "고린도후서", "고후", "2 Corinthians", listOf("2cor", "2co")),
        Book(48, "갈라디아서", "갈", "Galatians", listOf("gal", "ga")),
        Book(49, "에베소서", "엡", "Ephesians", listOf("eph", "ephes")),
        Book(50, "빌립보서", "빌", "Philippians", listOf("phil", "php", "pp")),
        Book(51, "골로새서", "골", "Colossians", listOf("col", "co")),
        Book(52, "데살로니가전서", "살전", "1 Thessalonians", listOf("1thess", "1thes", "1th")),
        Book(53, "데살로니가후서", "살후", "2 Thessalonians", listOf("2thess", "2thes", "2th")),
        Book(54, "디모데전서", "딤전", "1 Timothy", listOf("1tim", "1ti")),
        Book(55, "디모데후서", "딤후", "2 Timothy", listOf("2tim", "2ti")),
        Book(56, "디도서", "딛", "Titus", listOf("tit", "ti")),
        Book(57, "빌레몬서", "몬", "Philemon", listOf("philem", "phm", "pm")),
        Book(58, "히브리서", "히", "Hebrews", listOf("heb")),
        Book(59, "야고보서", "약", "James", listOf("jas", "jm")),
        Book(60, "베드로전서", "벧전", "1 Peter", listOf("1pet", "1pe", "1pt", "1p")),
        Book(61, "베드로후서", "벧후", "2 Peter", listOf("2pet", "2pe", "2pt", "2p")),
        Book(62, "요한일서", "요일", "1 John", listOf("1jn", "1jo", "1jhn")),
        Book(63, "요한이서", "요이", "2 John", listOf("2jn", "2jo", "2jhn")),
        Book(64, "요한삼서", "요삼", "3 John", listOf("3jn", "3jo", "3jhn")),
        Book(65, "유다서", "유", "Jude", listOf("jud", "jd")),
        Book(66, "요한계시록", "계", "Revelation", listOf("rev", "re", "revelations")),
    )

    fun byNum(num: Int) = books[num - 1]

    private fun key(s: String) = s.lowercase().filterNot { it.isWhitespace() || it == '.' }

    private val index: Map<String, Book> = buildMap {
        // Abbreviations first, full names last so they win any clash.
        for (b in books) b.enAbbr.forEach { put(key(it), b) }
        for (b in books) { put(key(b.koAbbr), b); put(key(b.ko), b); put(key(b.en), b) }
        // Common English ordinals: "first john", "i john"
        for (b in books) {
            val m = Regex("^([123]) (.+)$").find(b.en) ?: continue
            val (n, name) = m.destructured
            val words = mapOf("1" to listOf("first", "i"), "2" to listOf("second", "ii"), "3" to listOf("third", "iii"))
            words.getValue(n).forEach { put(key("$it $name"), b) }
        }
    }

    /** Find a book by Korean/English name or abbreviation; unique English prefixes also work ("phili" → Philippians). */
    fun find(name: String): Book? {
        val k = key(name)
        if (k.isEmpty()) return null
        index[k]?.let { return it }
        if (k.length < 3) return null
        return books.filter { key(it.en).startsWith(k) }.singleOrNull()
    }

    private val refPattern = Regex("""^\s*(.+?)\s*(\d+)\s*(?:[:장편.]\s*(\d+)\s*(?:절)?\s*(?:[-~–]\s*(\d+)\s*(?:절)?)?)?\s*$""")

    /** Parse a reference; null if the text isn't one (then it's treated as a word search). */
    fun parseRef(text: String): Ref? {
        // "시편 23편" / "창세기 1장" (a whole chapter, Korean style)
        val t = text.trim().let { if (it.endsWith("편") || it.endsWith("장")) it.dropLast(1) else it }
        val m = refPattern.find(t) ?: return null
        val (bookPart, ch, vs, ve) = m.destructured
        val book = find(bookPart) ?: return null
        val start = vs.toIntOrNull()
        val end = ve.toIntOrNull()?.takeIf { start != null && it >= start }
        return Ref(book, ch.toInt(), start, end)
    }

    /** [1, 2, 3, 5] → "1-3, 5" */
    fun formatVerses(verses: List<Int>): String {
        val v = verses.distinct().sorted()
        val parts = mutableListOf<String>()
        var i = 0
        while (i < v.size) {
            var j = i
            while (j + 1 < v.size && v[j + 1] == v[j] + 1) j++
            parts += if (j > i) "${v[i]}-${v[j]}" else "${v[i]}"
            i = j + 1
        }
        return parts.joinToString(", ")
    }

    fun refKo(book: Book, chapter: Int, verses: List<Int>) = "${book.ko} $chapter:${formatVerses(verses)}"
    fun refEn(book: Book, chapter: Int, verses: List<Int>) = "${book.enRef} $chapter:${formatVerses(verses)}"
}
