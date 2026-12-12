package com.hangulpen

import com.hangulpen.data.Verses
import org.junit.Assert.assertEquals
import org.junit.Assert.assertNotNull
import org.junit.Assert.assertTrue
import org.junit.Test

class VersesTest {
    private fun isHangulSyllable(c: Char) = c.code in 0xAC00..0xD7A3

    @Test fun everyWordIsWritableHangul() {
        for (v in Verses.all) for (w in v.words) {
            assertTrue("${v.refEn}: word '$w' has non-Hangul characters", w.all(::isHangulSyllable))
        }
    }

    @Test fun keyWordsBelongToTheirVerse() {
        for (v in Verses.all) {
            assertTrue("${v.refEn} has no key words", v.keyWords.isNotEmpty())
            for ((k, _) in v.keyWords) assertTrue("${v.refEn}: '$k'", v.korean.contains(k))
            // Memorize mode needs at least one blankable word
            assertTrue("${v.refEn}: nothing to blank", v.words.any { v.glossFor(it) != null })
        }
    }

    @Test fun knownVerses() {
        val john316 = Verses.all.first { it.refEn == "John 3:16" }
        assertEquals("요한복음 3:16", john316.refKo)
        assertTrue(john316.korean.startsWith("하나님이 세상을 이처럼 사랑하사"))
        assertNotNull(john316.glossFor("영생을"))
        assertEquals("The LORD is my shepherd; I shall not want.", Verses.all.first { it.refEn == "Psalm 23:1" }.english)
        assertEquals(34, Verses.all.size)
        assertEquals(Verses.all.size, Verses.all.map { it.id }.distinct().size)
    }
}
