package com.nihongopen.data

/**
 * Worship songs for singing, reading, copy-writing (筆写) and memorizing.
 *
 * Each section of a song becomes a [Verse], so the verse tools (tap-to-hear, key words,
 * 筆写, 暗唱, progress) work on songs too.
 */
data class SongLine(val japanese: String, val kana: String, val romaji: String, val english: String)

data class SongSection(val key: String, val labelJa: String, val labelEn: String, val lines: List<SongLine>)

/** A word to practise: [roman] in Hepburn, [soundsLike] an English pronunciation approximation. */
data class SongWord(val japanese: String, val kana: String, val roman: String, val english: String, val soundsLike: String = "")

/** One line of a chorus broken into beats: (Japanese chunk, romaji with syllables, English approximation). */
data class BeatLine(val title: String, val japanese: String, val english: String, val beats: List<Triple<String, String, String>>)

data class PlanDay(val day: Int, val text: String, val sectionKey: String? = null)

data class Song(
    val id: String,
    val titleJa: String,
    val titleEn: String,
    val note: String,
    val sections: List<SongSection>,
    /** Words to practise (table, flashcards). */
    val words: List<SongWord>,
    /** Extra glosses for other words in the lyrics, shown as key words in the sections. */
    val glosses: List<Pair<String, String>> = emptyList(),
    /** Words sung differently from their usual reading, e.g. 聖霊 sung いぶき. */
    val sayAs: List<Pair<String, String>> = emptyList(),
    val beats: List<BeatLine> = emptyList(),
    val pronunciationNotes: List<String> = emptyList(),
    val plan: List<PlanDay> = emptyList(),
) {
    val japanese: String get() = sections.joinToString(" ") { s -> s.lines.joinToString(" ") { it.japanese } }

    fun sectionId(s: SongSection) = "song:$id:${s.key}"

    /** A section as a verse, with the key words that occur in it. */
    fun verse(s: SongSection): Verse {
        val ja = s.lines.joinToString(" ") { it.japanese }
        val keys = words.filter { it.japanese.length > 1 && it.japanese in ja }
            .map { it.japanese to "${it.english.lowercase()} — ${it.kana} ${it.roman.lowercase()}" } +
            glosses.filter { it.first in ja }
        return Verse(
            refJa = "$titleJa ・ ${s.labelJa}",
            refEn = "$titleEn · ${s.labelEn}",
            themeJa = THEME_JA, themeEn = THEME_EN,
            japanese = ja,
            english = s.lines.joinToString(" ") { it.english },
            keyWords = keys.distinctBy { it.first },
            customId = sectionId(s),
            sayAs = sayAs,
        )
    }

    companion object {
        const val THEME_JA = "賛美"
        const val THEME_EN = "Worship songs"

        /** How Japanese vowels sound: (vowel, said like, English example). */
        val VOWELS = listOf(
            Triple("A", "Ah", "father"),
            Triple("I", "Ee", "see"),
            Triple("U", "Oo (lips relaxed, not rounded)", "food"),
            Triple("E", "Eh", "bed"),
            Triple("O", "Oh", "go, without the final glide"),
        )
    }
}

object Songs {

    private fun l(romaji: String, ja: String, kana: String, en: String) = SongLine(ja, kana, romaji, en)

    private val chorus = l(
        "Shu no ibuki de ikikaeri tachiagaru", "主の息吹で生き返り立ち上がる", "しゅのいぶきでいきかえりたちあがる",
        "By the breath of the Lord, we come alive and rise again.",
    )
    private val peopleKnow = l(
        "Anata koso ga shu de aru to tami wa shiru", "あなたこそが主であると民は知る", "あなたこそがしゅであるとたみはしる",
        "The people will know that You alone are Lord.",
    )
    private val iKnow = l(
        "Anata koso ga shu de aru to watashi wa shiru", "あなたこそが主であると私は知る", "あなたこそがしゅであるとわたしはしる",
        "I will know that You alone are Lord.",
    )

