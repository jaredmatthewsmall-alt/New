package com.nihongopen.data

/**
 * Worship songs for reading, listening, copy-writing (筆写) and memorizing.
 *
 * Each section of a song becomes a [Verse], so the verse tools (tap-to-hear, key words,
 * 筆写, 暗唱, progress) work on songs too.
 */
data class SongLine(val japanese: String, val kana: String, val english: String)

data class SongSection(val key: String, val labelJa: String, val labelEn: String, val lines: List<SongLine>)

/** A word the learner should know. [roman] is shown as written (Hepburn with spaces between words). */
data class SongWord(val japanese: String, val kana: String, val roman: String, val english: String)

data class Song(
    val id: String,
    val titleJa: String,
    val titleEn: String,
    val note: String,
    val sections: List<SongSection>,
    /** The song's significant words (shown in a table and added to the flashcards). */
    val words: List<SongWord>,
    /** Extra glosses for other words in the lyrics, shown as key words in the sections. */
    val glosses: List<Pair<String, String>> = emptyList(),
) {
    val japanese: String get() = sections.joinToString("") { s -> s.lines.joinToString("") { it.japanese } }

    fun sectionId(s: SongSection) = "song:$id:${s.key}"

    /** A section as a verse, with the key words that occur in it. */
    fun verse(s: SongSection): Verse {
        val ja = s.lines.joinToString("") { it.japanese }
        val keys = words.filter { it.japanese in ja }.map { it.japanese to "${it.english.lowercase()} — ${it.kana} ${it.roman}" } +
            glosses.filter { it.first in ja }
        return Verse(
            refJa = "$titleJa ・ ${s.labelJa}",
            refEn = "$titleEn · ${s.labelEn}",
            themeJa = THEME_JA, themeEn = THEME_EN,
            japanese = ja,
            english = s.lines.joinToString(" ") { it.english },
            keyWords = keys,
            customId = sectionId(s),
        )
    }

    companion object {
        const val THEME_JA = "賛美"
        const val THEME_EN = "Worship songs"
    }
}

object Songs {

    private fun l(ja: String, kana: String, en: String) = SongLine(ja, kana, en)

    private val chorus = l(
        "主の息吹によって、わたしたちは生き返る。ふたたび立ち上がる。",
        "しゅのいぶきによって、わたしたちはいきかえる。ふたたびたちあがる。",
        "By the breath of the Lord, we come alive and rise again.",
    )
    private val peopleWillKnow = l(
        "民は知る、あなただけが主であることを。",
        "たみはしる、あなただけがしゅであることを。",
        "The people will know that You alone are Lord.",
    )

    val breathOfTheLord = Song(
        id = "breath-of-the-lord",
        titleJa = "主の息吹",
        titleEn = "By the Breath of the Lord",
        note = "Based on Ezekiel 37 (the valley of dry bones). The Japanese lyrics are a study translation of the English, " +
            "in the style of the 口語訳 Bible. Verse 1 is not included yet.",
        sections = listOf(
            SongSection("chorus1", "サビ", "Chorus", listOf(chorus)),
            SongSection(
                "verse2", "2番", "Verse 2",
                listOf(
                    l("望みがすっかり絶えたときにも、主は言われる。", "のぞみがすっかりたえたときにも、しゅはいわれる。",
                        "Even when all hope is completely lost, the Lord declares,"),
                    l("「わたしはあなたがたの墓を開き、あなたがたを引き上げる。」", "「わたしはあなたがたのはかをひらき、あなたがたをひきあげる。」",
                        "“I will open your graves and bring you up.”"),
                    l("神の民は約束の地に導かれ、", "かみのたみはやくそくのちにみちびかれ、",
                        "The people of God are led into the promised land,"),
                    l("失われた者たちは、ふたたび集められる。", "うしなわれたものたちは、ふたたびあつめられる。",
                        "And those who were lost are gathered together once again."),
                ),
            ),
            SongSection(
                "chorus2", "サビ", "Chorus",
                listOf(
                    chorus, peopleWillKnow,
                    l("主は語られ、主のことばは成し遂げられる。", "しゅはかたられ、しゅのことばはなしとげられる。",
                        "The Lord speaks and brings His word to pass."),
                ),
            ),
            SongSection(
                "bridge1", "ブリッジ 1", "Bridge 1",
                listOf(
                    l("すっかり枯れはてたこの心にも、", "すっかりかれはてたこのこころにも、",
                        "Even into this heart that has completely withered,"),
                    l("わが魂よ、主のことばを聞け。", "わがたましいよ、しゅのことばをきけ。",
                        "O my soul, hear the word of the Lord,"),
                    l("とこしえに生ける神、主の御声を。", "とこしえにいけるかみ、しゅのみこえを。",
                        "The voice of the Lord, the everlasting God."),
                ),
            ),
            SongSection(
                "bridge2", "ブリッジ 2", "Bridge 2",
                listOf(
                    l("地のちりから、あなたは人を造り、", "ちのちりから、あなたはひとをつくり、",
                        "From the dust of the earth, You formed mankind,"),
                    l("息を吹き入れて、いのちを与えられた。", "いきをふきいれて、いのちをあたえられた。",
                        "Breathing into him and giving him life."),
                    l("よみがえられた主の息吹、聖霊が、", "よみがえられたしゅのいぶき、せいれいが、",
                        "The Holy Spirit—the breath of the risen Lord—"),
                    l("わたしたちのうちに住み、わたしたちを造り変える。", "わたしたちのうちにすみ、わたしたちをつくりかえる。",
                        "Dwells within us and transforms us."),
                ),
            ),
            SongSection(
                "final", "ラストサビ", "Final chorus",
                listOf(
                    chorus, peopleWillKnow, chorus,
                    l("わたしは知る、あなただけが主であることを。", "わたしはしる、あなただけがしゅであることを。",
                        "I will know that You alone are Lord."),
                ),
            ),
        ),
        words = listOf(
            SongWord("枯れた骨", "かれたほね", "kareta hone", "Dry bones"),
            SongWord("主の息吹", "しゅのいぶき", "shu no ibuki", "Breath of the Lord"),
            SongWord("生ける神", "いけるかみ", "ikeru kami", "Living God"),
            SongWord("主のことば", "しゅのことば", "shu no kotoba", "Word of the Lord"),
            SongWord("生き返る", "いきかえる", "ikikaeru", "Come back to life"),
            SongWord("立ち上がる", "たちあがる", "tachiagaru", "Rise up"),
        ),
        glosses = listOf(
            "望み" to "hope — のぞみ nozomi",
            "墓" to "grave — はか haka",
            "約束の地" to "the promised land — やくそくのち yakusoku no chi",
            "民" to "people (of God) — たみ tami",
            "集められる" to "are gathered (集める あつめる)",
            "成し遂げ" to "bring to pass, fulfil (成し遂げる なしとげる)",
            "枯れはてた" to "completely withered (枯れはてる かれはてる)",
            "魂" to "soul — たましい tamashii",
            "御声" to "voice (of God) — みこえ mikoe",
            "ちり" to "dust — chiri",
            "息" to "breath — いき iki",
            "聖霊" to "the Holy Spirit — せいれい seirei",
            "造り変える" to "transform, remake (つくりかえる)",
        ),
    )

    val all: List<Song> = listOf(breathOfTheLord)

    fun find(id: String) = all.firstOrNull { it.id == id }
}
