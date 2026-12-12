package com.nihongopen

import com.nihongopen.data.JaText
import com.nihongopen.data.StrokeData
import com.nihongopen.data.Verses
import org.junit.Assert.assertEquals
import org.junit.Assert.assertNotNull
import org.junit.Assert.assertTrue
import org.junit.BeforeClass
import org.junit.Test

class VersesTest {
    companion object {
        @BeforeClass @JvmStatic fun load() = TestAssets.init()
    }

    @Test fun everyPhraseIsWritable() {
        for (v in Verses.all) for (w in v.words) {
            assertTrue("${v.refEn}: phrase '$w' has unwritable characters", w.isNotEmpty() && w.all(JaText::writable))
            assertTrue("${v.refEn}: phrase '$w' too long", w.length <= 6)
            for (c in w) assertTrue("${v.refEn}: no strokes for '$c'", StrokeData.has(c.toString()))
        }
    }

    @Test fun keyWordsBelongToTheirVerse() {
        for (v in Verses.all) {
            assertTrue("${v.refEn} has no key words", v.keyWords.isNotEmpty())
            for ((k, _) in v.keyWords) assertTrue("${v.refEn}: '$k'", v.japanese.contains(k))
            // Memorize mode needs at least one blankable word
            assertTrue("${v.refEn}: nothing to blank", v.words.any { v.glossFor(it) != null })
        }
    }

    @Test fun knownVerses() {
        val john316 = Verses.all.first { it.refEn == "John 3:16" }
        assertEquals("ヨハネによる福音書 3:16", john316.refJa)
        assertTrue(john316.japanese.startsWith("神はそのひとり子を賜わったほどに"))
        assertNotNull(john316.glossFor("永遠の命"))
        assertEquals("The LORD is my shepherd; I shall not want.", Verses.all.first { it.refEn == "Psalm 23:1" }.english)
        assertEquals(34, Verses.all.size)
        assertEquals(Verses.all.size, Verses.all.map { it.id }.distinct().size)
    }
}
