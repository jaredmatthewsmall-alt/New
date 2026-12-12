package com.nihongopen.data

/** One book of the Bible. [num] follows the standard Protestant order (1 = Genesis … 66 = Revelation). */
data class Book(val num: Int, val ja: String, val jaAbbr: String, val en: String, val enAbbr: List<String>, val jaAlt: List<String> = emptyList()) {
    val oldTestament get() = num <= 39
    /** English name used in a single reference ("Psalm 23:1", not "Psalms 23:1"). */
    val enRef get() = if (num == 19) "Psalm" else en
}

/** A parsed reference such as "ヨハネ 3:16", "John 3", "Psalm 23:1-3" or "詩篇23篇". */
data class Ref(val book: Book, val chapter: Int, val verseStart: Int? = null, val verseEnd: Int? = null)

object BibleBooks {

    val books: List<Book> = listOf(
        Book(1, "創世記", "創", "Genesis", listOf("gen", "ge", "gn")),
        Book(2, "出エジプト記", "出", "Exodus", listOf("exo", "ex", "exod")),
        Book(3, "レビ記", "レビ", "Leviticus", listOf("lev", "le", "lv")),
        Book(4, "民数記", "民", "Numbers", listOf("num", "nu", "nm")),
        Book(5, "申命記", "申", "Deuteronomy", listOf("deut", "deu", "dt", "de")),
        Book(6, "ヨシュア記", "ヨシュ", "Joshua", listOf("josh", "jos", "jsh"), listOf("ヨシュア")),
        Book(7, "士師記", "士", "Judges", listOf("judg", "jdg", "jg")),
        Book(8, "ルツ記", "ルツ", "Ruth", listOf("ru", "rth")),
        Book(9, "サムエル記上", "サム上", "1 Samuel", listOf("1sam", "1sa", "1s")),
        Book(10, "サムエル記下", "サム下", "2 Samuel", listOf("2sam", "2sa", "2s")),
        Book(11, "列王紀上", "王上", "1 Kings", listOf("1kgs", "1ki", "1k"), listOf("列王記上")),
        Book(12, "列王紀下", "王下", "2 Kings", listOf("2kgs", "2ki", "2k"), listOf("列王記下")),
        Book(13, "歴代志上", "代上", "1 Chronicles", listOf("1chr", "1ch"), listOf("歴代誌上")),
        Book(14, "歴代志下", "代下", "2 Chronicles", listOf("2chr", "2ch"), listOf("歴代誌下")),
        Book(15, "エズラ記", "エズ", "Ezra", listOf("ezr")),
        Book(16, "ネヘミヤ記", "ネヘ", "Nehemiah", listOf("neh", "ne")),
        Book(17, "エステル記", "エス", "Esther", listOf("esth", "est", "es")),
        Book(18, "ヨブ記", "ヨブ", "Job", listOf("jb")),
        Book(19, "詩篇", "詩", "Psalms", listOf("psalm", "ps", "psa", "pss"), listOf("詩編")),
        Book(20, "箴言", "箴", "Proverbs", listOf("prov", "pro", "prv", "pr")),
        Book(21, "伝道の書", "伝", "Ecclesiastes", listOf("eccl", "ecc", "ec", "qoh"), listOf("コヘレトの言葉", "コヘレト")),
        Book(22, "雅歌", "雅", "Song of Solomon", listOf("song", "sos", "so", "songofsongs", "canticles")),
        Book(23, "イザヤ書", "イザ", "Isaiah", listOf("isa", "is"), listOf("イザヤ")),
        Book(24, "エレミヤ書", "エレ", "Jeremiah", listOf("jer", "je", "jr"), listOf("エレミヤ")),
        Book(25, "哀歌", "哀", "Lamentations", listOf("lam", "la")),
        Book(26, "エゼキエル書", "エゼ", "Ezekiel", listOf("ezek", "eze", "ezk"), listOf("エゼキエル")),
        Book(27, "ダニエル書", "ダニ", "Daniel", listOf("dan", "da", "dn"), listOf("ダニエル")),
        Book(28, "ホセア書", "ホセ", "Hosea", listOf("hos", "ho"), listOf("ホセア")),
        Book(29, "ヨエル書", "ヨエ", "Joel", listOf("jl"), listOf("ヨエル")),
        Book(30, "アモス書", "アモ", "Amos", listOf("am"), listOf("アモス")),
        Book(31, "オバデヤ書", "オバ", "Obadiah", listOf("obad", "ob"), listOf("オバデヤ")),
        Book(32, "ヨナ書", "ヨナ", "Jonah", listOf("jon", "jnh")),
        Book(33, "ミカ書", "ミカ", "Micah", listOf("mic", "mc")),
        Book(34, "ナホム書", "ナホ", "Nahum", listOf("nah", "na"), listOf("ナホム")),
        Book(35, "ハバクク書", "ハバ", "Habakkuk", listOf("hab", "hb"), listOf("ハバクク")),
        Book(36, "ゼパニヤ書", "ゼパ", "Zephaniah", listOf("zeph", "zep", "zp"), listOf("ゼパニヤ", "ゼファニヤ書")),
        Book(37, "ハガイ書", "ハガ", "Haggai", listOf("hag", "hg"), listOf("ハガイ")),
        Book(38, "ゼカリヤ書", "ゼカ", "Zechariah", listOf("zech", "zec", "zc"), listOf("ゼカリヤ")),
        Book(39, "マラキ書", "マラ", "Malachi", listOf("mal", "ml"), listOf("マラキ")),
        Book(40, "マタイによる福音書", "マタ", "Matthew", listOf("matt", "mat", "mt"), listOf("マタイ", "マタイ福音書")),
        Book(41, "マルコによる福音書", "マル", "Mark", listOf("mrk", "mar", "mk", "mr"), listOf("マルコ", "マルコ福音書")),
        Book(42, "ルカによる福音書", "ルカ", "Luke", listOf("luk", "lk"), listOf("ルカ福音書")),
        Book(43, "ヨハネによる福音書", "ヨハ", "John", listOf("jhn", "jn", "joh"), listOf("ヨハネ", "ヨハネ福音書")),
        Book(44, "使徒行伝", "使", "Acts", listOf("act", "ac"), listOf("使徒", "使徒言行録")),
        Book(45, "ローマ人への手紙", "ロマ", "Romans", listOf("rom", "ro", "rm"), listOf("ローマ", "ローマ書", "ローマの信徒への手紙")),
        Book(46, "コリント人への第一の手紙", "1コリ", "1 Corinthians", listOf("1cor", "1co"), listOf("1コリント", "コリント第一", "コリントの信徒への手紙一")),
        Book(47, "コリント人への第二の手紙", "2コリ", "2 Corinthians", listOf("2cor", "2co"), listOf("2コリント", "コリント第二", "コリントの信徒への手紙二")),
        Book(48, "ガラテヤ人への手紙", "ガラ", "Galatians", listOf("gal", "ga"), listOf("ガラテヤ")),
        Book(49, "エペソ人への手紙", "エペ", "Ephesians", listOf("eph", "ephes"), listOf("エペソ", "エフェソ", "エフェソの信徒への手紙")),
        Book(50, "ピリピ人への手紙", "ピリ", "Philippians", listOf("phil", "php", "pp"), listOf("ピリピ", "フィリピ", "フィリピの信徒への手紙")),
        Book(51, "コロサイ人への手紙", "コロ", "Colossians", listOf("col", "co"), listOf("コロサイ")),
        Book(52, "テサロニケ人への第一の手紙", "1テサ", "1 Thessalonians", listOf("1thess", "1thes", "1th"), listOf("1テサロニケ")),
        Book(53, "テサロニケ人への第二の手紙", "2テサ", "2 Thessalonians", listOf("2thess", "2thes", "2th"), listOf("2テサロニケ")),
        Book(54, "テモテへの第一の手紙", "1テモ", "1 Timothy", listOf("1tim", "1ti"), listOf("1テモテ")),
        Book(55, "テモテへの第二の手紙", "2テモ", "2 Timothy", listOf("2tim", "2ti"), listOf("2テモテ")),
        Book(56, "テトスへの手紙", "テト", "Titus", listOf("tit", "ti"), listOf("テトス")),
        Book(57, "ピレモンへの手紙", "ピレ", "Philemon", listOf("philem", "phm", "pm"), listOf("ピレモン", "フィレモン")),
        Book(58, "ヘブル人への手紙", "ヘブ", "Hebrews", listOf("heb"), listOf("ヘブル", "ヘブライ人への手紙")),
        Book(59, "ヤコブの手紙", "ヤコ", "James", listOf("jas", "jm"), listOf("ヤコブ")),
        Book(60, "ペテロの第一の手紙", "1ペテ", "1 Peter", listOf("1pet", "1pe", "1pt", "1p"), listOf("1ペテロ", "1ペトロ")),
        Book(61, "ペテロの第二の手紙", "2ペテ", "2 Peter", listOf("2pet", "2pe", "2pt", "2p"), listOf("2ペテロ", "2ペトロ")),
        Book(62, "ヨハネの第一の手紙", "1ヨハ", "1 John", listOf("1jn", "1jo", "1jhn"), listOf("1ヨハネ")),
        Book(63, "ヨハネの第二の手紙", "2ヨハ", "2 John", listOf("2jn", "2jo", "2jhn"), listOf("2ヨハネ")),
        Book(64, "ヨハネの第三の手紙", "3ヨハ", "3 John", listOf("3jn", "3jo", "3jhn"), listOf("3ヨハネ")),
        Book(65, "ユダの手紙", "ユダ", "Jude", listOf("jud", "jd")),
        Book(66, "ヨハネの黙示録", "黙", "Revelation", listOf("rev", "re", "revelations"), listOf("黙示録")),
    )