    val breathOfTheLord = Song(
        id = "breath-of-the-lord",
        titleJa = "主の息吹",
        titleEn = "Breath of the Lord (Dry Bones)",
        note = "Based on Ezekiel 37, the valley of dry bones. In bridge 2 the songwriter has 聖霊 (Holy Spirit, normally せいれい) " +
            "sung as いぶき (breath). Vowels may be held longer in the recording to fit the melody.",
        sections = listOf(
            SongSection(
                "verse1", "1番", "Verse 1",
                listOf(
                    l("Kareta hone no tanima ni watashi wa tatsu", "枯れた骨の谷間に私は立つ", "かれたほねのたにまにわたしはたつ",
                        "I stand in the valley of dry bones."),
                    l("Inochi no kakera mo mienai kono basho ni", "命の欠片も見えない この場所に", "いのちのかけらもみえない このばしょに",
                        "In this place where not even a trace of life can be seen."),
                    l("Kono hone wa ikirareru ka to anata ga tou", "「この骨は生きられるか」とあなたが問う", "「このほねはいきられるか」とあなたがとう",
                        "“Can these bones live?” You ask."),
                    l("Kareta hone yo ikeru kami no kotoba o kike", "枯れた骨よ 生ける神のことばを聞け", "かれたほねよ いけるかみのことばをきけ",
                        "O dry bones, hear the word of the living God."),
                ),
            ),
            SongSection("chorus1", "サビ", "Chorus", listOf(chorus)),
            SongSection(
                "verse2", "2番", "Verse 2",
                listOf(
                    l("Nozomi ga taehatete mo shu wa iwareru", "望みが絶え果てても 主は言われる", "のぞみがたえはてても しゅはいわれる",
                        "Even when all hope is lost, the Lord declares."),
                    l("Watashi ga haka o hiraite hikiageru", "「わたしが墓を開いて 引き上げる」", "「わたしがはかをひらいて ひきあげる」",
                        "“I will open your graves and bring you up.”"),
                    l("Kami no tami yakusoku no chi ni michibikare", "神の民 約束の地に導かれ", "かみのたみ やくそくのちにみちびかれ",
                        "The people of God are led into the promised land."),
                    l("Ushinawareta mono ga futatabi atsumerareru", "失われた者が 再び 集められる", "うしなわれたものが ふたたび あつめられる",
                        "Those who were lost are gathered together once again."),
                ),
            ),
            SongSection(
                "chorus2", "サビ", "Chorus",
                listOf(
                    l("Shu wa katari nashitogeru", "主は語り成し遂げる", "しゅはかたりなしとげる",
                        "The Lord speaks and brings it to pass."),
                ),
            ),
            SongSection(
                "bridge1", "ブリッジ 1", "Bridge 1",
                listOf(
                    l("Karehateta kono kokoro ni mo", "枯れ果てた この心にも", "かれはてた このこころにも",
                        "Even into this heart that has completely withered."),
                    l("Waga tamashii shu no kotoba o kike", "わがたましい 主のことばを聞け", "わがたましい しゅのことばをきけ",
                        "O my soul, hear the word of the Lord."),
                    l("Tokoshie no kami shu no koe o", "とこしえの神 主の声を", "とこしえのかみ しゅのこえを",
                        "Hear the voice of the Lord, the everlasting God."),
                ),
            ),
            SongSection(
                "bridge2", "ブリッジ 2", "Bridge 2",
                listOf(
                    l("Tsuchi no chiri de hito o tsukuri", "土の塵で人を造り", "つちのちりでひとをつくり",
                        "From the dust of the earth, You formed mankind."),
                    l("Iki fukiire inochi yadosu", "息 吹き入れ いのち宿す", "いき ふきいれ いのちやどす",
                        "Breathing into him and giving him life."),
                    l("Yomigaeri no shu no ibuki ga", "よみがえりの主の聖霊が", "よみがえりのしゅのいぶきが",
                        "The Holy Spirit—the breath of the risen Lord."),
                    l("Uchi ni yadori tsukurikaeru", "うちに宿り造り変える", "うちにやどりつくりかえる",
                        "Dwells within us and transforms us."),
                ),
            ),
            SongSection("final", "ラストサビ", "Final chorus", listOf(chorus, peopleKnow, chorus, iKnow, chorus, iKnow)),
        ),
        words = listOf(
            SongWord("主", "しゅ", "Shu", "Lord", "Shoo"),
            SongWord("息吹", "いぶき", "Ibuki", "Breath", "Ee-boo-kee"),
            SongWord("命", "いのち", "Inochi", "Life", "Ee-noh-chee"),
            SongWord("神", "かみ", "Kami", "God", "Kah-mee"),
            SongWord("骨", "ほね", "Hone", "Bones", "Hoh-neh"),
            SongWord("心", "こころ", "Kokoro", "Heart", "Koh-koh-roh"),
            SongWord("魂", "たましい", "Tamashii", "Soul", "Tah-mah-shee-ee"),
            SongWord("生き返り", "いきかえり", "Ikikaeri", "Coming alive again", "Ee-kee-kah-eh-ree"),
            SongWord("立ち上がる", "たちあがる", "Tachiagaru", "Rise up", "Tah-chee-ah-gah-roo"),
            SongWord("よみがえり", "よみがえり", "Yomigaeri", "Resurrection", "Yoh-mee-gah-eh-ree"),
            SongWord("枯れた骨", "かれたほね", "Kareta hone", "Dry bones"),
            SongWord("主の息吹", "しゅのいぶき", "Shu no ibuki", "Breath of the Lord"),
            SongWord("生ける神", "いけるかみ", "Ikeru kami", "Living God"),
            SongWord("主のことば", "しゅのことば", "Shu no kotoba", "Word of the Lord"),
            SongWord("生き返る", "いきかえる", "Ikikaeru", "Come back to life"),
        ),
        glosses = listOf(
            "谷間" to "valley — たにま tanima",
            "欠片" to "fragment, trace — かけら kakera",
            "場所" to "place — ばしょ basho",
            "問う" to "to ask — とう tou",
            "聞け" to "hear! (聞く きく)",
            "望み" to "hope — のぞみ nozomi",
            "絶え果て" to "to die out completely (絶え果てる たえはてる)",
            "墓" to "grave — はか haka",
            "引き上げる" to "to bring up — ひきあげる hikiageru",
            "民" to "people (of God) — たみ tami",
            "約束の地" to "the promised land — やくそくのち yakusoku no chi",
            "導かれ" to "are led (導く みちびく)",
            "集められる" to "are gathered (集める あつめる)",
            "成し遂げる" to "to bring to pass — なしとげる nashitogeru",
            "枯れ果てた" to "completely withered (枯れ果てる かれはてる)",
            "たましい" to "soul — tamashii",
            "とこしえ" to "everlasting — tokoshie",
            "声" to "voice — こえ koe",
            "塵" to "dust — ちり chiri",
            "土" to "earth, soil — つち tsuchi",
            "吹き入れ" to "breathe into (吹き入れる ふきいれる)",
            "宿す" to "to give a home to, to carry (やどす yadosu)",
            "聖霊" to "the Holy Spirit — sung いぶき ibuki here (usually せいれい seirei)",
            "宿り" to "dwells (宿る やどる)",
            "造り変える" to "to transform — つくりかえる tsukurikaeru",
            "知る" to "to know — しる shiru",
        ),
        sayAs = listOf("聖霊" to "いぶき"),
        beats = listOf(
            BeatLine(
                "Line 1", "主の息吹で生き返り立ち上がる", "By the breath of the Lord, we come alive and rise again.",
                listOf(
                    Triple("主の息吹で", "Shu no i-bu-ki de", "Shoo noh ee-boo-kee deh"),
                    Triple("生き返り", "I-ki-ka-e-ri", "Ee-kee-kah-eh-ree"),
                    Triple("立ち上がる", "Ta-chi-a-ga-ru", "Tah-chee-ah-gah-roo"),
                ),
            ),
            BeatLine(
                "Line 2", "あなたこそが主であると民は知る", "The people will know that You alone are Lord.",
                listOf(
                    Triple("あなたこそが", "A-na-ta ko-so ga", "Ah-nah-tah koh-soh gah"),
                    Triple("主であると", "Shu de a-ru to", "Shoo deh ah-roo toh"),
                    Triple("民は知る", "Ta-mi wa shi-ru", "Tah-mee wah shee-roo"),
                ),
            ),
            BeatLine(
                "Final declaration", "あなたこそが主であると私は知る", "I will know that You alone are Lord.",
                listOf(
                    Triple("あなたこそが", "A-na-ta ko-so ga", "Ah-nah-tah koh-soh gah"),
                    Triple("主であると", "Shu de a-ru to", "Shoo deh ah-roo toh"),
                    Triple("私は知る", "Wa-ta-shi wa shi-ru", "Wah-tah-shee wah shee-roo"),
                ),
            ),
        ),
        pronunciationNotes = listOf(
            "The Japanese R is a light tongue tap, somewhere between an English R, L and D.",
            "The particle は is pronounced wa rather than ha.",
            "The particle を is pronounced o rather than wo.",
            "聖霊 normally means Holy Spirit and is pronounced seirei, but the songwriter indicates ibuki for this song.",
            "The guide follows the written lyrics. Vowels may be extended in the recording to fit the melody.",
        ),
        plan = listOf(
            PlanDay(1, "Japanese vowels and chorus line 1"),
            PlanDay(2, "Remaining chorus and final declaration", "final"),
            PlanDay(3, "Verse 1", "verse1"),
            PlanDay(4, "Verse 2", "verse2"),
            PlanDay(5, "Both bridges", "bridge1"),
            PlanDay(6, "Sing the entire song while reading the romaji"),
            PlanDay(7, "Sing along while reading the original Japanese"),
        ),
    )

    val all: List<Song> = listOf(breathOfTheLord)

    fun find(id: String) = all.firstOrNull { it.id == id }
}
