package com.nihongopen

import com.nihongopen.data.JaText
import com.nihongopen.data.Kana
import com.nihongopen.data.Songs
import com.nihongopen.data.StrokeData
import com.nihongopen.data.Vocabulary
import org.junit.Assert.assertEquals
import org.junit.Assert.assertTrue
import org.junit.BeforeClass
import org.junit.Test

class SongsTest {
    companion object {
        @BeforeClass @JvmStatic fun load() = TestAssets.init()
    }

    private val song = Songs.breathOfTheLord

    @Test fun everyPhraseCanBeWrittenWithGuides() {
        for (s in song.sections) {
            val v = song.verse(s)
            for (w in v.words) {
                assertTrue("${s.key}: '$w' too long", w.length <= 6)
                for (c in w) assertTrue("${s.key}: no strokes for '$c'", StrokeData.has(c.toString()))
            }
            assertTrue("${s.key}: nothing to blank", v.words.any { v.glossFor(it) != null })
        }
    }

    @Test fun readingsMatchTheLyrics() {
        for (s in song.sections) for (l in s.lines) {
            assertTrue(l.kana, l.kana.none { Kana.isKanji(it) })
            // Kana and punctuation in the lyric appear, in order, in its reading
            var i = 0
            for (c in l.japanese.filter { Kana.isKana(it) || !JaText.writable(it) }) {
                i = l.kana.indexOf(c, i); assertTrue("${l.japanese}: '$c' missing from reading", i >= 0); i++
            }
        }
    }

    @Test fun keyWordsAndIds() {
        assertEquals(6, song.words.size)
        val ids = song.sections.map { song.verse(it).id }
        assertEquals(ids.size, ids.distinct().size)
        assertTrue(ids.all { it.startsWith("song:") })
        for (s in song.sections) for ((k, _) in song.verse(s).keyWords) assertTrue(k, k in song.verse(s).japanese)
        // Every key word but 枯れた骨 (from verse 1, not yet included) is sung
        assertEquals(listOf("枯れた骨"), song.words.map { it.japanese }.filter { it !in song.japanese })
        assertEquals(6, Vocabulary.words.count { it.category == "Song: 主の息吹" })
        assertEquals("shu no ibuki", Vocabulary.words.first { it.japanese == "主の息吹" }.roman)
    }

    @Test fun speechReadings() {
        assertEquals("しゅの息吹", JaText.forSpeech("主の息吹"))
        assertEquals("しゅイエス", JaText.forSpeech("主イエス"))
        assertEquals("救い主", JaText.forSpeech("救い主"))
        assertEquals("主人", JaText.forSpeech("主人"))
        assertEquals("しゅのみこえを。", JaText.forSpeech("主の御声を。"))
    }
}
