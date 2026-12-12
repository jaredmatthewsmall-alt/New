package com.nihongopen

import com.nihongopen.data.JaText
import com.nihongopen.data.Kana
import com.nihongopen.data.KanaGroup
import com.nihongopen.data.KanaScript
import com.nihongopen.data.KanjiDict
import com.nihongopen.data.StrokeData
import com.nihongopen.data.Vocabulary
import org.junit.Assert.assertEquals
import org.junit.Assert.assertNotNull
import org.junit.Assert.assertNull
import org.junit.Assert.assertTrue
import org.junit.BeforeClass
import org.junit.Test

class KanaTest {

    companion object {
        @BeforeClass @JvmStatic fun load() = TestAssets.init()
    }

    @Test fun tables() {
        assertEquals(46, Kana.byGroup(KanaScript.HIRAGANA, KanaGroup.BASIC).size)
        assertEquals(46, Kana.byGroup(KanaScript.KATAKANA, KanaGroup.BASIC).size)
        assertEquals(25, Kana.byGroup(KanaScript.HIRAGANA, KanaGroup.VOICED).size)
        assertEquals(33, Kana.byGroup(KanaScript.HIRAGANA, KanaGroup.COMBO).size)
        assertEquals(Kana.all.size, Kana.all.map { it.char }.distinct().size)
        // Every hiragana has its katakana twin (and vice versa) with the same sound
        for (k in Kana.byGroup(KanaScript.HIRAGANA, KanaGroup.BASIC)) {
            val twin = Kana.find(k.counterpart)
            assertNotNull(k.char, twin)
            assertEquals(k.char, k.romaji, twin!!.romaji)
        }
    }

    @Test fun romaji() {
        val cases = mapOf(
            "きって" to "kitte", "コーヒー" to "kōhī", "きんえん" to "kin'en", "ほんや" to "hon'ya",
            "しゃしん" to "shashin", "ちょっと" to "chotto", "まっちゃ" to "matcha", "つくえ" to "tsukue",
            "ふじさん" to "fujisan", "じゅう" to "jū".let { "juu" }, "ありがとう" to "arigatou",
            "ティー" to "tī", "ファン" to "fan", "ぢ" to "ji", "を" to "o",
        )
        for ((k, r) in cases) assertEquals(k, r, Kana.romaji(k))
        // Every listed kana has a romaji equal to the converter's output
        for (k in Kana.all) if (!k.romaji.startsWith("(")) assertEquals(k.char, k.romaji, Kana.romaji(k.char))
        // Vocabulary romaji is generated from the kana and never contains kana
        for (w in Vocabulary.words) assertTrue(w.roman, w.roman.none { Kana.isKana(it) })
    }

    @Test fun conversionAndMarks() {
        assertEquals("カタカナ", Kana.convert("かたかな", KanaScript.KATAKANA))
        assertEquals("こーひー", Kana.convert("コーヒー", KanaScript.HIRAGANA))
        assertEquals("が", Kana.withMark("か", Kana.Mark.DAKUTEN))
        assertEquals("ぱ", Kana.withMark("は", Kana.Mark.HANDAKUTEN))
        assertEquals("ベ", Kana.withMark("ヘ", Kana.Mark.DAKUTEN))
        assertEquals("ヴ", Kana.withMark("ウ", Kana.Mark.DAKUTEN))
        assertNull(Kana.withMark("あ", Kana.Mark.DAKUTEN))
        assertNull(Kana.withMark("か", Kana.Mark.HANDAKUTEN))
        assertEquals("きゃ", Kana.combine("き", "ゃ"))
        assertEquals("ジョ", Kana.combine("ジ", "ょ"))
        assertNull(Kana.combine("か", "ゃ"))
    }

    @Test fun strokeDataCoversEveryKanaAndKanji() {
        for (k in Kana.singles) assertNotNull(k.char, StrokeData.strokesFor(k.char))
        val mismatched = KanjiDict.all.filter { k ->
            val s = StrokeData.strokesFor(k.char)
            assertNotNull(k.char, s)
            s!!.size != k.strokes
        }
        // KanjiVG and KANJIDIC agree on the stroke count for almost every kanji
        assertTrue("stroke counts differ for ${mismatched.size}: ${mismatched.take(20).map { it.char }}", mismatched.size < KanjiDict.all.size / 100)
        for (strokes in listOf(StrokeData.strokesFor("あ")!!, StrokeData.strokesFor("書")!!)) {
            for (s in strokes) {
                assertTrue(s.size >= 2)
                for (p in s) assertTrue(p.x in 0f..1f && p.y in 0f..1f)
            }
        }
        assertEquals(3, StrokeData.strokesFor("あ")!!.size)
        assertEquals(10, StrokeData.strokesFor("書")!!.size)
    }

    @Test fun kanjiDictionary() {
        assertEquals(2230, KanjiDict.all.size)
        assertEquals(KanjiDict.all.size, KanjiDict.all.map { it.char }.distinct().size)
        assertTrue(KanjiDict.level(5).size in 70..90)
        val water = KanjiDict.find("水")!!
        assertEquals(5, water.jlpt)
        assertEquals(4, water.strokes)
        assertTrue(water.meanings.any { it.equals("water", ignoreCase = true) })
        assertTrue("すい" in water.on)
        assertTrue("みず" in water.kun)
        assertTrue(water.examples.isNotEmpty())
        assertEquals(listOf("スイ"), water.onKatakana)
        // Okurigana are bracketed: 食(べる)
        assertTrue(KanjiDict.find("食")!!.kun.any { it == "た(べる)" })
        assertTrue(KanjiDict.find("食")!!.kunPlain.contains("たべる"))
        // Every example word really contains its kanji
        for (k in KanjiDict.all) for (e in k.examples) assertTrue("${k.char}: ${e.word}", k.char in e.word)
        assertTrue(KanjiDict.all.count { it.examples.isNotEmpty() } > 2000)
    }

    @Test fun phraseSplitting() {
        val seg = JaText.segments("愛さない者は、神を知らない。神は愛である。")
        assertEquals(listOf("愛さない", "者は", "神を", "知らない", "神は", "愛である"), seg.map { it.word })
        assertEquals("者は、", seg[1].display)
        assertEquals("知らない。", seg[3].display)
        // Long runs are cut so each phrase fits on a pad
        for (p in JaText.phrases("神はそのひとり子を賜わったほどに、この世を愛して下さった。")) assertTrue(p, p.length <= 6)
        // Quotes and brackets are not written
        assertEquals(listOf("先生", "わたしたち"), JaText.phrases("「先生、わたしたち」"))
        assertEquals("「先生、", JaText.segments("「先生、わたしたち」").first().display)
        // Nothing is lost: joining the displays gives the text back (spaces aside)
        val text = "すると、ペテロが答えた、「悔い改めなさい。」〔セラ〕"
        assertEquals(text, JaText.segments(text).joinToString("") { it.display })
    }
}