    fun byNum(num: Int) = books[num - 1]

    private fun key(s: String) = java.text.Normalizer.normalize(s, java.text.Normalizer.Form.NFKC).lowercase().filterNot { it.isWhitespace() || it == '.' || it == '・' }

    private val index: Map<String, Book> = buildMap {
        // Abbreviations first, full names last so they win any clash.
        for (b in books) b.enAbbr.forEach { put(key(it), b) }
        for (b in books) b.jaAlt.forEach { put(key(it), b) }
        for (b in books) { put(key(b.jaAbbr), b); put(key(b.ja), b); put(key(b.en), b) }
        // Common English ordinals: "first john", "i john"
        for (b in books) {
            val m = Regex("^([123]) (.+)$").find(b.en) ?: continue
            val (n, name) = m.destructured
            val words = mapOf("1" to listOf("first", "i"), "2" to listOf("second", "ii"), "3" to listOf("third", "iii"))
            words.getValue(n).forEach { put(key("$it $name"), b) }
        }
    }

    /** Find a book by Japanese/English name or abbreviation; unique prefixes also work ("phili" → Philippians, "ネヘミ" → Nehemiah). */
    fun find(name: String): Book? {
        val k = key(name)
        if (k.isEmpty()) return null
        index[k]?.let { return it }
        if (k.any { it.code > 0x7F }) {
            if (k.length < 2) return null
            return books.filter { key(it.ja).startsWith(k) }.singleOrNull()
        }
        if (k.length < 3) return null
        return books.filter { key(it.en).startsWith(k) }.singleOrNull()
    }

    private val refPattern = Regex("""^\s*(.+?)\s*(\d+)\s*(?:[:章篇編.]\s*(\d+)\s*(?:節)?\s*(?:[-~–〜]\s*(\d+)\s*(?:節)?)?)?\s*$""")

    /** Parse a reference; null if the text isn't one (then it's treated as a word search). */
    fun parseRef(text: String): Ref? {
        // Full-width digits and colons (３：１６) become ASCII; "詩篇23篇" / "創世記1章" mean a whole chapter.
        val t = java.text.Normalizer.normalize(text.trim(), java.text.Normalizer.Form.NFKC)
            .let { if (it.endsWith("篇") || it.endsWith("編") || it.endsWith("章")) it.dropLast(1) else it }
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

    fun refJa(book: Book, chapter: Int, verses: List<Int>) = "${book.ja} $chapter:${formatVerses(verses)}"
    fun refEn(book: Book, chapter: Int, verses: List<Int>) = "${book.enRef} $chapter:${formatVerses(verses)}"
}
