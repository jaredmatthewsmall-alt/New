package com.nihongopen

import com.nihongopen.data.BibleBooks
import com.nihongopen.data.BibleText
import org.junit.Assert.assertEquals
import org.junit.Assert.assertNotNull
import org.junit.Assert.assertNull
import org.junit.Assert.assertTrue
import org.junit.BeforeClass
import org.junit.Test
import java.io.File
import java.util.zip.GZIPInputStream

class BibleTest {
    companion object {
        lateinit var bible: BibleText
        @BeforeClass @JvmStatic fun load() {
            val f = listOf("src/main/assets/bible.dat", "app/src/main/assets/bible.dat", System.getProperty("bible.asset") ?: "")
                .map(::File).first { it.isFile }
            bible = GZIPInputStream(f.inputStream()).bufferedReader().useLines { BibleText.parse(it) }
        }
    }

    @Test fun wholeBibleIsThere() {
        assertTrue(bible.verses.size > 31_000)
        for (b in BibleBooks.books) assertTrue("${b.en} has no chapters", bible.chapterCount(b.num) > 0)
        assertEquals(50, bible.chapterCount(1))
        assertEquals(150, bible.chapterCount(19))
        assertEquals(22, bible.chapterCount(66))
        assertEquals(31, bible.chapter(1, 1).size)
    }

    @Test fun referencesInJapaneseAndEnglish() {
        for (q in listOf("ヨハネ 3:16", "ヨハ3:16", "ヨハネによる福音書 3:16", "John 3:16", "jn 3:16", "ヨハネによる福音書3章16節", "ヨハネ３：１６")) {
            val r = bible.search(q)
            assertEquals(q, 1, r.verses.size)
            assertTrue(q, r.verses[0].japanese.startsWith("神はそのひとり子を"))
        }
        assertEquals("Acts 2:38", bible.search("使徒行伝2:38").verses.single().refEn)
        assertEquals("Acts 2:38", bible.search("Acts 2:38").verses.single().refEn)
        assertEquals("Deuteronomy 6:4", bible.search("申 6:4").verses.single().refEn)
        assertEquals(listOf(1, 2, 3), bible.search("Psalm 23:1-3").verses.map { it.verse })
        assertEquals(6, bible.search("詩篇23篇").verses.size)
        assertEquals(6, bible.search("Ps 23").verses.size)
        assertEquals("1 John 4:8", bible.search("1 John 4:8").verses.single().refEn)
        assertEquals("1 John 4:8", bible.search("1ヨハ 4:8").verses.single().refEn)
        assertEquals("1 Corinthians 13:4", bible.search("1コリ 13:4").verses.single().refEn)
        assertEquals("1 Corinthians 13:4", bible.search("1 cor 13:4").verses.single().refEn)
        assertEquals("Philippians 4:13", bible.search("phil 4:13").verses.single().refEn)
        assertEquals("Revelation 22:21", bible.search("黙 22:21").verses.single().refEn)
    }

    @Test fun wordSearch() {
        val shepherd = bible.search("shepherd")
        assertTrue(shepherd.total > 50)
        assertTrue(shepherd.verses.any { it.refEn == "Psalm 23:1" })
        val love = bible.search("愛")
        assertTrue(love.total > 300)
        assertTrue(love.verses.size <= 300)
        assertTrue(bible.search("牧者").verses.any { it.refEn == "Psalm 23:1" })
        assertEquals(0, bible.search("xyzzyqq").total)
    }

    @Test fun parserRejectsNonReferences() {
        assertNull(BibleBooks.parseRef("愛"))
        assertNull(BibleBooks.parseRef("shepherd"))
        assertNotNull(BibleBooks.parseRef("Song of Solomon 2:4"))
        assertEquals("1-3, 5, 7-8", BibleBooks.formatVerses(listOf(3, 1, 2, 5, 8, 7)))
    }

    @Test fun kjvCleaned() {
        val ps3 = bible.search("Psalm 3:1").verses.single().english
        assertTrue(ps3, ps3.startsWith("LORD, how are they increased"))
        assertTrue(bible.verses.none { '[' in it.english || '<' in it.english })
    }
}
